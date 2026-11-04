## Why

Roadmap row 7.10. Since 7.6 a skirmish player can be any race, but the AI opponent always plays Terran: its build script
names Terran units. The user asked the roadmap to go on with the recommended options.

## What Changes

- **The AI plays a race.** `--enemy R` sets it in a skirmish. Without `--enemy` the AI stays Terran, as now: `--enemy`'s
  default, Protoss, belongs to the FPS wave mode.
- **A build script for each race**, of the same shape: a basic unit kept up from the start, a second unit and an
  upgrade at 3 minutes, a heavier unit for Bravo at 7, and upgrades at 9. Each step goes to the top of its list.
  - Terran: unchanged.
  - Protoss: Zealots; then Dragoons and Singularity Charge; then Reavers and an Observer; then Ground Weapons, Ground
    Armor and Leg Enhancements.
  - Zerg: Zerglings; then Hydralisks and Metabolic Boost; then Lurkers; then Missile Attacks, Carapace and Muscular
    Augments.
- **Same waves, difficulty and hero.** Its hero is its race's (Fenix, the Hunter Killer).
- **Tests.**
  - `fp_aitest` runs a Protoss and a Zerg AI ten minutes against a passive player: its steps are built, and a wave
    reaches the player's base.
  - The skirmish self-test checks the AI's own race.
  - `tools/playtests.sh` gains a Protoss player against a Zerg AI.

## Capabilities

### New Capabilities
None.

### Modified Capabilities
- `ai-opponent`: the AI's build in steps for each race.
- `skirmish-mode`: `--enemy` picks the AI's race (Terran by default).

## Impact

- Code: `src/fp_ai.h`, `src/fp_aitest.cpp`, `src/fp_play.cpp` (skirmish setup, self-test), `tools/playtests.sh`.
- The AI acts through its director's commands, as before, so the protocol is unchanged.
