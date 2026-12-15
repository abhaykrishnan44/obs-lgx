#include <obs-module.h>
#include <util/platform.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "CapturePipeline.h"
#include "NoSignalCard.h"
#include "lgxinterfaces.h"
#include "usb/DeviceSession.h"
#include "usb/UsbContext.h"

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("obs-lgx", "en-US")

MODULE_EXPORT const char *obs_module_name(void)
{
    return "AVerMedia LGX / LGX2 Capture";
}

MODULE_EXPORT const char *obs_module_description(void)
{
    return "Native USB 3.0 capture source for AVerMedia Live Gamer Extreme (GC550) and LGX2 (GC551).";
}

namespace {

    constexpr const char *PROP_STATUS_INFO = "status_info";
    constexpr const char *PROP_DEVICE_MODE = "device_mode";
    constexpr const char *PROP_COLOR_SPACE = "color_space";
    constexpr const char *PROP_COLOR_RANGE = "color_range";
    constexpr const char *PROP_SHOW_STATUS_CARD = "show_status_card";
    constexpr const char *PROP_DEACTIVATE_WHEN_HIDDEN = "deactivate_when_not_showing";
    constexpr const char *PROP_RECONNECT = "reconnect";

    enum DeviceMode : int {
        DEVICE_AUTO = 0,
        DEVICE_LGX = 1,
        DEVICE_LGX2 = 2,
    };

    enum ColorSpaceMode : int {
        CS_AUTO = 0,
        CS_709 = 1,
        CS_601 = 2,
    };

    enum ColorRangeMode : int {
        RANGE_PARTIAL = 0,
        RANGE_FULL = 1,
    };

    enum class LinkHealth {
        Normal,
        Warning,
        Error,
    };

    class ObsVideoOutput final : public lgx2::VideoOutput {
    public:
        explicit ObsVideoOutput(obs_source_t *source) : _source{source} {
            updateColorParameters();
        }

        void initialiseVideo(lgx2::VideoScale) override {}
        void display() override {}
        void shutdownVideo() override {}

        void setVideoDimensions(uint16_t width, uint16_t height) override {
            if (width == 0 || height == 0) return;
            if (width == _width && height == _height) return;
            _width = width;
            _height = height;
            updateColorParameters();
        }

        void setColorOptions(int colorSpaceMode, int colorRangeMode) {
            if (colorSpaceMode == _colorSpaceMode && colorRangeMode == _colorRangeMode) return;
            _colorSpaceMode = colorSpaceMode;
            _colorRangeMode = colorRangeMode;
            updateColorParameters();
        }

        void showNoSignal(lgx2::InputState) override {
            _clearedWhenHidden = false;
        }

        void videoFrameAvailable(uint32_t *image) override {
            if (image == nullptr) return;
            _clearedWhenHidden = false;

            obs_source_frame2 frame{};
            frame.data[0] = reinterpret_cast<uint8_t *>(image);
            frame.linesize[0] = static_cast<uint32_t>(_width) * 2;
            frame.width = _width;
            frame.height = _height;
            frame.timestamp = os_gettime_ns();
            frame.format = VIDEO_FORMAT_YUY2;
            frame.range = _range;
            std::memcpy(frame.color_matrix, _colorMatrix, sizeof(_colorMatrix));
            std::memcpy(frame.color_range_min, _colorRangeMin, sizeof(_colorRangeMin));
            std::memcpy(frame.color_range_max, _colorRangeMax, sizeof(_colorRangeMax));
            obs_source_output_video2(_source, &frame);
        }

        void clearFrame() {
            if (!_clearedWhenHidden) {
                obs_source_output_video2(_source, nullptr);
                _clearedWhenHidden = true;
            }
        }

