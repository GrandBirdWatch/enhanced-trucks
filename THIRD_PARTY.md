# Enhanced Trucks 使用的接口

`src/SteelSpawn.h` 参考了以下项目的游戏任务布局与生命周期管理。`transport/TransportDispatcher.inc` 的接单员生成复用同一套任务句柄管理，人物创建参数参考 VISE 的 `submit_ped_create_task`。插件通过 VISE 调用游戏接口，无需独立版 ViceHook。

- [VISE 0.8.0](https://github.com/letilav0/VISE/tree/v0.8.0) 的 `core/src/object_spawn.cpp` 和 `plugins/vise-menu/src/scarlett_runtime.cpp`
- [ACDevkit/ViceHook](https://github.com/ACDevkit/ViceHook/blob/main/src/spawn.cpp) 的 `src/spawn.cpp`

地图与活动索引的样式注册、条目布局和脚本对象管理参考 VISE 0.8.0 的 [game_ui.hpp](https://github.com/letilav0/VISE/blob/v0.8.0/core/include/vise/game_ui.hpp)、[map_rows.hpp](https://github.com/letilav0/VISE/blob/v0.8.0/core/include/vise/map_rows.hpp)、[map_rows.cpp](https://github.com/letilav0/VISE/blob/v0.8.0/core/src/map_rows.cpp) 和 [game_ui.cpp](https://github.com/letilav0/VISE/blob/v0.8.0/core/src/game_ui.cpp)。

Enhanced Trucks 的 VISE 调试菜单扩展接口参考 [VISE SDK 自定义菜单示例](https://github.com/letilav0/VISE/blob/v0.8.0/sdk/examples/custom_menu_plugin.cpp)。

运费和调试存款链接 [VISE 0.8.0 的 credit_bank_transaction](https://github.com/letilav0/VISE/blob/v0.8.0/plugins/vise-menu/src/scarlett_runtime.cpp)，该实现注明参考 [ACDevkit/Kerosene 的 wallet.cpp](https://github.com/ACDevkit/Kerosene/blob/main/src/wallet.cpp)。读取余额使用 VISE 的 `_GET_BANK_BALANCE`。

## Project license and local inputs

The project code uses [GPL-3.0-only](LICENSE). The setup and packaging scripts adapt the GPL-3.0-only [NPC Insults to Compliments](https://github.com/GrandBirdWatch/npc-insults-to-compliments) workflow for this plugin. Native signatures reference [ScriptHook VI NativeDB](https://github.com/modpapi/scripthook-vi) under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).

The installer uses [vicerpf 0.4.0](https://github.com/0x000NULL/vicerpf/releases/tag/v0.4.0) and [FFmpeg 7.1](https://github.com/GyanD/codexffmpeg/releases/tag/7.1) as separate tools. Neither executable is in the archives. The reversing beep is prepared from the player's local audio bank. The optional basket is built from local vehicle models. Those game resources remain subject to the rights of their owners and are outside the code license.

## MIT License

Copyright (c) 2026 letilav0

Copyright (c) 2026 Ethan Aldrich

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

## Player setup

The batch launchers and Python setup files are adapted with the author's permission from [Leonida Outfitters](https://github.com/SirReborn/leonida-outfitters/tree/597b7e9f407794fe20122b2c9b797ff09f474658) by SirReborn, copyright 2026. The original project has [separate terms](https://github.com/SirReborn/leonida-outfitters/blob/597b7e9f407794fe20122b2c9b797ff09f474658/TERMS.md). Enhanced Trucks uses its own VISE session checks, file manifest, plugin and resource preparation.

The Windows player ZIP includes the unmodified [Python 3.12.10 embedded distribution](https://www.python.org/ftp/python/3.12.10/python-3.12.10-embed-amd64.zip). Its notices are in setup/python/LICENSE.txt.
