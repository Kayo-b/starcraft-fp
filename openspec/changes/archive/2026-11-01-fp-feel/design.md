# Design

## Context

See proposal.md. In free movement, the hero's position is integer physics in `Fps::move_step` / `slide` / `stands`,
run once per simulation frame for every hero in both games. `stands` checks only terrain walkability and map bounds.
`view_position` runs the same physics ahead over the input still in flight. All feedback and HUD drawing is in
`fp_play.cpp`'s render loop: SDL rectangles and text over the scaled scene, plus the gun view model.

## Goals / Non-Goals

**Goals:** collision that stays deterministic and synchronized; feedback and HUD that change nothing in the
simulation; the existing tests and recordings staying meaningful.

**Non-Goals:** enemy projectiles drawn in the world (M4); collision in order-driven mode (OpenBW's own pathing already
does it); pushing units aside.

## Decisions

**D1. Collision is part of the simulation-side physics.** `stands` also asks OpenBW's unit finder for units whose box
intersects the hero's box at the new position, and rejects the step if any blocker there was not already intersecting
at the old position. Both games run it at the same point on the same state, so they stay in sync. The state hash
already covers the mover, and recordings replay it. *Alternative:* only the camera collides. Rejected: the simulation
would let the hero through, and the two would disagree. *Why "not already intersecting":* a hero spawned or respawned
against a unit, or a unit walking into a standing hero, would otherwise freeze it.

**D2. What blocks:** buildings of any owner (including mineral fields and geysers: StarCraft's units cannot walk
through them either), and ground units of the other players. Not blocking: the hero's own player's units (a base full
of SCVs would trap it; StarCraft pushes own idle units aside), flyers, burrowed units, units that do not collide
(OpenBW's no-collide flag, e.g. workers carrying resources), and dying units. The other player's hero blocks.

**D3. Prediction with moving units.** `view_position` uses the same collision against the units as they are now. A
unit that moves into the way before the input lands makes the simulation stop where the prediction did not. The next
frame's prediction starts from the simulation again, so the camera follows within a frame. `fp_nettest`'s camera
check keeps passing because its heroes walk in open ground; it now says so.

**D4. `--speed` in free movement:** top speed = 2064 × speed / 90 (1/256 px per frame), so the default 90 keeps
192 px/s. Acceleration is unchanged, so a faster hero takes a little longer to reach its top speed.

**D5. `kProtocol` 5 → 6:** the same commands now move a hero differently, so older recordings and programs must be
refused, not desync.

**D6. Feedback is drawn from observed state, not from new simulation events.** The render loop already counts shots
(`Fps::shots`, misses). The hit marker remembers the last target fired at and its HP plus shields; a drop within
0.5 s, or its death, is a hit (red for death). Tracers are drawn from the gun's screen position to the target's
projected chest point, or short of it on a miss. Puffs are world points projected every frame. The damage indicator
picks the nearest enemy whose order target is the hero (or, failing that, the nearest enemy within 200 px). Nothing is
sent as a command, so multiplayer and recordings are untouched.

**D7. A world-to-screen projection on the Renderer** (`project(cam, x, y, z) -> sx, sy, depth`), using the same view
math as the sprites. It is only used by the overlays.

**D8. The FP minimap reuses TopDown's minimap** through a variant that draws into any frame (stride and size given) and
marks the camera with a cone instead of the top-down view's rectangle. The existing top-down call keeps its output
(`fp_topdowntest`). The cone and the dots use the renderer's unit snapshot, so the fog of war applies.

**D9. Help overlay** lists the same controls as the bottom help line, one per line, plus the keys that line omits. H
toggles it, and it is off by default.

## Risks / Trade-offs

- [Heroes blocked by each other in multiplayer: the two predictions disagree near the other hero] → D3. It
  corrects within a frame, and walking into the other hero is rare and short.
- [A Zergling swarm can now trap the hero] → That is StarCraft's rule for a lone Marine, and the hero still shoots
  its way out.
- [Unit finder cost per step] → At most a few lookups per frame for 1-2 heroes. Measured by the autotest's frame time.

## Migration Plan

`kProtocol` 6 refuses older recordings with the existing message. Players of the old default pass `--fps-order-move`.
