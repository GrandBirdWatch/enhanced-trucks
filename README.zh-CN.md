![Enhanced Trucks 商用车模组](docs/brand/enhanced-trucks.svg)

# Enhanced Trucks · 0.9.63

[English](README.md) · [下载](https://github.com/GrandBirdWatch/enhanced-trucks/releases/latest) · [本版说明](docs/releases/v0.9.63.md) · [详细玩法](docs/GAMEPLAY.zh-CN.md) · [构建与打包](docs/DEVELOPMENT.md)

Enhanced Trucks 给 GTA VI 故事模式里的商用车带来两类玩法。开货运板车装载并运送车辆，或者用高空作业车把吊篮升到高处。

[货运板车](#货运板车) · [高空作业车](#高空作业车-cherry-picker) · [安装](#安装)

## 货运板车

<a href="docs/images/car-on-ramp.jpg"><img src="docs/images/car-on-ramp.jpg" width="680" alt="一辆深绿色 SUV 停在倾斜的载车板上，车头连接着绞盘钢缆"></a>

给 ’97 班森、MB2-10 等兼容卡车装上载车货板，就能把小车甚至履带车运走。可使用原厂滑板或外接钢板坡道。轮式车辆沿用游戏的挂钩和绑带，支持的履带车对正停稳后会固定在货板上。滑动载车板和外接钢板坡道放下、收回时都会播放游戏里的倒车蜂鸣声。两处提示分别写明操作对象，文字和按键图标跟随游戏设置。

1. **放板**。找块空地停稳，长按车尾操作杆旁的原生提示，等滑板或坡道完全展开。
2. **装车并运走**。从车尾把待运车辆开上货板，在中间对正停稳。确认固定后收板，再开货车上路。
3. **卸车**。停车并再次放板，坐进板上车辆的驾驶位，按游戏提示解钩，慢慢驶下坡道。

查看[兼容车型和货板](docs/GAMEPLAY.zh-CN.md#兼容车型和货板)。

## 高空作业车（Cherry Picker）

装有标准关节吊臂的 D7700 可以当作移动高空作业平台。你可以在驾驶室内控制吊臂，也可以站在吊篮里操作。

- **驾驶室操控**。进入游戏原生关节臂模式，按住 **□ / X** 并上下推左摇杆，可单独控制上臂。
- **吊篮操控**。停稳并空出驾驶座，站进吊篮，在转轴提示处长按 **△ / Y / F** 接管。左摇杆上下控制升降，按住 **□ / X** 可单独控制上臂，按住手刹再左右推可旋转底座。短按同一个交互键退出。
- **吊篮内待命**。剧情伙伴站进吊篮后会自动留在原地。玩家倒地满五秒后，插件会把角色移到吊篮中央并恢复站立。

还可以用本地游戏文件生成[可选的加宽吊篮](docs/GAMEPLAY.zh-CN.md#d7700-标准吊篮加宽可选)。

## 安装

**适配环境** · GTA VI 1.0.2.1 故事模式 · Windows x64 · [VODKA](https://github.com/skuza-oss/vodka) · [VISE Windows Runner 0.8.0+](https://github.com/letilav0/VISE/releases)

1. 把 **[EnhancedTrucks-0.9.63-Windows-x64.zip](https://github.com/GrandBirdWatch/enhanced-trucks/releases/download/v0.9.63/EnhancedTrucks-0.9.63-Windows-x64.zip)** 完整解压到游戏和 VODKA 目录之外。双击 **Install Enhanced Trucks.cmd**，输入含 `vodka.exe` 的外置加载器目录。
2. 安装器先查找已验证的倒车蜂鸣声。首次安装时会尝试识别游戏目录，必要时请指定含 `audio.rpf` 的目录。安装器只读原版文件，按需下载并校验 vicerpf 和 FFmpeg，在外置加载器内生成 `ramp-warning.wav`。单独复制 ASI 会漏掉警示音。
3. 升级时按提示确认备份。已加载的 `MuleRamp.asi` 会沿用原文件名。先卸车、收板、离开吊篮，等其他插件空闲后按 **F4 → Extensions & Custom Menus → Reload Eligible Plugins**。这会重载所有符合条件的插件。
4. 在 `vise.log` 的本次重载记录里核对 `Enhanced Trucks 0.9.63 ready` 和 `local reversing beep available`。站在车旁放板，听到倒车声后确认收放到位时停止。

## 源码与许可

源码包为 **EnhancedTrucks-0.9.63-source.zip**。构建步骤见[开发说明](docs/DEVELOPMENT.md)。自定义菜单和提示支持游戏的 13 种文字语言，按键图标沿用游戏设置。

本项目为非官方单机模组，项目代码采用 [GPL-3.0-only](LICENSE)。游戏资源及依赖的权利归属见[第三方说明](THIRD_PARTY.md)。
