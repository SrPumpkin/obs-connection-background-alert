# Building

The root CMake project intentionally contains only the product build. Standalone tests live under `tests/` and are not imported by the normal CLion profile.

## Windows x64 with CLion

### Required software

- CLion with bundled CMake 3.28 or newer
- MSVC Build Tools 2022 or newer
- Complete Windows SDK `10.0.20348.0` or newer, including headers, x64 libraries, and `rc.exe`
- Internet access on the first configure

### CLion workflow

1. Open the repository root.
2. Let CLion read `CMakePresets.json`.
3. Select the Windows preset displayed as **Release**.
4. Select an x64 MSVC toolchain. The C and C++ compilers must resolve to `cl.exe`.
5. Reload CMake.
6. Build `obs-connection-background-alert`.

Do not add Ninja arguments to the Windows profile. The Windows preset explicitly uses the `Visual Studio 17 2022` CMake generator.

### Dependency preparation

On the first configure, `cmake/prepare_obs_sdk.cmake`:

1. reads `buildspec.json`;
2. downloads pinned OBS Studio, OBS dependency, and Qt archives from official OBS Project releases;
3. verifies each archive using its pinned SHA-256;
4. detects the newest complete supported Windows SDK;
5. builds and installs a minimal local OBS development SDK;
6. configures the plugin against that local SDK.

Downloaded archives and generated SDK files are stored under `.deps/` and are excluded from Git.

The dependency build is limited to one job to avoid the uncontrolled parallel build behavior that can occur when a nested OBS build inherits the host's full parallelism.

### Windows output

```text
build-vs-release/dist/files/
├── Install-OBS-Connection-Quality-Indicator.exe
├── obs-connection-background-alert.dll
├── en-US.ini
└── ru-RU.ini
```

The user-facing build target depends on an internal plugin-module target, because Windows must produce both a DLL and a graphical EXE installer. The internal target is a build component, not a separate feature, mode, or test configuration.

## Linux x86_64 with CLion

Install:

- CMake 3.28 or newer;
- Ninja;
- a C++20 compiler;
- libobs development files;
- OBS frontend API development files;
- Qt 6 Core, Gui, and Widgets development files.

Package names vary by distribution. On systems that split OBS development files, `libobs-dev` and the OBS Studio development package may both be required.

Open the repository root, select the Linux preset displayed as **Release**, reload CMake, and build `obs-connection-background-alert`.

Output:

```text
build-linux-release/dist/files/
├── obs-connection-background-alert.so
├── en-US.ini
└── ru-RU.ini
```

## Standalone logic tests

The tests use only the platform-independent state machine and can be configured from the `tests/` directory. They verify thresholds, completed averaging windows, reconnect reset, dropped-frame recovery, disable, and stop behavior.

They are deliberately isolated from the root project so opening the plugin in CLion does not expose test/dashboard targets in the normal Release build.
