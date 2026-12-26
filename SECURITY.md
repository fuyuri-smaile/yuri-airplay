# Security Policy

## Supported versions

Only the latest release of Yuri AirPlay receives fixes.

## Reporting a vulnerability

Please **do not** open a public issue for security problems. Instead use
GitHub's private reporting: repository → **Security** → **Report a vulnerability**,
or contact team [Fuyuri TR](https://fuyuri.net/).

Include the version, what an attacker could do, and steps to reproduce.
We aim to reply within 7 days.

## What the program exposes

Yuri AirPlay listens on the local network so Apple devices can connect:

| Protocol | Ports (receiver 1) | Receiver 2 |
| --- | --- | --- |
| TCP | 7000, 7100 | 7002, 7102 |
| UDP | 6000, 6001, 7011 | 6002, 6003, 7013 |

Discord status (optional) only talks to the Discord app on the same PC
through its local pipe; it sends the device type and elapsed time, never
device names.

On Windows the program asks GitHub Releases over HTTPS for the newest version
at startup (`[update] check=0` in `settings.ini` turns this off). Nothing about
the user is sent. An update is downloaded only after a click, and its installer
runs only if its SHA-256 matches the release's `update.txt`. That protects
against damaged downloads; the installer is not code-signed, so trust rests on
the GitHub account that publishes the releases. No other outgoing connections
are made.

The installer allows the program through Windows Firewall on **Private** and
**Domain** networks only, never on Public networks. Anyone on the same private
network can see the receiver and request to mirror to it.
