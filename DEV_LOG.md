# DEV_LOG — TankBattleQt

## Phase 0 — Isolated Qt 6.10.0 + MinGW 13.1.0 Smoke-Test Harness

- **Date:** 2026-12-21 (America/Los_Angeles)
- **Status:** Build, Qt runtime deployment, launch, and visual smoke inspection verified.
- **Scope:** Smoke-test skeleton only. No maze, tanks, bullets, ricochet, collision, A*, or LLM logic implemented.

### Verified toolchain

- Qt: `D:\Qt\6.10.0\mingw_64` — **Qt 6.10.0 MinGW 64-bit**, `windeployqt6` 6.10.0
- Compiler: `D:\Qt\Tools\mingw1310_64\bin\gcc.exe` / `g++.exe` — **MinGW GCC 13.1.0** (`x86_64-posix-seh-rev1`)
- CMake: `D:\Qt\Tools\CMake_64\bin\cmake.exe` — **3.30.5**
- Generator: **Ninja 1.12.1** (`D:\Qt\Tools\Ninja\ninja.exe`)
- Build type: **Release**
- `D:\Qt\Tools\mingw1310_64\bin` and `D:\Qt\6.10.0\mingw_64\bin` were prepended to `PATH` for configure/build/deploy (never the system `g++ 4.9.2`, `mingw32-make 3.82.90`, or CMake 4.2.0-rc3).
- Build directory: `D:\Projects\TankBattleQt\build` only; no writes to `C:`.

### Architecture decisions

- `src/core/` contains pure C++17 constants and state/input types only (`GameConfig.h`, `GameState.h`); it includes no Qt headers.
- `src/render/GameCanvas.*` owns Qt Widgets rendering, QPainter drawing, timers, and Qt event-to-core input mapping.
- `src/ui/MainWindow.*` owns the top-level `QMainWindow`, exact window title, initial 1280x800 size, and hosts `GameCanvas`.
- `src/main.cpp` only starts `QApplication` and shows `MainWindow`.
- `QElapsedTimer` + 16 ms `QTimer` drive a fixed simulation step (`1/60 s`) using an accumulator; frame `dt` is clamped to `0.05 s`.
- `CMakeLists.txt` detects Qt6 Widgets first and falls back to Qt5 Widgets; Qt path is supplied by `CMAKE_PREFIX_PATH`, not hardcoded in CMake. `Qt6::Network` is left commented for a later phase.

### Files created

- `.gitignore` — ignores `build/`, `build-*/`, IDE files, binaries, Qt generated files, `*_local.bat`, and `config/api_secrets.json`; `.dsh/` and `AGENTS.md` remain trackable.
- `CMakeLists.txt` — C++17, AUTOMOC/AUTORCC/AUTOUIC, Qt6/Qt5 fallback, per-compiler UTF-8 flags, Windows GUI executable.
- `README.md` — build, deployment, run, and Phase 0 controls guide.
- `src/main.cpp`
- `src/core/GameConfig.h` — 1280x800, fixed step `1.0/60.0`, max `dt` `0.05 s`, P1/P2 default bindings, `fireCooldownMs=250`, `tankMaxHp=100`.
- `src/core/GameState.h` — `GameScreen` enum (`MainMenu`, `Playing`, `Settings`, `GameOver`) and minimal `InputState` / `FrameInput`.
- `src/ui/MainWindow.h`, `src/ui/MainWindow.cpp`
- `src/render/GameCanvas.h`, `src/render/GameCanvas.cpp`
- `src/ai/.gitkeep`, `assets/.gitkeep`, `config/.gitkeep`
- `run_local.bat` — local ignored launcher; not tracked.

### Verified commands and outputs

Configure:

```powershell
$env:PATH = "D:\Qt\Tools\mingw1310_64\bin;D:\Qt\6.10.0\mingw_64\bin;$env:PATH"
& "D:\Qt\Tools\CMake_64\bin\cmake.exe" -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH=D:/Qt/6.10.0/mingw_64 `
  -DCMAKE_C_COMPILER=D:/Qt/Tools/mingw1310_64/bin/gcc.exe `
  -DCMAKE_CXX_COMPILER=D:/Qt/Tools/mingw1310_64/bin/g++.exe `
  -DCMAKE_MAKE_PROGRAM=D:/Qt/Tools/Ninja/ninja.exe
