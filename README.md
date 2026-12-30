![Enhanced Trucks — a carrier ramp and articulated boom](docs/brand/enhanced-trucks.svg)

# Enhanced Trucks · 0.9.63

[简体中文](README.zh-CN.md) · [Download](https://github.com/GrandBirdWatch/enhanced-trucks/releases/latest) · [Release notes](docs/releases/v0.9.63.md) · [Build from source](docs/DEVELOPMENT.md)

Enhanced Trucks adds two ways to put commercial vehicles to work in GTA VI Story Mode. Haul vehicles on a flatbed or use a cherry picker to reach elevated spots.

[Flatbed hauling](#flatbed-hauling) · [Cherry picker](#cherry-picker) · [Install](#install)

## Flatbed hauling

<a href="docs/images/car-on-ramp.jpg"><img src="docs/images/car-on-ramp.jpg" width="680" alt="A dark green SUV secured to a tilted carrier bed by the front winch"></a>

Drive a compatible carrier, such as a ’97 Benson or MB2-10 with a carrier bed, and haul cars or even tracked vehicles. Use the factory sliding bed or deploy an external steel ramp. Wheeled vehicles use the game's hook and straps. Supported tracked vehicles lock onto the bed once aligned and stopped. Both the sliding bed and the steel ramp play a reversing beep from the game while moving. Their prompts name the equipment and follow the game language and input bindings.

1. **Deploy.** Park on clear ground and hold the native prompt beside the rear controls. Wait until the bed or ramp stops moving.
2. **Load and haul.** Drive the cargo vehicle up from the rear and stop near the middle of the bed. Once it's secured, stow the bed or ramp before driving off.
3. **Unload.** Park and deploy the bed or ramp again. Get into the loaded vehicle's driver's seat, use the native release prompt and drive down slowly.

See [compatible carrier beds](docs/GAMEPLAY.zh-CN.md#兼容车型和货板).

## Cherry picker

The D7700 with the standard articulated boom doubles as a mobile work platform. Operate the boom from the cab, or climb into the basket and take control from up there.

- **From the cab.** Use the game's articulated-arm mode. Hold **X / □** and move the left stick up or down to move the upper arm independently.
- **From the basket.** Park and leave the driver's seat empty. Stand in the basket and hold **Y / △ / F** at the hinge prompt. Move the left stick up or down to raise or lower the arms. Hold **X / □** to move only the upper arm, or hold the handbrake and move the stick left or right to rotate the base. Tap the interaction button to exit.
- **Staying in the basket.** A story partner standing inside automatically stays put. If the player stays down for five seconds, the plugin moves them to the center and restores their standing posture.

An [optional wider basket](docs/GAMEPLAY.zh-CN.md#d7700-标准吊篮加宽可选) can be generated from your local game files.

## Install

**Compatibility** · GTA VI 1.0.2.1 Story Mode · Windows x64 · [VODKA](https://github.com/skuza-oss/vodka) · [VISE Windows Runner 0.8.0+](https://github.com/letilav0/VISE/releases)

**Public v0.9.63** · The [Windows ZIP](https://github.com/GrandBirdWatch/enhanced-trucks/releases/download/v0.9.63/EnhancedTrucks-0.9.63-Windows-x64.zip) and source ZIP for this release support VODKA only. For a first install, extract **EnhancedTrucks-0.9.63-Windows-x64.zip** outside the game and runner folders. Run **Install Enhanced Trucks.cmd** and select the folder containing `vodka.exe`.

**Current source build** · This checkout also targets native LMB 0.9.1 with VISE 1.1.0. Follow the [build instructions](docs/DEVELOPMENT.md) and run `.\installer\Install.ps1` from the repository root. For LMB, select the folder containing `larp.exe`, one level above `bin`.

For updates with the current installer, unload vehicles, stow the ramps and leave the basket first. The installer checks for an active VISE plugin watcher before replacing an existing ASI. If the check fails, it keeps the existing file. The public v0.9.63 installer lacks this check.

Setup reuses a verified reversing beep or creates `ramp-warning.wav` from your local game archive. If asked, select the folder containing `audio.rpf`. Setup downloads and verifies vicerpf and FFmpeg if needed. Copying just the ASI skips the sound.

Check the current session in `vise.log` for `Enhanced Trucks 0.9.63 ready` and `local reversing beep available`. Stand near the truck and check that the beep stops as soon as the bed finishes moving.

## Source and license

For **EnhancedTrucks-0.9.63-source.zip**, follow the [build instructions](docs/DEVELOPMENT.md). Custom menus and prompts cover the 13 game text languages. Button icons follow the game's input settings.

Unofficial single-player mod. Project code uses [GPL-3.0-only](LICENSE). See [third-party notices](THIRD_PARTY.md) for tools and local game resources.
