# TankBattleQt 仓库事实表（HEAD `b6ac2a4`）

> 编制口径：只记录当前仓库中可直接核验的静态事实；运行期数值、试玩结果与仓库外分工一律标为「待实测」或「待确认」。代码引用使用「相对路径:行号」。
>
> 当前提交：`b6ac2a4 Phase 5: pure code-drawn indie visual and UI overhaul`；分支 `main`。

## 1. 文件清单与真实行数

### 1.1 行数明细

统计命令为 PowerShell：`(Get-Content -LiteralPath <文件>).Count`，覆盖 `src/core/`、`src/render/`、`src/ui/`、`tests/` 下全部文件（含头文件），不包含 `src/main.cpp` 与构建产物。

| 目录 | 文件 | 行数 |
|---|---|---:|
| `src/core/` | `BotController.cpp` | 715 |
| `src/core/` | `BotController.h` | 48 |
| `src/core/` | `Bullet.cpp` | 225 |
| `src/core/` | `Bullet.h` | 40 |
| `src/core/` | `GameConfig.h` | 105 |
| `src/core/` | `GameState.h` | 152 |
| `src/core/` | `GameWorld.cpp` | 576 |
| `src/core/` | `GameWorld.h` | 101 |
| `src/core/` | `Maze.cpp` | 294 |
| `src/core/` | `Maze.h` | 65 |
| `src/core/` | `Tank.cpp` | 129 |
| `src/core/` | `Tank.h` | 45 |
| `src/core/` | `Vec2.h` | 102 |
| `src/render/` | `GameCanvas.cpp` | 1538 |
| `src/render/` | `GameCanvas.h` | 106 |
| `src/ui/` | `ControlSettings.h` | 59 |
| `src/ui/` | `MainWindow.cpp` | 550 |
| `src/ui/` | `MainWindow.h` | 42 |
| `src/ui/` | `SettingsDialog.cpp` | 364 |
| `src/ui/` | `SettingsDialog.h` | 52 |
| `tests/` | `core_tests.cpp` | 1454 |

| 分组 | 文件数 | 行数小计 |
|---|---:|---:|
| `src/core/` | 13 | 2597 |
| `src/render/` + `src/ui/` | 7 | 2711 |
| `tests/` | 1 | 1454 |
| 合计 | 21 | 6762 |

### 1.2 `#include <Q` 大小写敏感检查

检查模式为 `^\s*#include\s*<Q`，对 `src/core/` 与 `tests/core_tests.cpp` 使用大小写敏感匹配。

- 命中数：**0**。
- `src/core/` 与 `tests/core_tests.cpp` 均未包含 Qt 头文件；`src/core/BotController.cpp:7` 的 `#include <queue>` 是标准库头文件，不是 Qt 头文件。

### 1.3 构建配置摘要（`CMakeLists.txt`）

| 项目 | 事实 | 依据 |
|---|---|---|
| 最低 CMake 版本 | `3.16` | `CMakeLists.txt:1` |
| 工程名与版本 | `TankBattleQt`，`0.1.0` | `CMakeLists.txt:3` |
| 语言 | `C`、`CXX` | `CMakeLists.txt:3` |
| C++ 标准 | `CMAKE_CXX_STANDARD 17`，强制要求 17，关闭扩展 | `CMakeLists.txt:5-7` |
| Qt 自动工具 | `CMAKE_AUTOMOC/AUTORCC/AUTOUIC` 均为 `ON` | `CMakeLists.txt:9-11` |
| Qt 查找顺序 | 先查 `Qt6 COMPONENTS Widgets QUIET`；找不到再用 `Qt5 COMPONENTS Widgets REQUIRED` | `CMakeLists.txt:13-22` |
| 使用模块 | `Widgets`；`TankCore` 不链接 Qt | `CMakeLists.txt:22,27-41,57,69-73` |
| 未启用模块 | `Network` 仅以注释形式保留 | `CMakeLists.txt:24-25` |
| 目标 `TankCore` | `STATIC` 库；包含 `Maze`、`Tank`、`Bullet`、`GameWorld`、`BotController` 的 `.cpp`/`.h` | `CMakeLists.txt:28-39` |
| `TankCore` 接口 | 公开包含目录 `src`，公开编译特性 `cxx_std_17` | `CMakeLists.txt:40-41` |
| 目标 `TankBattleQt` | 可执行文件；包含 `src/main.cpp`、`MainWindow.*`、`GameCanvas.*`、`ControlSettings.h`、`SettingsDialog.*`、`GameConfig.h`、`GameState.h` | `CMakeLists.txt:43-54` |
| `TankBattleQt` 链接 | `TankCore` 加 `Widgets`（Qt6 或 Qt5） | `CMakeLists.txt:56-57` |
| 字符集 | MSVC 使用 `/utf-8`；其他编译器使用 `-finput-charset=UTF-8 -fexec-charset=UTF-8` | `CMakeLists.txt:59-63` |
| Windows 属性 | `WIN32_EXECUTABLE TRUE` | `CMakeLists.txt:65-67` |
| 目标 `TankCoreTests` | 可执行文件；仅 `tests/core_tests.cpp`；仅链接 `TankCore` | `CMakeLists.txt:69-73` |
| 测试注册 | 未调用 `enable_testing()` 或 `add_test()`；测试程序直接运行 | `CMakeLists.txt` 全文 |

## 2. 关键常量与公开接口表

### 2.1 全局常量与默认绑定（`src/core/GameConfig.h`）

