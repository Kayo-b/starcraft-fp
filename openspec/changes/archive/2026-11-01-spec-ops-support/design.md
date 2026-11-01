# Design

## Context

See proposal.md. `Mission` (fp_mission.h) runs triggers in the simulation step and calls `on_comment(player, text)` for
Comment actions. `Fps` owns the FPS command channel (`Game::kChanFps` messages applied in the step) and the mission hero
(`start_mission`, per-hero tuning in the shot path). OpenBW: Stim Packs is replay action 54 (`action_stim_pack`: tech
check, 10 HP, `stim_timer` 37, `update_unit_speed`). The Comsat's scan creates a `Spell_Scanner_Sweep` unit, then
finishes and completes it (`order_CastScannerSweep`).

## Goals / Non-Goals

**Goals:** support that a map grants and that plays the same in every run; a wheel that later branches can join.

**Non-Goals:** support in wave and multiplayer games (later, through the same commands); more calls (nukes, Medics);
progression between missions (S5).

## Decisions

**D1. `Support` (fp_support.h) beside `Fps`.** It holds, per player, the charges, cooldowns and calls in progress, and
parses directives. `Fps` gains two message kinds (support call, stim) and hands the support kind to `Support`'s handler,
and `Support`'s state hash is added to `Fps`'s. `Mission::on_comment` feeds `Support::directive`. *Alternative:* all in
`Fps`. Rejected: it already carries waves, versus, free movement and shots.

**D2. Calls are commands; their effects are simulation code.** `Support::call(kind, x, y)` sends one command. Applying
it, in both games and in playback, checks the charges, cooldown and hero, then creates the units. The calls in progress
advance in `Support::tick()` (after `Fps::tick`, every frame): orders, arrival, healing, leaving, removal. Only frame
counts and positions are used, so the result is the same on every run.

**D3. Support units are ordinary units of the player**, made with `Game::spawn` and set invincible. They fight and give
vision under OpenBW's rules, and they leave with a move order to their entry point. On arrival there, or after a safety
timeout, they are removed. `Mission::forget(unit)` marks them first, so their removal is no death (as Remove Unit). The
entry point is the target plus 480 px (drop) or 640 px (airstrike) along the hero-to-target direction, kept inside the map.

**D4. Directive grammar:** `fp:` prefix, `;` or newline separated, whitespace split, names lower case. Numbers are
integers. Percentages are clamped to 10..1000, cooldowns to 0..600 s, and grants to 0..99.

**D5. Kit in `Fps`.** `set_kit(fire_rate, range, damage)` replaces the mission hero's tuning. Damage scales the
`weapon_deal_damage` amount in the free-movement shot. Stim is a command: applied, it runs StarCraft's own checks and
effects (as `action_stim_pack`, but on the hero alone, without touching the selection), and while `stim_timer` is set,
`cooldown_of` halves and `move_step` raises the top speed by half.

**D6. The wheel is local input.** It opens on C, notes the crosshair's floor point, takes the mouse's relative motion
into a selection vector, and on release sends the chosen call through `Support::call`. Nothing about it is in the
simulation. Its entries come from a list the later branches (change 6) extend.

**D7. `kProtocol` 7.** New command kinds.

## Risks / Trade-offs

- [Wraiths may chase enemies away from the point] → They attack-move to the point, and after the strike time they are
  ordered back whatever they are doing. They are invincible, so they always make it out.
- [A Dropship can be blocked from landing near a cliff] → It is a flyer (no terrain), and arrival also counts after 10 s.
- [Directives can be duplicated by a preserved trigger] → That is the author's intent ("grant 1 every time"), and grants
  are capped at 99.

## Migration Plan

New commands only. Older recordings are refused by the protocol check, as before.
