# Building Yuri AirPlay

The program builds on Windows 10/11 x64 (MSVC) and on Linux (GCC). The
installer and the website build on Windows; the website also on Linux/macOS.

## Linux (`standalone/`)

Tested target: Ubuntu 24.04+ / Debian 13+ (Wayland or X11).

```bash
sudo apt install build-essential cmake ninja-build pkg-config git   libsdl2-dev libsdl2-ttf-dev libsdl2-image-dev libfontconfig-dev   libavcodec-dev libavutil-dev libswscale-dev libswresample-dev   libssl-dev libplist-dev libavahi-compat-libdnssd-dev   avahi-daemon zenity fonts-noto-core
sudo systemctl enable --now avahi-daemon

cd standalone
bash fetch-deps.sh                 # Linux: only fetches + patches UxPlay
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/yuri-airplay               # or: sudo cmake --install build
```

`cmake --install` puts `yuri-airplay` in `bin/`, the logo in
`share/yuri-airplay/`, an icon and a `.desktop` entry, so it shows up in the
application menu.

Linux differences: Bonjour is the Avahi daemon; the right-click menu is drawn
inside the window; renaming uses `zenity` (or `kdialog`); settings and the log
are in `~/.config/yuri-airplay/`; Discord status works with the Discord app,
including the Flatpak and Snap versions. If a firewall (ufw) is active, open
TCP 7000, 7100 and UDP 6000, 6001, 7011 (plus 7002, 7102, 6002, 6003, 7013 for
a second device).

| Linux file | Purpose |
| --- | --- |
| `linux.cmake` | Linux build (pkg-config libraries) |
| `src/text-ttf.c` | text via SDL_ttf + fontconfig (Windows: `text-gdi.c`) |
| `src/ui-linux.c` | message boxes, xdg-open, lock file, zenity (Windows: `ui-win32.c`) |
| `src/popup.c` | in-window right-click menu |
| `src/platform.c` | POSIX versions of the Win32 basics in `platform.h` |

## Windows

## Program and installer (`standalone/`)

### Tools

| Tool | Notes |
| --- | --- |
| Visual Studio 2022 Build Tools | “Desktop development with C++” workload (MSVC + CMake + Ninja) |
| Windows 10/11 SDK | `winget install Microsoft.WindowsSDK.10.0.26100` if the VS installer skipped it (needed for `rc.exe`) |
| Git for Windows | provides the `bash` that runs `fetch-deps.sh` |
| Python 3.12+ | only to extract the OpenSSL `.conda` package and to redraw the logo |
| Inno Setup 6 | only for the installer: `winget install JRSoftware.InnoSetup` |

### Dependencies

`standalone/fetch-deps.sh` downloads everything into `deps/` at the repository
root (ignored by git):

| Library | Version | Source |
| --- | --- | --- |
| UxPlay (AirPlay protocol) | 1.73.6 | github.com/FDH2/UxPlay |
| FFmpeg (shared, LGPL) | 8.1 | BtbN builds |
| SDL2 | 2.32.10 | libsdl.org |
| OpenSSL | 3.x | conda-forge |
| libplist | 2.7.0 | libimobiledevice |
| w32-pthreads | from OBS Studio | obsproject/obs-studio |

### Build

```bat
cd standalone
build.bat              :: program  -> dist\YuriAirPlay\YuriAirPlay.exe
build-installer.bat    :: program + installer -> dist\YuriAirPlay-Setup-<version>.exe
```

`build-installer.bat` also writes the release files: `YuriAirPlay-Setup.exe`,
`YuriAirPlay-win64.zip` and `update.txt` (see [RELEASING.md](RELEASING.md)).

Discord Rich Presence is off unless built with an Application ID:
`set DISCORD_CLIENT_ID=...` before `build.bat` (see [DISCORD.md](DISCORD.md)).

The version comes from `project(airplay-receiver VERSION x.y.z)` in
`standalone/CMakeLists.txt`.

### Source layout

| File | Purpose |
| --- | --- |
| `src/main.c` | windows, rendering, audio output, menus, home page wiring |
| `src/home.c` | the home page (software-drawn, anti-aliased UI + GDI text) |
| `src/overlay.c` | the “Ready / Connecting / error” screen |
| `src/server.c` | wraps UxPlay's RAOP server and Bonjour registration |
| `src/h264-decoder.c` | FFmpeg H.264 decoding |
| `src/discord.c` | Discord Rich Presence over the local IPC pipe ([DISCORD.md](DISCORD.md)) |
| `src/updater.c` | in-app updates from GitHub Releases (Windows) |
| `src/settings.c` | `%APPDATA%\Yuri AirPlay\settings.ini` |
| `src/ui-strings.c` | English and Thai texts |
| `installer/YuriAirPlay.iss` | Inno Setup script |
| `tools/make_logo.py` | draws `src/app.ico` and `assets/logo-*.png` |
| `tools/make_installer_art.py` | draws the installer side pictures |

> If `cmd` says `build.bat is not recognized` although you are in the folder,
> the `NoDefaultCurrentDirectoryInExePath` environment variable is set; run
> `.\build.bat` instead.

## Website (`website/`)

Requires Node.js 20+.

```bash
cd website
npm install
npm run dev      # http://localhost:3000
npm run build    # production build
npm run lint
```

See [website/README.md](../website/README.md) for configuration and deployment.

## OBS plugin (repository root)

The original OBS plugin still builds from the root `CMakeLists.txt`; see
[OBS-PLUGIN.md](OBS-PLUGIN.md).
