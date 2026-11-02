// Missions bundled with the project, defined in code over a stock map's terrain (Bottleneck) and written out as .scm files
// by tools/missions.cpp: "Outpost Raid" (the Ghost's spec-ops mission), "Raynor's Raiders" (Raynor and his squad) and a
// small demo (the window self-test's). They
// are ordinary Use Map Settings maps: StarEdit opens them, StarCraft plays them (the fp: comments then do nothing). They
// hold the base map's Blizzard terrain: local use only, never committed.
#pragma once
#include "fp_parity.h"
#include <cmath>
#include <functional>
#include <string>

namespace fp {

// A small playable mission for the window self-test and a first look: your Marine (in "FP Hero") against two Zerglings
// at B, two minutes on the clock.
inline chk::Scenario demo_mission(const chk::Scenario& base, int ax, int ay, int bx, int by) {
	using namespace chk;
	MissionMap m; m.name = "fp demo mission"; m.description = "Kill the two Zerglings before the timer runs out.";
	m.players[0] = {kHuman, kTerran, 0}; m.players[7] = {kComputer, kZerg, 1};
	m.loc("FP Hero", ax - 32, ay - 32, ax + 32, ay + 32);
	m.units.push_back({0, ax, ay, 0}); m.units.push_back({37, bx - 12, by, 7}); m.units.push_back({37, bx + 12, by, 7});
	auto& a = m.trigger({0}); a.conditions.push_back({kAlways});
	a.actions.push_back({kText, 0, m.str("Kill the two Zerglings before the timer runs out.")}); a.actions.push_back({kObjectives, 0, m.str("Kill the two Zerglings")});
	a.actions.push_back({kSetCountdown, 0, 0, 0, 120, 0, 0, 0, kSetTo});
	a.actions.push_back({kComment, 0, m.str("fp: grant scan; grant drop; grant airstrike")}); // support (fp_support.h)
	m.researched.push_back({0, 0}); // Stim Packs
	auto& b = m.trigger({0}); b.conditions.push_back({kDeaths, 0, 7, 2, 37, kAtLeast}); b.actions.push_back({kText, 0, m.str("Area clear.")}); b.actions.push_back({kVictory});
	auto& c = m.trigger({0}); c.conditions.push_back({kCountdown, 0, 0, 0, 0, kExactly}); c.conditions.push_back({kElapsed, 0, 0, 5, 0, kAtLeast}); c.actions.push_back({kDefeat});
	chk::Scenario sc = base; m.write_into(sc); return sc;
}

// Points on the base map, snapped to ground that suits them (a probe game on the base map tells walkability, height,
// reachability and building placement).
struct MapProbe {
	Game g;
	MapProbe(const std::string& data_dir, const std::string& base_map) {
		g.open(data_dir, base_map, bwgame::race_t::terran, bwgame::race_t::terran, 1, true);
		for (auto& t : g.st().tiles) { t.explored &= ~1; t.visible |= 1; } // placement asks about player 1's knowledge of the tiles; the probe knows the whole map
	}
	int height(int x, int y) { return g.fn().get_ground_height_at(bwgame::xy{x, y}); }
	bool open(int x, int y, int r) { for (int dy = -r; dy <= r; dy += 8) for (int dx = -r; dx <= r; dx += 8) { int px = x + dx, py = y + dy;
		if (px < 0 || py < 0 || px >= (int)g.st().game->map_width || py >= (int)g.st().game->map_height || !g.fn().is_walkable(bwgame::xy{px, py})) return false; } return true; }
	// The nearest point to (x, y), within 480 px, where a square of half-size r is walkable, reachable from `from` (x < 0:
	// anywhere), and `ok`.
	bool snap(int& x, int& y, int r, bwgame::xy from, const std::function<bool(int, int)>& ok = nullptr) {
		for (int d = 0; d <= 480; d += 16) for (int k = 0; k < (d ? 16 + d / 16 : 1); ++k) { double a = k * 6.283185307179586 / (d ? 16 + d / 16 : 1);
			int px = x + (int)std::lround(std::cos(a) * d), py = y + (int)std::lround(std::sin(a) * d);
			if (open(px, py, r) && (from.x < 0 || g.fn().is_reachable(from, bwgame::xy{px, py})) && (!ok || ok(px, py))) { x = px; y = py; return true; } }
		return false;
	}
	// A building's centre near (x, y) where it can be placed (tile-aligned, as StarEdit puts buildings).
	bool place(int type, int& x, int& y) {
		const bwgame::unit_type_t* ut = g.fn().get_unit_type((bwgame::UnitTypes)type);
		for (int d = 0; d <= 512; d += 32) for (int dy = -d; dy <= d; dy += 32) for (int dx = -d; dx <= d; dx += 32) { if (std::max(std::abs(dx), std::abs(dy)) != d) continue;
			int tx = (x + dx - ut->placement_size.x / 2) / 32, ty = (y + dy - ut->placement_size.y / 2) / 32; if (tx < 0 || ty < 0) continue;
			bwgame::xy c{tx * 32 + ut->placement_size.x / 2, ty * 32 + ut->placement_size.y / 2};
			if (g.fn().can_place_building(nullptr, 0, ut, c, false, false)) { x = c.x; y = c.y; return true; } }
		return false;
	}
};

// Outpost Raid, the Ghost's spec-ops mission (ghost-spec-ops). Insertion on the south-western plains; the ridge on the
// central plateau (an airstrike there); the Dominion outpost east, its relay turret the target (a Missile Turret: a detector,
// so the cloak does not hide you near it; a drop and a heal when it falls, and the outpost hunts you); evac south-east.
// Player 1 (you): a Ghost with Personnel Cloaking and one scan. Player 8: Terran, a computer player: ridge guards, a patrol on
// the plains, the outpost's garrison. Returns false (and why) if the base map has no room for one of its points.
inline bool outpost_raid(const std::string& data_dir, const std::string& base_map, chk::Scenario& out, std::string& why) {
	using namespace chk;
	MapProbe p(data_dir, base_map);
	const int Marine = 0, Ghost = 1, Firebat = 32, Depot = 109, Turret = 124, PersonnelCloaking = 10;
	int ix = 700, iy = 3300; if (!p.snap(ix, iy, 32, bwgame::xy{-1, -1})) { why = "no room to insert the hero"; return false; }
	bwgame::xy from{ix, iy}; int low = p.height(ix, iy);
	int rx = 1400, ry = 2300; if (!p.snap(rx, ry, 40, from, [&](int x, int y) { return p.height(x, y) > low; })) { why = "no ridge above the plains"; return false; }
	int ax = 1500, ay = 3050, bx = 2600, by = 3050; if (!p.snap(ax, ay, 32, from) || !p.snap(bx, by, 32, from)) { why = "no patrol route"; return false; }
	int ox = 3700, oy = 2450; if (!p.snap(ox, oy, 48, from)) { why = "no room for the outpost"; return false; }
	int tx = ox + 90, ty = oy - 40; if (!p.place(Turret, tx, ty)) { why = "the relay turret cannot be placed"; return false; }
	int d1x = ox - 90, d1y = oy + 90, d2x = ox + 120, d2y = oy + 100; p.place(Depot, d1x, d1y); p.place(Depot, d2x, d2y);
	int ex = 3400, ey = 3600; if (!p.snap(ex, ey, 48, from)) { why = "no evac point"; return false; }
	MissionMap m; m.name = "fp outpost raid";
	m.description = "Cloak past the patrol, scout the Dominion outpost from the ridge, destroy its relay turret, and get to the evac point.";
	m.players[0] = {kHuman, kTerran, 0}; m.players[7] = {kComputer, kTerran, 1};
	m.researched.push_back({0, PersonnelCloaking});
	m.loc("FP Hero", ix - 32, iy - 32, ix + 32, iy + 32);
	int Ridge = m.loc("Ridge", rx - 64, ry - 64, rx + 64, ry + 64), PatrolA = m.loc("Patrol A", ax - 48, ay - 48, ax + 48, ay + 48), PatrolB = m.loc("Patrol B", bx - 48, by - 48, bx + 48, by + 48);
	int Outpost = m.loc("Outpost", ox - 256, oy - 256, ox + 256, oy + 256), Evac = m.loc("Evac", ex - 64, ey - 64, ex + 64, ey + 64);
	m.units.push_back({Ghost, ix, iy, 0});
	auto squad = [&](int type, int n, int x, int y) { for (int i = 0; i < n; ++i) { int ux = x + (i % 2) * 28 - 14, uy = y + (i / 2) * 28 - 14; if (p.snap(ux, uy, 8, from)) m.units.push_back({type, ux, uy, 7}); } };
	squad(Marine, 2, rx + 60, ry - 50);       // ridge guards
	squad(Marine, 3, ax, ay);                 // the patrol
	squad(Marine, 4, ox - 40, oy - 30);       // the garrison
	squad(Firebat, 2, ox + 30, oy + 40);
	m.units.push_back({Turret, tx, ty, 7}); m.units.push_back({Depot, d1x, d1y, 7}); m.units.push_back({Depot, d2x, d2y, 7});
	auto& t1 = m.trigger({0}); t1.conditions.push_back({kAlways});
	t1.actions.push_back({kText, 0, m.str("Raynor: Get up on that ridge and take a look at the outpost. Quietly: cloak (G) to slip past their patrol, and scope (Z) for a clean shot.")});
	t1.actions.push_back({kObjectives, 0, m.str("1. Reach the ridge to scout the outpost\n2. Destroy the relay turret\n3. Get to the evac point")});
	t1.actions.push_back({kComment, 0, m.str("fp: grant scan")});
	auto& t2 = m.trigger({0}); t2.conditions.push_back({kBring, Ridge, kCurrentPlayer, 1, Ghost, kAtLeast});
	t2.actions.push_back({kText, 0, m.str("Raynor: Good view. The relay is the turret by the depots, and it sees through your cloak. Air support is standing by (3).")});
	t2.actions.push_back({kComment, 0, m.str("fp: grant airstrike")}); t2.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 0, 0, kSetSwitchOn});
	auto& t3 = m.trigger({0}); t3.conditions.push_back({kDeaths, 0, 7, 1, Turret, kAtLeast});
	t3.actions.push_back({kText, 0, m.str("Raynor: Relay's down! They know you're here. Get to the evac, a drop is on its way if you need it (2).")});
	t3.actions.push_back({kObjectives, 0, m.str("Get to the evac point")});
	t3.actions.push_back({kComment, 0, m.str("fp: grant drop; heal")}); t3.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 1, 0, kSetSwitchOn});
	auto& t4 = m.trigger({0}); t4.conditions.push_back({kSwitch, 0, 0, 0, 0, kIsSet, 1}); t4.conditions.push_back({kBring, Evac, kCurrentPlayer, 1, Ghost, kAtLeast});
	t4.actions.push_back({kText, 0, m.str("Raynor: Dropship's here. Good work, son.")}); t4.actions.push_back({kVictory});
	auto& t5 = m.trigger({7}); t5.conditions.push_back({kAlways}); t5.actions.push_back({kOrder, PatrolA, 0, 0, 0, kCurrentPlayer, PatrolB, Marine, kPatrolOrder});
	auto& t6 = m.trigger({7}); t6.conditions.push_back({kDeaths, 0, kCurrentPlayer, 1, Turret, kAtLeast});
	t6.actions.push_back({kCreateUnit, Outpost, 0, 0, 0, kCurrentPlayer, 0, Marine, 3}); t6.actions.push_back({kComment, 0, m.str("fp: hunt Outpost")});
	out = Scenario::from_map(base_map); m.write_into(out);
	return true;
}

