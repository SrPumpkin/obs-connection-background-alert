# Architecture

## Components

- `plugin-main.cpp` declares the OBS module, author metadata, localization, version checks, and GUI-thread-safe lifetime management.
- `PluginController` owns the settings action, frontend event callback, connection monitor, and interface tint controller.
- `ConnectionMonitor` holds a strong reference to the main streaming output and samples it once per second.
- `ConnectionStateMachine` converts congestion, reconnect, and dropped-frame samples into Normal, Medium, and Poor states.
- `BackgroundColorController` captures the active OBS theme and applies a luminance-preserving target hue/saturation across the application palette, explicit widget palettes, and color literals in Qt style-sheet declaration values.
- `Settings` loads and atomically saves the two target colors and enabled state.
- `SettingsDialog` provides the localized Qt configuration window.
- `Installer.cpp` is the Windows graphical installer.

## OBS output ownership

`obs_frontend_get_streaming_output()` returns a strong output reference. `ObsOutputRef` owns exactly one such reference and calls `obs_output_release()` on stop, error, replacement, and unload.

## Threading and shutdown

OBS frontend events may originate outside the Qt GUI thread. The callback queues work to the controller's QObject context. Qt automatically discards queued work when the context is destroyed. Shutdown uses an atomic guard, stops the timer, releases the output, removes the OBS callback, restores the theme, and only then destroys UI objects.

## State classification

The monitor samples every 1000 ms.

1. Congestion is clamped to `[0, 1]`.
2. Rising values are applied immediately to the smoothed sample; falling values are averaged with the previous raw sample.
3. The first smoothed sample is classified immediately.
4. Completed non-overlapping windows of four smoothed samples are averaged and classified.
5. Thresholds:
   - Normal: `≤ 0.3333`
   - Medium: `> 0.3333` and `≤ 0.6667`
   - Poor: `> 0.6667`
6. Reconnecting resets congestion history and forces Poor.
7. The first post-reconnect sample starts a fresh history.
8. Any increase in OBS's dropped-frame counter forces Poor.
9. Poor state is held briefly to avoid rapid interface flashing.

This is an application-level indication based on values exposed by OBS. It is not a packet sniffer and does not directly calculate IP/UDP packet-loss percentages. The thresholds and congestion smoothing follow the OBS status-indicator model; dropped-frame escalation and the recovery hold are deliberate plugin policies.

## Theme tinting

The selected target color supplies hue and saturation. For every source color, the plugin uses a binary search over HSL lightness until the tinted color's relative luminance closely matches the original. Alpha is preserved.

The controller handles:

- application palette roles;
- widgets with explicit palettes;
- hexadecimal and `rgb()`/`rgba()` color literals inside Qt style-sheet declaration values;
- theme changes while an alert is active;
- widgets created while an alert is active;
- exact restoration when the state returns to Normal or the plugin unloads.

Color-like text in selectors, comments, and quoted strings is intentionally ignored to avoid corrupting Qt style sheets.

## Settings

The plugin writes an atomic JSON file through `QSaveFile`. Current schema:

```json
{
  "settingsVersion": 2,
  "enabled": true,
  "mediumColor": "#83560E",
  "poorColor": "#5E1D1F"
}
```

Older single-color settings are migrated to the poor state. Exact previous built-in defaults are migrated, while custom user colors are preserved.
