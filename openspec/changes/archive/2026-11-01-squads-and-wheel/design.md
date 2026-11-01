# Design

## Context

See proposal.md. The director (`fp_director.h`) acts through the player's commands and tracks entries. The mission
wheel (`fp_play.cpp`) is one ring of three support calls, picked by the mouse's direction and confirmed on release.

## Goals / Non-Goals

**Goals:** one wheel for everything, at most three steps deep; squads that follow simple orders; defences placed
where the hero stands.

**Non-Goals:** formations, micro, unit abilities from the wheel (siege mode, stim for the army), and squads for
Protoss and Zerg.

## Decisions

**D1. `Squads` (fp_squads.h):** per player, membership by unit id, one order per squad (kind, point, frame). The director
reports units made for an entry (a callback with the entry's squad). Unassigned combat units join Bravo. Orders go out
when they change (all members, in groups of 12: select, order). Escort, follow-me and defend-the-base are re-issued
every 48 frames to members that drifted.

**D2. The wheel is a tree (`fp_wheel.h`)** of items: label, detail, children or an action id. The local input state is a
stack of open rings, the selection vector, and the count and Shift state for Produce. Items on a ring are evenly spaced
from straight up, so the mission's three support calls keep their directions. `fp_play` builds the tree once per game
from what that game has (Support in missions; the director and squads in skirmish and multiplayer) and draws the top
ring.

**D3. Placement mode** is local input too: the footprint's four corners on the floor are projected
(`Renderer::project`) and drawn as lines, green or red by `can_place_building` for the player's nearest SCV. LMB hands
the tile to `Director::place(type, tile)`. The director keeps placements in a list, builds their requirements, then the
building with the nearest SCV, and drops a placement that `can_place_building` refuses when it is due.

**D4. `--skirmish`** opens a melee game as the sandbox does, and starts `Fps` in versus mode (a hero per side, as in
multiplayer: the same code path change 7 builds on). The director and squads belong to the player.

## Risks / Trade-offs

- [Re-issuing follow orders interrupts fights] → Only to units more than 192 px from the hero, and not to units
  attacking.
- [The wheel's three levels take time in a fight] → Keys 1-3 stay for support in missions. Squads may get keys later
  after a play check.
