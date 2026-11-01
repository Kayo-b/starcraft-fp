# Design

## Context

See proposal.md. In OpenBW, `next_frame()` runs `process_frame()` and then `process_triggers()`. That loop walks
`st.running_triggers[player]`, which the TRIG loader fills for human ("occupied") players only.
`test_trigger_condition` and `execute_trigger_action` are non-virtual switches that `error()` on anything unknown. The
loader reads MRGN, STR, TRIG, UPRP and every player's UNIT entries when the game is "use map settings" (victory
condition, starting units and tournament mode all 0), which `Game::open(fps=true)` already sets. OpenBW keeps no
death or kill counts per player and unit type. `unit_t::last_attacking_player` exists.

Constraint (`openspec/config.yaml`): the 1.16.1 executable is reference only. Trigger semantics here come from the
public scenario format documentation and OpenBW's code, written as the behaviour notes in the spec. The parity maps
check them against the real game.

## Goals / Non-Goals

**Goals:** missions authored in StarEdit play; a 1.16.1 check that needs no access to the game's memory; melee games
untouched.

**Non-Goals:** AI scripts (campaign-ai), EUD tricks, leaderboards, sounds and portraits, pausing the game from
triggers, `fp:` directives (change 3), enemy behaviour (change 4).

## Decisions

**D1. Our own loop beside OpenBW's, without patching OpenBW.** For a mission, after the map loads, every player's
`running_triggers` list is emptied, so OpenBW's `process_triggers` finds nothing to run, and our engine keeps its own
list per player (humans and computer players). `Game` gains an after-frame hook, called inside `step()` right after
`next_frame()`, in the same position as OpenBW's loop. Our engine keeps its own timer and wait state rather than
`st.trigger_timer` / `st.trigger_waiting`, which OpenBW's loop still changes each frame. *Alternative:* patch
`bwgame.h`. Rejected: OpenBW is an outside checkout, not part of this repository.

**D2. Reuse OpenBW's helpers where they are right, and reimplement where they are not.** `trigger_players_pred`,
`trigger_bring_count`, `trigger_create_unit`, `trigger_count_comparison` and `find_units` are reused. Unit counting is
reimplemented: OpenBW's `trigger_command_count` reads `unit_counts[owner]` instead of `[p]` for a specific unit type,
counting the triggering player's units. Elapsed Time is reimplemented too: OpenBW compares it against the frame number.
We use game seconds of 15 frames, to be confirmed by parity map P-time.

**D3. Deaths are seen, not hooked.** OpenBW's `on_kill_unit` cannot be overridden through `game_player`. After each
frame the engine compares the units alive now with the units alive before. A unit that died since adds a death for its
owner and type, and a kill for its `last_attacking_player` (when that is a player 0-7). Units our own Remove Unit
actions take are marked first and not counted.

**D4. Mission setup is `Game::open_mission`.** It loads the map in use-map-settings mode, keeps the OWNR/FORC setup,
makes the first human slot the local player, closes the other human slots and keeps computer slots as computer players.
Races: the map's, with "user select"/"random" becoming Terran.

**D5. The hero is adopted, not spawned.** `Fps` gains a mission mode: no waves, no respawn, the hero picked by the rule
in the spec. The tuning applies to the hero alone: in this mode, fire rate and range are applied in the free-movement
shot path (`on_message` / `reaches`) instead of by writing `weapon_type_t`. Free movement only: order-driven mode would
need OpenBW's attack code to read tuned data. With `--fps-order-move`, a mission plays untuned and says so.

**D6. Parity maps are self-checking.** `src/fp_chk.h` reads a scenario's sections, replaces OWNR, SIDE, FORC, MRGN,
STR, UNIT and TRIG, and writes the result raw (for `load_map_data`) or as an MPQ (`.scm`). The MPQ has one file,
"staredit\scenario.chk", whose sectors are stored raw under the compress flag; OpenBW and Storm both read that. VCOD,
terrain and the remaining sections come from the stock base map (Bottleneck, from `MAPS_DIR`), so the maps are local-only
like any Blizzard data. Each map's player 1 triggers end in Victory when the tested behaviour holds and in Defeat on an
Elapsed Time timeout. The same file run in 1.16.1 shows which way it went. *Alternative:* compare 1.16.1's memory
frame by frame (BWAPI-style injection). Rejected for now: it needs code injected into the game, and outcomes are enough
for trigger semantics.

**D7. HUD texts.** The engine keeps the messages and objectives addressed to the local player. `fp_play` draws them.
StarCraft's control codes (bytes 0x01-0x1F, used for colours and alignment) are removed, and `\r\n` splits lines.

## Risks / Trade-offs

- [The 31-frame trigger period and 42 ms wait step come from OpenBW, not 1.16.1 measurements] → Parity maps P-wait
  and P-order time them against the real game.
- [Deaths detected one frame late for units removed by OpenBW mid-frame] → Detection runs after the full frame,
  before the triggers, which is when triggers can first see a death.
- [A 1.16.1 run has to be done by a person] → `docs/PARITY.md` records it, and the headless half runs on every `make
  test`.

## Migration Plan

New mode only. Wave, sandbox and multiplayer games load as before.
