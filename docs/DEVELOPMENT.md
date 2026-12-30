# Build and package Enhanced Trucks

Tequila is the primary target for future development. VODKA support is frozen at its current implementation. The installer in this revision recognizes VODKA and native LMB only. Tequila integration is pending.

## Build from source

Use Windows x64, PowerShell 7.2+ and Python 3.11+ with pip. Run from the extracted source ZIP or repository root. Build-only mode needs no game or runner.

```powershell
.\Setup.ps1 -BuildOnly
.\Setup.ps1 -BuildOnly -Zig 'D:\Tools\zig.exe' -Sdk 'D:\Tools\VISE-0.8.0\sdk'
```

The first command caches the verified Zig 0.14.1 wheel and [VISE 0.8.0 source](https://github.com/letilav0/VISE/releases/tag/v0.8.0) under `build/`. The second uses local tools. Keep the SDK beside `core/include` and `plugins/vise-menu/src`. The build runs offline host and gameplay tests and writes `build/EnhancedTrucks.asi`.

## Install and verify

```powershell
.\installer\Install.ps1 -Runner 'D:\VODKA' -Game 'D:\Games\GTA VI'
.\installer\Install.ps1 -Runner 'D:\VODKA' -Check
```

Use `-Update` to back up and atomically replace an earlier ASI at its existing path. Keep the game running. Setup refuses duplicate plugin names or unknown sound files. Check mode verifies both files on disk. Updates require a matching runner process, loaded VISE core and current `enable_plugin_watch=true` log record. Check `vise.log` for the reloaded truck plugin and warning audio. Native LMB 0.9.1 uses the directory containing `larp.exe`, `larp_runtime.dll` and VISE 1.1.0. Setup reads the game folder from `larp-game-dir.txt` unless `-Game` is supplied.

The installer accepts the original verified MuleRamp beep. Otherwise it reads the local `distant_alleyways_reverse_beeps.awc` bank, trims 1.4 seconds from stream 019ccc3f and filters the recording for looping. The conversion requires the pinned Windows x64 binaries of vicerpf 0.4.0 and FFmpeg 7.1 Essentials. Setup checks PATH first and downloads missing tools into a temporary folder after the runner has been verified. Downloads and output are checked against SHA-256 values in `installer/Warning.ps1`.

The generated file lives under `plugins/EnhancedTrucks-assets/warning-v1/ramp-warning.wav`. A future sound change should use a new directory and switch the path in both the installer and plugin. Leave the old resource available for hot reload and rollback.

## Prepare a release

1. Update VERSION, both READMEs, the plugin version, installation guide and changelog. Add a bilingual note under `docs/releases/`. Review the source allowlist in `tools/package_release.py`.
2. Run `.\Release.ps1 -Draft` for an uncommitted working tree. Review `dist/drafts/v<version>/`. Run `.\Release.ps1` on a clean commit for `dist/releases/v<version>/`. Both commands accept `-Sdk` and `-Zig`. Keep earlier builds intact by using a new version or moving unpublished drafts aside.
3. The script extracts the source ZIP, builds it, checks the locale catalog and PE version, verifies both archives and runs installation tests in a mock runner. CI uses the same checks with read-only repository permissions.
4. On a separate test runner, check a first install and an upgrade. Verify the latest ready line, both ramp sounds and stop points, Dock icons, cargo release, basket entry, upper-arm input, partner stay and exit. Check the game language and input glyphs in both modes. Offline checks cannot confirm the final mix or native HUD.
5. When approved for publication, use Release-Notes.md for the release body. Attach the player ZIP, matching source ZIP and SHA256SUMS.txt together. Keep generated game resources, local settings and test logs out of both archives. The scripts do not tag, push or publish.
