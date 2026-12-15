# obs-lgx (AVerMedia LGX / LGX2 Native OBS Source Plugin)

Native OBS Studio capture source (`avermedia_lgx_source`) built on `liblgx-core` and `liblgx-usb` from [`lgx2userspace`](https://github.com/abhaykrishnan44/lgx2userspace/tree/macos-dynamic-res) (fork of [`ChrisAJS/lgx2userspace`](https://github.com/ChrisAJS/lgx2userspace)).

> **Important GC550 Notice:** Built strictly on post-`f150158` `lgx2userspace` (AT88SC anti-clone login replay removed). Still, always read upstream's GC550 safety notes before running on a pristine card. Requires a **USB 3.0 SuperSpeed** cable & port, **SDR**, and **HDCP off** on the HDMI source. Only one app (`obs-lgx` or `LGX Viewer.app`) can claim the USB card at a time.
>
> **GC550 Limits:** Hardware is HDMI 1.4a (**1080p60 max**, no 4K input). `HDMI OUT` passthrough on GC550 is unverified/may not output a signal under `lgx2userspace`.

### Features
- Native `YUY2` async video (`1080p`, `720p`, `576p`, `480p`, `640x480`) + `48 kHz` stereo audio in one OBS source
- Live USB/HDMI status banner inside source Properties (including USB 2.0 vs 3.0 warnings and HDCP status)
- Auto-reconnect, `Reconnect Device` button, and optional `Deactivate when not showing`

---

## macOS (OBS 33.x)

### Installing a Prebuilt Release
Download `obs-lgx-macos-arm64.zip` from the [**Releases page**](https://github.com/abhaykrishnan44/obs-lgx/releases):
1. Copy `obs-lgx.plugin` into `~/Library/Application Support/obs-studio/plugins/`.
2. Clear Gatekeeper quarantine (ad-hoc signed without an Apple Developer ID):
   ```bash
   xattr -dr com.apple.quarantine "$HOME/Library/Application Support/obs-studio/plugins/obs-lgx.plugin"
   ```
3. In OBS, add **Sources → `+` → AVerMedia LGX / LGX2 Capture**.

### Building from Source
Requires OBS Studio (`33.0.3` in `/Applications/OBS.app`) and Homebrew:
```bash
brew install cmake pkg-config libusb simde
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
cmake --install build
```
CMake automatically sparse-clones the matching `libobs` headers at configure time if `third_party/obs-studio` is not present, bundles `libusb-1.0.0.dylib` inside `Contents/Frameworks/` (LGPL-2.1 compliant), ad-hoc signs, and installs to `~/Library/Application Support/obs-studio/plugins/obs-lgx.plugin`.

Pass `-DLGX_ROOT=/path/to/lgx2userspace/src/liblgx` if `lgx2userspace` is in a different location.

---

## Windows (MSYS2 UCRT64 or MSVC — Community / Untested)

> **Note:** Windows CMake support is provided for building `obs-lgx.dll` with WinUSB, and has not yet been hardware-tested on a Windows PC.

### 1. Bind WinUSB with Zadig
`libusb` on Windows requires WinUSB:
1. Download [Zadig](https://zadig.akeo.ie/).
2. Enable **Options → List All Devices**, select your card (`07ca:4710` for GC550 or `07ca:0551` for GC551), and install **WinUSB**.

### 2. Build & Install (MSYS2 UCRT64)
From an **MSYS2 UCRT64** shell:
```bash
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-libusb mingw-w64-ucrt-x86_64-pkgconf
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DOBS_INSTALL_DIR="C:/Program Files/obs-studio"
cmake --build build --parallel
cmake --install build --prefix "C:/Program Files/obs-studio"
```
If linking dynamically against `libusb-1.0.dll`, copy `libusb-1.0.dll` next to `obs-lgx.dll` in `obs-plugins/64bit/`.
*(If using MSVC instead of MinGW64, pass `-DLIBUSB_DIR=<path-to-libusb-sdk>` and point `-DOBS_INSTALL_DIR` at an OBS build/SDK directory containing `obs.lib`.)*
