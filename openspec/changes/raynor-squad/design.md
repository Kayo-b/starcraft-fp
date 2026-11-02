## Context

`fp_squads.h` drives three squads with ordinary player commands. Its Alpha squad takes every order. The mission engine
already uses location names for conventions ("FP Hero"). Raynor's unit, `Hero_Jim_Raynor_Marine`, is StarCraft's own:
the mission uses its data unchanged (local game data, never committed).

## Goals / Non-Goals

**Goals:** a hero leading a squad in a mission, controlled from the same keyed menu; one mission that plays it.

**Non-Goals:** reinforcements joining the squad during a mission (an `fp: squad LOCATION` directive later); several
squads in a mission.

## Decisions

**D1. "FP Squad" names the squad.** The same convention as "FP Hero": a mission author puts the units there in StarEdit.
Joining every combat unit of the player instead would sweep a campaign-sized army into one following blob.

**D2. The mission squad is Alpha.** It already takes every order. Escort is limited to "follow me". It starts on follow.
Auto-join is off, so units the triggers give the player later stay their own.

**D3. Squad on the menu's first page, key 4.** The support calls keep 1-3, the same as their direct keys. The squad page
is lettered like every page below the first.

**D4. Stim by StarCraft's rule.** `unit_can_use_tech` already encodes "heroes need no research". The G key and its message
use it.

**D5. The mission.** Raynor's numbers are StarCraft's hero data, so he is "stronger than a regular Marine" without any
kit tuning. The waves come from a preserved trigger with a 40 s Wait and `fp: hunt Spawn`, so they always find the
squad. Clearing the crossing is a Bring condition (Zerg men at most 0), and it grants the airstrike.

## Risks / Trade-offs

- The Wait in the Zerg player's wave trigger holds that player's other triggers too (StarCraft's rule). The mission
  gives player 8 no others.
