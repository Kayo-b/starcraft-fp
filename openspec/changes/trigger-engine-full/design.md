# Design

## Context

- **The engine** (`fp_mission.h`) runs after each OpenBW frame. It keeps deaths and kills per player and type: a unit
  gone since the last frame is a death for its owner and a kill for its `last_attacking_player`.
- **OpenBW** keeps `unit_score` and `building_score` per player (the build score of what was made).
- **OpenBW's trigger code** covers only the melee subset, so the new conditions follow the public scenario format
  documentation. The parity maps then check them against 1.16.1 by hand.

## Goals / Non-Goals

**Goals:**
- Every condition and action of the scenario format runs or is deliberately accepted, except Run AI Script (row 9) and
  Set Doodad State (OpenBW).

**Non-Goals:**
- AI scripts beyond shared vision.
- Traps and doors (OpenBW).
- Pausing the game.

## Decisions

1. **Score types** (the condition's and action's type byte): 0 Total, 1 Units, 2 Buildings, 3 Units and Buildings,
   4 Kills, 5 Razings, 6 Kills and Razings, 7 Custom.
   - Base values: Units and Buildings are OpenBW's. Kills sum destroy score × kills over non-building types; Razings
     do the same over buildings. Custom is 0.
   - Each type's value is its base plus an adjustment of its own (`score_add_`, hashed).
   - Sums: Total = Units + Buildings + Kills + Razings + Custom; Units and Buildings, and Kills and Razings, are their
     two parts. Each sum has its own adjustment too.
   - Set Score of type t sets t's adjustment so the score becomes the modified value.
   - Rejected: copying scores into our own counters. That would drift from OpenBW's unit and building scores.
2. **Most and least.**
   - The current player's value against every other player 0–7 still in the game (`in_game`). Strictly more for
     "most", strictly less for "least", so ties are false.
   - Values compared:
     - Command: completed units of the group;
     - At: units of the group in the location, counted as Bring counts them;
     - Kills: the kill table;
     - Score: a score type;
     - Resources: ore, gas or both, the condition's resource byte.
   - The tie rule is the one to check in 1.16.1: parity map `most-tie`.
3. **Set Doodad State stays unsupported** (found while building). The plan was to switch a trap's
   `status_flag_disabled`, but OpenBW runs no traps: a trap's order (`HiddenGun`) stops the game with an error on its
   first frame, as `OpenDoor` and `CloseDoor` do. The action is reported as "Set Doodad State (OpenBW runs no traps or
   doors)". A map holding a trap cannot be played at all until OpenBW runs them.
4. **Modify Unit Hangar Count** (`group2_n` the number to add, `num_n` how many units, 0 all). For each Carrier or
   Reaver of the player and type at the location, up to its capacity:
   - create an Interceptor or Scarab, finish it and complete it;
   - hide it, make the Carrier or Reaver its parent, put it inside and count it.

   This is how OpenBW's hangar order stores a finished fighter.
5. **Pause and Unpause Game** join the actions without effect in first person.
6. **The unsupported example.** The test and the spec use Run AI Script with an id that isn't shared vision, and the
   condition Mission Briefing, which is for briefings only.

## Risks / Trade-offs

- **The rules may differ from 1.16.1.** If the tie rule, the score formula (Total's parts) or the players compared turn
  out different, the parity maps show it, and the rule changes with its map.
- **Hidden fighters.** A fighter created hidden inside its Carrier relies on OpenBW's fighter fields being enough. The
  test sends the Carrier to attack with them.
