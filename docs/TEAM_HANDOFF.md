# TankBattleQt 课程报告与答辩交接稿

对应 `b6ac2a4` 后的三项修复。[仓库事实表](REPO_FACT_SHEET.md) 保留修复前数据。报告里将“源码已实现”“测试有断言”“本机实测通过”分开写。需要解释原理时查 [个人导读](HOW_IT_WORKS.md)。

## 一、1 分钟事实红线卡

### 可以直接写

- **产品**　C++17、Qt Widgets 桌面坦克对战。`GameMode` 选 `VsBot` 人机或 `Local2P` 同机双人，`RuleSet` 选 `Classic` 经典或 `Feast` 狂宴。这是两个独立维度。
- **规模**　按含空行和注释的物理行计，`src/core` 13 文件 2601 行，`src/render` 2 文件 1651 行，`src/ui` 5 文件 1067 行，`tests/core_tests.cpp` 1462 行，合计 21 文件 **6781 行**。这个数字不含 `src/main.cpp` 的 17 行及 CMake。仅统计 src 下 C++ 源码和头文件，含入口为 5336 行。`TankCoreTests` 的 main 调用 **27 个测试函数**，本次全部通过。
- **时钟与地图**　16 ms 唤醒，模拟步长 1/60 s，单次计入最多 0.05 s。11×7 格，每格 96 px，墙厚 8 px。DFS 先连通，再按全部 136 条内部邻接边的 20% 取整，多开 27 面墙。
- **默认对战**　`tankRadius=16`、`bulletRadius=4`，炮管 24 px。车速 160、弹速 320 px/s。初始 1 HP、冷却 250 ms、每人同时 5 发、寿命 8 s、反弹上限 10、自伤保护 0.12 s。有空余名额且冷却结束时，炮管触墙开火会炸膛。首次死亡后有 **0.5 s** 结算窗口，双死平局，胜方加 1。
- **人机**　A* 四邻格寻路，卡住倒车转向。默认安全检查到 **44 px**。36 个角度粗搜一次反弹，再局部细搜。有效瞄准解按 **0.12 s** 间隔刷新，无解可能下一步重搜。**0.45 s** 直线来弹预测，转向和进退避让。这里的 0.12 s 与自伤保护是两个独立参数。
- **狂宴方案 B**　双方 100 理智起步。分胜负双方各 **−15**，平局不扣、不选。败者从 6 张普通牌随机给出的 3 张中选 1，胜者可签 `WineFrenzy` **额外 −30** 或 `AbyssArmor` **额外 −28**，两阶段均可跳过。低于 60 提升移速和弹速并产生开火后退，低于 30 进一步缩短冷却。人机只显示玩家自己的选择。
- **显示与设置**　QPainter 绘制，QPixmap 缓存迷宫，坦克实时画。弹尾、炮管回缩、爆炸、渐隐焦痕、微震、理智边缘暗色。支持两人动作键去重、P1 左键开关、冷却 50–2000 ms、基础 HP 1–10。

### 严禁写成已有功能

请直接删除草稿中宣称下列功能已完成的句子，图注、流程图和讲稿也一起检查。

| 删除的说法 | 真实边界 |
|---|---|
| MLP、神经网络训练、MCTS、调用 LLM API 决策 | `BotController` 使用寻路和几何规则。开发时使用 AI 工具与游戏运行时 AI 分开讲。 |
| Web/WASM、浏览器版本、联网多人、服务器同步 | CMake 目标为桌面程序、核心库和测试。同机双人共用键盘。 |
| 音效或配乐系统、存档读档、录像回放 | 当前无这些功能。跨小局保留数值只在当前比赛内。 |
| 炮口被挡时红色预警、已装备卡牌图标栏 | 有炸膛判定和选牌面板，没有这两种常驻提示。 |
| BO5、五局三胜、达到某分自动结束 | 仅累计小局比分。 |
| 缩视野圈、反转方向键 | 理智影响数值、后退和边缘着色。 |
| 坦克精灵缓存、全程稳定 60 FPS、必躲或必命中 | 只确认静态迷宫缓存、固定模拟步长和决策逻辑。 |

### 必须留出的空位

