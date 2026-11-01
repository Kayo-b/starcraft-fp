# Design

## Context

See proposal.md. Missions run StarCraft triggers in our engine (`Mission`), the hero in `Fps` (mission mode), support and
directives in `Support`. Computer players' units otherwise sit in OpenBW's idle "guard" behaviour: they attack enemies
within acquisition range and stop when the target dies or leaves. OpenBW gives `unit_sight_range`,
`get_ground_height_at`, `set_unit_order` (to a position or a unit) and `last_attacking_player`.

## Goals / Non-Goals

**Goals:** stealth, alarm and escape that come out of a few rules; nothing for the author to set up beyond placing
units (directives for the exceptions); deterministic.

**Non-Goals:** building, economy or tactics (that is the AI of changes 5-9); flyers; behaviour toward other units than
the hero (StarCraft's own acquisition handles that).

## Decisions

**D1. `Behavior` (fp_behavior.h)**, one per mission, ticked after `Support` every frame and acting every 6th. It tracks
the computer players' eligible units by id: post, state (calm, alert, returning, hold, hunt), patrol target (when it had
a Patrol order), and last-contact frame. New eligible units get a post when first seen. *Alternative:* in `Mission`.
Rejected: triggers and behaviour change for different reasons.

**D2. Senses, all from simulation state.** Sight: distance ≤ `unit_sight_range` and `get_ground_height_at(hero) ≤
get_ground_height_at(unit)`. Hearing: `Fps` counts the hero's shots (direct mode and order mode alike, via `shots` and
`misses`). Behavior keeps the count it saw last, and a new shot alerts units within 384 px of the hero. Hit: the
unit's HP or shields fell while `last_attacking_player` is the hero's player.

**D3. Alarm by flood** from each newly alerted unit to its player's eligible units within 320 px, in id order, within
the same tick. Last known position: the hero's position whenever any alerted unit sees it, or hears it.

**D4. Orders.** Alert: attack-move to the last known position, re-issued every 24 frames, and only when the unit is not
attacking a unit (so OpenBW's targeting keeps working). Returning: move to the post, then calm (patrol units get their
Patrol order back). Hold: `HoldPosition` once. Hunt: attack-move to the hero every 24 frames.

**D5. Directives** reach `Behavior` through a hook on `Support`'s directive runner: names it does not know go to the
extra handler before being reported.

**D6. Missions in code (`fp_missions.h`).** Outpost Raid is a `MissionMap` over Bottleneck, its key points snapped to
walkable ground reachable from the insertion point, as `parity_spots` does. `tools/missions.cpp` writes it and the demo
mission. The demo moves here from `fp_parity.h`, and `parity_maps` writes parity maps only.

**D7. `kProtocol` 8.**

## Risks / Trade-offs

- [Units on a ramp's high end see down, and units below never see up, even close] → StarCraft's own rule for ground
  units. Hearing and being hit still alert them.
- [Attack-moving squads can clump at the last known position] → They spread when they find the hero (OpenBW's
  targeting), and calm down after 10 s.
- [Outpost Raid's buildings must be placeable where the generator puts them] → `fp_trigtest` checks that every unit the
  mission defines exists after load.

## Migration Plan

New behaviour in missions only. Wave and multiplayer games are unchanged.