```

- Exit code `0`; compiler identification GNU 13.1.0; CMake reported `TankBattleQt: using Qt6 Widgets (6.10.0)`; generated `D:/Projects/TankBattleQt/build`.

Build:

```powershell
& "D:\Qt\Tools\CMake_64\bin\cmake.exe" --build build
```

- Exit code `0`; 6 Ninja steps; produced `build/TankBattleQt.exe` (146,273 bytes).

Deploy:

```powershell
& "D:\Qt\6.10.0\mingw_64\bin\windeployqt6.exe" --release "build\TankBattleQt.exe"
```

- Exit code `0`; deployed `Qt6Core.dll`, `Qt6Gui.dll`, `Qt6Widgets.dll`, `platforms\qwindows.dll`, and the MinGW runtime DLLs `libgcc_s_seh-1.dll`, `libstdc++-6.dll`, `libwinpthread-1.dll` next to the executable (plus Qt plugins/styles/translations). All required files were present; no manual DLL copy was needed.

Runtime smoke check:

- Launched `build/TankBattleQt.exe` with the MinGW/Qt PATH, waited 3 seconds, then closed it gracefully.
- Observed process alive and `Responding = True`; `MainWindowTitle = "Tank Battle - Qt C++ (Phase 0 Smoke Test)"`; graceful exit code `0`.
- A DPI-aware window capture confirmed the full client area (1920x1200 physical = 1280x800 logical at 150% Windows scaling), mixed Chinese/English banner with readable UTF-8 glyphs, FPS/frame-time box at top right, vector tank placeholder, and the full P1/P2 input HUD. Captures are in ignored `build/` files only.

### Issues encountered and resolved

- Initial window capture helper was not DPI-aware and returned a cropped 1295x837 physical image of a 150%-scaled window. Fix: call `SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2)` before `GetWindowRect`/`PrintWindow`; the app itself was not changed. Re-capture showed the complete 1280x800 logical UI.
- No compiler, linker, or deployment errors occurred.

### Tests and known gaps

- Verified: CMake configure, Ninja build, windeployqt deployment, required runtime DLL presence, GUI launch/window title/responsiveness, graceful close, static visual inspection.
- Not automated/verified by synthetic input: rotation via held Left/Right or A/D, LMB/M/Q/W/S/A/D pills, cursor coordinates, pause overlay toggling, focus recovery after clicking. These are listed as the manual checklist in the Phase 0 handoff.
- No gameplay logic exists yet by design.

### Phase 1 entry criteria

1. User manually checks launch, keyboard rotation, mouse LMB tracking/focus, P1/P2 HUD pills, and Esc pause/resume.
2. User reviews `git status`, then stages/commits/pushes explicitly (including `.dsh/` and `AGENTS.md`).
3. Phase 1 starts only with the scoped core battle features; no Phase 2/3 features before their phase.

## Phase 1A — Core Types + Random Maze (Pure C++17)

- **Date:** 2026-12-21 (America/Los_Angeles)
- **Status:** `TankCore` static library builds and links into `TankBattleQt`; exit code `0`.
- **Scope:** `src/core/` types and maze only. No tank/bullet/movement, no `GameWorld`, no tests, no `GameCanvas` changes beyond keeping Phase 0 types compiling.

### Files

- `src/core/Vec2.h` — `Vec2` (`x, y`, arithmetic/dot/length/normalized) and `WallRect` (`x, y, w, h`).
- `src/core/GameConfig.h` — Phase 0 fields kept; added maze (`11x7`, cell `96`, wall `8`, loop ratio `0.2`), tank (`r=16`, barrel `24`, speed `160 px/s`, turn `3.2 rad/s`), bullet (`r=4`, speed `320 px/s`, life `8 s`, bounces `10`, self grace `0.12 s`, max active `5`).
- `src/core/GameState.h` — Phase 0 `InputState`/`FrameInput` kept; added `PlayerId`, `RoundOutcome`, `PlayerInput`, `ExplosionEffect`.
- `src/core/Maze.h` / `Maze.cpp` — seeded `std::mt19937` randomized DFS, ~20% interior-wall removal, four outer border walls, `walls()`, BFS `isFullyConnected()`, deterministic `pickSpawnPair(seed)` at cell centers with Manhattan distance >= 4 cells.
- `CMakeLists.txt` — `TankCore` STATIC library (`Maze.cpp`, no Qt link) linked into `TankBattleQt`.

### Verification

- Configure and build used the same verified Phase 0 commands; configure exit `0`, Ninja 9 steps, build exit `0`.
- Ad-hoc throwaway check (compiled directly with g++ in ignored `build/`, then deleted; not added to the repo): 300 seeds all fully connected and deterministic, default maze 37 wall rects, spawn pairs at cell centers with Manhattan distance >= 4 cells; edge cases 2x1 and loopRatio 1.0 passed. Exit `0`.
- `grep` of `src/core/` found no Qt includes.
- `git status`: Phase 0 commit `f1969bd` present and tree was clean before this work; Phase 1A changes left uncommitted.

### Known gaps

- No unit-test target yet; maze checks were ad-hoc only.
- Maze geometry not yet rendered or collision-tested against tanks/bullets.

## Phase 1B — Tank/Bullet Physics, GameWorld & Headless Core Tests (Pure C++17)

- **Date:** 2026-12-21 (America/Los_Angeles)
- **Status:** Core library, game executable, and headless tests build; `TankCoreTests` passes (exit `0`).
- **Scope:** Core physics/world only; no `GameCanvas`, `MainWindow`, or UI changes.

### Files

- `src/core/Tank.h` / `Tank.cpp` — circle-vs-AABB 3-pass sliding collision, tank overlap push-out, config-driven movement/cooldown.
- `src/core/Bullet.h` / `Bullet.cpp` — micro-substep ricochet, muzzle spawn clearance, self-grace hit test, config-driven lifetime/bounces/radius.
- `src/core/GameConfig.h` — kept all Phase 0/1A constants; promoted `GameConfig` to a real struct with defaults.
- `src/core/GameWorld.h` / `GameWorld.cpp` — owns config, `Maze`, two `Tank`s, bullets, explosions, scores, round state; fire cooldown/max-active enforcement, owner active-bullet accounting, 0.35 s round-end delay, Draw on both dead.
- `tests/core_tests.cpp` — assert-based tests for maze connectivity/spawns, fast-step ricochet, speed/axis reflection, self-damage grace, muzzle-wall clearance, tank collision, and `GameWorld` expiry/HP/Draw behavior.
- `CMakeLists.txt` — added `GameWorld.cpp` to `TankCore`; added `TankCoreTests` linked only to `TankCore` (no Qt).
- **1B-1 commit:** `30baf75` — "Phase 1B-1: add Tank and Bullet physics" (local only, not pushed).

### Verification

- Configure/build: prepended `D:\Qt\Tools\mingw1310_64\bin` to `PATH`; `cmake --build build` reconfigured with Qt 6.10.0.
- Parallel build hit `cc1plus.exe: out of memory allocating 65536 bytes` on `MainWindow.cpp`/`GameCanvas.cpp`; retried `cmake --build build --parallel 1` → exit `0` (no warnings).
- `build\TankCoreTests.exe` → exit `0`, output `TankCoreTests: all tests passed`.
- `src/core/` and `tests/core_tests.cpp` contain zero `#include <Q...>`.

### Known gaps

- Phase 1B-2 changes are uncommitted pending review.
- `GameCanvas` does not yet render `GameWorld` state; gameplay input mapping to `PlayerInput.moveX/moveY` is not wired.

## Phase 1C — GameCanvas Wired to GameWorld (Local 2P)

- **Date:** 2026-12-21 (America/Los_Angeles)
- **Status:** Builds and launches; gameplay loop and core tests pass.
- **Scope:** Local 2P wiring only; no menus, Settings dialog, A*, QtNetwork/LLM, or art polish.

### Files

- `src/render/GameCanvas.h` / `GameCanvas.cpp` — owns `GameWorld`; 16 ms `Qt::PreciseTimer` + `QElapsedTimer` fixed-step loop (dt clamped 0.05 s); key/LMB/focus handling; P1/P2 controls, Esc pause, R reset, Enter/Space next round; cached offscreen maze/background `QPixmap` with uniform scale and centered offset; modular `rebuildMazeCache()`, `drawTank()`, `drawBullet()`, `drawExplosions()`, `drawHud()`, `drawOverlay()` using plain shapes.
- `src/ui/MainWindow.cpp` — window title set to `"Tank Battle - Qt C++ (Phase 1 Local 2P)"`.
- `DEV_LOG.md` — this entry.
- `src/core/` — unchanged.

### Verification

