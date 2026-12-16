# obs-lgx (AVerMedia LGX / LGX2 OBS Studio Plugin)

Use your **AVerMedia Live Gamer Extreme (GC550)** or **LGX2 (GC551)** natively inside **OBS Studio** (video + audio in a single source) on macOS and Windows.

---

## Quick Start (Download & Install)

### macOS (Apple Silicon, OBS 33.x)
Run this one command in Terminal (downloads the latest [Release](https://github.com/abhaykrishnan44/obs-lgx/releases), installs `obs-lgx.plugin` into OBS, and clears Gatekeeper quarantine):
```bash
curl -fsSL https://raw.githubusercontent.com/abhaykrishnan44/obs-lgx/main/scripts/install-macos.sh | bash
```
Then open **OBS Studio** → **Sources** → **`+`** → **AVerMedia LGX / LGX2 Capture**.

*(Prefer manual install? Download `obs-lgx-macos-arm64.zip` from [Releases](https://github.com/abhaykrishnan44/obs-lgx/releases), move `obs-lgx.plugin` to `~/Library/Application Support/obs-studio/plugins/`, and run `xattr -dr com.apple.quarantine "$HOME/Library/Application Support/obs-studio/plugins/obs-lgx.plugin"`.)*

### Windows (x64, OBS 33.x — Community / Untested on hardware)
1. Plug your GC550 (`07ca:4710`) or GC551 (`07ca:0551`) into a **USB 3.0** port.
2. Download and run **`obs-lgx-windows-x64-setup.exe`** from [Releases](https://github.com/abhaykrishnan44/obs-lgx/releases)—it installs the plugin into OBS Studio **and automatically binds Microsoft's `WinUSB` driver** to your card via `wdi-simple.exe` (no separate Zadig download needed).
3. Open **OBS Studio** → **Sources** → **`+`** → **AVerMedia LGX / LGX2 Capture**.

*(If your card wasn't plugged in during installation, plug it in later and run `C:\Program Files\obs-studio\obs-plugins\64bit\obs-lgx-tools\Bind-WinUSB.bat` as Administrator, or bind WinUSB with [Zadig](https://zadig.akeo.ie/).)*

---

## Important Hardware Notes
- **USB 3.0 Required:** Connect with a **10-pin USB 3.0 Micro-B SuperSpeed cable** into a USB 3.0+ port (a standard Micro-USB 2.0 cable forces 480 Mbps and won't capture).
- **1080p60 Max / SDR / No HDCP:** GC550 supports up to `1920x1080` @ 60 Hz SDR (`1080p`, `720p`, `576p`, `480p`, `640x480`). Turn **HDR** and **HDCP** off on your console/source. *(macOS HDMI outputs enable HDCP even for desktops.)*
- **One app at a time:** Close standalone `LGX Viewer` / `lgx2userspace` before opening OBS.
- **GC550 Safety:** Built on post-`f150158` [`lgx2userspace`](https://github.com/abhaykrishnan44/lgx2userspace/tree/macos-dynamic-res) (fork of [`ChrisAJS/lgx2userspace`](https://github.com/ChrisAJS/lgx2userspace)) with the AT88SC anti-clone login replay removed and the `FrameBuilder` carry-byte fix applied.
- **GC550 `HDMI OUT` passthrough:** Unverified / may not output a signal under `lgx2userspace`.

---

<details>
<summary>Building from Source (macOS & Windows)</summary>

### macOS
Requires OBS Studio (`33.0.3` in `/Applications/OBS.app`) and Homebrew:
```bash
brew install cmake pkg-config libusb simde
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
cmake --install build
```
CMake automatically sparse-clones `libobs` headers at configure time if `third_party/obs-studio` is absent, bundles `libusb-1.0.0.dylib` (LGPL-2.1), and ad-hoc signs the bundle. Pass `-DLGX_ROOT=/path/to/lgx2userspace/src/liblgx` if needed.

### Windows (MSYS2 UCRT64 or MSVC)
From an **MSYS2 UCRT64** shell:
```bash
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-libusb mingw-w64-ucrt-x86_64-pkgconf
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DOBS_INSTALL_DIR="C:/Program Files/obs-studio"
cmake --build build --parallel
cmake --install build --prefix "C:/Program Files/obs-studio"
```
Copy `/ucrt64/bin/libusb-1.0.dll` next to `obs-lgx.dll` in `obs-plugins/64bit/`. *(For MSVC, pass `-DLIBUSB_DIR=<path-to-libusb-sdk>` and point `-DOBS_INSTALL_DIR` at an OBS build/SDK directory containing `obs.lib`.)*

</details>
