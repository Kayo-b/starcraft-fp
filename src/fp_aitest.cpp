// Headless tests of the skirmish AI (fp_ai.h): against a passive player, it builds in steps (in each race), sends a wave to
// the player's base, leaves the player's selection alone, runs the same way twice, and its difficulty settings are what
// they say.
//
//   fp_aitest DATA_DIR MAP.scm
#include "fp_ai.h"
#include "fp_aiscript.h"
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

		// CampaignAi (fp_aiscript.h): aiscript.bin loader, synthetic bytecode control flow, real scripts in all three races, determinism
		AiScriptBin bin;
		bool loaded = bin.load_dir(data);
		check(loaded && bin.count() >= 130 && bin.has(AiScriptBin::fourcc("Ter3")) && bin.has(AiScriptBin::fourcc("TMED")) && bin.has(AiScriptBin::fourcc("PMED")) && bin.has(AiScriptBin::fourcc("TMCu")),
		      bwgame::format("aiscript.bin loaded (%d scripts; Ter3, TMED, PMED, TMCu present)", (int)bin.count()).c_str());

		// Synthetic bytecode: defaultbuild_off, build 6 SCVs, build 2 Barracks, multirun thread waits for 1 Barracks then trains 3 Marines,
		// main thread calls subroutine, waits for 2 Barracks, then attack_add + attack_prepare + attack_do.
		{ AiScriptBin syn;
		  auto put16 = [](std::vector<uint8_t>& v, uint16_t x) { v.push_back((uint8_t)x); v.push_back((uint8_t)(x >> 8)); };
		  // Build code with relative offsets then relocate by base=4
		  std::vector<uint8_t> code;
		  const uint16_t base = 4;
		  code.push_back(0x03); // start_town
		  code.push_back(0x23); // defaultbuild_off
		  code.push_back(0x06); code.push_back(6); put16(code, (uint16_t)U::Terran_SCV); code.push_back(130); // build 6 SCV
		  code.push_back(0x06); code.push_back(2); put16(code, (uint16_t)U::Terran_Barracks); code.push_back(80); // build 2 Barracks
		  code.push_back(0x48); size_t mr_patch = code.size(); put16(code, 0); // multirun child
		  code.push_back(0x01); put16(code, (uint16_t)U::Terran_Factory); size_t nj_patch = code.size(); put16(code, 0); // notowns_jump Factory -> ok
		  code.push_back(0x24); // stop (should be skipped)
		  uint16_t ok_addr = (uint16_t)(base + code.size());
		  code[nj_patch] = (uint8_t)ok_addr; code[nj_patch + 1] = (uint8_t)(ok_addr >> 8);
		  code.push_back(0x40); size_t call_patch = code.size(); put16(code, 0); // call sub
		  code.push_back(0x09); code.push_back(2); put16(code, (uint16_t)U::Terran_Barracks); // wait_build 2 Barracks
		  code.push_back(0x3e); code.push_back(3); put16(code, (uint16_t)U::Terran_Marine); // wait_force 3 Marines
		  code.push_back(0x0c); code.push_back(3); put16(code, (uint16_t)U::Terran_Marine); // attack_add 3 Marines
		  code.push_back(0x0d); // attack_prepare
		  code.push_back(0x0e); // attack_do
		  code.push_back(0x24); // stop
		  uint16_t sub_addr = (uint16_t)(base + code.size());
		  code[call_patch] = (uint8_t)sub_addr; code[call_patch + 1] = (uint8_t)(sub_addr >> 8);
		  code.push_back(0x41); // return
		  uint16_t child_addr = (uint16_t)(base + code.size());
		  code[mr_patch] = (uint8_t)child_addr; code[mr_patch + 1] = (uint8_t)(child_addr >> 8);
		  code.push_back(0x09); code.push_back(1); put16(code, (uint16_t)U::Terran_Barracks); // wait_build 1 Barracks
		  code.push_back(0x4c); code.push_back(3); put16(code, (uint16_t)U::Terran_Marine); // train 3 Marines
		  code.push_back(0x24); // stop
		  syn.add_custom(AiScriptBin::fourcc("TEST"), code);
		  Game g; g.open(data, map, race_t::terran, race_t::terran, 1, false);
		  const int ai_slot = g.enemy(); g.st().current_minerals[ai_slot] = 1000;
		  CampaignAi cai(g, syn); cai.start(ai_slot, AiScriptBin::fourcc("TEST"));
		  for (int i = 0; i < 5 * m; ++i) { g.step(); cai.tick(); }
		  int bks = 0, mar = 0, scv = 0;
		  for (unit_t& u : g.st().player_units[ai_slot]) { if (g.fn().unit_dying(&u)) continue;
		    bks += u.unit_type->id == U::Terran_Barracks; mar += u.unit_type->id == U::Terran_Marine; scv += u.unit_type->id == U::Terran_SCV; }
		  check(bks >= 2 && mar >= 3 && scv == 6 && cai.waves(ai_slot) >= 1,
		        bwgame::format("synthetic bytecode (multirun, call/return, notowns_jump, wait_build, attack): %d Barracks, %d Marines, %d SCVs (capped at 6), %d wave(s)", bks, mar, scv, cai.waves(ai_slot)).c_str()); }

		// Real aiscript.bin scripts across all three races (TMED Terran, Ter3 Zerg, PMED Protoss)
		auto run_script = [&](const char sid[5], race_t ai_race, int frames, int start_minerals) {
			struct SOut { int waves = 0, peak_army = 0, closest = 1 << 30; bool selection = true; std::vector<uint32_t> hashes; std::map<U, int> have; };
			SOut o; Game g; g.open(data, map, race_t::terran, ai_race, 1, false);
			for (unit_t& u : g.st().player_units[g.owner()]) g.fn().u_set_status_flag(&u, unit_t::status_flag_invincible, true);
			const int ai_slot = g.enemy(); g.st().current_minerals[ai_slot] = start_minerals;
			unit_t* my_cc = nullptr; for (unit_t& u : g.st().player_units[g.owner()]) if (g.fn().ut_resource_depot(&u)) { my_cc = &u; break; }
			if (my_cc) g.select(my_cc);
			xy home = g.start_location(g.owner());
			CampaignAi cai(g, bin); cai.start(ai_slot, AiScriptBin::fourcc(sid));
			for (int i = 0; i < frames; ++i) {
				g.step(); cai.tick();
				if (i % 24 == 0) o.hashes.push_back(g.state_hash() ^ cai.hash());
				if (i % 48 == 0) {
					int army = 0;
					for (unit_t& u : g.st().player_units[ai_slot]) {
						if (g.fn().unit_dying(&u) || g.fn().ut_building(&u) || g.fn().ut_worker(&u)) continue;
						U id = u.unit_type->id;
						if (id == U::Zerg_Larva || id == U::Zerg_Egg || id == U::Zerg_Overlord) continue;
						++army;
						o.closest = std::min(o.closest, (int)std::hypot(u.sprite->position.x - home.x, u.sprite->position.y - home.y));
					}
					o.peak_army = std::max(o.peak_army, army);
					auto s = g.selection(); if (my_cc && (s.size() != 1 || s[0] != my_cc)) o.selection = false;
				}
			}
			for (unit_t& u : g.st().player_units[ai_slot]) if (!g.fn().unit_dying(&u)) ++o.have[u.unit_type->id];
			o.waves = cai.waves(ai_slot); return o;
		};
		{ auto t1 = run_script("TMED", race_t::terran, 10 * m, 500);
		  check(t1.have[U::Terran_Barracks] >= 1 && t1.have[U::Terran_Factory] >= 1 && t1.peak_army >= 4 && t1.waves >= 1 && t1.selection,
		        bwgame::format("aiscript TMED (Terran, 10 min): %d Barracks, %d Factory, peak %d combat units, %d wave(s), selection untouched", t1.have[U::Terran_Barracks], t1.have[U::Terran_Factory], t1.peak_army, t1.waves).c_str());
		  auto t2 = run_script("TMED", race_t::terran, 10 * m, 500);
		  check(t1.hashes == t2.hashes, bwgame::format("two runs of aiscript TMED agree on all %d sampled state+AI hashes", (int)t1.hashes.size()).c_str()); }
		{ auto z = run_script("Ter3", race_t::zerg, 10 * m, 500);
		  check(z.have[U::Zerg_Spawning_Pool] >= 1 && z.have[U::Zerg_Hydralisk_Den] >= 1 && z.peak_army >= 4 && z.waves >= 1,
		        bwgame::format("aiscript Ter3 (Zerg, 10 min): %d Spawning Pool, %d Hydralisk Den, peak %d combat units, %d wave(s)", z.have[U::Zerg_Spawning_Pool], z.have[U::Zerg_Hydralisk_Den], z.peak_army, z.waves).c_str()); }
		{ auto p = run_script("PMED", race_t::protoss, 10 * m, 500);
		  check(p.have[U::Protoss_Gateway] >= 1 && p.have[U::Protoss_Cybernetics_Core] >= 1 && p.peak_army >= 4 && p.waves >= 1,
		        bwgame::format("aiscript PMED (Protoss, 10 min): %d Gateway, %d Cybernetics Core, peak %d combat units, %d wave(s)", p.have[U::Protoss_Gateway], p.have[U::Protoss_Cybernetics_Core], p.peak_army, p.waves).c_str()); }
	} catch (const std::exception& e) { std::cout << "ERROR: " << e.what() << "\n"; return 1; }
	std::cout << (failures ? "AITEST FAILED" : "AITEST PASSED") << "\n";
	return failures ? 1 : 0;
}