- Build: `cmake --build build --parallel 1` with MinGW/Qt6 `bin` on `PATH` → exit `0`, no warnings.
- Tests: `build\TankCoreTests.exe` → exit `0`, `TankCoreTests: all tests passed`.
- Deploy: `windeployqt6.exe --release "build\TankBattleQt.exe"` → exit `0`.
- Smoke: launched `TankBattleQt.exe` for 3 s; process alive and responding, title `"Tank Battle - Qt C++ (Phase 1 Local 2P)"`; closed via main window → graceful exit code `0`.

### Known gaps

- Phase 1C changes are uncommitted pending review.
- Manual gameplay checklist (movement, rotation, firing, pause, reset, round overlay) has not been interactively played beyond the launch smoke test.

## Phase 2A — Pure C++ A* & BotController

- **Date:** 2026-12-21 (America/Los_Angeles)
- **Baseline commit:** `b48c64a` — "Phase 1C: wire GameCanvas to GameWorld" (local commit). Push to `origin main` failed: `fatal: could not read Username for 'https://github.com': terminal prompts disabled`; remote head remained `fe015e03bdf3d84aa0c18b1cea48b81250b0d276`.
- **Status:** `TankCore`, `TankBattleQt`, and `TankCoreTests` build; tests pass.
- **Scope:** Core bot/pathfinding only; `GameWorld`, `GameCanvas`, `MainWindow`, and UI untouched.

### Files

- `src/core/BotController.h` / `BotController.cpp` — 4-neighbor Manhattan A* (`findPath`), 0.25 s/cell-change replanning, waypoint following with angle deadband, unstuck reverse+turn fallback, LOS and muzzle-safe firing check, `reset()`; maps turn/forward intent onto existing `PlayerInput.moveX`/`moveY`.
- `src/core/Maze.h` / `Maze.cpp` — added minimal const helpers `cellCenter`, `posToCell`, `canMoveBetween`; generation unchanged.
- `tests/core_tests.cpp` — added A* path validity across 10 seeds, aligned bot aim/move/fire, and wall-blocked/off-target fire suppression tests.
- `CMakeLists.txt` — added `BotController` sources to `TankCore`.
- `DEV_LOG.md` — this entry.

### Verification

- Build: `cmake --build build --parallel 1` with MinGW/Qt6 `bin` on `PATH` → exit `0`, no warnings.
- Tests: `build\TankCoreTests.exe` → exit `0`, `TankCoreTests: all tests passed`.
- Zero `#include <Q...>` in `src/core/` and `tests/core_tests.cpp`.

### Known gaps

- Phase 2A changes are uncommitted pending review; `origin` push still requires GitHub credentials.
- `BotController` is not yet wired into `GameWorld` or the UI (future phase).

## Phase 2B — VsBot Mode Wiring + Sanity Checks

- **Date:** 2026-12-21 (America/Los_Angeles)
- **Baseline commit:** `9339f29` — "Phase 2A: add pure C++ A* BotController" (local only).
- **Status:** Builds, tests pass, deploys, and smoke-launches.
- **Scope:** VsBot wiring and minimal HUD toggle only; no menus, Settings dialog, LLM/QtNetwork, or art polish.

### Sanity checks

- **Check A (bullet hit vs tank disappearing):** default `tankMaxHp` is `DefaultTankMaxHp = 100`; bullet hits call `damageTank(tank, 1)`, which decrements `hp` and sets `hp = 0`, `alive = false` when `hp <= 0`; `GameCanvas::drawTank()` returns early when `!tank.alive`. No bug found; no fix needed.
- **Check B (`moveX`/`moveY` signs):** `Tank::applyMovement` treats `moveX < 0` as left/decrease angle, `moveX > 0` as right/increase angle (Y-down), `moveY > 0` as forward along `(cos, sin)`, `moveY < 0` as reverse. `BotController` and `GameCanvas` key mappings both match this convention (Up/W forward, Down/S reverse, Left/A left, Right/D right). No sign mismatch; no fix needed.

### Files

- `src/core/GameState.h` — added `GameMode { Local2P, VsBot }`.
- `src/core/GameWorld.h` / `GameWorld.cpp` — added `mode_` (default `VsBot`), `bot_`, `setMode()`, `mode()`; `VsBot` steps P2 via `bot_.computeInput(...)`; `bot_.reset()` on round/match reset; reset tests pinned to `Local2P`.
- `src/render/GameCanvas.cpp` — F1 selects `VsBot`, F2 selects `Local2P`; HUD shows current mode + F1/F2 hint and labels P2 as `P2 BOT` in VsBot mode.
- `src/ui/MainWindow.cpp` — title `"Tank Battle - Qt C++ (Phase 2B VsBot/2P)"`.
- `tests/core_tests.cpp` — added VsBot autonomous P2 drive test (120 ticks, zero human P2 input, finite coordinates) and tank-death `alive == false` test; pinned earlier GameWorld tests to `Local2P`.
- `DEV_LOG.md` — this entry.

### Verification

- Build: `cmake --build build --parallel 1` with MinGW/Qt6 `bin` on `PATH` → exit `0`, no warnings.
- Tests: `build\TankCoreTests.exe` → exit `0`, `TankCoreTests: all tests passed`.
- Deploy: `windeployqt6.exe --release "build\TankBattleQt.exe"` → exit `0`.
- Launch smoke: alive/responding after 3 s, title `"Tank Battle - Qt C++ (Phase 2B VsBot/2P)"`, closed via main window → exit `0`.
- Zero `#include <Q...>` in `src/core/` and `tests/core_tests.cpp`.

### Known gaps

- Phase 2B changes are uncommitted/unpushed pending review.
- F1/F2 mode switching and VsBot gameplay were verified by build/tests and a launch smoke only, not interactively played.

## Phase 2C — Default HP Fix + Main Menu & Settings Dialog (MVP)

- **Date:** 2026-12-21 (America/Los_Angeles)
- **Baseline commit:** `1c181b9` — "Phase 2B: wire VsBot mode and sanity checks" (local only).
- **Status:** Builds, tests pass, deploys, and smoke-launches on the menu page.
- **Scope:** Minimal menu/settings UI and default rules only; no art/QSS polish, LLM/QtNetwork, or items/themes.

### Files