| 常量/类型 | 值或内容 | 行号 |
|---|---|---:|
| `WindowWidth` | `1280` | 5 |
| `WindowHeight` | `800` | 6 |
| `FixedStepSeconds` | `1.0 / 60.0` | 8 |
| `MaxFrameDtSeconds` | `0.05` | 9 |
| `TurretRotationSpeedDegPerSecond` | `120.0`（当前无引用） | 10 |
| `TimerIntervalMs` | `16` | 12 |
| `DefaultFireCooldownMs` | `250` | 13 |
| `DefaultTankMaxHp` | `1` | 14 |
| `DefaultP1Bindings` | `ArrowUp, ArrowDown, ArrowLeft, ArrowRight, LeftMouse, M` | 41-48 |
| `DefaultP2Bindings` | `W, S, A, D, Q, None` | 50-57 |
| `MazeCols` / `MazeRows` | `11` / `7` | 60-61 |
| `MazeCellSize` | `96.0` | 62 |
| `MazeWallThickness` | `8.0` | 63 |
| `MazeLoopRatio` | `0.2` | 64 |
| `TankRadius` | `16.0` | 67 |
| `TankBarrelLength` | `24.0` | 68 |
| `TankSpeed` | `160.0` | 69 |
| `TankTurnRate` | `3.2` | 70 |
| `BulletRadius` | `4.0` | 73 |
| `BulletSpeed` | `320.0` | 74 |
| `BulletLifetimeSeconds` | `8.0` | 75 |
| `BulletMaxBounces` | `10` | 76 |
| `BulletSelfGraceSeconds` | `0.12` | 77 |
| `BulletMaxActive` | `5` | 78 |

当前实际输入设置由 `ControlSettings` 提供，而不是上述 `GameKey`/`PlayerBindings`：P1 默认 `Up/Down/Left/Right` + `M`，且 `p1LmbFire = true`；P2 默认 `W/S/A/D/Q`（`src/ui/ControlSettings.h:39-52`）。

### 2.2 `GameConfig` 全部字段与默认值

| 字段 | 类型 | 默认值 | 行号 |
|---|---|---|---:|
| `mazeCols` | `int` | `MazeCols` = `11` | 83 |
| `mazeRows` | `int` | `MazeRows` = `7` | 84 |
| `mazeCellSize` | `double` | `MazeCellSize` = `96.0` | 85 |
| `mazeWallThickness` | `double` | `MazeWallThickness` = `8.0` | 86 |
| `mazeLoopRatio` | `double` | `MazeLoopRatio` = `0.2` | 87 |
| `tankRadius` | `double` | `TankRadius` = `16.0` | 89 |
| `tankBarrelLength` | `double` | `TankBarrelLength` = `24.0` | 90 |
| `tankSpeed` | `double` | `TankSpeed` = `160.0` | 91 |
| `tankTurnRate` | `double` | `TankTurnRate` = `3.2` | 92 |
| `tankMaxHp` | `int` | `DefaultTankMaxHp` = `1` | 93 |
| `bulletRadius` | `double` | `BulletRadius` = `4.0` | 95 |
| `bulletSpeed` | `double` | `BulletSpeed` = `320.0` | 96 |
| `bulletLifetimeSec` | `double` | `BulletLifetimeSeconds` = `8.0` | 97 |
| `bulletMaxBounces` | `int` | `BulletMaxBounces` = `10` | 98 |
| `bulletSelfGraceSec` | `double` | `BulletSelfGraceSeconds` = `0.12` | 99 |
| `fireCooldownSec` | `double` | `DefaultFireCooldownMs / 1000.0` = `0.25` | 101 |
| `maxActiveBullets` | `int` | `BulletMaxActive` = `5` | 102 |

### 2.3 结算与内部常量

| 常量 | 值 | 位置 |
|---|---:|---|
| `kRoundEndDelaySeconds` | `0.5` 秒 | `src/core/GameWorld.cpp:11`（匿名命名空间，非导出常量） |
| `kExplosionDurationSeconds` | `0.4` 秒 | `src/core/GameWorld.cpp:12` |
| `kBulletDamage` | `1` | `src/core/GameWorld.cpp:13` |
| `kNaturalSanityDrain` | `15` | `src/core/GameWorld.cpp:14` |
| `kInitialSeed` | `0x5EED1234u` | `src/core/GameWorld.cpp:15` |
| 玩家默认理智 | `{100, 100}` | `src/core/GameWorld.h:88`、`src/core/GameWorld.cpp:39` |
| 每发子弹伤害 | `1` HP | `src/core/GameWorld.cpp:13,324`、`src/core/GameWorld.cpp:208` |
| 双管夹角 | 左右各 `0.10` 弧度 | `src/core/GameWorld.cpp:241` |

`GameWorld::updateRules()` 把冷却钳制为不小于 `0.05` 秒、`tankMaxHp` 钳制到 `1..10`（`src/core/GameWorld.cpp:59-66`）；设置对话框的冷却范围是 `50..2000` 毫秒，生命上限范围是 `1..10`（`src/ui/SettingsDialog.cpp:154-164`）。

### 2.4 `CardId`：8 张卡的精确效果

应用函数为 `applyCard(CardId card, TankModifiers &mod, int &sanity)`（`src/core/GameState.h:107-150`）。

| `CardId` | 界面显示名 | 对 `TankModifiers` 的修改 | 理智变化 | 是否酒诡 | 依据 |
|---|---|---|---:|---|---:|
| `SwiftTreads` | `迅捷履带` | `moveSpeedMult *= 1.20f`，`turnSpeedMult *= 1.20f` | 0 | 否 | `GameState.h:110-113`、`GameCanvas.cpp:115-117` |
| `HighVelocity` | `高速炮弹` | `bulletSpeedMult *= 1.25f` | 0 | 否 | `GameState.h:114-116`、`GameCanvas.cpp:118-120` |
| `RapidFire` | `急速连射` | `cooldownMult *= 0.78f` | 0 | 否 | `GameState.h:117-119`、`GameCanvas.cpp:121-123` |
| `ExtraBounce` | `额外弹跳` | `bonusMaxBounces += 2` | 0 | 否 | `GameState.h:120-122`、`GameCanvas.cpp:124-126` |
| `ExpandedMag` | `扩容弹匣` | `bonusMaxBullets += 2` | 0 | 否 | `GameState.h:123-125`、`GameCanvas.cpp:127-129` |
| `TwinBarrel` | `双管炮` | `doubleShot = true`，`cooldownMult *= 1.15f` | 0 | 否 | `GameState.h:126-129`、`GameCanvas.cpp:130-132` |
| `WineFrenzy` | `酒诡·狂热` | `cooldownMult *= 0.72f`，`bulletSpeedMult *= 1.15f` | **-30** | 是 | `GameState.h:130-134`、`GameCanvas.cpp:133-135` |
| `AbyssArmor` | `酒诡·深渊护甲` | `bonusMaxHp += 1`，`bonusMaxBounces += 1` | **-28** | 是 | `GameState.h:135-139`、`GameCanvas.cpp:136-138` |