| 项目 | 填写方式 |
|---|---|
| 普通战斗 FPS / 帧时间 | 待实测。记录机器、构建类型、分辨率、DPR、模式、时长、平均 FPS 和帧时间分位数。HUD 是定时器间隔及其倒数，选牌截图约 37 FPS 不能代替战斗基准。 |
| 内存 / CPU | 待实测。注明进程工作集峰值、CPU 平均值、采样时段和工具。 |
| 缩放 | 125% 待实测，150% 待实测。逐项记录键帽、抽卡、HUD、跨屏清晰度。 |
| 试玩反馈 | 待实测。人数____，局数____，常见误操作____，原话____，建议____。 |
| 人员与 AI 辅助 | 待组长填写。姓名____，实际任务____，提交或文档证据____，工具用途____，人工复核____。 |

## 二、可直接贴入报告的两张图

### 图 1　依赖方向与职责

箭头表示创建、持有或调用。`GameCanvas` 同时承担输入转换和绘制。图中省略 Qt 基类。

```mermaid
flowchart TD
    Entry["main.cpp · main"] --> MW
    subgraph ui["src/ui"]
        MW["MainWindow"] --> SD["SettingsDialog"]
        SD --> GS["GameSettings"]
        GS --> CS["ControlSettings"]
    end
    subgraph render["src/render"]
        GC["GameCanvas"] --> Cache["QPixmap · mazeCache_"]
        GC --> Paint["QPainter"]
    end
    subgraph core["src/core · TankCore"]
        GW["GameWorld"] --> M["Maze"]
        GW --> T["Tank"]
        GW --> B["Bullet"]
        GW --> Bot["BotController"]
        Bot --> M
        Bot --> PI["PlayerInput"]
        GW --> Mods["TankModifiers"]
        GW --> Rules["RuleSet / DraftStage / CardId"]
        GW --> Config["GameConfig"]
    end
    MW -->|创建| GC
    MW --> GS
    GC --> CS
    GC --> PI
    GC --> GW
    Tests["TankCoreTests"] --> GW
```

### 图 2　一次物理步与跨回合选择

上半段每个固定步可执行一次。下半段跨越多次计时和用户输入，锁定后等待回车或空格，绝不能提前重置地图。

```mermaid
flowchart TD
    A["GameCanvas::onFrameTick"] --> B{"画布隐藏、暂停、选牌或结果已锁定？"}
    B -->|是| Z["清累积时间，更新界面"]
    B -->|否| C["累积时间，单次最多 0.05 s"]
    C --> D{"够 1/60 s？"}
    D -->|否| U["update 请求 paintEvent"]
    Z --> U
    D -->|是| E["stepSimulation → GameWorld::step"]
    E --> F["updateExplosions · VsBot 存活 P2 用 computeInput"]
    F --> G["applyMovement → resolveTankOverlap"]
    G --> H["tryFire 两方 → updateBullets → updateRoundEnd"]
    H --> I{"有坦克死亡？"}
    I -->|否| Back["返回画布，累积时间扣一步"] --> D
    I -->|是| J["首次启动 0.5 s 窗口，当步起扣 dt"]
    J --> K{"到期？"}
    K -->|否| Back
    K -->|是| L["lockRoundOutcome"]
    L --> Q{"双死？"}
    Q -->|是| Draw["Draw · 不加分"] --> Wait["等待 advanceAfterRound"]
    Q -->|否| P["胜方加 1"] --> R{"RuleSet::Feast？"}
    R -->|否| Wait
    Wait --> Reset["resetRound"]
    R -->|是| S["双方理智各减 15"] --> Mode{"GameMode 与胜方"}
    Mode -->|Local2P 或 VsBot 玩家输| N["LoserNormal · generateNormalDraftChoices"]
    Mode -->|VsBot 玩家赢| Auto["autoPickBotNormalCard"]
    Auto --> W["WinnerPact · generatePactDraftChoices"]
    N --> Show["advanceAfterRound → showDraftOverlay"]
    W --> Show
    Show --> Pick["有效 selectDraftCard 或 skipDraft → advanceDraft"]
    Pick --> Stage{"刚结束 LoserNormal？"}
    Stage -->|否| Clear["clearDraft"]
    Stage -->|是| Local{"Local2P？"}
    Local -->|是| Next["WinnerPact · 原地刷新 showDraftOverlay"]
    Next --> Pick
    Local -->|否| Roll["机器人按 nextRandom 选择签约或跳过"]
    Roll --> Clear
    Clear --> Reset
    Reset --> A
```

