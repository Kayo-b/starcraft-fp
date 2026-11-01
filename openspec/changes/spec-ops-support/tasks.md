# Tasks

## 1. Branch

- [x] 1.1 Create branch `fp-spec-ops-support` off `main`; verify with `git branch --show-current`.

## 2. Directives and kit

- [x] 2.1 `src/fp_support.h`: the directive parser (D4) wired to `Mission::on_comment`, charges and cooldowns per player, unknown directives reported; verify `fp_trigtest` checks: two directives in one comment, a plain comment, a grant on an objective's trigger, a typo reported while the next directive applies.
- [x] 2.2 Kit in `Fps` (D5): `set_kit`, damage in the shot, heal, the stim command with StarCraft's checks, stim effects on cooldown and speed; verify `fp_trigtest`: 9 damage to a Zergling after "damage 150", heal to full, stim with and without the research (HP, timer, speed, cooldown).

## 3. Support calls

- [x] 3.1 The call command and its checks (charges, cooldown, hero alive), scan (D2); verify `fp_trigtest`: no charges refused, cooldown refused then accepted, a scan's Scanner Sweep at the point.
- [x] 3.2 Supply drop and airstrike (D2, D3), `Mission::forget`; verify `fp_trigtest`: the drop heals the hero and the Dropship is gone afterwards; the airstrike kills two Zerglings, the kills count for the player, the Wraiths leave and count as neither units nor deaths.
- [x] 3.3 State hash and `kProtocol` 7; verify two runs with the same calls agree on every frame (`fp_trigtest`), and `fp_nettest` still passes.

## 4. In first person

- [x] 4.1 `fp_play`: Support in mission games, keys 1-3 and G, the support panel, refusals as HUD messages; the demo mission grants support (scan 1, drop 1, airstrike 1) and researches stim; verify the mission self-test: key 1 makes a scan, the panel's charges drop.
- [x] 4.2 The command wheel (D6): hold C, mouse selection, release/LMB confirm, RMB cancel, its drawing; verify the mission self-test: an airstrike through the wheel, and a cancelled drop.

## 5. Docs and integration

- [x] 5.1 README (directives, support, kit, wheel), `docs/PLAN.md` roadmap row 3; verify the README's directive list matches the parser's.
- [x] 5.2 `make test`, every window self-test, `--autotest`, golden views; verify all pass and golden views are unchanged.
- [ ] 5.3 Commit on `fp-spec-ops-support`, merge to `main`; verify `git log main`.

## Workflow follow-up

- Archive with `/opsx:archive`, then ask the user for a play check of the support calls and the wheel.
