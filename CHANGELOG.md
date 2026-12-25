# Changelog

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
