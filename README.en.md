<div align="center">

<img src="standalone/assets/logo-256.png" width="112" alt="Yuri AirPlay logo">

# Yuri AirPlay

**Mirror your iPhone, iPad or Mac screen to a Windows PC, with sound.**

[**⬇ Download**](https://github.com/fuyuri-smaile/yuri-airplay/releases/latest/download/YuriAirPlay-Setup.exe) ·
[User guide (Thai)](docs/USER-GUIDE.md) ·
[ภาษาไทย](README.md)

Made by team **[Fuyuri TR](https://fuyuri.net/)**

</div>

## Features

- AirPlay screen mirroring from iPhone, iPad and Mac, up to 4K / 120 FPS
- Audio with sender volume control
- Two devices at once, each in its own window with its own name
- Home page: pick the device (iPhone = portrait window, iPad = 4:3, Mac = widescreen),
  resolution, frame rate and language before starting
- Full screen (F11 / double-click), mute (M), always on top
- Thai and English user interface and installer
- Installer that opens Windows Firewall, checks for Bonjour and uninstalls cleanly
- In-app updates: one click on the home page downloads and installs the new version (Windows, since 1.1.0)
- Discord status (Rich Presence): friends see when you are mirroring; can be turned off, never shows device names ([docs/DISCORD.md](docs/DISCORD.md), Thai)
- Recovers by itself when the Bonjour service comes back after stopping

## Install

Download **[YuriAirPlay-Setup.exe](https://github.com/fuyuri-smaile/yuri-airplay/releases/latest/download/YuriAirPlay-Setup.exe)**
(or the portable **[YuriAirPlay-win64.zip](https://github.com/fuyuri-smaile/yuri-airplay/releases/latest/download/YuriAirPlay-win64.zip)**).

Requires Windows 10/11 64-bit and [Apple Bonjour](https://support.apple.com/kb/DL999).
The Apple device and the PC must be on the same network.

If Windows shows "Windows protected your PC", choose **More info → Run anyway**
(the files are not code-signed yet; all source code is in this repository).

## Use

1. Open **Yuri AirPlay**, pick your device and click **Start receiving**.
2. On the iPhone / iPad: Control Center → **Screen Mirroring** → **Yuri AirPlay**.
3. Close the window to stop and return to the home page.

## Repository

| Folder | Contents |
| --- | --- |
| [`standalone/`](standalone/) | The Yuri AirPlay program (C, SDL2, FFmpeg, UxPlay) and its Inno Setup installer |
| [`website/`](website/) | Project website (Next.js, React, Tailwind CSS) |
| [`docs/`](docs/) | User guide, build instructions, release and direct-download notes |
| `src/`, `CMakeLists.txt` | The original OBS plugin ([docs/OBS-PLUGIN.md](docs/OBS-PLUGIN.md)) |

Build: [docs/BUILDING.md](docs/BUILDING.md) ·
Release: [docs/RELEASING.md](docs/RELEASING.md) ·
Contribute: [CONTRIBUTING.md](CONTRIBUTING.md) ·
Changes: [CHANGELOG.md](CHANGELOG.md)

## Credits and license

Based on [aomkoyo/obs-airplay-receiver](https://github.com/aomkoyo/obs-airplay-receiver),
a Windows port of [mika314/obs-airplay](https://github.com/mika314/obs-airplay),
using [UxPlay](https://github.com/FDH2/UxPlay) for the AirPlay protocol.
See [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) for licenses.

AirPlay, iPhone, iPad and Mac are trademarks of Apple Inc. This project is not
affiliated with or endorsed by Apple.
