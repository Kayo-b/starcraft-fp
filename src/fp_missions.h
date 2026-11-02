// Missions bundled with the project, defined in code over a stock map's terrain (Bottleneck) and written out as .scm files
// by tools/missions.cpp: "Outpost Raid" (the Ghost's spec-ops mission), the squad missions (Raynor's Raiders; Fenix's
// Vanguard, Protoss; Hunter Killer, Zerg) and a small demo (the window self-test's). They
// are ordinary Use Map Settings maps: StarEdit opens them, StarCraft plays them (the fp: comments then do nothing). They
// hold the base map's Blizzard terrain: local use only, never committed.
#pragma once
#include "fp_parity.h"
#include <cmath>
#include <functional>
#include <string>
#include <vector>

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

// A squad mission over Bottleneck's north (raynor-squad; zerg-protoss-start): a hero and its squad (in "FP Squad") land in
// the north-west; an enemy pack holds the crossing on the way; the enemy's base in the north-east (a main building and a
// defence, with guards) sends three hunters every 40 s while the main building stands. Objectives: clear the crossing (an
// airstrike granted), destroy the main building. A drop and a scan from the start; the hero's death fails it. Player 8 is
// the enemy, a computer player. One description per race: Raynor's Raiders (Terran against Zerg), Fenix's Vanguard
// (Protoss against Zerg), Hunter Killer (Zerg against Terran).
struct SquadMission {
	std::string name, description; int race, enemy_race; // chk races
	int hero; std::vector<std::pair<int, int>> squad;      // unit type, count (the first kind in a ring, the rest nearer)
	std::vector<std::pair<int, int>> crossing, guards;     // the crossing's pack; the base's guards
	int base, defence, hunter;                             // the main building, a 2x2 defence (-1: none), the waves' unit
	std::string briefing, objectives, cleared, objectives2, won;
};
inline bool squad_mission(const SquadMission& sm, const std::string& data_dir, const std::string& base_map, chk::Scenario& out, std::string& why) {
	using namespace chk; using U = bwgame::UnitTypes;
	MapProbe p(data_dir, base_map);
	int lx = 640, ly = 760; if (!p.snap(lx, ly, 72, bwgame::xy{-1, -1})) { why = "no landing zone"; return false; }
	bwgame::xy from{lx, ly};
	int nx = 3420, ny = 720; if (!p.place(sm.base, nx, ny) || !p.g.fn().is_reachable(from, bwgame::xy{nx, ny + 80})) { why = "no room for the enemy base"; return false; }
	int cx = (lx + nx) / 2, cy = (ly + ny) / 2 + 160; if (!p.snap(cx, cy, 48, from, [&](int x, int y) { return std::hypot(x - lx, y - ly) > 900 && std::hypot(x - nx, y - ny) > 700; })) { why = "no crossing between them"; return false; }
	int kx = nx - 160, ky = ny + 140; if (sm.defence >= 0 && !p.place((int)U::Terran_Missile_Turret, kx, ky)) { why = "no room for the defence"; return false; } // a 2x2 spot (the probe has no creep; a Hatchery spreads it)
	int sx = nx + 40, sy = ny + 200; if (!p.snap(sx, sy, 32, from)) { why = "no spawn point by the base"; return false; }
	MissionMap m; m.name = sm.name; m.description = sm.description;
	m.players[0] = {kHuman, sm.race, 0}; m.players[7] = {kComputer, sm.enemy_race, 1};
	m.loc("FP Hero", lx - 24, ly - 24, lx + 24, ly + 24);
	m.loc("FP Squad", lx - 128, ly - 128, lx + 128, ly + 128);
	int Crossing = m.loc("Crossing", cx - 224, cy - 224, cx + 224, cy + 224); m.loc("Base", nx - 320, ny - 260, nx + 320, ny + 320);
	int Spawn = m.loc("Spawn", sx - 48, sy - 48, sx + 48, sy + 48);
	m.units.push_back({sm.hero, lx, ly, 0});
	auto ring = [&](int type, int n, int x, int y, int r, int owner, double turn) { for (int i = 0; i < n; ++i) { double a = turn + i * 6.283185307179586 / n;
		int ux = x + (int)std::lround(std::cos(a) * r), uy = y + (int)std::lround(std::sin(a) * r); if (p.snap(ux, uy, 8, from)) m.units.push_back({type, ux, uy, owner}); } };
	for (size_t i = 0; i < sm.squad.size(); ++i) ring(sm.squad[i].first, sm.squad[i].second, lx, ly, i == 0 ? 56 : 96, 0, i == 0 ? 0.3 : 3.4); // the second kind further out: room for Dragoons
	for (size_t i = 0; i < sm.crossing.size(); ++i) ring(sm.crossing[i].first, sm.crossing[i].second, cx, cy, i == 0 ? 48 : 90, 7, i * 1.2);
	m.units.push_back({sm.base, nx, ny, 7}); if (sm.defence >= 0) m.units.push_back({sm.defence, kx, ky, 7});
	for (size_t i = 0; i < sm.guards.size(); ++i) ring(sm.guards[i].first, sm.guards[i].second, i == 0 ? nx : nx - 90, i == 0 ? ny + 110 : ny + 70, i == 0 ? 40 : 24, 7, 0.5);
	auto& t1 = m.trigger({0}); t1.conditions.push_back({kAlways});
	t1.actions.push_back({kText, 0, m.str(sm.briefing)}); t1.actions.push_back({kObjectives, 0, m.str(sm.objectives)});
	t1.actions.push_back({kComment, 0, m.str("fp: grant drop; grant scan")});
	auto& t2 = m.trigger({0}); t2.conditions.push_back({kBring, Crossing, 7, 0, kMen, kAtMost}); t2.conditions.push_back({kElapsed, 0, 0, 5, 0, kAtLeast});
	t2.actions.push_back({kText, 0, m.str(sm.cleared)}); t2.actions.push_back({kObjectives, 0, m.str(sm.objectives2)}); t2.actions.push_back({kComment, 0, m.str("fp: grant airstrike")});
	auto& t3 = m.trigger({0}); t3.conditions.push_back({kDeaths, 0, 7, 1, sm.base, kAtLeast});
	t3.actions.push_back({kText, 0, m.str(sm.won)}); t3.actions.push_back({kVictory});
	auto& w = m.trigger({7}); w.conditions.push_back({kDeaths, 0, kCurrentPlayer, 0, sm.base, kExactly}); // while the base stands: three hunters every 40 s
	w.actions.push_back({kWait, 0, 0, 0, 40000}); w.actions.push_back({kCreateUnit, Spawn, 0, 0, 0, kCurrentPlayer, 0, sm.hunter, 3});
	w.actions.push_back({kComment, 0, m.str("fp: hunt Spawn")}); w.actions.push_back({kPreserve});
	out = Scenario::from_map(base_map); m.write_into(out);
	return true;
}

