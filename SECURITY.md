# Security policy

## Supported version

Security fixes are applied to the latest release on the default branch.

## Reporting a vulnerability

Use GitHub's private security-advisory reporting feature when it is available for the repository. Do not publish exploit details in a public issue before a fix is ready.

Include the affected version, operating system, OBS version, reproduction steps, impact, and any relevant OBS log excerpt. Remove stream keys, account identifiers, local paths, and other secrets from logs before sharing them.

## Security-relevant design notes

- The Windows installer requests elevation only for installation.
- Normal Windows installs go to the OBS-recommended ProgramData plugin directory.
- The installer copies only the three known payload files and removes only known legacy files belonging to this plugin.
- Windows dependency downloads use HTTPS and pinned SHA-256 hashes.
- The plugin does not transmit telemetry or user data.