锁定结果的那一步返回后也会扣除步长，剩余循环由 stepSimulation 的入口检查拦截，下一次回调清空余量。图中按正常操作推进，省略 R、F10 等快捷中断。`lockRoundOutcome` 已生成待选状态，`advanceAfterRound` 只负责决定是否显示它。机器人签约判断用 `nextRandom() % 2u == 0u`，不能据此声称实测签约率正好 50%。

## 三、报告章节怎么落笔

| 章节 | 可写事实与证据 | 建议图或数据 |
|---|---|---|
| 需求与目标 | 同机对战或人机，独立选择经典、狂宴。`MainWindow::startGame` | Menu Classic 与 Menu Feast 同尺寸并排，标出规则入口 |
| 总体架构 | `CMakeLists.txt` 中 `TankBattleQt` 链接 Widgets、TankCore，`TankCoreTests` 只链接 TankCore | 图 1，标出输入和状态流向 |
| 核心算法 | `Maze::generate`、`Bullet::step`、`BotController::computeInput`、`GameWorld::lockRoundOutcome` | Classic Arena 标注弹道、墙角最近点。Feast Arena 标注理智与比分。图 2 配 Draft Card 两阶段截图 |
| 功能测试 | 下表分开记录断言覆盖和手动观测 | Settings 改键前后，测试真实输出及环境 |
| 迭代与代表性 Bug 修复 | `5989f16` 炸膛、`85b061f` 墙角、`709ed73` 结算窗口从 0.35 s 调至 0.5 s。`ca269ac` 方案 B、`b71d247` 反弹与躲弹属于功能迭代 | 画原墙、炮管段、半径 4 的圆，配擦角和真穿墙两条断言。没有旧版截图就注明示意图 |
| AI 辅助开发与分工说明 | 组长按实际贡献填生成、采纳、修改、验证环节 | 姓名与可核查产物表，勿从文件行数推算贡献 |
| 局限与展望 | 一次反弹、直线短期预测、卡顿时模拟时间损失、快捷键冲突 | 失败场景与待测表，展望单列 |

### 功能测试记录表

自动项均来自 `tests/core_tests.cpp`，同一行合并同类函数。2026-12-21 在 Windows、MinGW 13.1.0 下运行 TankCoreTests，退出码 0，输出 `TankCoreTests: all tests passed`。Qt 6.10.0 离屏检查另确认战斗失焦暂停、隐藏不推进、选牌和跳过换局清除旧特效。即使看到文件末尾的成功输出字符串，也不能当作运行记录。

| 类型 | 函数或人工操作 | 检查目标 | 结果 |
|---|---|---|---|
| 核心 | `testMazeSeedsAndSpawns`、`testBotPathAcrossMazeSeeds` | 多种子连通、出生间距、机器人路径 | 通过 |
| 核心 | `testFastBulletDoesNotTunnel`、`testBouncePreservesSpeedAndFlipsAxis`、`testFlatWallReflectionRegression` | 给定高速弹不穿墙，平墙反射保速、法向翻转 | 通过 |
| 核心 | `testSelfDamageGraceAndBouncedOwnerHit`、`testWorldBulletExpiryReleasesActiveBullets` | 自伤保护与回弹自伤、过期释放名额 | 通过 |
| 核心 | `testMuzzleSpawnAgainstWall`、`testTankWallCollision` | 出弹点、车体与墙的关系 | 通过 |
| 核心 | `testFiringIntoWallBackfires`、`testFiringInOpenSpaceSpawnsBullet` | 满额贴墙不扣血，恢复名额后堵管扣血，空旷处正常生成 | 通过 |
| 核心 | `testMuzzleCornerSkimDoesNotFalseBackfire`、`testGenuineWallPenetrationStillBackfires` | 指定擦角不过判，真穿墙仍炸膛 | 通过 |
| 核心 | `testWorldTankMaxHpAndSecondHit`、`testTankDeathDropsAlive` | 多 HP 二次命中及死亡标记 | 通过 |
| 核心 | `testWorldSimultaneousKillIsDraw`、`testWorldGraceWindowDrawAndWin` | 同步双死、窗口内双死与单方获胜 | 通过 |
| 核心 | `testBotAimsMovesAndFiresWhenAligned`、`testBotBlocksFireBehindWallOrOffTarget`、`testBotBlocksFireWhenFacingWallInMuzzleRange` | 对准与禁射场景的输入决策 | 通过 |
| 核心 | `testBotBankShotAndBulletDodge`、`testWorldVsBotDrivesP2` | 检查反弹开火意图、规避输入和 P2 接管，不证明命中或躲开 | 通过 |
| 核心 | `testFeastClassicNeutrality`、`testFeastSanityPacing` | 经典不受狂宴影响，理智节奏 | 通过 |
| 核心 | `testFeastDraftSchemeB` | 两阶段顺序和人机分支，机器人胜后理智允许 85、55、57 | 通过 |
| 核心 | `testFeastLowSanityRecoil`、`testFeastClampingAndDoubleShot` | 低理智后退、叠加上限、扩容后双发不超容量 | 通过 |
| 人工 | 菜单 M、战场 M、按住方向后切窗再返回、Esc、F10 | 失焦自动暂停，返回按 Esc 继续，验证松键与回菜单 | 待实测 |
| 人工 | Settings 两人绑同键，再试 R，确认设置前记录比分 | 原绑定清空，记录全局键冲突及重开影响 | 待实测 |
| 人工 | 狂宴双人结算按回车、普通牌按 1、契约按 3 再跳过 | 原地换阶段，第三键无效，新局查理智和旧焦痕 | 待实测 |
| 人工 | 125% 和 150% 缩放，普通战斗与选牌分别采样 | 裁切、帧时间、CPU、内存，按上表填 | 待实测 |

