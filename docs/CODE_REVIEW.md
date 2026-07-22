# Code review summary for 1.1.3

The repository was reviewed for a clean public release rather than only for the last compiler error.

## High-impact findings fixed

1. **Missing dependency manifest** — `buildspec.json` was absent from the previous archive, so a clean Windows checkout could not prepare its OBS SDK.
2. **Declared OBS compatibility was too broad** — the project built against an OBS 32 SDK while claiming OBS 30. The minimum is now OBS 32.0.
3. **Congestion window was one tick late** — the sample completing a four-sample window was not included until the next timer event.
4. **Reconnect history** — congestion sampling now pauses during reconnect and restarts from a fresh sample afterward.
5. **Cross-thread shutdown guard** — the frontend callback and GUI shutdown now share an atomic state.
6. **Settings write completeness** — short writes are detected before `QSaveFile::commit()`.
7. **Theme restoration** — only explicit widget palettes are overridden; external palette changes are preserved during refresh.
8. **Style-sheet safety** — color replacement is restricted to declaration values and ignores selectors, comments, and quoted strings.
9. **Installer path** — normal Windows installs now use the current recommended ProgramData layout; portable mode keeps local paths.
10. **SDK completeness** — Windows SDK selection now validates the x64 resource compiler as well as headers and libraries.
11. **Preset visibility** — build presets now carry host conditions, so CLion/CMake does not expose the other operating system's build preset.
12. **Metadata fallback** — the module description remains valid even if a locale string cannot be resolved.
13. **Live widget palette changes** — an explicit palette changed by OBS or another plugin while an alert is active is adopted as the new base and is no longer overwritten when the alert ends.

## Author attribution

`SrPumpkin` is recorded in places where authorship is technically and legally useful:

- `OBS_MODULE_AUTHOR("SrPumpkin")`;
- SPDX copyright headers;
- README and AUTHORS;
- build metadata;
- Windows DLL/EXE version resources.

A decorative signature was not inserted into function bodies or logs because that would add noise without improving attribution.

## Remaining release risk

The source-review environment is Linux-only and does not contain the real Windows OBS/Qt SDK. The code and build graph were reviewed and portable logic tests were executed, but a clean Windows Release build and an OBS runtime smoke test are still required before uploading Windows binaries.
