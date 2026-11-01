# Proposal

## Why

The pieces of the first-person commander game exist (director, squads, wheel, placement), but a multiplayer game
still starts without them, and a skirmish has nobody to fight. This change makes the multiplayer game the one decided in
G1-G9, Terran against Terran, and gives the skirmish an opponent driven by the same director (G9): multiplayer is
playable.

## What Changes

- **Multiplayer games** (`--host` / `--join`) start with the director, squads and command wheel for each player (no
  `--director` needed; `--no-director` turns them off). Terran is the default race, and the director is Terran only, so
  another race plays without it and is told so. Melee rules, hero respawn, F for the top-down view: as before.
- **The AI opponent** (`fp_ai.h`) plays the other side of a skirmish with its own director and squads, acting for its
  player: a build that grows in steps (Marines; then an Academy, Stim Packs, Medics and Firebats; then Siege Tanks),
  attack waves on the player's base (the first after about 6 minutes, then every 3, once enough units are gathered), and
  its hero fights with the waves. `--ai easy|normal|hard` sets the waves' timing and size (normal by default).
- **Acting for any player:** the director's and squads' commands go through `Game`'s commands "as" a player. The local
  player's go out as commands (network, recordings); another player's (the AI, single player only) are applied
  directly.

## Capabilities

### New Capabilities

- `multiplayer-fp`: what a multiplayer game gives each player.
- `ai-opponent`: the skirmish AI: build steps, waves, its hero, difficulty.

### Modified Capabilities

- `skirmish-mode`: the other base is played by the AI.

## Impact

- New `src/fp_ai.h`, `src/fp_aitest.cpp`. `src/fp_game.h` (commands as a player, per-player supply), `src/fp_director.h`
  and `src/fp_squads.h` (act for their player), `src/fp_fps.h` (the AI hero fights on its own), `src/fp_play.cpp`
  (defaults, `--ai`, `--no-director`), Makefile, README, `docs/PLAN.md`.
