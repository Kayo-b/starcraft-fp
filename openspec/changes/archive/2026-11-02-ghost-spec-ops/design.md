## Context

The hero layer (`fp_fps.h`) already runs StarCraft's Stim Packs on the hero alone as a command. OpenBW implements
Personnel Cloaking as the Cloak and Decloak secondary orders, with the energy drain in `update_unit_energy`. Detection
(`unit_is_undetected`) is per player. This change uses only OpenBW's rules and game data; nothing from the 1.16.1
executable is involved. Game data stays local and is never committed.

## Goals / Non-Goals

**Goals:** a Ghost hero that sneaks (cloak) and snipes (scope), with the enemy soldiers reacting the StarCraft way,
deterministic in the simulation.

**Non-Goals:** Lockdown and Nuclear Strike (later, as support or kit directives); scope tuning by directive.

## Decisions

**D1. Cloak is StarCraft's.** A command (`kMsgCloak`) applies `action_cloak`'s checks on the hero alone: a Ghost unit,
`unit_can_use_tech(Personnel_Cloaking)`, not already cloaked, enough energy. It then takes the energy and sets the
Cloak secondary order. Decloak sets Decloak. OpenBW drains energy and decloaks at zero. Going through our channel
rather than the selection keeps the director's and squads' selections out of it.

**D2. The scope is simulation state.** `kMsgScope` sets `Hero::scoped`, which is hashed and only possible for a Ghost.
Damage (×3), range (×1.5), cooldown (×2) and top speed (×0.5) read it in the step, so both games and recordings
agree. The zoom is local and immediate (`scope_wanted`): the field of view drops to a third, and mouse turning scales
with it. Defaults: `Fps::kScopeDamage` 300, `kScopeRange` 150, `kScopeCooldown` 200, `kScopeSpeed` 50,
`kScopeZoom` 3 in `fp_play.cpp`. No options yet.

**D3. Cloaked means unseen and unheard.** Behaviour asks `unit_is_undetected(hero, soldier's player)`. When the hero is
undetected, sight and hearing do not count. Being hit still does: a sniper's victim knows it was shot. The alarm then
spreads to `known_`, the hero's position at the shot. Hunters only re-aim at the hero while they can see it.

**D4. G is the class's ability.** A Ghost cloaks and a Marine or Firebat stims, on the same key. Z is the Ghost's only.

**D5. Outpost Raid is the Ghost's.** Its relay turret, a Missile Turret, is a detector, which gives the cloak a
counter: the airstrike or a careful approach.

## Risks / Trade-offs

- With the default `--range 200`, a Ghost already outranges its sight. The scope's range matters where a scan or an
  ally's vision shows targets further away.
- The scope mask hides the minimap while scoped.