`isCursedCard()` 只把 `WineFrenzy` 和 `AbyssArmor` 判为酒诡卡（`src/core/GameState.h:102-105`）。每张卡应用后统一钳制：

| 字段 | 钳制范围 |
|---|---|
| `moveSpeedMult`、`turnSpeedMult` | `0.6f..1.8f` |
| `bulletSpeedMult` | `0.7f..1.8f` |
| `cooldownMult` | `0.45f..1.5f` |
| `bonusMaxBounces` | `0..5` |
| `bonusMaxBullets` | `0..5` |
| `bonusMaxHp` | `0..4` |
| `sanity` | `0..100` |

依据：`src/core/GameState.h:142-149`。`TankModifiers` 初始默认值全为中性，见 `src/core/GameState.h:72-81`。

### 2.5 `RuleSet` 与 `DraftStage`

`RuleSet`（`src/core/GameState.h:66-69`）：

| 值 | 行为 |
|---|---|
| `Classic` | 默认规则；每回合 `resetRound()` 把修正清零、理智恢复 `{100,100}`；无选卡（`src/core/GameWorld.cpp:80-83`、`src/core/GameWorld.h:80`） |
| `Feast` | 狂宴规则；跨回合保留修正与理智；非平局回合结算时双方各掉 `15` 理智（`src/core/GameWorld.cpp:397-400`）；理智 `< 60` 时移动/子弹速度再乘 `1.10`（`src/core/GameWorld.cpp:544-565`）；理智 `< 30` 时冷却再乘 `0.85`（`src/core/GameWorld.cpp:567-573`）；低理智开火后座位移见 `src/core/GameWorld.cpp:255-269`；非平局结算进入选卡（`src/core/GameWorld.cpp:397-426`） |

`DraftStage`（`src/core/GameState.h:96-100`）：

| 值 | 含义 |
|---|---|
| `None` | 无待选卡 |
| `LoserNormal` | 败者从 3 张随机普通卡中选择追赶强化 |
| `WinnerPact` | 胜者从 `WineFrenzy`、`AbyssArmor` 两张酒诡卡中加码或跳过 |

双人模式为「败者普通卡 → 胜者酒诡卡」两阶段；人机模式根据 P1 胜负由机器人自动补卡或 50% 掷酒诡卡（`src/core/GameWorld.cpp:397-498`）。跳过选卡使用 `skipDraft()`；非法卡会被拒绝（`src/core/GameWorld.cpp:451-471`）。

### 2.6 公开接口表

#### `GameWorld`（`src/core/GameWorld.h:20-56`）

| 公开接口 | 说明 |
|---|---|
| `GameWorld()` | 构造并调用 `resetMatch()`；默认模式 `VsBot`，默认规则 `Classic`（`GameWorld.h:22,79-80`；`GameWorld.cpp:26-29`） |
| `void resetRound(std::optional<std::uint32_t> seed = std::nullopt)` | 生成新迷宫与出生点，清空子弹/爆炸/选卡；狂宴保留修正与理智，经典重置 |
| `void resetMatch()` | 分数、回合数、暂停、随机数、修正、理智、选卡全部复位 |
| `void setMode(GameMode mode)` / `GameMode mode() const` | 设置/读取 `Local2P` 或 `VsBot`；设置模式会重置整场 |
| `void setRuleSet(RuleSet ruleSet)` / `RuleSet ruleSet() const` | 设置/读取 `Classic` 或 `Feast`；设置规则会重置整场 |
| `void updateRules(float fireCooldownSec, int tankMaxHp)` | 冷却下限 `0.05` 秒，生命上限 `1..10` |
| `void togglePause()` | 翻转暂停 |
| `void step(double dt, const PlayerInput &p1, const PlayerInput &p2)` | 推进一帧；`dt` 上限 `0.05` 秒；人机模式下 P2 输入被机器人覆盖 |
| `const TankModifiers &playerModifiers(PlayerId id) const` | 读取指定玩家累计修正 |
| `int playerSanity(PlayerId id) const` | 读取理智 |
| `float distortionLevel(PlayerId id) const` | 狂宴且理智 `< 60` 时返回 `(60 - sanity) / 60`，否则 `0` |
| `bool hasPendingDraft() const` | `draftStage() != None` |
| `DraftStage draftStage() const` | 当前选卡阶段 |
| `PlayerId pendingDraftPlayer() const` | 当前选卡玩家 |
| `const std::vector<CardId> &draftChoices() const` | 当前可选卡 |
| `bool selectDraftCard(CardId card)` | 选择当前可选卡并推进阶段；非法返回 `false` |
| `bool skipDraft()` | 跳过当前阶段 |
| `GameConfig &config()` / `const GameConfig &config() const` | 读写运行配置；测试会修改 |
| `const Maze &maze() const` | 读取迷宫 |
| `Tank &tank(PlayerId id)` / `const Tank &tank(PlayerId id) const` | 读写指定坦克 |
| `const std::vector<Bullet> &bullets() const` | 当前存活子弹 |
| `const std::vector<ExplosionEffect> &explosions() const` | 当前爆炸特效 |
| `const std::array<int, 2> &scores() const` | 比分 |
| `int roundNumber() const` | 当前回合号 |
| `bool paused() const` | 是否暂停 |
| `RoundOutcome roundOutcome() const` | 当前回合结果 |
| `double roundEndTimerSec() const` | 结算宽限剩余时间 |

#### `Tank`（`src/core/Tank.h:11-43`）

公开数据成员：`int id`、`Vec2 pos`、`double angle`（弧度，`0` 为 `+X`）、`int hp`、`int maxHp`、`bool alive`、`double fireCooldownSec`、`int activeBullets`。

