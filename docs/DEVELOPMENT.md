# Build and package Enhanced Trucks

Tequila Native PC with VISE 1.1.0 is the primary target. Use the folder containing vise_core.dll and plugins. The native game process runs one level below it. The same installer handles a verified integrated MuleRamp build when the matching upgrade payload is included. For a local release with the matching integrated plugin, run `.\Release.ps1 -IncludeTequilaUpgrade` with the verified `TequilaUpgrade.bin` and `TequilaUpgrade-source.zip` in `build/deps`. The option requires both pinned hashes and includes the matching sources in the source ZIP. Drafts include the pair when the binary is present. The default public build excludes both local files. Preserve other builds. The same player ZIP also lists native LMB, VODKA and VODKA Continued.

## Build from source

Use Windows x64, PowerShell 7.2+ and Python 3.11+ with pip. Run from the extracted source ZIP or repository root. Build-only mode needs no game or runner.

```powershell
.\Setup.ps1 -BuildOnly
.\Setup.ps1 -BuildOnly -Zig 'D:\Tools\zig.exe' -Sdk 'D:\Tools\VISE-0.8.0\sdk'
```

The first command caches the verified Zig 0.14.1 wheel and [VISE 0.8.0 source](https://github.com/letilav0/VISE/releases/tag/v0.8.0) under `build/`. The second uses local tools. Keep the SDK beside `core/include` and `plugins/vise-menu/src`. The build runs offline host and gameplay tests and writes `build/EnhancedTrucks.asi`.

## Install and verify

```powershell
.\installer\Install.ps1 -Runner 'D:\tequila-win64' -Game 'D:\Games\GTA VI'
.\installer\Install.ps1 -Runner 'D:\tequila-win64' -Check
```

Both player buttons call `setup/easy.py` with the packaged Python 3.12.10 runtime. The shared `setup/launcher.py` lists every detected launcher and asks for a selection and confirmation before sending its root to `installer/Install.ps1`. Native LMB uses the root containing `larp.exe` and `larp_runtime.dll`. Setup can read the game folder from `larp-game-dir.txt`.

With no game running, setup uses the selected runner and installed files. It verifies the receipt or the exact public 0.9.63 plugin hash for pre-receipt installations, preserves unknown files and backs up a recognized legacy Tequila build before upgrading it in place. The `-Check` switch verifies files on disk.

For live changes, verify the current runner process, loaded VISE core and current `enable_plugin_watch=true` log entry. For Tequila check the native child and its VISE shadow ASI. Live uninstall switches to the callback-free `Deactivate.dll`, confirms the new shadow and log entry, then removes owned files. Deleting an ASI alone cannot stop the active generation.

The installer accepts the original verified MuleRamp beep. Otherwise it reads the local `distant_alleyways_reverse_beeps.awc` bank, trims 1.4 seconds from stream 019ccc3f and filters the recording for looping. The conversion requires the pinned Windows x64 binaries of vicerpf 0.4.0 and FFmpeg 7.1 Essentials. Setup checks PATH first and downloads missing tools into a visible per-run `Work-` folder under the extracted package. It is removed on completion or error. `Install.log` and verified upgrade copies in `Backups` stay in the package. Across volumes only atomic switch files are staged in the target directory. Downloads and output are checked against SHA-256 values in `installer/Warning.ps1`.

The audio test in tests/vise.cpp simulates the nested native executable, VISE core path, interruptions, failed playback and repeated unloads. The generated file lives under `plugins/EnhancedTrucks-assets/warning-v1/ramp-warning.wav`. A future sound change should use a new directory and switch the path in both the installer and plugin. Leave the old resource available for hot reload and rollback.

## VT dispatcher regression (issue #1)

VT is experimental. By default the plugin skips the Activities hook and hides both VT and the BuckMe test deposit. An existing `[Modules]` value of `Transport=1` alone cannot enable it. For development, `ShowVT=1` under `[Debug]` in the runner's `MuleRamp.ini` exposes the controls on targeted plugin load. The VT toggle uses `[Modules]` → `Transport` and defaults to off when absent. A saved on value takes effect when debugging is enabled.

Run `./build.ps1` to check the settings and both native output pointers in the mock host. For a live check, approach the dispatcher on foot to about 9 m without a job or carrier. With defaults, expect no dispatcher, marker or preview. With VT enabled, check for the preview confirmation and dispatcher readiness without a dimensions fault. Disable VT and check cleanup, then repeat after a targeted reload. A full delivery needs separate verification.

## Player package requirements

Apply these release criteria to every supported launcher and executable variant. Record any gaps separately from passing tests.

- Ship one Windows player ZIP with `Install.bat` for fresh installs and upgrades, and `Uninstall.bat` for removal. Detect the launcher, external loader and game folders. Always ask the player to choose and confirm the launcher, including when there is a single match. Keep every README focused on first-time players. Put changes in release notes and diagnostics in developer documentation.
- With the game closed, require no running process, current log or watcher. Verify ownership and back up the previous version before upgrading. With the game running, switch only this mod and confirm activation or deactivation in the same session. Preserve the working version if the switch is unavailable. Never force a restart, reload all plugins or write offline while session state is uncertain.
- Extract the final ZIP and use its actual buttons in both states. Test fresh install, repeat install, upgrade, removal, repeat removal, reinstall and rollback. Check multiple launchers, a loose game EXE in a parent Downloads folder, protected game paths and junctions, modified files, corrupt packages, session changes and timeouts. Verify backups and confirm that game files, user changes and other mods remain intact.
- Report disk checks, simulation, live registration, bindings and observed gameplay separately. Mark missing live checks as pending.

## Prepare a release

1. Update VERSION, both READMEs, the plugin version, installation guide and changelog. Add a bilingual note under `docs/releases/`. Review the source allowlist in `tools/package_release.py`.
2. Run `.\Release.ps1 -Draft` for an uncommitted working tree. Review `dist/drafts/v<version>-<source hash prefix>/`. Run `.\Release.ps1` on a clean commit for `dist/releases/v<version>/`. Both commands accept `-Sdk` and `-Zig`. Keep earlier builds intact by using a new version or moving unpublished drafts aside.
3. The script verifies the Python embeddable ZIP from python.org or build/deps, extracts the source ZIP, builds it, checks the locale catalog and PE version, verifies both archives and runs installation tests in a mock runner. CI uses the same checks with read-only repository permissions.
4. On a separate test runner, check a first install and an upgrade. Verify the latest ready line, both ramp sounds and stop points, Dock icons, cargo release, basket entry, upper-arm input, partner stay and exit. Check the game language and input glyphs in both modes. Offline checks cannot confirm the final mix or native HUD.
5. When approved for publication, use Release-Notes.md for the release body. Attach the player ZIP, matching source ZIP and SHA256SUMS.txt together. Keep generated game resources, local settings and test logs out of both archives. The scripts do not tag, push or publish.
