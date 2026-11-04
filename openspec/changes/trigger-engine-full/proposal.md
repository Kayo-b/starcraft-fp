## Why

Roadmap row 8, Use Map Settings compatibility. The engine runs the spec-ops subset of StarCraft's triggers, and a map
using anything else plays with it reported and skipped. Most of what is left:
- **Conditions:** the "most / least / score" family: Command the Most and Least (also at a location), Most and Least
  Kills, Highest and Lowest Score, Most and Least Resources, Score.
- **Actions:** Set Score, Set Doodad State, Modify Unit Hangar Count, Pause Game, Unpause Game.

The user asked the roadmap to go on with the recommended options.

## What Changes

- **Scores.** Every player has StarCraft's score types:
  - Units and Buildings: OpenBW's own build scores.
  - Kills and Razings: the destroy score of every unit and building the player killed, from the kill counts the
    engine keeps.
  - Custom.
  - Totals: Units and Buildings, Kills and Razings, and Total (all five).
  - Set Score adds to, subtracts from or sets any type. The scores are part of the state hash.
- **The eleven conditions.**
  - "Most" and "least" compare the current player with every other player still in the game. It must have strictly
    more (or fewer), so a tie is false.
  - Score compares a score type with a number.
- **Set Doodad State** stays unsupported and is reported with its reason: OpenBW runs no traps or doors. Their orders
  (`HiddenGun`, `OpenDoor`...) stop it with an error, so a map that holds a trap cannot run at all, whatever its
  triggers. This was found while building: the plan had been to switch traps on and off.
- **Modify Unit Hangar Count** adds Interceptors or Scarabs to the player's Carriers and Reavers at a location, up to
  their capacity.
- **Pause Game and Unpause Game** are accepted and do nothing: in first person the player keeps control during a
  map's cinematics, as with Center View.
- **Run AI Script** (other than shared vision) stays unsupported until the AI script interpreter (row 9). It is now the
  spec's example of an unsupported action.
- **Six parity maps** for 1.16.1: most and least, a tie, most at a location, resources, score, kills. Each gets a row
  in `docs/PARITY.md`, not checked yet.

## Capabilities

### New Capabilities
None.

### Modified Capabilities
- `trigger-engine`: the conditions, Set Score, Modify Unit Hangar Count, Pause and Unpause Game, the unsupported
  example (Set Doodad State reported with its reason), the parity maps.

## Impact

- **Code:** `src/fp_mission.h`, `src/fp_chk.h` (names), `src/fp_parity.h`, `src/fp_trigtest.cpp`, `docs/PARITY.md`.
- **Protocol:** the trigger engine runs in the step and its state is hashed, so new state (the score adjustments)
  goes into the hash. `kProtocol` goes 12 → 13, since an older build would run these maps differently.