// Raynor's Raiders (raynor-squad): Jim Raynor, the hero Marine (200 HP and a heavier rifle than a Marine's 40 HP), and his
// squad of five Marines and a Medic, against a Zerg nest (a Hatchery and a Sunken Colony) sending Zerglings.
inline SquadMission raynors_raiders_spec() {
	using U = bwgame::UnitTypes; SquadMission m;
	m.name = "fp raynor's raiders"; m.description = "Lead Raynor's squad through the Zerg at the crossing and destroy their Hatchery.";
	m.race = chk::kTerran; m.enemy_race = chk::kZerg; m.hero = (int)U::Hero_Jim_Raynor_Marine;
	m.squad = {{(int)U::Terran_Marine, 5}, {(int)U::Terran_Medic, 1}};
	m.crossing = {{(int)U::Zerg_Zergling, 6}, {(int)U::Zerg_Hydralisk, 2}}; m.guards = {{(int)U::Zerg_Zergling, 4}, {(int)U::Zerg_Hydralisk, 2}};
	m.base = (int)U::Zerg_Hatchery; m.defence = (int)U::Zerg_Sunken_Colony; m.hunter = (int)U::Zerg_Zergling;
	m.briefing = "Raynor: Alright, Raiders, on me. There's a Zerg nest north-east of here and it ain't getting any smaller. C, Squad gives the boys their orders.";
	m.objectives = "1. Clear the crossing\n2. Destroy the Zerg Hatchery\nRaynor must survive";
	m.cleared = "Raynor: Crossing's clear. Air support's on call now (3). Let's burn that nest."; m.objectives2 = "Destroy the Zerg Hatchery\nRaynor must survive";
	m.won = "Raynor: That's the nest. Good work, Raiders.";
	return m;
}
// Fenix's Vanguard (zerg-protoss-start): Fenix, the hero Zealot (shields that recharge), with three Zealots and two
// Dragoons, against a Zerg nest. Support: an Observer over the point, a Shuttle that restores shields and life, Scouts.
inline SquadMission fenix_spec() {
	using U = bwgame::UnitTypes; SquadMission m;
	m.name = "fp fenix's vanguard"; m.description = "Lead Fenix's vanguard through the Zerg at the crossing and destroy their Hatchery.";
	m.race = chk::kProtoss; m.enemy_race = chk::kZerg; m.hero = (int)U::Hero_Fenix_Zealot;
	m.squad = {{(int)U::Protoss_Zealot, 3}, {(int)U::Protoss_Dragoon, 2}};
	m.crossing = {{(int)U::Zerg_Zergling, 8}, {(int)U::Zerg_Hydralisk, 3}}; m.guards = {{(int)U::Zerg_Zergling, 6}, {(int)U::Zerg_Hydralisk, 3}};
	m.base = (int)U::Zerg_Hatchery; m.defence = (int)U::Zerg_Sunken_Colony; m.hunter = (int)U::Zerg_Zergling;
	m.briefing = "Fenix: En Taro Adun, warriors. The Zerg have nested north-east of us. Hold together and follow me. C, Squad commands the vanguard.";
	m.objectives = "1. Clear the crossing\n2. Destroy the Zerg Hatchery\nFenix must survive";
	m.cleared = "Fenix: The crossing is ours. The Scouts await my word (3). On to the hive!"; m.objectives2 = "Destroy the Zerg Hatchery\nFenix must survive";
	m.won = "Fenix: The nest burns. Well fought, my brothers.";
	return m;
}
// Hunter Killer (zerg-protoss-start): the Hunter Killer, a hero Hydralisk that burrows (G), with four Zerglings and two
// Hydralisks, against a Terran outpost (a Command Center and a Missile Turret, a detector) sending Marines. Support: an
// Overlord over the point (a detector), an Overlord that restores life, Mutalisks.
inline SquadMission hunter_killer_spec() {
	using U = bwgame::UnitTypes; SquadMission m;
	m.name = "fp hunter killer"; m.description = "Lead the brood through the Terran pickets at the crossing and destroy their Command Center.";
	m.race = chk::kZerg; m.enemy_race = chk::kTerran; m.hero = (int)U::Hero_Hunter_Killer;
	m.squad = {{(int)U::Zerg_Zergling, 4}, {(int)U::Zerg_Hydralisk, 2}};
	m.crossing = {{(int)U::Terran_Marine, 5}, {(int)U::Terran_Firebat, 2}}; m.guards = {{(int)U::Terran_Marine, 4}, {(int)U::Terran_Firebat, 2}};
	m.base = (int)U::Terran_Command_Center; m.defence = (int)U::Terran_Missile_Turret; m.hunter = (int)U::Terran_Marine;
	m.briefing = "Cerebrate: The Terrans have dug in to the north-east. Take the brood and purge them. Burrow (G) to wait unseen; C, Squad directs the brood.";
	m.objectives = "1. Clear the crossing\n2. Destroy the Command Center\nThe Hunter Killer must survive";
	m.cleared = "Cerebrate: The crossing is clear. The Mutalisks answer your call (3)."; m.objectives2 = "Destroy the Command Center\nThe Hunter Killer must survive";
	m.won = "Cerebrate: The Terran outpost is no more. The Swarm grows.";
	return m;
}
inline bool raynors_raiders(const std::string& data_dir, const std::string& base_map, chk::Scenario& out, std::string& why) { return squad_mission(raynors_raiders_spec(), data_dir, base_map, out, why); }

} // namespace fp