## 四、答辩 PPT 建议 11 页

| 页与标题 | 唯一核心信息 | 放什么图或数据 | 这一页别说什么 |
|---|---|---|---|
| 1　坦克对战 | 利用迷宫反弹击败对手 | Classic Arena 全景 | 别称为联网竞技。 |
| 2　怎么玩 | 对手类型和规则可以分别选 | Menu Classic / Menu Feast | 别把狂宴说成第三位玩家。 |
| 3　架构 | 核心可独立验证 | 图 1 和三个构建目标 | 别把按钮逻辑放进核心。 |
| 4　一帧发生什么 | 计时、模拟、绘制解耦 | 图 2 上半段，16 ms 与 1/60 s | 别承诺恒定帧率。 |
| 5　随机迷宫 | 先连通再开环 | 77 格、76 条树边、额外 27 条边 | 别说随机删剩余墙的 20%。 |
| 6　墙角与炸膛 | 炮管与圆弹用不同几何判定 | 角点 (3,3) 对半径 4 的示意图 | 别保证高速永不漏碰。 |
| 7　人机怎样决策 | 寻路、一次反弹、短时避让 | 36 方向、44 px、0.45 s | 别说有训练模型或必命中。 |
| 8　半秒与狂宴 | 锁定胜负后再决定谁选牌 | 图 2 下半段、Feast Arena、Draft Card | 别说平局也扣理智。 |
| 9　画面与操作 | 静态图复用，输入可配置 | Settings、战场局部、DPR 示意 | 别写坦克贴图也做了缓存。 |
| 10　验证与修复 | 用边界样例约束改动 | 27 个函数、两条墙角回归、真实测试记录 | 别把函数数量当通过率。 |
| 11　分工与局限 | 展示人工核验和未验证项 | 分工表、试玩记录或待测项 | 别编贡献比例和性能收益。 |

### 现场演示约 2 分 40 秒

1. **0:00–0:20**　展示两种菜单和设置，指出 P1 方向键与 M、P2 的 WASD 与 Q。保持默认 1 HP，回菜单。
2. **0:20–0:55**　经典人机，开阔处射击，指一次反弹和 P2 自主移动。Esc 暂停讲解，再恢复，F10 返回。
3. **0:55–1:35**　狂宴选本地双人，让一辆车贴墙正对墙开火，利用炸膛制造可控的单方死亡。等结算，指出双方理智从 100 到 85。
4. **1:35–2:10**　按回车，败方按 1，指出同一面板切给赢家。赢家选 `WineFrenzy`，新局核对 55 理智，向空处开火观察后退。
5. **2:10–2:40**　回到第 10 页，解释擦角样例与真正穿墙的区别。若现场没有复现预期局面，展示预先准备的实机截图，标明截图来源，不声称现场已成功。