        void tickNoSignal(lgx2::InputState state, bool showCard, lgx2::CapturePipeline::Clock::time_point now) {
            if (!showCard) {
                clearFrame();
                return;
            }
            _clearedWhenHidden = false;

            if (_lastCardTime != lgx2::CapturePipeline::Clock::time_point{} &&
                state == _lastCardState &&
                now - _lastCardTime < std::chrono::milliseconds(100)) {
                return;
            }
            _lastCardTime = now;
            _lastCardState = state;

            obs_source_frame2 frame{};
            frame.data[0] = reinterpret_cast<uint8_t *>(_card.frame(state));
            frame.linesize[0] = static_cast<uint32_t>(lgx2::NoSignalCard::WIDTH) * 2;
            frame.width = lgx2::NoSignalCard::WIDTH;
            frame.height = lgx2::NoSignalCard::HEIGHT;
            frame.timestamp = os_gettime_ns();
            frame.format = VIDEO_FORMAT_YUY2;
            frame.range = VIDEO_RANGE_PARTIAL;
            video_format_get_parameters_for_format(
                    VIDEO_CS_709, VIDEO_RANGE_PARTIAL, VIDEO_FORMAT_YUY2,
                    frame.color_matrix, frame.color_range_min, frame.color_range_max);
            obs_source_output_video2(_source, &frame);
        }

        void resetCardClock() {
            _lastCardTime = {};
        }

    private:
        void updateColorParameters() {
            enum video_colorspace cs = VIDEO_CS_709;
            if (_colorSpaceMode == CS_601 || (_colorSpaceMode == CS_AUTO && _height < 720)) {
                cs = VIDEO_CS_601;
            }
            _range = (_colorRangeMode == RANGE_FULL) ? VIDEO_RANGE_FULL : VIDEO_RANGE_PARTIAL;
            video_format_get_parameters_for_format(
                    cs, _range, VIDEO_FORMAT_YUY2,
                    _colorMatrix, _colorRangeMin, _colorRangeMax);
        }

        obs_source_t *_source;
        uint16_t _width{1920};
        uint16_t _height{1080};
        int _colorSpaceMode{CS_AUTO};
        int _colorRangeMode{RANGE_PARTIAL};
        enum video_range_type _range{VIDEO_RANGE_PARTIAL};
        float _colorMatrix[16]{};
        float _colorRangeMin[3]{};
        float _colorRangeMax[3]{};

        lgx2::NoSignalCard _card;
        lgx2::InputState _lastCardState{lgx2::InputState::Signal};
        lgx2::CapturePipeline::Clock::time_point _lastCardTime{};
        bool _clearedWhenHidden{false};
    };

    class ObsAudioOutput final : public lgx2::AudioOutput {
    public:
        explicit ObsAudioOutput(obs_source_t *source) : _source{source} {}

        void initialiseAudio() override {}
        void render() override {}
        void shutdownAudio() override {}

        void audioFrameAvailable(const uint8_t *audio, uint32_t byteLength) override {
            if (audio == nullptr || byteLength < 4) return;
            obs_source_audio pkt{};
            pkt.data[0] = audio;
            pkt.frames = byteLength / 4;
            pkt.speakers = SPEAKERS_STEREO;
            pkt.format = AUDIO_FORMAT_16BIT;
            pkt.samples_per_sec = 48000;
            pkt.timestamp = os_gettime_ns();
            obs_source_output_audio(_source, &pkt);
        }

    private:
        obs_source_t *_source;
    };

    class LgxObsSource {
    public:
        LgxObsSource(obs_data_t *settings, obs_source_t *source)
                : _video{source},
                  _audio{source},
                  _pipeline{&_video, &_audio, lgx2::CapturePipeline::Options{}},
                  _showing{obs_source_showing(source)} {
            updateSettings(settings);
            _worker = std::thread(&LgxObsSource::run, this);
        }

        ~LgxObsSource() {
            _stopping.store(true, std::memory_order_release);
            if (_worker.joinable()) _worker.join();
        }

        void updateSettings(obs_data_t *settings) {
            const int newMode = static_cast<int>(obs_data_get_int(settings, PROP_DEVICE_MODE));
            const int newCs = static_cast<int>(obs_data_get_int(settings, PROP_COLOR_SPACE));
            const int newRange = static_cast<int>(obs_data_get_int(settings, PROP_COLOR_RANGE));
            const bool newCard = obs_data_get_bool(settings, PROP_SHOW_STATUS_CARD);
            const bool newDeactivate = obs_data_get_bool(settings, PROP_DEACTIVATE_WHEN_HIDDEN);

            const int prevMode = _deviceMode.exchange(newMode, std::memory_order_relaxed);
            _colorSpaceMode.store(newCs, std::memory_order_relaxed);
            _colorRangeMode.store(newRange, std::memory_order_relaxed);
            _showStatusCard.store(newCard, std::memory_order_relaxed);
            _deactivateWhenHidden.store(newDeactivate, std::memory_order_relaxed);

            if (prevMode != newMode) {
                _reconnectRequested.store(true, std::memory_order_release);
            }
        }

