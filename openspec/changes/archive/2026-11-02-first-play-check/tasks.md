# Tasks

## 1. Branch

- [x] 1.1 Create branch `fp-first-play-check` off `main`; verify with `git branch --show-current`.

## 2. Fog

- [x] 2.1 Refresh the hero's vision when `Fps::steer` moves it to another tile (D1); `kProtocol` 9. In `fp_fpstest`, walk a hero three tiles toward a tile just out of its sight, with no vision refresh in between. Verify the tile is visible in the frame the hero enters range, that the check fails without the fix, and that `fp_nettest` passes.

## 3. Icons

- [x] 3.1 `src/fp_icons.h` (D5) and `Assets::icons()`. In `fp_dirtest`, verify:
  - 390 frames of 36x34;
  - the Marine's frame has opaque pixels, all in the yellow ramp's colours;
  - a truncated GRP or PCX is refused.
  
  Extract the two files into the local data directory (never committed).

## 4. The menu

- [x] 4.1 `src/fp_menu.h` (D2). In `fp_dirtest`, verify:
  - digits pick on the first page, letters below;
  - a counted entry waits for a digit (0 = 10, Shift = keep);
  - Backspace steps back and closes at the first page;
  - unknown keys do nothing.
- [x] 4.2 `fp_play.cpp`: replace the wheel with the menu: the pages (D6), the keys (D3), the aim at the pick (D4), the drawing with icons and states, research and upgrades refused when done. Remove `src/fp_wheel.h` and update the Makefile's header list. Verify that it builds.
- [x] 4.3 Rewrite the mission and skirmish self-tests for the menu:
  - an airstrike with C, 3;
  - cancel with Backspace;
  - Alpha attack after turning the camera, aimed at the new spot;
  - Marines x6 for Alpha;
  - a Bunker placed from Build;
  - Expand;
  - the mouse turns the camera while the menu is open.
  
  Verify both self-tests pass, and take a screenshot of the menu with icons to check by eye.

## 5. Docs and integration

- [x] 5.1 README (the menu's keys, the two icon files to extract) and `docs/PLAN.md` (decision G1 after the play check, the roadmap note); verify the commands shown run.
- [x] 5.2 `make test`, every window self-test, `--autotest`, golden views; verify that all pass and that the golden views are unchanged.
- [x] 5.3 Commit on `fp-first-play-check` and merge to `main`; verify with `git log main`.

## Workflow follow-up

- Archive the change (`openspec archive first-play-check`). Delete the then-empty `command-wheel` spec, and fix the
  Purpose lines of `multiplayer-fp` and `skirmish-mode` that still name the wheel.
- Ask the user to play-check the fog and the menu.