- `src/core/GameConfig.h` — default `DefaultTankMaxHp` changed from `100` to `1` (1-hit kill by default).
- `src/core/GameWorld.h` / `GameWorld.cpp` — added `updateRules(float fireCooldownSec, int tankMaxHp)`: clamps cooldown to `>= 0.05 s` and HP to `1..10`.
- `src/ui/ControlSettings.h` — `ControlSettings` default key codes (P1 arrows + `M` + LMB toggle; P2 `WASD` + `Q`) and `GameSettings` (cooldown ms + max HP).
- `src/ui/SettingsDialog.h` / `SettingsDialog.cpp` — plain `QDialog` form with `QKeySequenceEdit` per action, P1 LMB-fire checkbox, fire-interval `50..2000 ms`, hits-to-kill `1..10`, OK/Cancel, and empty-key guard warning.
- `src/render/GameCanvas.h` / `GameCanvas.cpp` — stores `ControlSettings`, reads keys from it; added `setMode()`, `applySettings(...)`, and `returnToMenuRequested()` (F10); HUD/overlay note F10 menu.
- `src/ui/MainWindow.h` / `MainWindow.cpp` — `QStackedWidget`: page 0 menu (title + VsBot/Local 2P/Settings/Quit buttons + key hint), page 1 game with thin top strip (`Menu`/`Settings`, `Qt::NoFocus`) above `GameCanvas`; window title `"Tank Battle - Qt C++ (Phase 2C MVP)"`.
- `CMakeLists.txt` — added `SettingsDialog` sources/header and `ControlSettings.h` to the app target.
- `tests/core_tests.cpp` — unchanged (no test assumed `tankMaxHp == 100`; explicit `tankMaxHp = 2` survival test kept).
- `DEV_LOG.md` — this entry.

### Verification

- Build: `cmake --build build --parallel 1` with MinGW/Qt6 `bin` on `PATH` → exit `0`, no warnings.
- Tests: `build\TankCoreTests.exe` → exit `0`, `TankCoreTests: all tests passed`.
- Deploy: `windeployqt6.exe --release "build\TankBattleQt.exe"` → exit `0`.
- Zero `#include <Q...>` in `src/core/` and `tests/core_tests.cpp`.
- Launch smoke: alive/responding after 3 s with title `"Tank Battle - Qt C++ (Phase 2C MVP)"`, closed via main window → exit `0`.

### Known gaps

- Phase 2C changes are uncommitted/unpushed pending review.
- Menu buttons, Settings dialog edits, key rebinding, and default 1-hit gameplay were not interactively walked through beyond the launch smoke.

## Phase 3A — Entry Screen (M + Mouse) & Visual Keycap Settings Dialog

- **Date:** 2026-12-21 (America/Los_Angeles)
- **Baseline commit:** `4e051d3` — "Phase 2C: fix default HP, add main menu and settings dialog" (already committed and pushed; no duplicate 2C commit created).
- **Status:** Builds, tests pass, deploys, and smoke-launches on the menu page.
- **Scope:** Menu M shortcut + visual keycap settings dialog only; `src/core/` untouched.

### Files

- `src/ui/MainWindow.h` / `MainWindow.cpp` — menu page gets `Qt::StrongFocus` + event filters on page and buttons; pressing `M` starts the last selected mode (default `VsBot`), with hint text `"鼠标点击模式进入，或按 M 键直接开始（默认人机）"`; mouse buttons unchanged.
- `src/ui/SettingsDialog.h` / `SettingsDialog.cpp` — rebuilt as a `760x560` pure-`QPainter` beige/maroon keycap panel: inverted-T clusters for P1/P2, `开火` caps, LMB-fire checkbox, connector lines/dots, compact cooldown (`50..2000 ms`) and `击毁中弹数` (`1..10 发`), reset/OK/Cancel buttons. `KeyCapButton` supports click-to-listen, blue listening border, `无` for unbound keys, Esc-cancel, modifier ignore, cross-slot conflict reassignment, and a non-blocking orange `存在未绑定按键（无）` note; saving with unbound keys is allowed. Restore defaults resets keys/LMB/cooldown/HP.
- `src/render/GameCanvas.cpp` — `playerInput()` now ignores unassigned (`0`) bound keys.
- `DEV_LOG.md` — this entry.
- `src/core/`, `tests/core_tests.cpp`, `CMakeLists.txt` — unchanged.

### Verification

- Build: `cmake --build build --parallel 1` with MinGW/Qt6 `bin` on `PATH` → exit `0`, no warnings.
- Tests: `build\TankCoreTests.exe` → exit `0`, `TankCoreTests: all tests passed`.
- Deploy: `windeployqt6.exe --release "build\TankBattleQt.exe"` → exit `0`.
- Zero `#include <Q...>` in `src/core/` and `tests/core_tests.cpp`.
- Launch smoke: alive/responding after 3 s, closed via main window → exit `0`.

### Known gaps

- Phase 3A changes are uncommitted/unpushed pending review.
- Menu `M` shortcut, key rebinding/conflict handling, and the new visual dialog were verified by build/smoke only, not interactively clicked through.

## Phase 3B — Pure Chinese Large UI & Clickable Overlay Cards

- **Date:** 2026-12-21 (America/Los_Angeles)
- **Baseline commit:** `e9272fb` — "Phase 3A: add M menu entry and visual keycap settings" (local only).
- **Status:** Builds, tests pass, deploys, and smoke-launches.
- **Scope:** UI typography/language and clickable pause/outcome cards only; `src/core/`, `tests/`, `CMakeLists.txt` untouched; no sprites/images/heavy art.

### Files

- `src/ui/ControlSettings.h` — added shared `keyDisplayName()` (arrows, `空格`, `回车`, `Tab`, `无`, letters/digits).
- `src/ui/MainWindow.h` / `MainWindow.cpp` — window title `"坦克大战"`, minimum `1080x720`; menu title + 5 big buttons (`人机对战`/`双人对战`/`操作说明`/`按键设置`/`退出游戏`); dynamic `M`-shortcut badge; top strip (`返回菜单`/`按键设置`/`操作说明`, `Qt::NoFocus`); inline pure-Chinese `操作说明` dialog reading current controls.
- `src/ui/SettingsDialog.cpp` — kept visual keycap design; all labels/suffixes/buttons/checkbox/notice pure Chinese and enlarged (`毫秒`, `发击毁`, `允许鼠标左键开火`, `有按键未绑定，将显示为「无」`); dialog `840x660`; fonts raised to `>=15px`.
- `src/render/GameCanvas.h` / `GameCanvas.cpp` — removed old `|` instruction bar and English overlay text; tall `84px` HUD with `玩家 1`/`人机`/`玩家 2`, HP blocks, bullet slots, big scores, dynamic keycap chips, center mode badge/`VS`/`FPS … ms`; child `QFrame` pause and outcome cards with Chinese buttons and `resizeEvent` centering.
- `DEV_LOG.md` — this entry.

### Verification

