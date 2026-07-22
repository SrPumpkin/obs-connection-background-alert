# Contributing

Contributions are welcome when they keep the plugin focused, predictable, and safe during an active stream.

## Before opening a pull request

- Build the normal Release target on the platform you changed.
- Run the standalone tests from `tests/` when changing connection-state logic.
- Manually verify theme restoration, stream start/stop, reconnect, dropped-frame behavior, plugin disable/unload, and OBS shutdown.
- Do not add test, dashboard, packaging, or experimental targets to the root CMake project. The root project must remain a straightforward product build in CLion.
- Do not commit `.deps`, build directories, generated binaries, CLion metadata, or downloaded OBS/Qt archives.

## Code style

- C++20.
- RAII for OBS references and Windows resources.
- Qt UI operations must run on the Qt GUI thread.
- OBS frontend callbacks must be removed before destroying Qt state.
- Use `obs_module_text()` for user-facing strings.
- Keep comments and identifiers in English; translations belong in `data/locale`.
- Add SPDX headers to new source, CMake, and resource files.

## Pull request description

Include:

- the problem being fixed;
- platforms and OBS versions tested;
- exact manual test steps;
- screenshots for visible UI changes;
- whether settings or installation paths changed.

## Releases

Maintainers should follow [docs/RELEASING.md](docs/RELEASING.md) and complete the manual checklist before publishing binaries.
