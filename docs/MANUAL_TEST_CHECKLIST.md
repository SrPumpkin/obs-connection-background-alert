# Manual release test checklist

Run this checklist on every supported platform before publishing a binary release.

## Build and files

- [ ] Clean checkout configures without files copied from an older working directory.
- [ ] Windows build produces the DLL, EXE, and both locale files.
- [ ] Linux build produces the SO and both locale files.
- [ ] Windows version properties show product name, version, and `SrPumpkin`.
- [ ] No tests, CTest dashboards, or unrelated product modes appear in the normal root build workflow.

## Installation

- [ ] Normal Windows install uses ProgramData.
- [ ] Portable Windows install uses the selected OBS root.
- [ ] Installer refuses to overwrite files while OBS is running.
- [ ] Installer reports a missing side-by-side payload clearly.
- [ ] Upgrade from a legacy-path release does not leave a duplicate DLL.
- [ ] Manual Linux installation loads successfully.

## OBS lifecycle

- [ ] Plugin loads on OBS 32.0 or newer x64.
- [ ] `Сервис → Индикация качества подключения` / `Tools → Connection Quality Indicator` opens.
- [ ] Disabling the plugin restores the original theme immediately.
- [ ] Stopping the stream restores the original theme.
- [ ] Disabling the plugin through OBS's plugin manager unloads without a crash.
- [ ] Closing OBS during Normal, Medium, and Poor states does not crash or produce an unclean shutdown.

## State behavior

- [ ] Normal congestion keeps the original theme.
- [ ] Medium congestion applies the medium color family.
- [ ] Poor congestion applies the poor color family.
- [ ] Reconnecting immediately applies Poor.
- [ ] Recovery after reconnect does not reuse stale congestion history.
- [ ] A new dropped frame immediately applies Poor.
- [ ] The recovery hold prevents rapid flickering.

## Theme and UI

- [ ] Default dark theme restores exactly.
- [ ] Default light theme restores exactly.
- [ ] Switching OBS themes while Medium/Poor is active keeps tinting and later restores the new theme.
- [ ] Menus, docks, lists, buttons, status bar, and dialogs retain useful contrast.
- [ ] Preview and Program video pixels are unchanged.
- [ ] Opening and closing the settings dialog during an active alert does not accumulate tint or alter saved colors.

## Localization and settings

- [ ] English locale strings load.
- [ ] Russian locale strings load.
- [ ] Defaults are `#83560E` and `#5E1D1F`.
- [ ] Custom colors survive OBS restart.
- [ ] Invalid or partially written JSON falls back safely without a crash.
