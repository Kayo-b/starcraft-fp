# Design

## Context

See proposal.md. `Director` and `Squads` act through `Game::select/train/build/...` for `Game::owner()`, the local
player. In a single-player game `Game::act_` is a plain `action_functions`, whose `action_*` calls take the acting player
as an argument. `Fps` in versus mode keeps a hero per player. A hero's trigger mode decides whether it fights on its own
(`kTriggerFree`).

## Decisions

**D1. Commands as a player.** `Game` gains `select_as`, `train_as`, `build_as`, `research_as`, `upgrade_as`,
`order_as`, `smart_as`, `hold_as`, `selection_of` and per-player supply. For the local player they are the existing
commands. For another player they call `action_*` directly, which is allowed only without a network (a two-player game
has no AI). `Director` and `Squads` take the player they act for. *Alternative:* a second `Game` command channel for the
AI. Rejected: an AI exists only in single-player games, where nothing needs to travel.

**D2. The AI is a script over the director (`fp_ai.h`):** the list per step (minute marks), its squads (production to
Alpha, Bravo defending), a wave state machine (gathering → attacking → returning), and its hero switched to fight on its
own (`Fps::set_free(slot)`) and ordered with the wave. It ticks after the player's director and squads.

**D3. Multiplayer defaults:** `Args::director` defaults on for `--host`/`--join`; `--no-director` turns it off. The race
check makes the director a no-op for non-Terran players, with a console message and a HUD note.

**D4. Difficulty** is three numbers (first wave, interval, size), with no hidden bonuses.

## Risks / Trade-offs

- [The AI is predictable] → It is a first opponent; the steps and waves are data, easy to vary later.
- [The AI's direct actions are not recorded] → Skirmish games are not recorded (`--record` is refused with
  `--skirmish`), as before.
