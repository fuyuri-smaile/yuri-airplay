# Building Yuri AirPlay

Everything builds on Windows 10/11 x64.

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

Portable zip:

```powershell
Compress-Archive standalone\dist\YuriAirPlay standalone\dist\YuriAirPlay-win64.zip -Force
```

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