        void setShowing(bool showing) {
            _showing.store(showing, std::memory_order_release);
        }

        void requestReconnect() {
            _reconnectRequested.store(true, std::memory_order_release);
        }

        void statusSummary(std::string &text, LinkHealth &health) const {
            std::lock_guard<std::mutex> lock(_statusMutex);
            text = _statusText;
            health = _statusHealth;
        }

    private:
        static bool matchesMode(lgx2::DeviceType type, int mode) {
            if (mode == DEVICE_LGX) return type == lgx2::DeviceType::LGX;
            if (mode == DEVICE_LGX2) return type == lgx2::DeviceType::LGX2;
            return true;
        }

        static const char *deviceName(lgx2::DeviceType type) {
            return type == lgx2::DeviceType::LGX ? "LGX (GC550)" : "LGX2 (GC551)";
        }

        void setStatus(const std::string &text, LinkHealth health) {
            std::lock_guard<std::mutex> lock(_statusMutex);
            _statusText = text;
            _statusHealth = health;
        }

        void tryOpenSession(int mode) {
            auto devices = _context.findDevices();
            for (const auto &found : devices) {
                if (!matchesMode(found.type(), mode)) continue;
                try {
                    libusb::DeviceSession::Options opts;
                    opts.statusPoll = true;
                    auto session = std::make_unique<libusb::DeviceSession>(found.device(), found.type(), opts);
                    session->bootstrap();
                    session->start();
                    _session = std::move(session);
                    blog(LOG_INFO, "[obs-lgx] Connected and capturing from %s", deviceName(found.type()));
                    setStatus(std::string("Connected: ") + deviceName(found.type()), LinkHealth::Normal);
                    return;
                } catch (const std::exception &e) {
                    blog(LOG_WARNING, "[obs-lgx] Failed to open %s: %s", deviceName(found.type()), e.what());
                    std::string errMsg = std::string(deviceName(found.type())) + " error: " + e.what();
#ifdef _WIN32
                    errMsg += " — Make sure WinUSB is bound to 07ca:4710 (GC550) or 07ca:0551 (GC551) via Zadig.";
#endif
                    setStatus(errMsg, LinkHealth::Error);
                }
            }

            lgx2::DeviceType usb2Type;
            if (_context.findUsb2OnlyDevice(usb2Type) && matchesMode(usb2Type, mode)) {
                setStatus(std::string(deviceName(usb2Type)) +
                          " detected on USB 2.0 (480 Mbps). Connect via a USB 3.0 SuperSpeed cable and port.",
                          LinkHealth::Warning);
            } else {
                setStatus("Waiting for an AVerMedia LGX / LGX2 on USB 3.0...", LinkHealth::Warning);
            }
        }

        void closeSession(const char *reason) {
            if (!_session) return;
            blog(LOG_INFO, "[obs-lgx] Disconnected (%s)", reason);
            _session->stop();
            _session.reset();
        }

