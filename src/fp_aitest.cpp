// Headless tests of the skirmish AI (fp_ai.h): against a passive player, it builds in steps (in each race), sends a wave to
// the player's base, leaves the player's selection alone, runs the same way twice, and its difficulty settings are what
// they say.
//
//   fp_aitest DATA_DIR MAP.scm
#include "fp_ai.h"
#include <iostream>
#include <map>
#include <memory>

using namespace fp;

static int failures = 0;
static void check(bool ok, const std::string& what) { std::cout << (ok ? "  ok   " : "  FAIL ") << what << "\n"; if (!ok) ++failures; }

int main(int argc, char** argv) {
	std::cout << std::unitbuf;
	if (argc < 3) { std::cerr << "usage: fp_aitest DATA_DIR MAP.scm\n"; return 2; }
	std::string data = argv[1], map = argv[2];
	try {
		using U = UnitTypes; const int m = 60 * 24;
		struct Out { int barracks = 0, marines = 0, academy = 0, factory = 0, waves = 0, closest = 1 << 30; bool selection = true; std::vector<uint32_t> hashes; std::map<U, int> have; };
		// sturdy: the passive player cannot lose (its units invincible), so a strong AI's game goes on to the end
		auto skirmish = [&](const std::string& lvl, int frames, race_t ai_race = race_t::terran, bool sturdy = false) {
			Out o; Game g; g.open(data, map, race_t::terran, ai_race, 1, false);
			Fps f(g, 7, 200, 200, 90, true, true); f.start(); Ai ai(g, f, g.enemy(), Ai::level(lvl));
			if (sturdy) for (unit_t& u : g.st().player_units[g.owner()]) g.fn().u_set_status_flag(&u, unit_t::status_flag_invincible, true);
			unit_t* hero = f.player(); g.select(hero); xy home = g.start_location(g.owner()); const int ai_slot = g.enemy();
			for (int i = 0; i < frames; ++i) { g.step(); f.tick(); ai.tick(); if (i % 24 == 0) o.hashes.push_back(g.state_hash());
				if (i % 48 == 0) { for (unit_t& u : g.st().player_units[ai_slot]) if (!g.fn().ut_building(&u) && !g.fn().ut_worker(&u)) o.closest = std::min(o.closest, (int)std::hypot(u.sprite->position.x - home.x, u.sprite->position.y - home.y));
					auto s = g.selection(); if (f.player() == hero && (s.size() != 1 || s[0] != hero)) o.selection = false; } } // while that hero lives (a wave can kill it; it comes back as a new unit)
			for (unit_t& u : g.st().player_units[ai_slot]) { if (g.fn().unit_dying(&u)) continue; o.barracks += u.unit_type->id == U::Terran_Barracks; o.marines += u.unit_type->id == U::Terran_Marine;
				o.academy += u.unit_type->id == U::Terran_Academy; o.factory += u.unit_type->id == U::Terran_Factory; ++o.have[u.unit_type->id]; }
			o.waves = ai.waves(); return o; };
		Out a = skirmish("normal", 10 * m);
		check(a.barracks >= 1 && a.marines >= 8 && a.academy >= 1 && a.factory >= 1,
		      bwgame::format("ten minutes against a passive player: %d Barracks, %d Marines, %d Academy, %d Factory", a.barracks, a.marines, a.academy, a.factory).c_str());
		check(a.waves >= 1 && a.closest < 600, bwgame::format("a wave reached the player's base on normal (%d wave(s); the closest AI unit came within %d px)", a.waves, a.closest).c_str());
		check(a.selection, "the player's selection (the hero) is never touched by the AI");
		Out b = skirmish("normal", 10 * m);
		check(a.hashes == b.hashes, bwgame::format("two skirmishes against the AI agree at every second (%d)", (int)a.hashes.size()).c_str());
		// a Protoss and a Zerg AI the same way: its steps built (the 7-minute one's buildings), a wave at the player's base
		// (whose units cannot die: Zerglings would win by 7 minutes and end the game before its 7-minute step)
		{ Out p = skirmish("normal", 10 * m, race_t::protoss, true); int army = p.have[U::Protoss_Zealot] + p.have[U::Protoss_Dragoon] + p.have[U::Protoss_Reaver];
		  check(p.have[U::Protoss_Gateway] >= 1 && army >= 8 && p.have[U::Protoss_Cybernetics_Core] >= 1 && p.have[U::Protoss_Robotics_Facility] >= 1,
		        bwgame::format("Protoss AI, ten minutes: %d Gateway, %d Zealots, %d Dragoons, %d Reavers, %d Cybernetics Core, %d Robotics Facility", p.have[U::Protoss_Gateway], p.have[U::Protoss_Zealot], p.have[U::Protoss_Dragoon], p.have[U::Protoss_Reaver], p.have[U::Protoss_Cybernetics_Core], p.have[U::Protoss_Robotics_Facility]).c_str());
		  check(p.waves >= 1 && p.closest < 600, bwgame::format("Protoss AI: a wave reached the player's base (%d wave(s), the closest unit within %d px)", p.waves, p.closest).c_str()); }
		{ Out z = skirmish("normal", 10 * m, race_t::zerg, true); int army = z.have[U::Zerg_Zergling] + z.have[U::Zerg_Hydralisk] + z.have[U::Zerg_Lurker];
		  int lair = z.have[U::Zerg_Lair] + z.have[U::Zerg_Hive];
		  check(z.have[U::Zerg_Spawning_Pool] >= 1 && army >= 8 && z.have[U::Zerg_Hydralisk_Den] >= 1 && lair >= 1,
		        bwgame::format("Zerg AI, ten minutes: %d Spawning Pool, %d Zerglings, %d Hydralisks, %d Lurkers, %d Hydralisk Den, %d Lair", z.have[U::Zerg_Spawning_Pool], z.have[U::Zerg_Zergling], z.have[U::Zerg_Hydralisk], z.have[U::Zerg_Lurker], z.have[U::Zerg_Hydralisk_Den], lair).c_str());
		  check(z.waves >= 1 && z.closest < 600, bwgame::format("Zerg AI: a wave reached the player's base (%d wave(s), the closest unit within %d px)", z.waves, z.closest).c_str()); }
		Ai::Level e = Ai::level("easy"), n = Ai::level("normal"), h = Ai::level("hard");
		check(e.first_wave == 8 * m && e.interval == 4 * m && e.size == 6 && n.first_wave == 6 * m && n.interval == 3 * m && n.size == 8 && h.first_wave == 4 * m && h.interval == 2 * m && h.size == 12,
		      "difficulty: easy 8 min / 4 min / 6 units, normal 6 / 3 / 8, hard 4 / 2 / 12");
	} catch (const std::exception& e) { std::cout << "ERROR: " << e.what() << "\n"; return 1; }
	std::cout << (failures ? "AITEST FAILED" : "AITEST PASSED") << "\n";
	return failures ? 1 : 0;
}
