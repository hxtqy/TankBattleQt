# AGENTS.md — 2D Tank Battle (C++17 + Qt Widgets)

## Project
Standalone C++17/Qt Widgets 2D tank battle: 360° movement, random maze, ricochet bullets that can self-damage, and an A* bot. Windows-first course-design project built with CMake.

## Tank-project skills (3, at the Phase -1 cap)
- `.dsh/skills/cpp-qt-tank-guardrails/SKILL.md` — read before every C++/Qt edit, build, or review.
- `.dsh/skills/systematic-debugging/SKILL.md` — read on any bug, test failure, or build failure before proposing fixes.
- `.dsh/skills/verification-before-completion/SKILL.md` — read before claiming work is complete, fixed, or passing.
Add no further skills for this project without explicit user approval.

## Phases — implement the current phase only
- **Phase 0 — Smoke:** CMake + Qt skeleton, window opens, core test target builds and runs. No battle features.
- **Phase 1 — Core Battle:** 360° tank movement, random maze, bullet ricochet with self-damage, fixed-step loop, rendering, controls.
- **Phase 2 — Bot + Menu + Settings MVP:** A* bot, main/pause/menu flow, settings.
- **Phase 3 — Optional Extensions:** LLM API integration, Cthulhu content, roguelite items, etc.
**HARD RULE:** Never implement features from a future phase unless explicitly instructed. Ask when scope is ambiguous.

## Workflow
1. Read this file and the local guardrail skill; inspect only the files in scope.
2. Plan the smallest in-scope change. If a build works, capture the baseline result first.
3. Implement one logical step, then configure/build and smoke-test it before continuing.
4. For bugs: reproduce, find the root cause, add a failing check when practical, then make the minimal fix.
5. Verify with fresh commands; report evidence and any unverified gaps plainly.
6. Update `DEV_LOG.md` at the end of every phase, then stop at the phase boundary unless told to continue.

## Hard Rules
- **Secrets and artifacts:** Never commit API keys, tokens, `.env` files, local secret config, or build outputs (`build/`, `build-*/`, `CMakeFiles/`, `*.user`). Add a `.gitignore` covering them before the first commit; load keys from environment variables or ignored local config.
- **Git boundary:** This workspace has no `.git` or `.gitignore` yet; a parent drive-level repository exists. Do not run `git add -A` or commit from a parent directory. Establish the project repository boundary and `.gitignore` in Phase 0.
- **Scope:** No unrelated refactors, formatting sweeps, dependency swaps, or file renames. Preserve user changes. Compile after every logical step.
- **Architecture:** `src/core/` stays pure C++17 with no Qt Widgets/QPainter or display dependencies; Qt rendering lives in `src/render/`; menus/dialogs live in `src/ui/`.
- **Build truth:** Working configure/build/run commands are not verified yet. Phase 0 must discover them and record the exact verified commands in `DEV_LOG.md`; do not claim an unrun command works.
- **Process safety:** Never terminate or restart protected user processes (Magpie, Clash Verge, Codex, DSH) or change system proxy settings as part of this project.

## DEV_LOG.md Contract
At each phase end, append: date, verified configure/build/run commands and outcomes, architecture decisions, bugs (symptom -> root cause -> fix -> verification), tests run, known gaps, and next-phase entry criteria. Keep entries factual; this log feeds the course-design report.