        void run() {
            using Clock = lgx2::CapturePipeline::Clock;
            Clock::time_point nextScan{};
            lgx2::InputState prevState{lgx2::InputState::Signal};
            std::string lastSignalSummary;

            while (!_stopping.load(std::memory_order_acquire)) {
                auto now = Clock::now();

                _video.setColorOptions(
                        _colorSpaceMode.load(std::memory_order_relaxed),
                        _colorRangeMode.load(std::memory_order_relaxed));

                const bool deactivate = _deactivateWhenHidden.load(std::memory_order_relaxed) &&
                                        !_showing.load(std::memory_order_acquire);

                if (deactivate) {
                    if (_session) {
                        closeSession("source hidden");
                        _video.clearFrame();
                    }
                    setStatus("Deactivated (source is not showing)", LinkHealth::Normal);
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                    continue;
                }

                if (_reconnectRequested.exchange(false, std::memory_order_acq_rel)) {
                    closeSession("reconnect requested");
                    nextScan = now;
                }

                if (_session && _session->ended()) {
                    std::string reason = _session->endReason();
                    closeSession(reason.empty() ? "session ended" : reason.c_str());
                    nextScan = now + std::chrono::milliseconds(500);
                }

                if (!_session && now >= nextScan) {
                    tryOpenSession(_deviceMode.load(std::memory_order_relaxed));
                    nextScan = Clock::now() + std::chrono::milliseconds(_session ? 500 : 1000);
                }

                const lgx2::InputState state = _session ? _session->inputState() : lgx2::InputState::NoDevice;
                if (state != prevState) {
                    _video.resetCardClock();
                    prevState = state;
                }

                _pipeline.setInputState(state, now);

                if (_session) {
                    uint16_t w = 1920;
                    uint16_t h = 1080;
                    _session->videoDimensions(w, h);
                    _pipeline.setVideoDimensions(w, h);

                    std::string desc = _session->statusDescription();
                    if (desc != lastSignalSummary) {
                        lastSignalSummary = desc;
                        LinkHealth health = (state == lgx2::InputState::Signal) ? LinkHealth::Normal :
                                            (state == lgx2::InputState::Protected) ? LinkHealth::Error :
                                            LinkHealth::Warning;
                        setStatus(std::string(deviceName(_session->type())) + ": " + desc, health);
                    }

                    if (_pipeline.wantsData()) {
                        _session->deliver([this](uint8_t *data, uint32_t length, bool gapped) {
                            _pipeline.feed(data, length, gapped);
                        });
                    } else {
                        _session->discard();
                    }
                } else {
                    lastSignalSummary.clear();
                }

                _pipeline.tick(now);

                if (state != lgx2::InputState::Signal) {
                    _video.tickNoSignal(state, _showStatusCard.load(std::memory_order_relaxed), now);
                }

                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }

            closeSession("source destroyed");
        }

        libusb::UsbContext _context;
        std::unique_ptr<libusb::DeviceSession> _session;
        ObsVideoOutput _video;
        ObsAudioOutput _audio;
        lgx2::CapturePipeline _pipeline;

        std::atomic<int> _deviceMode{DEVICE_AUTO};
        std::atomic<int> _colorSpaceMode{CS_AUTO};
        std::atomic<int> _colorRangeMode{RANGE_PARTIAL};
        std::atomic<bool> _showStatusCard{true};
        std::atomic<bool> _deactivateWhenHidden{false};
        std::atomic<bool> _showing{true};
        std::atomic<bool> _reconnectRequested{false};
        std::atomic<bool> _stopping{false};

        mutable std::mutex _statusMutex;
        std::string _statusText{"Initialising..."};
        LinkHealth _statusHealth{LinkHealth::Normal};

        std::thread _worker;
    };

    void updateStatusProperty(obs_property_t *prop, LgxObsSource *src) {
        if (prop == nullptr || src == nullptr) return;
        std::string text;
        LinkHealth health = LinkHealth::Normal;
        src->statusSummary(text, health);
        obs_property_set_description(prop, text.c_str());
        obs_text_info_type infoType = (health == LinkHealth::Error) ? OBS_TEXT_INFO_ERROR :
                                      (health == LinkHealth::Warning) ? OBS_TEXT_INFO_WARNING :
                                      OBS_TEXT_INFO_NORMAL;
        obs_property_text_set_info_type(prop, infoType);
    }

    const char *lgx_get_name(void *) {
        return obs_module_text("LgxSourceName");
    }

    void *lgx_create(obs_data_t *settings, obs_source_t *source) {
        try {
            return new LgxObsSource(settings, source);
        } catch (const std::exception &e) {
            blog(LOG_ERROR, "[obs-lgx] Failed to create source: %s", e.what());
            return nullptr;
        }
    }

    void lgx_destroy(void *data) {
        delete static_cast<LgxObsSource *>(data);
    }

    void lgx_get_defaults(obs_data_t *settings) {
        obs_data_set_default_int(settings, PROP_DEVICE_MODE, DEVICE_AUTO);
        obs_data_set_default_int(settings, PROP_COLOR_SPACE, CS_AUTO);
        obs_data_set_default_int(settings, PROP_COLOR_RANGE, RANGE_PARTIAL);
        obs_data_set_default_bool(settings, PROP_SHOW_STATUS_CARD, true);
        obs_data_set_default_bool(settings, PROP_DEACTIVATE_WHEN_HIDDEN, false);
    }

