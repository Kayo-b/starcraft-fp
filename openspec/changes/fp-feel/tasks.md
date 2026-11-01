# Tasks

## 1. Branch

- [x] 1.1 Create branch `fp-feel` off `main`; verify with `git branch --show-current`.

## 2. Movement default and speed

- [x] 2.1 Make free movement the `--fps` default, add `--fps-order-move`, keep `--fps-move-shoot` as an alias, and update the usage text and file header; verify `./run.sh --fps` starts in free movement (FPS self-test) and `--fps-order-move` still selects order mode.
- [x] 2.2 Scale the free top speed by `--speed` (D4) in `move_step` and the prediction; add an `fp_fpstest` check that `--speed 180` reaches about 384 px/s; verify `make test`.

## 3. Collision

- [x] 3.1 Implement D1/D2 in `Fps::stands` (blockers at the new position not already intersecting at the old one); verify it builds and `fp_fpstest`'s existing movement checks still pass.
- [x] 3.2 Add `fp_fpstest` checks: the hero stops at a Supply Depot, stops at an idle enemy Marine, slides along a building, walks through its own SCV, and walks out of a unit it overlaps; verify they pass.
- [x] 3.3 Bump `kProtocol` to 6; run `fp_nettest` and verify every session still holds the same state on all frames, with the camera check passing.

## 4. Combat feedback

- [x] 4.1 Add `Renderer::project` (D7); verify by a self-test check that a unit's projected point lies inside its drawn billboard.
- [x] 4.2 Draw tracers, impact puffs and the hit marker (D6); extend the FPS self-test: after the kill, a tracer was drawn for each shot, a puff appeared and the hit marker was red; after the miss, no hit marker.
- [x] 4.3 Draw the directional damage indicator and the low-HP effect; extend the FPS self-test: an enemy spawned behind the hero hits it and the indicator points to the bottom edge; at under 30% HP the effect is on.

## 5. HUD

- [x] 5.1 Add the TopDown minimap variant with a view cone (D8) and draw it in first person with a hero; verify `fp_topdowntest` still passes and an FPS self-test check finds the minimap and the cone at the hero.
- [x] 5.2 Add the compass strip; verify an FPS self-test check that the heading shown matches the camera heading.
- [x] 5.3 Add the help overlay on H in every mode (D9); verify FPS and sandbox self-test checks that H toggles it.
- [x] 5.4 Add `--fov` and `--sens` with their limits; verify the usage text lists them and `--fov 90` sets the renderer's FOV (self-test check).

## 6. Docs and integration

- [x] 6.1 Update the README (FPS section: default movement, collision, feedback, HUD, options) and `docs/PLAN.md` (M7-M9 done through `fp-feel`, M10 dropped, roadmap row 1); verify the README's commands match the usage text.
- [x] 6.2 Run `make test`, every window self-test (replay, sandbox, FPS, inspect, host and joiner, watch) and `--autotest`, and `tools/golden.sh` before/after; verify all pass, the golden views are unchanged (no HUD there), and the autotest frame time stays within 10% of the baseline's 3.7 ms.
- [ ] 6.3 Commit on `fp-feel` and merge to `main`; verify `git log main` shows the merge.

## Workflow follow-up

- Archive with `/opsx:archive`, then ask the user for a play check of the feel (collision, feedback, HUD).