| 公开接口 | 说明 |
|---|---|
| `void applyMovement(float dt, const PlayerInput &input, const GameConfig &cfg, const std::vector<WallRect> &walls, float moveSpeedMult = 1.0f, float turnSpeedMult = 1.0f)` | `moveX` 转向、`moveY` 前进/后退；3 遍圆与 AABB 推离 |
| `void applyDisplacement(const Vec2 &delta, float radius, const std::vector<WallRect> &walls, double worldW, double worldH)` | 后座等位移；4 个子步并钳制在场地内 |
| `static void resolveTankOverlap(Tank &a, Tank &b, float radius, const std::vector<WallRect> &walls)` | 两坦克重叠时沿法线各推一半 |

#### `Bullet`（`src/core/Bullet.h:10-38`）

公开数据成员：`int ownerId`、`Vec2 pos`、`Vec2 vel`、`double radius = BulletRadius`、`double age`、`int bounces`、`int maxBounces = 0`（`<= 0` 时回退到配置值）、`bool alive`。

| 公开接口 | 说明 |
|---|---|
| `static Vec2 computeMuzzleSpawn(const Tank &tank, const GameConfig &cfg, const std::vector<WallRect> &walls)` | 沿炮管逐点检查真实圆与墙的间隙，返回最后一个安全生成点 |
| `static bool isMuzzleBlocked(const Tank &tank, const GameConfig &cfg, const std::vector<WallRect> &walls, Vec2 *hitPosOut = nullptr)` | 炮管中心线段是否穿过未扩张墙体；可选返回首个交点 |
| `void step(float dt, const GameConfig &cfg, const std::vector<WallRect> &walls)` | 微子步移动、圆与 AABB 推离、仅在朝墙运动时反射、按反弹上限销毁 |
| `bool canHitTank(const Tank &tank, const GameConfig &cfg) const` | 自身子弹在 `bulletSelfGraceSec` 内不可命中，之后按圆重叠判定 |

#### `BotController`（`src/core/BotController.h:15-29`）

| 公开接口 | 说明 |
|---|---|
| `static std::vector<Vec2> findPath(const Maze &maze, const Vec2 &start, const Vec2 &goal)` | 4 邻域、曼哈顿启发式 A*；返回从起点格到终点格的中心点序列，不可达返回空 |
| `PlayerInput computeInput(float dt, const Tank &self, const Tank &target, const Maze &maze, const GameConfig &cfg, const std::vector<Bullet> &bullets = {})` | 计算转向/前进/开火；直接视线优先，否则 36 方向 1 次反弹扫描；扫描接近中的子弹并躲避 |
| `void reset()` | 清空路径、卡住计时、反弹瞄准缓存、躲避状态 |

#### `Maze`（`src/core/Maze.h:17-63`）

| 公开接口 | 说明 |
|---|---|
| `Maze(std::uint32_t seed = 0, int cols = MazeCols, int rows = MazeRows, double cellSize = MazeCellSize, double wallThickness = MazeWallThickness, double loopRatio = MazeLoopRatio)` | 生成随机 DFS 迷宫并拆除约 `loopRatio` 的内部墙 |
| `seed()`、`cols()`、`rows()`、`cellSize()`、`wallThickness()`、`loopRatio()` | 读取生成参数 |
| `worldWidth()`、`worldHeight()` | 返回 `cols * cellSize`、`rows * cellSize` |
| `walls()` | 返回外墙与内墙的 `WallRect` 列表 |
| `cellCenter(int cell)`、`posToCell(const Vec2 &pos)`、`canMoveBetween(int fromCell, int toCell)` | 网格辅助 |
| `isFullyConnected()` | BFS 检查全格连通 |
| `pickSpawnPair(std::uint32_t seed)` | 选择格中心出生点对，曼哈顿距离至少 4 格（`Maze.cpp:21`） |

#### `GameCanvas`（`src/render/GameCanvas.h:29-38`）

公开构造：`explicit GameCanvas(QWidget *parent = nullptr)`。

| 公开接口/信号 | 说明 |
|---|---|
| `void setMode(tank::core::GameMode mode)` | 隐藏选卡层、清特效、设置模式并重置 |
| `void setRuleSet(tank::core::RuleSet ruleSet)` | 隐藏选卡层、清特效、设置规则并重置 |
| `void applySettings(const ControlSettings &settings, int fireCooldownMs, int tankMaxHp)` | 应用按键、冷却、生命上限并重置整场 |
| `void dismissDraftOverlay()` | 关闭选卡层 |
| `void returnToMenuRequested()`（信号） | 请求返回主菜单 |

还重写 `paintEvent`、`keyPressEvent`、`keyReleaseEvent`、`mousePressEvent`、`mouseReleaseEvent`、`focusOutEvent`、`resizeEvent`（`GameCanvas.h:40-47`）。HUD 直接绘制生命、子弹、理智、比分、按键提示、模式与 FPS/帧时间（`GameCanvas.cpp:1297-1538`）。

#### `MainWindow`（`src/ui/MainWindow.h:14-30`）

| 公开接口 | 说明 |
|---|---|
| `explicit MainWindow(QWidget *parent = nullptr)` | 建立菜单页与游戏页；标题 `坦克大战`，初始大小 `1280x800`，最小 `960x620` |
| `bool eventFilter(QObject *watched, QEvent *event) override` | protected；菜单页按 `M` 以当前模式/规则开始 |

菜单默认当前模式 `VsBot`、当前规则 `Classic`（`MainWindow.h:40-41`、`MainWindow.cpp:364`）。菜单/对战页切换、`M` 开始、规则切换、`F10` 返回菜单等见 `MainWindow.cpp:470-550`。

#### `SettingsDialog`（`src/ui/SettingsDialog.h:14-21`）

| 公开接口 | 说明 |
|---|---|
| `explicit SettingsDialog(const GameSettings &current, QWidget *parent = nullptr)` | 固定 `668x402` 对话框（`SettingsDialog.cpp:30-31,121-132`） |
| `GameSettings settings() const` | 从控件回收当前键位、鼠标开火开关、冷却毫秒、生命上限 |

#### `ControlSettings` 与 `GameSettings`（`src/ui/ControlSettings.h:39-58`）