    bool lgx_reconnect_clicked(obs_properties_t *props, obs_property_t *, void *data) {
        auto *src = static_cast<LgxObsSource *>(data);
        if (src != nullptr) {
            src->requestReconnect();
            updateStatusProperty(obs_properties_get(props, PROP_STATUS_INFO), src);
        }
        return true;
    }

    obs_properties_t *lgx_get_properties(void *data) {
        obs_properties_t *props = obs_properties_create();
        auto *src = static_cast<LgxObsSource *>(data);

        obs_property_t *infoProp = obs_properties_add_text(
                props, PROP_STATUS_INFO, obs_module_text("StatusInfo"), OBS_TEXT_INFO);
        obs_property_text_set_info_word_wrap(infoProp, true);
        updateStatusProperty(infoProp, src);

        obs_property_t *devList = obs_properties_add_list(
                props, PROP_DEVICE_MODE, obs_module_text("DeviceMode"),
                OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
        obs_property_list_add_int(devList, obs_module_text("DeviceMode.Auto"), DEVICE_AUTO);
        obs_property_list_add_int(devList, obs_module_text("DeviceMode.LGX"), DEVICE_LGX);
        obs_property_list_add_int(devList, obs_module_text("DeviceMode.LGX2"), DEVICE_LGX2);

        obs_property_t *csList = obs_properties_add_list(
                props, PROP_COLOR_SPACE, obs_module_text("ColorSpace"),
                OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
        obs_property_list_add_int(csList, obs_module_text("ColorSpace.Auto"), CS_AUTO);
        obs_property_list_add_int(csList, obs_module_text("ColorSpace.709"), CS_709);
        obs_property_list_add_int(csList, obs_module_text("ColorSpace.601"), CS_601);

        obs_property_t *rangeList = obs_properties_add_list(
                props, PROP_COLOR_RANGE, obs_module_text("ColorRange"),
                OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
        obs_property_list_add_int(rangeList, obs_module_text("ColorRange.Partial"), RANGE_PARTIAL);
        obs_property_list_add_int(rangeList, obs_module_text("ColorRange.Full"), RANGE_FULL);

        obs_properties_add_bool(props, PROP_SHOW_STATUS_CARD, obs_module_text("ShowStatusCard"));
        obs_properties_add_bool(props, PROP_DEACTIVATE_WHEN_HIDDEN, obs_module_text("DeactivateWhenHidden"));
        obs_properties_add_button2(props, PROP_RECONNECT, obs_module_text("Reconnect"), lgx_reconnect_clicked, nullptr);

        return props;
    }

    void lgx_update(void *data, obs_data_t *settings) {
        if (data != nullptr) {
            static_cast<LgxObsSource *>(data)->updateSettings(settings);
        }
    }

    void lgx_show(void *data) {
        if (data != nullptr) {
            static_cast<LgxObsSource *>(data)->setShowing(true);
        }
    }

    void lgx_hide(void *data) {
        if (data != nullptr) {
            static_cast<LgxObsSource *>(data)->setShowing(false);
        }
    }

    obs_source_info createLgxSourceInfo() {
        obs_source_info info{};
        info.id = "avermedia_lgx_source";
        info.type = OBS_SOURCE_TYPE_INPUT;
        info.output_flags = OBS_SOURCE_ASYNC_VIDEO | OBS_SOURCE_AUDIO | OBS_SOURCE_DO_NOT_DUPLICATE;
        info.get_name = lgx_get_name;
        info.create = lgx_create;
        info.destroy = lgx_destroy;
        info.get_defaults = lgx_get_defaults;
        info.get_properties = lgx_get_properties;
        info.update = lgx_update;
        info.show = lgx_show;
        info.hide = lgx_hide;
        info.icon_type = OBS_ICON_TYPE_CAMERA;
        return info;
    }

} // namespace

static obs_source_info g_lgxSourceInfo = createLgxSourceInfo();

bool obs_module_load(void)
{
    obs_register_source(&g_lgxSourceInfo);
    return true;
}
