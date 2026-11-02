## Context

`first-play-check` left `main` with all suites and window self-tests green. The review looked for what the tests did
not exercise: missions with more than two players, alliances, flyers, and input from files and the network.

## Goals / Non-Goals

**Goals:** fix every defect found, each with a test that fails without the fix. Keep the simulation deterministic
and the two games of a match in lockstep.

**Non-Goals:** new features. Performance work in the renderer (its golden views are unchanged).

## Decisions

**D1. Hostility is StarCraft's alliance table.** `Game::hostile(me, owner)` is true for one of the eight players who
is not `me` and with whom `me` is not allied (`alliances[me][owner] == 0`). Neutral units are never hostile. The
client's targeting (`Fps::is_enemy`) and the simulation's shot (`kMsgShoot`) both use it, so the aim and the result
cannot disagree. A mission's Set Alliance Status changes the table in both games alike.

**D2. The weapon fits the target.** OpenBW's own rule (`unit_target_weapon`): the air weapon for a flyer, the ground
weapon otherwise. The free-movement hero keeps one cooldown for both weapons, set on both on every shot, so switching
targets cannot double the rate of fire. The hero's weapon tuning scales both entries, once per weapon id.

**D3. Behaviour asks the soldier's player.** A unit senses the hero only while its player is hostile to the hero's
(`hostile(e->owner, me)`). Calm allied units are left to StarCraft. A hunter whose player became allied walks back
to its post.

**D4. Untrusted files stop at the boundary.** A recording's setup is checked when loaded (mode 0-2, two different
slots below 8). An action record from a slot past 11 ends the readable part, as a cut file does. The
command buffer drops what does not fit and the message is not sent.

**D5. Protocol 10.** D1-D3 change what the simulation does with the same commands, so recordings and peers of
protocol 9 are refused.

## Risks / Trade-offs

- A mission that relied on shooting allied units (none of the bundled ones) no longer can. StarCraft does not let
  units attack allies on their own either.
