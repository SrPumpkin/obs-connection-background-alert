# Verification record for 1.1.3

## Automated checks performed in the source-review environment

- Parsed `CMakePresets.json` and `buildspec.json` as JSON.
- Configured the root CMake graph on Linux with stub package targets to verify target and generator logic without pretending to link a real OBS plugin.
- Configured and built the standalone state-machine tests with GCC 14.2 and Clang 17.
- Ran the expanded test executable with both compilers, including both exact congestion boundaries, averaging-window completion, reconnect, dropped-counter reset, input sanitization, configuration sanitization, disable, and stop cases.
- Verified that only the Linux build preset is visible on Linux; the Windows preset has an equivalent host condition.
- Checked all project-authored C++/CMake/resource files for SPDX metadata.
- Checked the tree for accidental build outputs, downloaded SDKs, secrets, and TODO/FIXME markers.
- Generated `SOURCE_MANIFEST.sha256` for every committed source-tree file except the manifest itself.

## Not performed in this environment

- A real MSVC/Windows SDK build of the DLL and installer.
- Linking against real Windows OBS/Qt SDK binaries.
- Loading the plugin into OBS Studio on Windows or Linux.
- Runtime visual checks across every OBS theme.

Those checks require the target operating system and OBS runtime and remain mandatory before publishing binaries. Use [MANUAL_TEST_CHECKLIST.md](MANUAL_TEST_CHECKLIST.md).