| 字段 | 默认值 |
|---|---|
| `ControlSettings::p1MoveUp` | `Qt::Key_Up` |
| `ControlSettings::p1MoveDown` | `Qt::Key_Down` |
| `ControlSettings::p1RotateLeft` | `Qt::Key_Left` |
| `ControlSettings::p1RotateRight` | `Qt::Key_Right` |
| `ControlSettings::p1Fire` | `Qt::Key_M` |
| `ControlSettings::p1LmbFire` | `true` |
| `ControlSettings::p2MoveUp` | `Qt::Key_W` |
| `ControlSettings::p2MoveDown` | `Qt::Key_S` |
| `ControlSettings::p2RotateLeft` | `Qt::Key_A` |
| `ControlSettings::p2RotateRight` | `Qt::Key_D` |
| `ControlSettings::p2Fire` | `Qt::Key_Q` |
| `GameSettings::controls` | 默认 `ControlSettings` |
| `GameSettings::fireCooldownMs` | `DefaultFireCooldownMs` = `250` |
| `GameSettings::tankMaxHp` | `DefaultTankMaxHp` = `1` |

另有自由函数 `QString keyDisplayName(int key)`（`ControlSettings.h:9-36`），把 `0` 显示为 `无`，方向键显示为箭头，`Qt::Key_Space` 显示为 `空格`，`Qt::Key_Return`/`Qt::Key_Enter` 显示为 `回车`。

### 2.7 其他相关类型

| 类型 | 定义 |
|---|---|
| `GameScreen` | `MainMenu`、`Playing`、`Settings`、`GameOver`（`GameState.h:9-14`） |
| `GameMode` | `Local2P`、`VsBot`（`GameState.h:16-19`） |
| `PlayerId` | `Player1`、`Player2`（`GameState.h:39-42`） |
| `RoundOutcome` | `None`、`Player1Wins`、`Player2Wins`、`Draw`（`GameState.h:44-49`） |
| `PlayerInput` | `player`、`moveX`、`moveY`、`aimRadians`、`fire`（`GameState.h:51-57`） |
| `ExplosionEffect` | `position`、`radius`、`ageSeconds`、`durationSeconds = 0.4`（`GameState.h:59-64`） |
| `TankModifiers` | `moveSpeedMult`、`turnSpeedMult`、`bulletSpeedMult`、`cooldownMult`、`bonusMaxBounces`、`bonusMaxBullets`、`bonusMaxHp`、`doubleShot`（`GameState.h:72-81`） |
| `InputState` / `FrameInput` | 定义保留，但当前没有运行时代码引用（`GameState.h:21-37`） |

`GameCanvas` 的运行循环为：`16ms` `QTimer` 触发 `onFrameTick()`，`QElapsedTimer` 计算原始帧时间，再按 `FixedStepSeconds` 累积步进（`GameCanvas.cpp:346-349,695-718`）；`dt` 用 `MaxFrameDtSeconds` 钳制（`GameCanvas.cpp:703`）。

## 3. 全部单元测试清单

`tests/core_tests.cpp` 使用 `assert`，共 **27** 个 `void test...()` 测试函数；`main()` 在 `1422-1454` 行逐个调用这 27 个函数，全部通过时输出 `TankCoreTests: all tests passed`。`main()` 共调用 **27** 项。

| 序号 | 测试函数（行号） | 断言内容摘要 |
|---:|---|---|
| 1 | `testMazeSeedsAndSpawns`（78） | 种子 `1..20` 均全连通；出生点有限、不同，且圆与墙体保持间隙 |
| 2 | `testFastBulletDoesNotTunnel`（96） | `320px/s` 子弹以 `0.05s` 步长穿过 `8px` 墙时不隧穿，发生反弹并回到墙前 |
| 3 | `testBouncePreservesSpeedAndFlipsAxis`（116） | 垂直/水平墙反弹后速率不变，仅对应速度轴翻转 |
| 4 | `testSelfDamageGraceAndBouncedOwnerHit`（142） | 自己的子弹在 `0.12s` 宽限内不可伤己，超过宽限后可伤己；`GameWorld` 中回弹子弹使 P1 从 2 HP 降到 1 HP |
| 5 | `testMuzzleSpawnAgainstWall`（186） | 炮口贴近墙时生成点有限、在墙前，并与墙保持子弹半径间隙 |
| 6 | `testTankWallCollision`（203） | 坦克与墙重叠、撞墙、从墙内开始三种情况都会被推出，位置有限 |
| 7 | `testWorldBulletExpiryReleasesActiveBullets`（234） | 子弹超时销毁后 `activeBullets` 归零，子弹列表清空 |
| 8 | `testWorldTankMaxHpAndSecondHit`（267） | 2 HP 坦克第一发后存活，第二发后死亡；P1 得分加 1 |
| 9 | `testWorldSimultaneousKillIsDraw`（320） | 双方同时死亡结算为 `Draw`，比分不变 |
| 10 | `testWorldGraceWindowDrawAndWin`（361） | 0.5 秒宽限内被飞行中的敌方子弹击杀则判平、理智不掉、无选卡；无第二杀则在宽限结束后判胜并加分 |
| 11 | `testBotPathAcrossMazeSeeds`（447） | 10 个种子的 A* 路径起点/终点正确，相邻格曼哈顿距离为 1 且可通行 |
| 12 | `testBotAimsMovesAndFiresWhenAligned`（474） | 未对准时转向并前进且不开火；对准后停止转向、前进并开火 |
| 13 | `testBotBlocksFireBehindWallOrOffTarget`（501） | 墙后或背对目标时不发射 |
| 14 | `testWorldVsBotDrivesP2`（545） | 人机模式下人类 P2 输入全零，经过 120 帧机器人仍会移动或转向，坐标有限 |
| 15 | `testTankDeathDropsAlive`（575） | 2 HP 坦克第一发后 `alive` 仍为真，第二发后 `alive` 为假且 HP 归零 |
| 16 | `testFiringIntoWallBackfires`（618） | 炮口压入边界墙时开火：1 HP 坦克自身死亡、不生成子弹、炮口处产生爆炸 |
| 17 | `testFiringInOpenSpaceSpawnsBullet`（653） | 空旷处开火：自身存活、生成 1 发子弹、无爆炸 |
| 18 | `testBotBlocksFireWhenFacingWallInMuzzleRange`（678） | 目标在视线内但炮管已压墙时机器人不开火 |
| 19 | `testBotBankShotAndBulletDodge`（697） | 墙后目标可用 1 次反弹射击；来袭子弹触发侧向躲避；贴墙躲避时不开火 |
| 20 | `testMuzzleCornerSkimDoesNotFalseBackfire`（767） | 炮管擦过墙角不算堵口，不误炸膛、不提前反弹，生成点与炮管端点一致 |
| 21 | `testFlatWallReflectionRegression`（803） | 正面、45 度入射到垂直/水平平面墙时反射轴与速度正确 |
| 22 | `testGenuineWallPenetrationStillBackfires`（842） | 炮管中心线真实穿过墙体时返回交点并触发炸膛，自身掉 1 HP、无子弹 |
| 23 | `testFeastClassicNeutrality`（874） | 经典模式默认理智 100、修正是中性、无选卡；胜利后也不进入选卡 |
| 24 | `testFeastSanityPacing`（911） | 酒诡卡直接扣 `30`/`28` 理智；非平局狂宴回合双方 100 → 85；败者普通卡不扣理智；胜者酒诡卡使 85 → 55 并产生失真值 `(60-55)/60` |
| 25 | `testFeastDraftSchemeB`（971） | 双人模式两阶段选卡、非法卡拒绝、跳过、阶段切换时血量/修正/回合数行为；人机 P1 胜/负两条路径及机器人补卡/50% 酒诡掷骰 |
| 26 | `testFeastLowSanityRecoil`（1165） | 经典模式及理智 ≥ 60 不后座；理智 55 时按 `6 + 10 * distortionLevel` 后移；靠墙后座不越界；炸膛不触发后座 |
| 27 | `testFeastClampingAndDoubleShot`（1271） | 50 轮叠加全部 8 卡后各修正和理智均被钳制；双管占两发弹药、堵口最多扣 1 HP、空射 2 发；扩容弹匣提高在场上限 |

