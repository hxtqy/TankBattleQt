# 坦克大战 · TankBattleQt

一款用 C++17 和 Qt Widgets 实现的桌面迷宫坦克游戏。支持本地双人和人机对战，画面由 QPainter 绘制。

**[Windows x64 单文件 EXE](https://github.com/hxtqy/TankBattleQt/releases/latest/download/TankBattleQt-Windows-x64.exe)** · [便携 ZIP](https://github.com/hxtqy/TankBattleQt/releases/latest/download/TankBattleQt-Windows-x64.zip) · [发布记录和校验值](https://github.com/hxtqy/TankBattleQt/releases)

双击 EXE 即可启动，无需安装 Qt。ZIP 请完整解压再打开 TankBattleQt.exe。首次运行可能出现 Windows 未签名应用提示。请核对来源及 SHA256SUMS.txt。

![狂宴反射激光演示](docs/laser.png)

*离屏演示场景，预设满级炮组。图中光束经过三次反射。*

## 怎么玩

玩家一用方向键移动和转向，M 或鼠标左键开火。玩家二用 WASD 和 Q。Esc 暂停，F10 返回菜单。结算按回车或空格。

- **经典**　随机连通迷宫、炮弹反射、堵管炸膛和半秒同归于尽窗口。两种模式都能拾取绿箱回血或加甲，金箱短时超频。
- **狂宴**　败者先选强化，胜者可付出理智签约。双管炮可升四联炮，第三次获得变为棱镜激光。光束最多反射 3 次，折返能伤己。
- **地狱**　任一玩家理智降到 −180，下一局全场开启雷击。预警 2.2 秒，一次扣 1 HP。

[试玩与操作指南](docs/PLAY.md) · [实现与答辩](docs/HOW_IT_WORKS.md) · [报告和 PPT 交接](docs/TEAM_HANDOFF.md) · [开发记录](DEV_LOG.md)

## 本地构建

Windows 参考环境为 Qt 6.10.0 MinGW 64-bit、MinGW 13.1.0、CMake 3.16+ 和 Ninja。在 PowerShell 将下方路径换为本机对应目录，确保 CMake 与 Ninja 已在 PATH 中。

```powershell
$qt = 'D:/Qt/6.10.0/mingw_64'
$gcc = 'D:/Qt/Tools/mingw1310_64/bin'
$env:PATH = "$gcc;$qt/bin;$env:PATH"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$qt" -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++
cmake --build build -j 4
./build/TankCoreTests.exe
./build/TankBattleQt.exe
```

核心测试使用 C++ assert，不依赖 Qt。覆盖物理、机器人、狂宴、拾取、雷击和激光路径。实机帧率、不同 DPI 下的表现以及数值平衡仍需试玩。

## Windows 发布

在上述环境中用 PowerShell 7 运行 `./packaging/package.ps1 -QtBin "$qt/bin" -MingwBin $gcc`。使用干净的输出目录，旧版同名目录请先归档。解压工具优先使用 7-Zip，也支持带 LZMA 解码器的 tar。脚本会下载并校验 NSIS 工具，生成 dist 下的独立启动器、便携 ZIP 和校验值。源代码仓库不跟踪这些产物。推送版本标签后，Windows 发布工作流重新构建、测试并发布到 Releases。

运行库使用动态链接。见 [第三方声明](packaging/NOTICE.txt) 和 [许可文本](packaging/licenses/)。