- Build: `cmake --build build --parallel 1` → exit `0`, no warnings.
- Tests: `build\TankCoreTests.exe` → exit `0`, `TankCoreTests: all tests passed`.
- Deploy: `windeployqt6.exe --release "build\TankBattleQt.exe"` → exit `0`.
- Launch smoke: alive/responding after 3 s, title `"坦克大战"`, closed gracefully → exit `0`.
- Smallest UI text size: `15px`; all buttons `>=18px` bold; main title `46px` bold; overlay headlines `36px` bold.

### Known gaps

- Phase 3B changes are uncommitted/unpushed pending review.
- Visual layout, M shortcut, help dialog, and overlay button clicks were verified by build/smoke only, not interactively clicked through.

## Step 4-fix — Muzzle-Blocked Backfire ("炸膛") + Bot Safe Check

- **Date:** 2026-12-21 (America/Los_Angeles)
- **Baseline commit:** `4c8688c` — "chore: ignore dist directory" (local only).
- **Status:** Builds, tests pass, deploys, and smoke-launches.
- **Scope:** `src/core/` and `tests/core_tests.cpp` only; no Feast Mode/cards, no `#include <Q...>` in core/tests, not committed or pushed for this fix.

### Files

- `src/core/Bullet.h` / `Bullet.cpp` — added `Bullet::isMuzzleBlocked(tank, cfg, walls, hitPosOut)`: the barrel segment from `tank.pos` to `tank.pos + dir * barrelLength` is sampled every `bulletRadius * 0.5` and tested against walls expanded by `bulletRadius`, mirroring `computeMuzzleSpawn`; returns the approximate contact point.
- `src/core/GameWorld.cpp` — `tryFire` checks `isMuzzleBlocked` first: on a blocked muzzle it pushes an explosion at the wall contact point, sets `fireCooldownSec`, calls `damageTank(tank, 1)`, and returns without spawning a bullet or incrementing `activeBullets`.
- `src/core/BotController.cpp` — forward clearance before `fire = true` now uses `max(tankBarrelLength + 20, tankBarrelLength + bulletRadius + 6)` (44px at defaults, unchanged behavior, ≥ muzzle + radius + 6 guaranteed for custom configs).
- `tests/core_tests.cpp` — added tests: firing into a wall backfires (0 bullets, hp drops by 1, dead at default `tankMaxHp == 1`, explosion at wall contact); open-space firing still spawns a bullet; bot does not fire facing a wall within muzzle-blocked range.
- `DEV_LOG.md` — this entry.

### Verification

- Build: `cmake --build build --parallel 1` → exit `0`.
- Tests: `build\TankCoreTests.exe` → exit `0`, `TankCoreTests: all tests passed`.
- Deploy: `windeployqt6.exe --release "build\TankBattleQt.exe"` → exit `0`.
- Zero `#include <Q...>` in `src/core/` and `tests/core_tests.cpp`.
- Launch smoke: title `"坦克大战"`, 3s, closes exit `0`.

## Step 4A-1 — Feast Mode Core Layer (Cards, Modifiers, Sanity & Draft State Machine)

- **Date:** 2026-12-21 (America/Los_Angeles)
- **Baseline commit:** `5989f16` — "Step 4-fix: add muzzle-blocked backfire and bot safe range" (local only).
- **Status:** Core builds and tests pass; no UI/render/CMake edits; no `windeployqt` this step.
- **Scope:** `src/core/` and `tests/core_tests.cpp` only; zero Qt includes; no MLP/tree search/LLM/Chinese strings in core; not committed or pushed.

### Files

- `src/core/GameState.h` — added `RuleSet { Classic, Feast }`, `TankModifiers` (neutral defaults), `CardId` (8 cards: `SwiftTreads`, `HighVelocity`, `RapidFire`, `ExtraBounce`, `ExpandedMag`, `TwinBarrel`, `WineFrenzy`, `AbyssArmor`), `isCursedCard()`, and `applyCard()` with card effects plus modifier/sanity clamping (sanity `0..100`).
- `src/core/Tank.h` / `Tank.cpp` — `applyMovement()` takes optional `moveSpeedMult` / `turnSpeedMult` (defaults `1.0f`, existing call sites unchanged).
- `src/core/Bullet.h` / `Bullet.cpp` — per-bullet `maxBounces` (0/negative falls back to `cfg.bulletMaxBounces`); spawn uses the shooter's effective bullet speed; `step()` enforces the per-bullet bounce limit.
- `src/core/GameWorld.h` / `GameWorld.cpp` — per-player modifiers/sanity, `ruleSet_`, world RNG, pending draft state; `setRuleSet`, `ruleSet`, `playerModifiers`, `playerSanity`, `distortionLevel`, `hasPendingDraft`, `pendingDraftPlayer`, `draftChoices`, `selectDraftCard`, `skipDraft`. `tryFire` checks ammo cap `maxActiveBullets + bonusMaxBullets`, checks muzzle blockage once on the center barrel (blocked → 1 explosion + `damageTank(tank, 1)` + effective cooldown, 0 bullets even with `doubleShot`), and spawns 2 shots at `angle ± 0.10` when `doubleShot` is set (per-shot ammo check; angled blocked shot skipped). Feast passives: sanity `< 60` → `*1.10` move & bullet speed; sanity `< 30` → extra `*0.85` cooldown; cooldown always clamped `>= 0.05s`. `lockRoundOutcome` generates 3 distinct draft choices (≥1 cursed) deterministically on non-draw wins in Feast; VsBot drafts for P1, Local2P drafts for the loser. `resetRound` preserves Feast modifiers/sanity, sets HP to `tankMaxHp + bonusMaxHp`, clears draft; `resetMatch` resets modifiers/sanity/draft/RNG; VsBot `selectDraftCard`/`skipDraft` auto-pick 1 card for the bot from the 8-card pool.
- `tests/core_tests.cpp` — added `testFeastClassicNeutrality`, `testFeastDraftFlow`, `testFeastClampingAndDoubleShot` (draft flow both modes, skip/invalid select, resetMatch, clamping, ammo cap, doubleShot blocked-muzzle 1-damage/0-bullet safety, open-space double shot).
- `DEV_LOG.md` — this entry.

### Verification

- Build: `cmake --build build --parallel 1` → exit `0`.
- Tests: `build\TankCoreTests.exe` → exit `0`, `TankCoreTests: all tests passed`.
- Zero `#include <Q...>` in `src/core/` and `tests/core_tests.cpp`.
- `windeployqt6` skipped (deferred to 4A-2).

## Step 4A-2 — Feast Mode UI Wiring (Rule Toggle, Sanity HUD, 3-Pick-1 Draft Overlay)