## 4. 真实迭代时间线

以下来自 `git log --format='%h %ad %s' --date=short --reverse`。仓库内所有提交日期均为 `2026-12-21`（提交时区 `-08:00`）。

| 顺序 | 提交 | 阶段/内容 |
|---:|---|---|
| 1 | `fe015e0` | `Initial commit` |
| 2 | `f1969bd` | `Phase 0: add Qt 6.10 smoke-test harness`；Qt 骨架、窗口、固定步进、部署链路 |
| 3 | `029f0b8` | `Phase 1A: add core types and random maze`；纯 C++ 类型、随机迷宫 |
| 4 | `30baf75` | `Phase 1B-1: add Tank and Bullet physics`；坦克与子弹物理 |
| 5 | `909949b` | `Phase 1B-2: add GameConfig struct, GameWorld and core tests`；配置、世界状态、测试目标 |
| 6 | `b48c64a` | `Phase 1C: wire GameCanvas to GameWorld`；本地双人对战渲染接入 |
| 7 | `9339f29` | `Phase 2A: add pure C++ A* BotController`；网格 A* 与人机 |
| 8 | `1c181b9` | `Phase 2B: wire VsBot mode and sanity checks`；人机模式接入与输入符号核查 |
| 9 | `4e051d3` | `Phase 2C: fix default HP, add main menu and settings dialog`；默认生命从 `100` 改为 `1`，主菜单与设置 |
| 10 | `e9272fb` | `Phase 3A: add M menu entry and visual keycap settings`；菜单 `M` 入口、键帽设置 |
| 11 | `9a5c0f2` | `Phase 3B: pure Chinese large UI and clickable overlay cards`；纯中文界面、可点击暂停/结算/选卡层 |
| 12 | `4c8688c` | `chore: ignore dist directory`；忽略发布目录 |
| 13 | `5989f16` | `Step 4-fix: add muzzle-blocked backfire and bot safe range`；炮口穿墙「炸膛」与机器人安全射击距离 |
| 14 | `6ea5007` | `Step 4A-1: add Feast mode core (cards, sanity, draft state)`；8 张卡、理智、修正、选卡状态 |
| 15 | `469a190` | `Step 4A-2: add Feast mode UI, sanity HUD, and draft overlay`；狂宴 UI、理智 HUD、选卡层 |
| 16 | `85b061f` | `Step 4B: use circle-vs-AABB corner collision and segment backfire check`；墙角圆与 AABB 碰撞、段检测堵口 |
| 17 | `ca269ac` | `Step 4C-1: Feast Scheme B, natural sanity drain, and low-sanity recoil`；败者追赶/胜者酒诡两阶段、非平局每回合掉 15、低理智后座 |
| 18 | `709ed73` | `Step 4C-2a: extend post-kill settlement grace window to 0.5s`；击杀后的 0.5 秒同归于尽判平窗口 |
| 19 | `b71d247` | `Step 4C-2b: add geometric 1-bounce aim and 0.45s bullet dodge`；1 次反弹射线瞄准与 0.45 秒躲弹 |
| 20 | `b6ac2a4` | `Phase 5: pure code-drawn indie visual and UI overhaul`；纯代码绘制美术与界面大改 |

### 4.1 关键修复与机制链

