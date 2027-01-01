# Changelog

## Unreleased

- Offer the steel ramp only on an empty flat bed or in an empty box body with an open rear. Trucks with a sliding bed use the bed controls. A car already on the deck can still be unloaded. Open bodies with high walls take no ramp.
- Leave the MB2-10 bed with folding ramps (`d546a57a`) to its own ramps.
- Tie cars down with four native straps on flat beds, in boxes and on beds with their own ramps. These bodies have no native load slot, so cars were left loose. The car keeps its own physics, so its suspension and doors go on working. Release from the driver's seat with D-pad right. A hint at the bottom right shows the button.

## 0.9.67

- Fixed the crash near the VT dispatcher by aligning both model bounds outputs (#1).
- Hide experimental VT tasks, map markers, shortcuts and test payments by default, including for legacy settings.
- Keep flatbed, forklift, loose cargo and basket handling together. Coordinate rear equipment changes with SprayGate and preserve older bundles when that workshop is unavailable.

## 0.9.66

- Scan for all supported launchers and require an explicit choice and confirmation before installation or removal.
- Keep setup logs, verified backups and temporary work in the extracted package folder.

## 0.9.65

- Added Tequila Native PC and LMB support. Fixed the ramp warning sound path on Tequila.
- Unified Windows installation, upgrades and removal across launchers. Setup recognizes the public 0.9.63 plugin under either supported filename and saves a verified backup.
- Removed the F10 vehicle spawn shortcut. Existing MB2-10 flatbeds retain their loading controls.

## 0.9.63

- Plays the same local reversing beep for both ramp types. Setup verifies the sound before switching plugins.
- Uses the correct vehicle icons for both positions of the Dock bed control.
- Localizes menus, status messages and equipment prompts across 13 game languages.
- Adds a Windows installer with backups and hot updates that preserve the existing ASI path.

## 0.9.62

- Uses the truck's factory reversing warning while the sliding bed or steel ramp deploys or retracts.
- Gives the sliding bed and steel ramp separate open and stow labels in all 13 game text languages, with native input glyphs.

## 0.9.61

- Adds carrier ramp controls for supported truck beds, with vehicle loading, securing and native release.
- Adds D7700 boom controls from the cab and basket, with the basket entry prompt positioned at the boom hinge.
- Adds basket stay behavior for the story partner and standing recovery for the player after five seconds down.
- Includes a script to generate the optional widened basket from a local copy of the game.
- The plugin is distributed as `EnhancedTrucks.asi`. The current installer preserves the active filename for upgrades.

The release build targets GTA VI 1.0.2.1 with VISE 0.8.0. Offline tests exercise the native call adapters and gameplay logic. The current hinge prompt and companion behavior still need in-game confirmation with this build.
