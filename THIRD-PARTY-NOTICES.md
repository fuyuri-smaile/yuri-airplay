# Third-party notices

Yuri AirPlay is built on the following projects. Their license texts are in
their own repositories (and, for the downloaded libraries, in `deps/` after
running `standalone/fetch-deps.sh`).

| Project | Used for | License |
| --- | --- | --- |
| [aomkoyo/obs-airplay-receiver](https://github.com/aomkoyo/obs-airplay-receiver) | starting point of this repository | LGPL-2.1 |
| [mika314/obs-airplay](https://github.com/mika314/obs-airplay) | original OBS AirPlay plugin | see its repository |
| [UxPlay](https://github.com/FDH2/UxPlay) | AirPlay protocol (RAOP, mirroring, FairPlay, Bonjour registration) | GPL-3.0 |
| [FFmpeg](https://ffmpeg.org/) | H.264 and AAC decoding (shared LGPL build) | LGPL-2.1+ |
| [SDL2](https://www.libsdl.org/) | windows, rendering, audio output | zlib |
| [OpenSSL](https://www.openssl.org/) | cryptography for the AirPlay handshake | Apache-2.0 |
| [libplist](https://github.com/libimobiledevice/libplist) | Apple property lists | LGPL-2.1 |
| [llhttp](https://github.com/nodejs/llhttp) (via UxPlay) | HTTP parsing | MIT |
| w32-pthreads (from [OBS Studio](https://github.com/obsproject/obs-studio)) | POSIX threads on Windows | LGPL-2.1 |
| [Apple Bonjour](https://support.apple.com/kb/DL999) | service discovery (installed separately, not redistributed) | Apple license |

Website: [Next.js](https://nextjs.org/) (MIT), [React](https://react.dev/) (MIT),
[Tailwind CSS](https://tailwindcss.com/) (MIT), [Motion](https://motion.dev/) (MIT),
[Lucide](https://lucide.dev/) (ISC), fonts Noto Sans Thai and Prompt (SIL OFL 1.1).

**Note on UxPlay:** UxPlay is licensed under GPL-3.0 and is compiled into the
program, so builds of Yuri AirPlay that you redistribute must follow the GPL-3.0
terms, including making the complete source code available. This repository
contains that source.

AirPlay, iPhone, iPad and Mac are trademarks of Apple Inc. This project is not
affiliated with or endorsed by Apple.
