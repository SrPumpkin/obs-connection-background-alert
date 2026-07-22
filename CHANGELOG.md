# Changelog

All notable changes to this project are documented here.

## [1.1.3] - 2026-07-22

### Added

- Public-repository documentation in English and Russian.
- Explicit author metadata for SrPumpkin through OBS module metadata, SPDX headers, build metadata, and Windows version resources.
- Preservation of explicit widget palette changes made by OBS or other plugins while an alert tint is active.
- Standalone state-machine regression tests that are not part of the normal plugin build.
- Current recommended ProgramData installation layout for normal Windows installations.
- Consistent public installer filename: `Install-OBS-Connection-Quality-Indicator.exe`.
- Portable OBS detection in the graphical installer.
- Public release checklist for GitHub source and binary releases.
- English and Russian known-limitations documents.

### Fixed

- Restored the missing `buildspec.json` required by a clean Windows checkout.
- Corrected the four-sample congestion-window cadence so the sample completing a window is included immediately.
- Cleared congestion history across reconnects and stopped collecting congestion while reconnecting.
- Made shutdown state atomic across the OBS callback and Qt GUI threads.
- Checked complete atomic settings-file writes.
- Improved theme-change handling while an alert tint is active.
- Avoided converting every QWidget into an explicitly paletted widget.
- Preserved externally changed widget palettes during a theme refresh.
- Restricted style-sheet color replacement to declaration values instead of selectors, comments, or quoted strings.
- Added complete Windows SDK/resource-compiler validation.
- Raised the documented/runtime minimum to OBS 32.0, matching the SDK used to build the module.
- Hid non-host build presets so Linux does not expose the Windows build preset and vice versa.
- Added a safe English fallback for the module description if localization lookup fails.

### Changed

- Default medium color: `#83560E`.
- Default poor color: `#5E1D1F`.
- Normal Windows installer now migrates this plugin away from OBS's legacy application-directory plugin path.

## [1.1.2]

- Added a graphical Windows installer emitted beside the plugin payload.
- Updated the default medium and poor colors.

## [1.1.1]

- Fixed Qt 6 palette reset and MSVC `std::clamp` type errors.

## [1.1.0]

- Added medium and poor connection states.
- Added full-interface tonal tinting with two user-selectable target colors.

## [1.0.0]

- Initial connection-quality background alert implementation.
