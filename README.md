# OBS Connection Quality Indicator

[Русская версия](README.ru.md)

An OBS Studio plugin that tints the **entire OBS interface** when the streaming connection becomes mediocre or poor. It keeps the luminance relationships of the active OBS theme, so dark panels remain dark, lighter controls remain lighter, and the preview/program image is not modified.

Author: **SrPumpkin**  
License: **GPL-2.0-or-later**

> This is an independent community project and is not affiliated with or endorsed by the OBS Project.

The historical technical module/file identifier `obs-connection-background-alert` is retained for upgrade and configuration compatibility. The public product name is **OBS Connection Quality Indicator**.

## What it does

- Normal connection: restores the original OBS theme.
- Medium connection quality: tints the interface toward `#83560E` by default.
- Poor connection quality: tints the interface toward `#5E1D1F` by default.
- Reconnecting or newly dropped output frames: immediately uses the poor-quality color.
- Users choose only the two target colors; shades are generated automatically from the current theme.
- Scenes, sources, preview/program video, recordings, and stream output pixels are not recolored.

The plugin reads OBS output congestion and dropped-frame counters. It does **not** inspect network packets directly, so “packet loss” should not be used as a literal technical description of its measurement.

## Requirements

Runtime:

- OBS Studio **32.0 or newer**
- Windows x64 or Linux x86_64

Build-time dependencies:

- Qt 6 Widgets
- libobs and the OBS frontend API development files
- CMake 3.28 or newer and a C++20 compiler

The Windows build uses a pinned OBS 32.0.4 development SDK so the build is reproducible. It downloads official OBS Project source/dependency archives and verifies their SHA-256 hashes.

## Build with CLion

### Windows

1. Install CLion, the MSVC Build Tools, and a complete Windows SDK `10.0.20348.0` or newer.
2. Open the repository root in CLion.
3. Select the CMake preset/profile named **Release** and an x64 MSVC toolchain.
4. Build the target `obs-connection-background-alert`.

The first configure prepares a minimal local OBS/Qt SDK in `.deps`. Dependency compilation is intentionally limited to one job.

Output:

```text
build-vs-release/dist/files/
├── Install-OBS-Connection-Quality-Indicator.exe
├── obs-connection-background-alert.dll
├── en-US.ini
└── ru-RU.ini
```

The installer executable expects the DLL and both locale files to remain beside it.

### Linux

Install the development packages for libobs, the OBS frontend API, Qt 6 Widgets, CMake, Ninja, and a C++20 compiler. Open the repository in CLion, select the Linux **Release** preset, and build `obs-connection-background-alert`.

Output:

```text
build-linux-release/dist/files/
├── obs-connection-background-alert.so
├── en-US.ini
└── ru-RU.ini
```

Detailed instructions: [docs/BUILDING.md](docs/BUILDING.md).

## Install

### Windows installer

Close OBS, keep all four files from `dist/files` together, and run:

```text
Install-OBS-Connection-Quality-Indicator.exe
```

For a normal OBS installation, the installer uses the current recommended system plugin layout under:

```text
C:\ProgramData\obs-studio\plugins\obs-connection-background-alert\
```

For an OBS portable installation containing `portable_mode.txt`, it installs into that OBS directory. The installer also removes this plugin's old legacy-path files after a successful normal installation to avoid duplicate loading.

### Manual installation

See [docs/INSTALLATION.md](docs/INSTALLATION.md) for exact Windows and Linux paths and removal instructions.

## Use

Start OBS and open:

```text
Tools → Connection Quality Indicator
```

In Russian OBS:

```text
Сервис → Индикация качества подключения
```

Choose the medium and poor target colors, enable the indicator, and apply the settings. Monitoring starts when the main stream output starts.

## Connection classification

The congestion thresholds follow the OBS status indicator:

| OBS congestion | Plugin state |
|---:|---|
| `≤ 0.3333` | Normal |
| `> 0.3333` and `≤ 0.6667` | Medium |
| `> 0.6667` | Poor |

The first congestion reading is applied immediately. Subsequent readings are smoothed and evaluated in four-sample windows. Reconnecting and newly dropped output frames force the poor state. A short recovery hold prevents rapid flashing after a poor event.

More detail: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md). Known limitations: [docs/KNOWN_LIMITATIONS.md](docs/KNOWN_LIMITATIONS.md).

## Repository layout

```text
src/        plugin source
installer/  graphical Windows installer
cmake/      reproducible Windows OBS SDK preparation
data/       OBS locale files
tests/      standalone state-machine tests (not added to the normal plugin build)
docs/       build, installation, architecture, and verification notes
```

## Contributing and security

See [CONTRIBUTING.md](CONTRIBUTING.md), [SECURITY.md](SECURITY.md), and [docs/RELEASING.md](docs/RELEASING.md).

## License and attribution

Copyright © 2026 **SrPumpkin**.

This project is licensed under the GNU General Public License, version 2 or any later version. OBS Studio is also distributed under GPL-2.0-or-later. See [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