- **默认生命值修复**：`4e051d3` 将 `DefaultTankMaxHp` 从 `100` 改为 `1`（`DEV_LOG.md:243`；当前 `GameConfig.h:14`）。
- **炮口穿墙「炸膛」**：`5989f16` 引入 `Bullet::isMuzzleBlocked()`，`tryFire()` 在堵口时生成炮口爆炸、自身掉 1 HP、不生成子弹；双管只检查中心炮管，一次扳机最多受 1 点自伤（`GameWorld.cpp:194-210`；`Bullet.cpp:133-160`）。
- **墙角斜射误判修复**：`85b061f` 用未扩张墙体的线段检测和真实圆与 AABB 碰撞替换扩张方形 AABB 点检测，炮管擦角不再误炸膛，子弹擦角不反向反弹（`Bullet.cpp:10-108,133-208`）。
- **狂宴追分方案 B**：`ca269ac` 将旧的「3 选 1 含酒诡」改为「败者先选普通追赶卡 → 胜者再选酒诡加码」，非平局双方各掉 15 理智，低理智开火触发后座（`GameState.h:94-105`、`GameWorld.cpp:397-498,255-269`）。
- **0.5 秒同归于尽窗口**：`709ed73` 把结算延迟从 `0.35` 秒提高到 `0.5` 秒；一方先死后子弹仍继续飞行，窗口内双方均死判 `Draw`，否则到期锁胜负（`GameWorld.cpp:11,350-427`）。
- **人机升级**：`b71d247` 增加 36 方向 1 次反弹扫描（每 `0.12s` 刷新，直接视线优先）与 0.45 秒来袭子弹规避（`BotController.cpp:23-32,268-322,346-409,507-529`；见 `DEV_LOG.md:490-493`）。
- **Phase 5 视觉与界面**：`b6ac2a4` 仅在 `src/render/`、`src/ui/` 与 `DEV_LOG.md` 产生变更；代码事实包括 2.5D 墙体、坦克三套车体（玩家 1/人机/玩家 2）、经典/狂宴双主题、法阵与爆炸/焦痕/后座/震动渲染、8 张卡的本地化卡面（`GameCanvas.cpp:112-141,1006-1120,1128-1254`；`MainWindow.cpp:159`；`SettingsDialog.cpp`），并以设备像素比缓存迷宫（`GameCanvas.cpp:980-1015`）。

## 5. 口径一致性与废案体检

### 5.1 当前可直接误导的陈旧口径

| 严重度 | 位置 | 文档或界面写法 | 代码实际 | 说明 |
|---|---|---|---|---|
| 高 | `DEV_LOG.md:389-390` | `WineFrenzy` 扣理智 `-22`，`AbyssArmor` 扣理智 `-20` | `GameState.h:133,138` 为 `-30`、`-28`；界面 `GameCanvas.cpp:135,138` 也是 `-30`、`-28` | 当前的「UI copy ↔ applyCard」映射表仍保留旧数值；应改为 `-30`/`-28` 或明确标为历史值 |
| 中 | `DEV_LOG.md:510` | Phase 5 日期 `2026-12-14` | 当前全部提交日期为 `2026-12-21`；`b6ac2a4` 提交时间为 `2026-12-21 10:44:21 -0800` | 与仓库时间线不一致 |
| 中 | `DEV_LOG.md:510` | Phase 5「仅调整 render 和 ui」 | `b6ac2a4` 实际改动 5 个文件，还包含 `DEV_LOG.md`（`git show --stat b6ac2a4`） | 应改为「render、ui 与 DEV_LOG」或「游戏源码仅 render/ui」 |
| 中 | `src/ui/MainWindow.cpp:503` | 菜单副标题「每局掉理智 · 败者追赶 · 胜者酒诡加码」 | `GameWorld.cpp:397-400` 只有 `Feast && roundOutcome_ != Draw` 才各掉 15 理智；平局不掉 | 「每局」应理解为「每个非平局回合」，文案略宽 |
| 低 | `src/render/GameCanvas.cpp:432` | 选卡提示「理智低于 60 时开火触发后座位移」 | `GameWorld.cpp:252-269` 仅在成功生成子弹后触发；炸膛不后座；双管距离另有 `1.25` 倍且上限 `20` | 属于简化提示，不是严格规则说明 |
| 低 | `src/render/GameCanvas.cpp:417,964` | 注释称「3-pick-1 draft overlay」/「pending 3-pick-1 draft」 | `generatePactDraftChoices()` 只给 2 张卡（`GameWorld.cpp:530-535`）；第二阶段是 2 选 1/跳过 | 注释沿用旧版概念，第二阶段不是 3 选 1 |
| 高（相关文档） | `README.md:5-8` | 「Current status: Phase 0 — smoke-test harness only」「Maze, tanks, bullets, ricochet, collision, and AI gameplay are intentionally not implemented yet」 | 当前已有完整 `GameWorld`、物理、A* 人机、狂宴模式与 UI | README 严重过期，不应作为现状依据 |
| 中（相关文档） | `README.md:53-65,71-74` | 仍写「Phase 0 controls」、`src/core/` 仅类型、`src/ai/` 为后续 A* 占位 | 当前输入/界面为中文菜单与 `ControlSettings`；A* 在 `src/core/BotController.*`；`src/ai/` 无源码 | README 的目录和操作说明同样过期 |
| 低（相关文档） | `AGENTS.md:12-17` | 把 Phase 3 定义为「Optional Extensions: LLM API integration, Cthulhu content, roguelite items」 | 实际 `Phase 3A/3B` 是菜单快捷键、中文 UI、可点击遮罩；LLM 未实现 | 作为后续计划文档可以保留，但与实际提交编号不一致 |

### 5.2 历史旧值（已被后续记录明确覆盖）

这些条目位于较早阶段记录中，属于时间线快照而非当前值；引用现状时应以最新代码和后续条目为准。

| 位置 | 旧写法 | 当前事实/覆盖位置 |
|---|---|---|
| `DEV_LOG.md:34` | `tankMaxHp=100` | `GameConfig.h:14` 当前为 `1`；`DEV_LOG.md:243` 明确记录 Phase 2C 改为 1 |
| `DEV_LOG.md:132` | `0.35 s round-end delay` | `GameWorld.cpp:11` 当前为 `0.5`；`DEV_LOG.md:471` 记录改为 0.5 |
| `DEV_LOG.md:357` | 旧选卡逻辑「3 distinct draft choices (≥1 cursed)」「 VsBot drafts for P1」 | `GameWorld.cpp:397-498` 已为败者普通卡 → 胜者酒诡卡的两阶段方案；`DEV_LOG.md:442-452` 记录替换 |
| `DEV_LOG.md:358` | 旧测试名 `testFeastDraftFlow` 等 | 当前测试为 `testFeastSanityPacing`、`testFeastDraftSchemeB`、`testFeastLowSanityRecoil`（`tests/core_tests.cpp:911,971,1165`） |
| `DEV_LOG.md:276,305` | 设置对话框 `760x560`、`840x660` | `SettingsDialog.cpp:30-31` 当前固定 `668x402` |
| `DEV_LOG.md:75,158,167,217,248,259,314` 等 | 多个历史窗口标题，如 `Tank Battle - Qt C++ (Phase 1 Local 2P)` | 当前 `MainWindow.cpp:311` 固定为 `坦克大战`；`DEV_LOG.md:304` 之后中文标题生效 |

