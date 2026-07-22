# Releasing

This checklist is for publishing the project in a public GitHub repository and for creating binary releases.

## Before the first public push

1. Create an empty public repository.
2. Upload the contents of this source tree, not the generated build directories or `.deps`.
3. Keep the repository license set to **GPL-2.0-or-later**.
4. Fill `buildspec.json`'s empty `website` field after the final repository URL is known, and then add the same URL as `repository-code` in `CITATION.cff`.
5. Enable private vulnerability reporting in the repository security settings when available.

The project author is recorded as **SrPumpkin** in OBS module metadata, SPDX headers, documentation, build metadata, and Windows version resources. Do not add decorative author signatures inside functions or log messages.

## Source release checklist

1. Update the version in `CMakeLists.txt`, `buildspec.json`, `CITATION.cff`, and `CHANGELOG.md`.
2. Confirm that `CMakePresets.json` exposes only the host platform's Release preset.
3. Run the standalone state-machine tests with at least one supported C++20 compiler.
4. Run the manual checklist in [MANUAL_TEST_CHECKLIST.md](MANUAL_TEST_CHECKLIST.md).
5. Regenerate `SOURCE_MANIFEST.sha256` (it lists every repository file except itself).
6. Tag the commit as `vMAJOR.MINOR.PATCH`.

## Binary release checklist

Do not publish Windows or Linux binaries based only on source review. Build each artifact from a clean checkout on its target operating system.

For Windows, attach one ZIP containing:

```text
Install-OBS-Connection-Quality-Indicator.exe
obs-connection-background-alert.dll
en-US.ini
ru-RU.ini
```

For Linux, attach a ZIP or tar archive containing the `.so` and both locale files in the documented plugin layout. Include SHA-256 checksums for every uploaded binary archive.

## Release notes

Release notes should include:

- supported OBS and operating-system versions;
- installation and upgrade instructions;
- visible behavior changes;
- configuration migrations;
- known limitations;
- the exact platforms and OBS versions tested.
