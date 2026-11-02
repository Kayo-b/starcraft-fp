## Why

The user asked for an adversarial review of the whole project as it is on `main` after `first-play-check`, with the
fixes applied, and play tests for single player and multiplayer. The review read every gameplay module (game, FPS
layer, mission engine, support, behaviour, director, squads, AI, network, recordings, command menu) looking for
wrong results, crashes and untrusted input. It found these defects:

- The hero could only target units of the game's first enemy slot. A StarEdit mission with two or more computer
  enemies left all but one of them untargetable, and a unit of a player the hero is allied with stayed a target.
- The hero fired its ground weapon at flyers. A hero without an air weapon (a Zealot) could still shoot one.
- In a mission, computer players allied with the hero's player still noticed, chased and hunted the hero.
- The airstrike's Wraiths could be sent after units that are loaded, hidden, invincible or undetected.
- A damaged or foreign `.fpr` recording could name player slots past the game's tables (out-of-bounds reads).
- The command buffer had no bound, and a stale hash record in a recording blocked every command after it.

## What Changes

- The hero's targets are the units of every player its player is not allied with (StarCraft's alliance table), in
  the client's aim and in the simulation's shot alike. Neutral units never are. The damage indicator and the HUD's
  owner label use the same rule.
- The hero fires the weapon that fits the target: the air weapon at flyers, the ground weapon otherwise. A target its
  weapon cannot hit is no target. One cooldown covers both weapons, and the hero tuning scales both.
- Enemy behaviour only senses and chases for players hostile to the hero's player. A hunt ends when its player
  becomes allied.
- The airstrike only picks targets it can attack.
- Recordings with an impossible setup are refused when loaded. Commands from slots past 11 end the readable part.
- `ActionWriter` refuses overflowing messages. Playback skips hash records of frames already past.
- `kProtocol` 10: the shot and behaviour rules changed in the simulation.
- Play tests: new headless checks for each fix, then every window self-test (replay, sandbox, FPS, inspect,
  director, skirmish, mission, host and join, watch).

## Capabilities

### New Capabilities
None.

### Modified Capabilities
- `fp-combat`: targets are every non-allied player's units; the weapon fits the target.
- `enemy-behavior`: allies of the hero's player leave it alone.
- `support-calls`: the airstrike attacks only what it can.
- `game-recording`: damaged recordings are refused.

## Impact

`src/fp_game.h`, `src/fp_fps.h`, `src/fp_behavior.h`, `src/fp_support.h`, `src/fp_feedback.h`, `src/fp_replay.h`,
`src/fp_net.h`, `src/fp_squads.h`, `src/fp_play.cpp`; tests in `fp_fpstest`, `fp_trigtest`, `fp_gametest`.
Recordings made by protocol 9 are refused, as for every protocol bump.
