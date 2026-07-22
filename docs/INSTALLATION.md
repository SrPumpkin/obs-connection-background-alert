# Installation and removal

Close OBS Studio completely before replacing plugin files.

## Windows: graphical installer

Keep these files together:

```text
Install-OBS-Connection-Quality-Indicator.exe
obs-connection-background-alert.dll
en-US.ini
ru-RU.ini
```

Run the EXE. It:

- requests elevation;
- refuses to continue while `obs64.exe` or `obs32.exe` is running;
- locates OBS through Windows registry entries and standard installation folders;
- allows manual selection of the OBS root;
- verifies `bin\64bit\obs64.exe`;
- uses the recommended ProgramData plugin layout for a normal installation;
- uses the selected OBS directory when `portable_mode.txt` or `portable_mode` is present;
- copies files atomically;
- removes only this plugin's known legacy files after a successful normal installation.

## Windows: manual normal installation

Create this structure:

```text
C:\ProgramData\obs-studio\plugins\obs-connection-background-alert\
├── bin\
│   └── 64bit\
│       └── obs-connection-background-alert.dll
└── data\
    └── locale\
        ├── en-US.ini
        └── ru-RU.ini
```

This is the current OBS-recommended Windows plugin location. The older application-directory location under `C:\Program Files\obs-studio\obs-plugins\64bit` is a legacy path and should not be used for new normal installations.

## Windows: portable OBS

For a portable OBS directory, use:

```text
<OBS root>\
├── obs-plugins\
│   └── 64bit\
│       └── obs-connection-background-alert.dll
└── data\
    └── obs-plugins\
        └── obs-connection-background-alert\
            └── locale\
                ├── en-US.ini
                └── ru-RU.ini
```

## Linux

For a native, non-Flatpak OBS installation, use the per-user plugin tree:

```text
~/.config/obs-studio/plugins/obs-connection-background-alert/
├── bin/
│   └── 64bit/
│       └── obs-connection-background-alert.so
└── data/
    └── locale/
        ├── en-US.ini
        └── ru-RU.ini
```

Flatpak plugin packaging is distribution-specific and is not produced by this repository.

## Verify loading

Start OBS and open:

```text
Tools → Connection Quality Indicator
```

Russian UI:

```text
Сервис → Индикация качества подключения
```

When the item is absent, open the current OBS log and search for:

```text
obs-connection-background-alert
OBS Connection Quality Indicator
```

## Removal

Close OBS and remove the complete plugin directory from the location used during installation. For a legacy installation, also remove:

```text
<OBS root>\obs-plugins\64bit\obs-connection-background-alert.dll
<OBS root>\data\obs-plugins\obs-connection-background-alert\
```

User settings are stored through the OBS module configuration path in `settings.json`; removing that file resets the plugin's settings.