- **Date:** 2026-12-21 (America/Los_Angeles)
- **Baseline commit:** `6ea5007` — "Step 4A-1: add Feast mode core (cards, sanity, draft state)" (local only).
- **Status:** Builds, tests pass, deploys, and smoke-launches on the Menu page.
- **Scope:** `src/ui/MainWindow.*` and `src/render/GameCanvas.*` only; `src/core/`, `tests/`, `CMakeLists.txt` untouched; no sprites/heavy shaders/extra mechanics; not committed or pushed.

### Files

- `src/ui/MainWindow.h` / `MainWindow.cpp` — added exclusive checkable `经典模式` | `狂宴模式` toggle row (default `经典模式`, checked state highlighted maroon/gold) and a 16px bold subtitle (`标准坦克对战（纯竞技）` / `回合结束 3 选 1 强化卡，含理智值与「酒诡」契约`); `startGame` passes the selected `RuleSet` to `GameCanvas::setRuleSet` before `applySettings`; `M` shortcut reuses the selected rule set; `showMenu` dismisses any draft overlay.
- `src/render/GameCanvas.h` / `GameCanvas.cpp` — added `setRuleSet`, `dismissDraftOverlay`; card localization kept inside `GameCanvas.cpp` (`cardDisplay` maps all 8 `CardId` values to Chinese titles, exact `applyCard` numbers, and `isCursed`); Feast HUD shows `狂宴` pill next to the center mode badge and `理智 XX` badges per side (amber `< 60`, crimson `< 30`); subtle dark-purple arena edge tint when any alive tank has `distortionLevel > 0`; 3-pick-1 draft overlay child panel with `玩家 1/2 选择强化` headline (30px), 3 large card buttons (`>= 16px`, word-wrapped, teal normal / crimson-purple cursed with `酒诡` tag and 1/2/3 number badges), and `跳过强化`; outcome `下一局` and Enter/Space call `advanceAfterRound()` which shows the draft overlay when `hasPendingDraft()` instead of calling `resetRound()`; keys `1`/`2`/`3` pick a card, Enter/Space/Esc and gameplay inputs are inert while drafting, `R`/`F10`/返回菜单 hide the draft cleanly; simulation stepping and `playerInput` are gated while outcome locked or drafting; `setMode`/`setRuleSet`/`applySettings` hide the draft overlay and refresh overlays.
- `DEV_LOG.md` — this entry.

### Card text mapping (UI copy <-> `applyCard`)

- `SwiftTreads`: 迅捷履带 — 移动速度 ×1.20，转向速度 ×1.20
- `HighVelocity`: 高速炮弹 — 子弹速度 ×1.25
- `RapidFire`: 急速连射 — 开火冷却 ×0.78
- `ExtraBounce`: 额外弹跳 — 弹跳上限 +2
- `ExpandedMag`: 扩容弹匣 — 同时在场子弹 +2
- `TwinBarrel`: 双管炮 — 每次射出 2 发（左右各偏 0.10 弧度），开火冷却 ×1.15
- `WineFrenzy` (酒诡): 酒诡·狂热 — 开火冷却 ×0.72，子弹速度 ×1.15，理智 -22
- `AbyssArmor` (酒诡): 酒诡·深渊护甲 — 生命上限 +1，弹跳上限 +1，理智 -20

### Verification

- Build: `cmake --build build --parallel 1` → exit `0`.
- Tests: `build\TankCoreTests.exe` → exit `0`, `TankCoreTests: all tests passed`.
- Deploy: `windeployqt6.exe --release "build\TankBattleQt.exe"` → exit `0`.
- Zero `#include <Q...>` in `src/core/` and `tests/core_tests.cpp`.
- Launch smoke: alive/responding after 3s on Menu page, title `"坦克大战"`, closed gracefully → exit `0`.

## Step 4B — True Circle-vs-AABB Bullet Collision (Wall-Corner Clip / False Backfire Fix)

- **Date:** 2026-12-21 (America/Los_Angeles)
- **Baseline commit:** `469a190` — "Step 4A-2: add Feast mode UI, sanity HUD, and draft overlay" (local only).
- **Status:** Builds, tests pass, deploys, and smoke-launches.
- **Scope:** `src/core/Bullet.{h,cpp}` and `tests/core_tests.cpp` only; `src/ui/`, `src/render/`, `CMakeLists.txt` untouched; not committed or pushed.

### Geometry inspected

- `tankRadius = 16`, `tankBarrelLength = 24`, `bulletRadius = 4`, `mazeWallThickness = 8`, `bulletSpeed = 320`.
- `drawTank` barrel: centerline 24 world px, pen width `max(2, radius*0.32)` ≈ 5.12 px.
- Previous `Bullet::step`, `computeMuzzleSpawn`, and `isMuzzleBlocked` used an expanded-AABB point test (`wall ± bulletRadius` square), so an expanded square corner could intercept a barrel/bullet path that clears the true rounded corner.

### Fix

- `src/core/Bullet.cpp` — replaced expanded-AABB helpers with:
  - `segmentIntersectsRect(a, b, rect, hitPosOut)` slab test on unexpanded wall rects.
  - `circleVsRect(center, radius, rect, outNormal, outPenetration)` closest-point circle-vs-AABB test on unexpanded rects (unit normal from closest point; inside-rect fallback to minimum penetration axis).
  - `Bullet::isMuzzleBlocked`: centerline segment test against unexpanded walls only; `hitPosOut` is the first wall intersection point. Skimming past a corner no longer triggers backfire.
  - `Bullet::computeMuzzleSpawn`: samples the barrel using true circle-vs-AABB clearance (rounded corners).
  - `Bullet::step`: advances each substep, resolves each overlapping wall via `circleVsRect`, pushes out by `penetration + 1e-7` along the contact normal, reflects with `v' = v - 2*dot(v,n)*n` only when `dot(v,n) < 0`, and counts at most one bounce per substep. Corner grazes moving away/past are pushed out without bouncing back into the shooter.
  - `GameWorld::tryFire` was checked and left unchanged: muzzle spawn is now circle-clear of unexpanded walls, so a spawned bullet cannot overlap a square-expanded corner pocket; any later corner contact that is moving away only pushes out, never reflects back into the owner.
- `tests/core_tests.cpp` — added `testMuzzleCornerSkimDoesNotFalseBackfire` (end-cap skim: no backfire, full muzzle spawn, zero bounces, unchanged velocity), `testFlatWallReflectionRegression` (head-on + 45° vertical/horizontal flat bounces), `testGenuineWallPenetrationStillBackfires` (centerline crossing unexpanded wall: hit point, 0 bullets, hp drops by 1).
- `DEV_LOG.md` — this entry.