### 5.3 已声明但当前无运行时引用的残留

以下符号只在核心头文件中定义，仓库内没有其他引用（不在 `src/render/`、`src/ui/`、`src/core/*.cpp` 或测试中使用）；属于 Phase 0 的旧接口残留，不是当前 UI 的实际配置来源。

| 符号 | 定义位置 | 现状 |
|---|---|---|
| `TurretRotationSpeedDegPerSecond` | `GameConfig.h:10` | 无引用；当前转向速率用 `TankTurnRate` |
| `GameKey`、`PlayerBindings`、`DefaultP1Bindings`、`DefaultP2Bindings` | `GameConfig.h:16-57` | 无引用；当前使用 `ControlSettings`（`src/ui/ControlSettings.h:39-52`） |
| `GameScreen`、`InputState`、`FrameInput` | `GameState.h:9-37` | 无引用；当前页面切换由 `QStackedWidget` 与 `MainWindow` 管理，输入由 `heldKeys_`/`mouseLeftDown_` 管理 |
| `PlayerInput::aimRadians` | `GameState.h:55` | 无引用；瞄准由坦克 `angle` 与按键控制 |
| `PlayerInput::player` | `GameState.h:52` | 仅 `GameCanvas.cpp:723` 赋值，核心逻辑未读取 |

### 5.4 常见设想中确认「未实现」的功能

| 设想功能 | 仓库证据 | 结论 |
|---|---|---|
| MLP/神经网络 | `BotController.cpp` 只包含标准算法/容器头；实现是 A*、射线与几何判定（`BotController.cpp:10-32`、`BotController.h:15-29`），无权重、层、激活函数或训练代码 | **未实现** |
| MCTS/树搜索 | `findPath()` 为 4 邻域 A*（`BotController.cpp` 的 `priority_queue`/`OpenNode`）；`computeInput()` 为 36 方向 1 次反弹扫描，无搜索树或蒙特卡洛模拟 | **未实现** |
| LLM API | `CMakeLists.txt` 仅链接 `Widgets`，`Network` 仅注释（`CMakeLists.txt:24-25,57`）；仓库无可用的网络客户端/API 密钥加载代码 | **未实现** |
| Web/WASM | `CMakeLists.txt:43-67` 构建 Qt Widgets 原生可执行文件，Windows 设置 `WIN32_EXECUTABLE TRUE`；无 Emscripten、WebAssembly 或浏览器目标 | **未实现** |
| 网络多人 | `GameMode` 只有 `Local2P`、`VsBot`（`GameState.h:16-19`）；无 `QTcpSocket`/`QUdpSocket`/`QWebSocket` 等代码 | **未实现** |
| 音频 | `src/` 无 `QMedia*`、`QSound*`、`QAudio*`；跟踪的 `assets/` 只有 `.gitkeep`；无音效/音乐资源或播放逻辑 | **未实现** |
| 存档/回放 | `src/` 无 `QFile`、`QSettings`、`QJson*`、序列化或回放状态；`settings_` 只在 `MainWindow` 内存中保存，程序退出即丢 | **未实现** |
| 炮口堵口的红色预警 | `Bullet::isMuzzleBlocked()` 的调用点只有 `GameWorld.cpp:195,218` 与 `BotController.cpp:196`；渲染层没有堵口检测或红色预警绘制，只有实际炸膛后的爆炸 | **未实现** |
| 已装备卡图标栏 | HUD 只绘制生命、子弹、理智、比分、按键提示和模式徽章；`playerModifiers()` 在渲染层仅用于计算子弹槽位上界（`GameCanvas.cpp:1325-1326`），不显示卡名/图标列表 | **未实现** |
| 对局胜利上限 | `GameWorld.cpp:390-394` 只累加比分，无目标分数、最大局数或匹配胜利状态；`scores_` 仅是 `std::array<int, 2>` 累计值 | **未实现** |
| 视野缩小圈 | 无视野/迷雾/缩圈逻辑；`drawSanityEdgeTint()` 只在狂宴低理智时绘制视觉边缘染色（`GameCanvas.cpp:1256-1295`），不改变可见范围 | **未实现** |
| 转向按键反转 | `ControlSettings` 只有键位、P1 鼠标开火开关；`Tank.cpp:75-79` 直接 `angle += turnInput * cfg.tankTurnRate * turnMult * step`，无反转开关 | **未实现** |

## 6. 待实测项占位清单

以下项目无法仅从静态源码证明，统一保留为占位；除特别说明外均未在本仓库留下可核验的实测记录。

| 待实测项 | 代码中可核验的部分 | 状态 |
|---|---|---|
| 正常对局 FPS / 帧时间 | `GameCanvas` 用 `QElapsedTimer` 计算 `fps_` 和 `frameTimeMs_` 并在 HUD 显示（`GameCanvas.cpp:697-701,1532-1537`），但没有采样数据 | **待实测** |
| 内存 / CPU 占用 | 无性能测量、基准或记录 | **待实测** |
| 125% / 150% Windows 缩放下 UI 是否切边、截图结果 | `DEV_LOG.md:511-512` 声称曾在隐藏窗口下复查；仓库没有截图产物，当前静态代码只能证明使用了 `devicePixelRatioF()` 缓存迷宫和固定尺寸文本 | **待实测/待复核** |
| 试玩反馈统计（手感、平衡性、人机反弹/躲弹等） | 无试玩问卷、日志或统计数据 | **待实测** |
| 团队成员 A/B/C 分工 | 跟踪文件中无分工记录 | **待实测/待确认（仓库无依据）** |
| 长时间对局稳定性、帧率是否持续流畅 | `DEV_LOG.md:512` 明确写着「未测长时间对局性能」 | **待实测** |