// Raynor's Raiders (raynor-squad). Jim Raynor, the hero Marine (200 HP and a heavier rifle than a Marine's 40 HP), and his
// squad, five Marines and a Medic standing in "FP Squad", land in the north-west. A Zerg pack holds the crossing on the way;
// the nest in the north-east (a Hatchery and a Sunken Colony, with guards) sends three Zerglings hunting every 40 s while
// the Hatchery stands. Objectives: clear the crossing (an airstrike is granted), destroy the Hatchery. A supply drop and a
// scan from the start; Raynor's death fails it. Player 8: Zerg, a computer player.
inline bool raynors_raiders(const std::string& data_dir, const std::string& base_map, chk::Scenario& out, std::string& why) {
	using namespace chk; using U = bwgame::UnitTypes;
	MapProbe p(data_dir, base_map);
	const int Raynor = (int)U::Hero_Jim_Raynor_Marine, Marine = (int)U::Terran_Marine, Medic = (int)U::Terran_Medic, Zergling = (int)U::Zerg_Zergling,
		Hydralisk = (int)U::Zerg_Hydralisk, Hatchery = (int)U::Zerg_Hatchery, Sunken = (int)U::Zerg_Sunken_Colony;
	int lx = 640, ly = 760; if (!p.snap(lx, ly, 72, bwgame::xy{-1, -1})) { why = "no landing zone"; return false; }
	bwgame::xy from{lx, ly};
	int nx = 3420, ny = 720; if (!p.place(Hatchery, nx, ny) || !p.g.fn().is_reachable(from, bwgame::xy{nx, ny + 80})) { why = "no room for the nest"; return false; }
	int cx = (lx + nx) / 2, cy = (ly + ny) / 2 + 160; if (!p.snap(cx, cy, 48, from, [&](int x, int y) { return std::hypot(x - lx, y - ly) > 900 && std::hypot(x - nx, y - ny) > 700; })) { why = "no crossing between them"; return false; }
	int kx = nx - 160, ky = ny + 140; if (!p.place((int)U::Terran_Missile_Turret, kx, ky)) { why = "no room for the Sunken Colony"; return false; } // a 2x2 spot (the probe has no creep; the Hatchery spreads it)
	int sx = nx + 40, sy = ny + 200; if (!p.snap(sx, sy, 32, from)) { why = "no spawn point by the nest"; return false; }
	MissionMap m; m.name = "fp raynor's raiders";
	m.description = "Lead Raynor's squad through the Zerg at the crossing and destroy their Hatchery.";
	m.players[0] = {kHuman, kTerran, 0}; m.players[7] = {kComputer, kZerg, 1};
	m.loc("FP Hero", lx - 24, ly - 24, lx + 24, ly + 24);
	int Squad = m.loc("FP Squad", lx - 112, ly - 112, lx + 112, ly + 112); (void)Squad;
	int Crossing = m.loc("Crossing", cx - 224, cy - 224, cx + 224, cy + 224), Nest = m.loc("Nest", nx - 320, ny - 260, nx + 320, ny + 320);
	int Spawn = m.loc("Spawn", sx - 48, sy - 48, sx + 48, sy + 48); (void)Nest;
	m.units.push_back({Raynor, lx, ly, 0});
	auto ring = [&](int type, int n, int x, int y, int r, int owner, double turn) { for (int i = 0; i < n; ++i) { double a = turn + i * 6.283185307179586 / n;
		int ux = x + (int)std::lround(std::cos(a) * r), uy = y + (int)std::lround(std::sin(a) * r); if (p.snap(ux, uy, 8, from)) m.units.push_back({type, ux, uy, owner}); } };
	ring(Marine, 5, lx, ly, 56, 0, 0.3); ring(Medic, 1, lx, ly, 30, 0, 3.4);  // the squad
	ring(Zergling, 6, cx, cy, 48, 7, 0); ring(Hydralisk, 2, cx, cy, 90, 7, 1.2); // the crossing's pack
	m.units.push_back({Hatchery, nx, ny, 7}); m.units.push_back({Sunken, kx, ky, 7});
	ring(Zergling, 4, nx, ny + 110, 40, 7, 0.5); ring(Hydralisk, 2, nx - 90, ny + 70, 24, 7, 0); // the nest's guards
	auto& t1 = m.trigger({0}); t1.conditions.push_back({kAlways});
	t1.actions.push_back({kText, 0, m.str("Raynor: Alright, Raiders, on me. There's a Zerg nest north-east of here and it ain't getting any smaller. C, Squad gives the boys their orders.")});
	t1.actions.push_back({kObjectives, 0, m.str("1. Clear the crossing\n2. Destroy the Zerg Hatchery\nRaynor must survive")});
	t1.actions.push_back({kComment, 0, m.str("fp: grant drop; grant scan")});
	auto& t2 = m.trigger({0}); t2.conditions.push_back({kBring, Crossing, 7, 0, kMen, kAtMost}); t2.conditions.push_back({kElapsed, 0, 0, 5, 0, kAtLeast});
	t2.actions.push_back({kText, 0, m.str("Raynor: Crossing's clear. Air support's on call now (3). Let's burn that nest.")});
	t2.actions.push_back({kObjectives, 0, m.str("Destroy the Zerg Hatchery\nRaynor must survive")}); t2.actions.push_back({kComment, 0, m.str("fp: grant airstrike")});
	auto& t3 = m.trigger({0}); t3.conditions.push_back({kDeaths, 0, 7, 1, Hatchery, kAtLeast});
	t3.actions.push_back({kText, 0, m.str("Raynor: That's the nest. Good work, Raiders.")}); t3.actions.push_back({kVictory});
	auto& w = m.trigger({7}); w.conditions.push_back({kDeaths, 0, kCurrentPlayer, 0, Hatchery, kExactly}); // while the Hatchery stands: three Zerglings hunting every 40 s
	w.actions.push_back({kWait, 0, 0, 0, 40000}); w.actions.push_back({kCreateUnit, Spawn, 0, 0, 0, kCurrentPlayer, 0, Zergling, 3});
	w.actions.push_back({kComment, 0, m.str("fp: hunt Spawn")}); w.actions.push_back({kPreserve});
	out = Scenario::from_map(base_map); m.write_into(out);
	return true;
}

} // namespace fp