### Verification

- Build: `cmake --build build --parallel 1` → exit `0`.
- Tests: `build\TankCoreTests.exe` → exit `0`, `TankCoreTests: all tests passed`.
- Deploy: `windeployqt6.exe --release "build\TankBattleQt.exe"` → exit `0`.
- Zero `#include <Q...>` in `src/core/` and `tests/core_tests.cpp`.
- Launch smoke: alive after 3s, title `"坦克大战"`, closed → exit `0`.

## Step 4C-1 — Feast Scheme B, Natural Sanity Drain & Low-Sanity Recoil

- **Date:** 2026-12-21 (America/Los_Angeles)
- **Baseline commit:** `85b061f` — "Step 4B: use circle-vs-AABB corner collision and segment backfire check" (local only).
- **Status:** Builds, tests pass, deploys, and smoke-launches.
- **Scope:** `src/core/{GameState.h,Tank.h,Tank.cpp,GameWorld.h,GameWorld.cpp}`, `src/render/GameCanvas.{h,cpp}`, `src/ui/MainWindow.cpp`, `tests/core_tests.cpp`, `DEV_LOG.md`; Classic mode, `isMuzzleBlocked` backfire, starting sanity 100, infinite rounds unchanged; not committed or pushed.

### Rules changes

- `GameState.h` — cursed sanity costs: `WineFrenzy` `-30` (was `-22`), `AbyssArmor` `-28` (was `-20`). Added `enum class DraftStage { None, LoserNormal, WinnerPact }`.
- `GameWorld::lockRoundOutcome()` — Feast non-draw rounds drain `15` sanity from both players (clamped `0..100`). Sanity passives unchanged (`< 60`: ×1.10 move/bullet speed; `< 30`: extra ×0.85 cooldown).
- **Scheme B draft** (`GameWorld`):
  - Normal pool: `SwiftTreads`, `HighVelocity`, `RapidFire`, `ExtraBounce`, `ExpandedMag`, `TwinBarrel`. Cursed pool: `WineFrenzy`, `AbyssArmor`.
  - `Local2P`: `LoserNormal` (3 distinct random normal cards for loser) → on select/skip → `WinnerPact` (both cursed cards for winner) → on select/skip → clear draft + `resetRound()`. Stage 1 → Stage 2 keeps the overlay open and refreshes in place.
  - `VsBot` P1 lost: `LoserNormal` for P1; when P1 selects/skips, Bot (winner) rolls deterministic 50% for one random cursed card or skips, then draft clears + `resetRound()`.
  - `VsBot` P1 won: Bot (loser) immediately auto-applies one random normal card (deterministic RNG), then `WinnerPact` for P1; when P1 selects/skips, clear draft + `resetRound()`.
  - `draftStage()` getter added; `hasPendingDraft()` is `draftStage() != None`; `resetRound`/`resetMatch` clear the draft stage.
- **Low-sanity recoil** (`Tank.cpp` + `tryFire`): Feast only, sanity `< 60`, and only when bullets actually spawn (blocked-muzzle backfire never recoils). `dist = 6.0 + 10.0 * distortionLevel(shooter)`; `doubleShot` multiplies by `1.25` and clamps to `20.0`. `Tank::applyDisplacement()` moves backward along `(-cos, -sin) * dist` in 4 substeps, resolving walls and clamping to arena bounds each substep.
- **UI sync**: `GameCanvas.cpp` cursed copy now `理智 -30` / `理智 -28`; draft overlay adds subtle note `理智低于 60 时开火触发后座位移`, shows `玩家 X 选择追赶强化` + `跳过强化` or `玩家 X 酒诡加码？` + `保持理智（跳过）`, handles 2 or 3 choices cleanly (3rd card hidden when only 2), and accepts `1`/`2`/`3` strictly within `choices.size()`. `MainWindow.cpp` Feast menu subtitle is now `每局掉理智 · 败者追赶 · 胜者酒诡加码`.
- `tests/core_tests.cpp` — replaced old draft-flow test with `testFeastSanityPacing`, `testFeastDraftSchemeB`, `testFeastLowSanityRecoil`; updated ammo/doubleShot helper for the two-stage draft.

### Verification

- Build: `cmake --build build --parallel 1` → exit `0`.
- Tests: `build\TankCoreTests.exe` → exit `0`, `TankCoreTests: all tests passed`.
- Deploy: `windeployqt6.exe --release "build\TankBattleQt.exe"` → exit `0`.
- Zero `#include <Q...>` in `src/core/` and `tests/core_tests.cpp`.
- Launch smoke: alive after 3s, title `"坦克大战"`, closed → exit `0`.

## Step 4C-2a — 0.5s Settlement Grace Window

- **Date:** 2026-12-21 (America/Los_Angeles)
- **Baseline commit:** `ca269ac` — "Step 4C-1: Feast Scheme B, natural sanity drain, and low-sanity recoil" (local only).
- **Status:** Builds and tests pass; not committed or pushed.
- **Scope:** `src/core/GameWorld.cpp`, `tests/core_tests.cpp`, `DEV_LOG.md` only; `BotController`, `src/ui/`, `src/render/`, `CMakeLists.txt` untouched.

### Changes

- `GameWorld.cpp` — `kRoundEndDelaySeconds` raised from `0.35` to `0.5`. While one tank is dead and `roundOutcome` is still unlocked, `step()` still advances bullets and applies bullet-vs-tank damage to the surviving tank (dead tanks cannot move, collide, or fire). A second kill inside the window triggers the survivor's explosion and settles as `Draw` (no score, no Feast natural sanity drain, no draft); otherwise `lockRoundOutcome()` runs once at the 0.5s expiry as `P1Win`/`P2Win` (+1 score), and later steps return early before updating bullets.
- `tests/core_tests.cpp` — added `testWorldGraceWindowDrawAndWin`: P2 killed, in-flight P2 bullet kills P1 inside 0.5s → `Draw` with 0 score, Feast sanity unchanged (100/100), no draft; separate no-second-hit world locks as `Player1Wins` with `+1` score after 0.5s.

### Verification

- Build: `cmake --build build --parallel 1` → exit `0`.
- Tests: `build\TankCoreTests.exe` → exit `0`, `TankCoreTests: all tests passed`.
- Zero `#include <Q...>` in `src/core/` and `tests/core_tests.cpp`.
- `windeployqt6` skipped until Step 4C-2b.

## Step 4C-2b — Geometric Bot (1-Bounce Aim + 0.45s Dodge)

