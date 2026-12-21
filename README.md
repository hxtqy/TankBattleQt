# TankBattleQt

C++17 + Qt Widgets 2D Tank Battle, created as a course-design project.

**Current status: Phase 0 — smoke-test harness only.** The window, fixed-step
loop, input HUD, UTF-8 rendering, and deployment path are in place. Maze,
tanks, bullets, ricochet, collision, and AI gameplay are intentionally not
implemented yet.

## Requirements

- CMake **3.16+** and a C++17 compiler
- Qt **Widgets** (Qt 6 preferred; Qt 5 is a build-time fallback)
- A matching Qt compiler kit, for example Qt 6.10.0 MinGW 64-bit + MinGW 13.1.0

`CMakeLists.txt` does not hardcode a Qt path. CMake detects Qt6 first, then Qt5.

## Build — verified local toolchain (Qt 6.10.0 + MinGW 13.1.0 + Ninja)

Run from the repository root in PowerShell:

```powershell
$env:PATH = "D:\Qt\Tools\mingw1310_64\bin;D:\Qt\6.10.0\mingw_64\bin;$env:PATH"

& "D:\Qt\Tools\CMake_64\bin\cmake.exe" -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH=D:/Qt/6.10.0/mingw_64 `
  -DCMAKE_C_COMPILER=D:/Qt/Tools/mingw1310_64/bin/gcc.exe `
  -DCMAKE_CXX_COMPILER=D:/Qt/Tools/mingw1310_64/bin/g++.exe `
  -DCMAKE_MAKE_PROGRAM=D:/Qt/Tools/Ninja/ninja.exe

& "D:\Qt\Tools\CMake_64\bin\cmake.exe" --build build

& "D:\Qt\6.10.0\mingw_64\bin\windeployqt6.exe" --release "build\TankBattleQt.exe"
```

Generic build for another Qt kit:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=<path-to-Qt-kit>
cmake --build build
<path-to-Qt-kit>\bin\windeployqt6.exe --release build\TankBattleQt.exe
```

Use `windeployqt.exe` instead of `windeployqt6.exe` for a Qt 5 kit. Keep the
build directory out of source (`build/` is ignored).

## Run

- Double-click `run_local.bat` (a local, git-ignored launcher that prepends the
  verified MinGW/Qt runtime paths), or
- run `build\TankBattleQt.exe` directly after deployment.

## Phase 0 controls

| Input | Smoke-test effect |
|---|---|
| `Left` / `Right`, or `A` / `D` | Rotate the vector tank placeholder |
| Left mouse button | Highlight `LMB`; clicking also focuses the canvas |
| `M` | Highlight P1 fallback `M` |
| `W` `S` `A` `D` | Highlight P2 movement keys |
| `Q` | Highlight P2 fire key |
| `Esc` | Toggle the PAUSED overlay |

The HUD also displays the live cursor position inside the canvas, `LMB` state,
FPS, and frame time. Moving the cursor outside the canvas shows `outside`.

## Project layout

```text
src/
  core/      Pure C++17 constants and input/state types (no Qt headers)
  render/    GameCanvas: QWidget + QPainter smoke rendering and input HUD
  ui/        MainWindow: top-level Qt window
  ai/        Placeholder for the later A* phase
assets/      Placeholder for later assets
config/      Placeholder for local configuration (api_secrets.json is ignored)
```

See [DEV_LOG.md](DEV_LOG.md) for the verified build/deploy record and Phase 1
entry criteria. This repository uses the shared project rules in
[AGENTS.md](AGENTS.md) and `.dsh/skills/`.
