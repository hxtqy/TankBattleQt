---
name: cpp-qt-tank-guardrails
description: Use before editing, building, debugging, or reviewing the C++17/Qt Widgets Tank Battle project — enforces core/render separation, CMake/Qt build hygiene, input and fixed-step loop discipline, continuous ricochet physics, and small verified changes.
---

# C++/Qt Tank Battle Guardrails

## 1. Architecture — Core vs Render
- `src/core/`: pure C++17 simulation and logic only — math, maze, tank/bullet state, collision, ricochet, A* AI, rules. It compiles and tests without a GUI.
- `src/render/`: Qt Widgets presentation — `QWidget`/`QPainter`, sprites, HUD, viewport-to-world mapping. It reads core state and never owns game rules.
- `src/ui/`: menus, dialogs, settings, key-binding screens.
- Dependencies point one way: `ui`/`render` -> `core`; `core` includes standard-library headers only (no `QWidget`, `QPainter`, `QApplication`, no render/ui headers).
- Keep simulation deterministic: no wall-clock calls, Qt events, or `rand()` inside `core`. Pass input commands and `dt` in; pass state out.

## 2. CMake / Qt Build Hygiene
- Use one CMake build, C++17 (`CMAKE_CXX_STANDARD 17`, `CMAKE_CXX_STANDARD_REQUIRED ON`, `CMAKE_CXX_EXTENSIONS OFF`).
- Try Qt6 first (`find_package(Qt6 COMPONENTS Widgets QUIET)`), fall back to Qt5 (`find_package(Qt5 COMPONENTS Widgets REQUIRED)`); link the imported target (`Qt6::Widgets` or `Qt5::Widgets`), not raw include/link flags.
- Enable `CMAKE_AUTOMOC ON`; enable `AUTOUIC`/`AUTORCC` only when `.ui`/`.qrc` files exist. Add sources to the existing target; do not add a second build system.
- On MSVC add `/utf-8` to the target's compile options so mixed Chinese/English UI literals compile correctly. Use `tr()`/`QStringLiteral` for user-visible text.
- Resolve paths from the CMake source/target directories; resolve runtime assets via Qt resources or a configured path, not working-directory assumptions. No machine-specific absolute paths.
- Keep build directories out of source (`build/`), and fix compiler errors before layering more code.

## 3. Input and Frame Loop
- Fixed simulation step (e.g. 1/60 s) with an accumulator; clamp frame `dt` to `[0, 0.05]` s before stepping so a stall cannot tunnel entities through walls.
- Track held keys in `QSet<int>`; ignore auto-repeat (`event->isAutoRepeat()`), and clear the set on `focusOutEvent`/window deactivation so keys never stick.
- Set `Qt::StrongFocus` on the game viewport; on LMB click call `setFocus()` and route mouse state only to the viewport. Handle press/release symmetrically.
- Fire on an edge-triggered, non-repeat press plus a simulation-time cooldown; never spawn one bullet per key-repeat or per paint.
- Paint only in `paintEvent`, with `QPainter::Antialiasing` enabled; rely on Qt double buffering (or blit a `QImage`/`QPixmap`) and call `update()` to request a frame. Never paint from input handlers.

## 4. 2D Physics and Ricochet
- Tanks are circles, walls AABBs. Resolve circle-vs-AABB with the closest point: push out along the surface normal, then project velocity onto the tangent so the tank slides along walls; iterate a few times for corners and stop when penetration is gone. Avoid axis-snapping that ignores the 360° heading.
- Bullets use continuous collision, not one end-of-step sample: advance in substeps no larger than half the smallest wall thickness and bullet radius, or sweep the segment and take the earliest hit. Fast bullets must never tunnel through thin walls.
- Reflect only when moving into the surface: if `dot(v, n) < 0`, set `v -= 2 * dot(v, n) * n`; push the bullet out along the normal. Ignore back-facing contacts and cap bounces/substeps per frame to prevent double reflections at corners.
- Spawn each bullet clear of its owner: offset by `ownerRadius + bulletRadius + margin` along the firing direction. Store the owner id and a grace timer of about 80–120 ms.
- During the grace timer and while the bullet still overlaps the owner, ignore owner collision. After that window, a wall-reflected bullet must be able to damage its owner. Use time/clearance, not "bounce count == 0".
- Keep maze generation seedable (`std::mt19937` + stored seed) so maze/collision bugs reproduce deterministically; log the seed when a run starts.

## 5. Change Discipline
- Implement only the current phase; no speculative files, menu items, AI, or extension hooks from later phases.
- Touch the smallest set of files; no unrelated refactors, formatting sweeps, or renames. Preserve existing user work.
- After each logical step run the actual configure/build (and the relevant test or smoke launch). Record exact commands and results in `DEV_LOG.md`.
- On any bug or build/test failure: load `systematic-debugging`, reproduce, find root cause, and add a failing check before fixing. Before any completion claim: load `verification-before-completion` and run fresh verification.