- **Date:** 2026-12-21 (America/Los_Angeles)
- **Baseline commit:** `709ed73` — "Step 4C-2a: extend post-kill settlement grace window to 0.5s" (local only).
- **Status:** Builds, tests, deploy, and smoke check pass; not committed or pushed.
- **Scope:** `src/core/{BotController.h,BotController.cpp,GameWorld.cpp}`, `tests/core_tests.cpp`, `DEV_LOG.md`; `src/ui/`, `src/render/`, `CMakeLists.txt` untouched.

### Changes

- `BotController::computeInput(...)` now takes `const std::vector<Bullet> &bullets = {}`; `GameWorld::step(...)` passes its active `bullets_`. Existing A* navigation, stuck recovery, and muzzle safety (`Bullet::isMuzzleBlocked` + `tankBarrelLength + bulletRadius + 6px` forward clearance) remain.
- **1-bounce aim:** local ray/slab helpers against unexpanded `WallRect`s plus arena bounds; 36 evenly spaced candidate angles throttled every `0.12s` (coarse scan plus bounded local refinement), cached between refreshes. Candidates require safe muzzle clearance, 1 reflection passing within `tankRadius * 0.9` of the target, and both segments staying outside `tankRadius + bulletRadius + 4` of the bot. Direct LoS is preferred when clear; otherwise the bot rotates toward the cached bank angle and fires within `±0.08 rad`. No per-ray heap allocations.
- **Bullet dodge:** scans live bullets approaching within `0.45s`, skips bullets moving away, triggers when closest approach `< tankRadius + bulletRadius + 10`. Picks the perpendicular side with greater wall clearance (with previous-side hysteresis/hold timer); drives forward/backward when `|dot(fwd, dodgeDir)| >= 0.45`, otherwise turns toward the escape direction while applying safe forward/back motion. Dodge overrides A* steering and suppresses firing while turning away.
- `tests/core_tests.cpp` — added `testBotBankShotAndBulletDodge`: bank-shot firing in a 3x3 maze with a blocking wall and open perpendicular reflection path; incoming-bullet dodge response in open space; dodge keeps `fire = false` while facing a close wall.

### Verification

- Build: `cmake --build build --parallel 1` → exit `0`.
- Tests: `build\TankCoreTests.exe` → exit `0`, `TankCoreTests: all tests passed`.
- Deploy: `windeployqt6.exe --release "build\TankBattleQt.exe"` → exit `0`.
- Zero `#include <Q...>` in `src/core/` and `tests/core_tests.cpp`.
- Launch smoke: alive after 3s, title `"坦克大战"`, closed → exit `0`.






## Phase 5 · 坦克大战视觉与界面更新（2026-12-14）

- 在 b71d247 上仅调整 render 和 ui。用 QPainter 绘制双坦克菜单、钢板与酒诡场地、三种车体和八种卡面。静态迷宫按设备像素比缓存，后座、焦痕和震动仅在渲染层记录。设置改为紧凑双排键位。
- 150% 缩放下模式说明因自动换行被裁切，改为固定宽度单行。Windows 隐藏窗口在 1080×720、125% 和 150% 下复查菜单、设置、战场和两阶段选牌，检查 M 快捷开始。狂宴低理智和选牌使用临时测试状态。
- 沿用现有 Release 配置，未重新配置。D:\Qt\Tools\CMake_64\bin\cmake.exe --build build --parallel 1、build\TankCoreTests.exe、windeployqt6.exe --release build\TankBattleQt.exe 均退出 0。build\TankBattleQt.exe 启动 3 秒后窗口“坦克大战”响应正常，WM_CLOSE 后退出 0。核心和测试无 Qt 引用，核心、测试与 CMakeLists.txt 无差异。
- 未测长时间对局性能。下一阶段前建议实机试玩确认动态反馈与阅读体验。

## 2026-12-21 - Post-Phase 5 fixes

- Full ammo could backfire because the muzzle check ran first. Added an early capacity guard and retained per-barrel checks. Extended testFiringIntoWallBackfires failed before the fix and passed after it.
- Draft completion reset the world without clearing canvas effects. Both final pick and skip now clear effects. Visible live combat pauses on focus loss, and hidden canvases discard elapsed time.
- Windows, MinGW 13.1, Qt 6.10.0. Verified with `cmake -S . -B build`, `cmake --build build -j 4`, `.\build\TankCoreTests.exe` (27 functions passed).
- Temporary Qt offscreen harness in build/check_ui.exe reproduced four failures before the UI fixes and exited 0 afterwards (focus, stage transitions, pick/skip effects, hidden accumulator). No interactive Alt-Tab, DPI or FPS measurements. Check these before presenting runtime claims.

## 2026-12-22 - Supplies, barrel upgrades and Feast lightning

- Two seeded supplies in both rulesets. Repair allows one extra HP, overdrive gives three extra slots and faster reload for eight seconds. TwinBarrel now upgrades to four shots and rapid four shots, then leaves that player's pool.
- Feast sanity floor -180. Either player reaching the floor enables the following round's delayed lightning. One hit per strike. No trained or dedicated pickup/hazard AI.
- QPainter: HUD timers, pickup lights, branching lightning, barrel visuals, bounce sparks, arena shading, draft and hangar details.
- Windows Qt 6.10.0: cmake --build build -j 4 and build/TankCoreTests.exe passed (28 functions). Temporary offscreen build/preview.exe checked staged 1280x800 and 960x620 scenes. Compact status clipping corrected. Interactive balance, DPI and frame times still need playtesting.

## 2026-12-22 - v1.0.0 Prism laser and Windows distribution

- Supersedes rapid four-shot at level 3. Laser uses the shared wall raycast, 1.25 map diagonals total, three reflections, one damage and reflected self-hit. Both inputs use positions captured before recoil. HUD, upgrade art, instructions, guide and team handoff updated.
- Windows Qt 6.10.0 MinGW 13.1 Release: cmake --build build -j 4 and build/TankCoreTests.exe passed all 29 functions. testLaserPath covers reflected hits, corners, range, walls and bounce limit. Offscreen preview checked the actual path and draft card.
- packaging/package.ps1 -QtBin D:/Qt/6.10.0/mingw_64/bin -MingwBin D:/Qt/Tools/mingw1310_64/bin built a self-extracting EXE and ZIP. Independent PATH smoke test verified packaged Qt libraries, platform plugin and responsive launcher window. Interactive play balance and high DPI remain unmeasured.

Windows release follow-up: remote build and tests passed. Windows Server 2022 tar rejected the NSIS LZMA archive. Prefer 7-Zip on the runner and retain tar for compatible local hosts.
