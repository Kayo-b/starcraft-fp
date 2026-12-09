// Headless tests of campaign mode (fp_campaign.h): episode catalog, progression persistence, Set Next Scenario
// resolution (skipping unsupported Installation trap/door maps), OWNR Rescue Passive map loading, hero selection
// priority (story hero -> non-worker combat unit -> spawned race hero), hero respawn in base-building missions, and
// (when the local StarCraft install is present) loading and stepping all 60 playable original campaign maps.
//
//   fp_campaigntest DATA_DIR BASE_MAP.scm [SC_INSTALL_DIR]
#include "fp_aiscript.h"
#include "fp_campaign.h"
#include "fp_fps.h"
#include "fp_mission.h"
#include "fp_parity.h"
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>

using namespace fp;

static int failures = 0;
static void check(bool ok, const std::string& what) { std::cout << (ok ? "  ok   " : "  FAIL ") << what << "\n"; if (!ok) ++failures; }

int main(int argc, char** argv) {
	std::cout << std::unitbuf;
	if (argc < 3) { std::cerr << "usage: fp_campaigntest DATA_DIR BASE_MAP.scm [SC_INSTALL_DIR]\n"; return 2; }
	std::string data_dir = argv[1], base_map = argv[2];
	std::string install_dir = (argc >= 4 && argv[3][0]) ? argv[3] : "";
	if (install_dir.empty()) {
		if (const char* home = std::getenv("HOME")) {
			std::string def = std::string(home) + "/.wine/drive_c/GOG Games/Starcraft";
			if (CampaignCatalog::has_install(def)) install_dir = def;
		}
	}
	try {
		using namespace chk;
		// 1. Catalog and progression
		int total = (int)CampaignCatalog::all().size(), playable = 0, unplayable = 0;
		for (const auto& m : CampaignCatalog::all()) if (m.playable) ++playable; else ++unplayable;
		check(total == 64 && playable == 60 && unplayable == 4,
		      bwgame::format("catalog has all 64 original missions (%d playable, %d Installation trap/door maps skipped)", playable, unplayable).c_str());

		std::string prog_path = (std::filesystem::temp_directory_path() / "fp_campaigntest_prog.txt").string();
		std::filesystem::remove(prog_path);
		{ CampaignProgress prog; prog.load(prog_path);
		  const auto* t1 = CampaignCatalog::resolve("terran", &prog);
		  check(t1 && t1->id == "terran01", "resolving 'terran' starts at terran01 (Wasteland)");
		  prog.mark_completed("terran01"); prog.mark_completed("terran02"); prog.mark_completed("terran03");
		  CampaignProgress prog2; prog2.load(prog_path);
		  const auto* t5 = CampaignCatalog::resolve("terran", &prog2);
		  check(prog2.is_completed("terran03") && t5 && t5->id == "terran05",
		        "progression persists to disk and 'terran' skips unplayable terran04 (Installation) to terran05");
		  const auto* t3 = CampaignCatalog::resolve("terran:3", &prog2);
		  const auto* nxt = t3 ? CampaignCatalog::next_after(*t3) : nullptr;
		  check(t3 && t3->id == "terran03" && nxt && nxt->id == "terran05",
		        "next_after(terran03) skips terran04 and advances to terran05");
		  const auto* bwt4 = CampaignCatalog::by_id("bw-terran04");
		  const auto* br = bwt4 ? CampaignCatalog::next_after(*bwt4, "Terran05b.scx") : nullptr;
		  const auto* after_b = br ? CampaignCatalog::next_after(*br) : nullptr;
		  check(br && br->id == "bw-terran05b" && after_b && after_b->id == "bw-terran06",
		        "Set Next Scenario branching ('Terran05b.scx' -> bw-terran05b -> bw-terran06)"); }
		std::filesystem::remove(prog_path);

		// 2. OWNR Rescue Passive, Set Next Scenario, hero selection priority, and base-building hero respawn
		Scenario base = Scenario::from_map(base_map);
		int ax, ay, bx, by;
		check(parity_spots(data_dir, base_map, ax, ay, bx, by), "found open test spots on base map");

		// 2a. OWNR Rescue Passive (controller 3) loads without OpenBW error and rescues units on approach
		{ MissionMap m; m.players[0] = {kHuman, kTerran, 0}; m.players[2] = {kRescue, kTerran, 0}; m.players[7] = {kComputer, kZerg, 1};
		  int A = m.loc("A", ax - 48, ay - 48, ax + 48, ay + 48), B = m.loc("B", bx - 48, by - 48, bx + 48, by + 48);
		  m.units.push_back({(int)UnitTypes::Terran_Marine, ax, ay, 0});
		  m.units.push_back({(int)UnitTypes::Terran_Marine, bx, by, 2});
		  auto& t = m.trigger({0}); t.conditions.push_back({kAlways});
		  t.actions.push_back({kOrder, A, 0, 0, 0, kCurrentPlayer, B, (int)UnitTypes::Terran_Marine, kMoveOrder});
		  t.actions.push_back({kNextScenario, 0, m.str("Terran02.scm")});
		  Scenario sc = base; m.write_into(sc);
		  std::vector<uint8_t> bytes = sc.bytes();
		  Game g; g.open_mission(data_dir, base_map, 1, &bytes);
		  Mission mis(g, sc);
		  for (int i = 0; i < 400; ++i) g.step();
		  int p1_mar = g.st().unit_counts[0][UnitTypes::Terran_Marine];
		  check((g.rescue_mask() & (1u << 2)) != 0 && p1_mar == 2 && mis.next_scenario() == "Terran02.scm",
		        bwgame::format("OWNR Rescue Passive loads cleanly, rescues unit (P1 Marines=%d), Set Next Scenario='%s'", p1_mar, mis.next_scenario().c_str()).c_str()); }

		// 2b. Hero selection priority: story hero > non-worker combat unit > spawned race hero (allow_spawn)
		{ MissionMap m; m.players[0] = {kHuman, kZerg, 0}; m.players[7] = {kComputer, kTerran, 1};
		  m.units.push_back({(int)UnitTypes::Zerg_Drone, ax - 32, ay, 0});
		  m.units.push_back({(int)UnitTypes::Zerg_Zergling, ax, ay, 0});
		  m.units.push_back({(int)UnitTypes::Hero_Infested_Kerrigan, ax + 32, ay, 0});
		  Scenario sc = base; m.write_into(sc); std::vector<uint8_t> bytes = sc.bytes();
		  Game g; g.open_mission(data_dir, base_map, 1, &bytes); Mission mis(g, sc);
		  unit_t* h = mission_hero(g, mis, true);
		  check(h && h->unit_type->id == UnitTypes::Hero_Infested_Kerrigan, "mission_hero prefers story hero (Infested Kerrigan) over Drone and Zergling"); }
		{ MissionMap m; m.players[0] = {kHuman, kTerran, 0}; m.players[7] = {kComputer, kZerg, 1};
		  m.units.push_back({(int)UnitTypes::Terran_SCV, ax - 24, ay, 0});
		  m.units.push_back({(int)UnitTypes::Terran_Marine, ax + 24, ay, 0});
		  Scenario sc = base; m.write_into(sc); std::vector<uint8_t> bytes = sc.bytes();
		  Game g; g.open_mission(data_dir, base_map, 1, &bytes); Mission mis(g, sc);
		  unit_t* h = mission_hero(g, mis, true);
		  check(h && h->unit_type->id == UnitTypes::Terran_Marine, "mission_hero prefers non-worker combat unit (Marine) over SCV"); }
		{ MissionMap m; m.players[0] = {kHuman, kZerg, 0}; m.players[7] = {kComputer, kTerran, 1};
		  m.units.push_back({(int)UnitTypes::Zerg_Infested_Terran, ax - 32, ay, 0});
		  m.units.push_back({(int)UnitTypes::Zerg_Lurker, ax - 16, ay, 0});
		  m.units.push_back({(int)UnitTypes::Zerg_Zergling, ax, ay, 0});
		  m.units.push_back({(int)UnitTypes::Zerg_Hydralisk, ax + 24, ay, 0});
		  Scenario sc = base; m.write_into(sc); std::vector<uint8_t> bytes = sc.bytes();
		  Game g; g.open_mission(data_dir, base_map, 1, &bytes); Mission mis(g, sc);
		  unit_t* h = mission_hero(g, mis, true);
		  check(h && h->unit_type->id == UnitTypes::Zerg_Hydralisk, "mission_hero skips Infested Terran/Lurker and prefers ranged Hydralisk over melee Zergling"); }
		{ MissionMap m; m.players[0] = {kHuman, kProtoss, 0}; m.players[7] = {kComputer, kZerg, 1};
		  m.units.push_back({(int)UnitTypes::Protoss_Nexus, ax, ay, 0});
		  Scenario sc = base; m.write_into(sc); std::vector<uint8_t> bytes = sc.bytes();
		  Game g; g.open_mission(data_dir, base_map, 1, &bytes); Mission mis(g, sc);
		  unit_t* h = mission_hero(g, mis, true);
		  check(h && h->unit_type->id == UnitTypes::Hero_Fenix_Zealot, "mission_hero(..., allow_spawn=true) spawns race hero (Fenix Zealot) when base has no armed ground unit");
		  Fps f(g, 7, 200, 200, 90, true); f.start_mission(h, /*respawn=*/true);
		  g.fn().kill_unit(h);
		  for (int i = 0; i < 300; ++i) { g.step(); f.tick(); }
		  unit_t* rh = f.player();
		  int expected_rng = rh && rh->unit_type->ground_weapon ? (int)g.fn().weapon_max_range(rh, rh->unit_type->ground_weapon) * 2 : 0;
		  check(f.alive() && rh != h && rh && (int)f.range(rh) == expected_rng,
		        bwgame::format("base-building campaign hero respawns without double-tuning range (range=%d, expected=%d)", rh ? (int)f.range(rh) : 0, expected_rng).c_str()); }

		// 2c. Regression checks: Wait does not re-run earlier actions; ground-only elevation_flags (0x38) counts ground units; FORC 0-based -> 1..4
		{ MissionMap m; m.players[0] = {kHuman, kTerran, 0}; m.players[7] = {kComputer, kZerg, 1};
		  int G = m.loc("GroundOnly", ax - 48, ay - 48, ax + 48, ay + 48); m.locations.back().elevation = 0x38; // bits 3..5 set = exclude air, allow ground
		  m.units.push_back({(int)UnitTypes::Terran_Marine, ax, ay, 0});
		  auto& t1 = m.trigger({18}); // Force 1 (0-based 0 -> 1-based 1)
		  t1.conditions.push_back({kBring, G, kForce1, 1, (int)UnitTypes::Terran_Marine, kAtLeast});
		  t1.actions.push_back({kCreateUnit, G, 0, 0, 0, kCurrentPlayer, 0, (int)UnitTypes::Terran_Marine, 1});
		  t1.actions.push_back({kWait, 0, 0, 0, 2000});
		  t1.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 5, 0, kSetSwitchOn});
		  Scenario sc = base; m.write_into(sc); std::vector<uint8_t> bytes = sc.bytes();
		  Game g; g.open_mission(data_dir, base_map, 1, &bytes); Mission mis(g, sc);
		  for (int i = 0; i < 120; ++i) g.step();
		  int mar = g.st().unit_counts[0][UnitTypes::Terran_Marine];
		  check(g.st().players[0].force == 1 && mar == 2 && mis.switch_set(5),
		        bwgame::format("FORC 1-based, ground-only Bring(0x38), and Wait resume without re-executing earlier actions (force=%d, Marines=%d, sw5=%d)", g.st().players[0].force, mar, mis.switch_set(5) ? 1 : 0).c_str()); }

		// 3. Real local StarCraft & Brood War install: load bwscript.bin and load+step all 60 playable original campaign maps!
		if (CampaignCatalog::has_install(install_dir)) {
			AiScriptBin bin; bin.load_dir(data_dir);
			bool bw_ok = bin.load_broodat(install_dir);
			check(bw_ok && bin.count() >= 290 && bin.has(AiScriptBin::fourcc("PB1A")) && bin.has(AiScriptBin::fourcc("PB1B")) && bin.has(AiScriptBin::fourcc("TB2B")) && bin.has(AiScriptBin::fourcc("ZB4B")),
			      bwgame::format("BrooDat.mpq bwscript.bin loaded all 8-byte entries (%d total AI scripts; PB1A, PB1B, TB2B, ZB4B present)", (int)bin.count()).c_str());
			int ok_maps = 0, failed_maps = 0, unsup_maps = 0, early_ends = 0;
			std::string first_err;
			for (const auto& cm : CampaignCatalog::all()) {
				if (!cm.playable) continue;
				try {
					std::vector<uint8_t> raw = CampaignCatalog::load_chk(install_dir, cm);
					chk::Scenario scen = chk::Scenario::parse(raw.data(), raw.size());
					Game g; g.open_mission(data_dir, cm.id, 1, &raw);
					Mission mis(g, scen);
					CampaignAi cai(g, bin, &mis);
					if (!mis.unsupported().empty()) ++unsup_maps;
					unit_t* h = mission_hero(g, mis, /*allow_spawn=*/true);
					if (!h) throw std::runtime_error("no hero");
					Fps f(g, 7, 200, 200, 90, true); f.start_mission(h, true);
					for (int i = 0; i < 60; ++i) { g.step(); f.tick(); cai.tick(); }
					if (mis.end() != Mission::End::none) ++early_ends;
					++ok_maps;
				} catch (const std::exception& e) {
					++failed_maps;
					if (first_err.empty()) first_err = cm.id + ": " + e.what();
				}
			}
			check(ok_maps == 60 && failed_maps == 0 && unsup_maps == 0 && early_ends == 0,
			      bwgame::format("all 60 playable original StarCraft & Brood War campaign maps load, pick/spawn a hero and step cleanly (%d ok, %d failed, %d unsup, %d early-end%s)",
			                     ok_maps, failed_maps, unsup_maps, early_ends, first_err.empty() ? "" : ("; first: " + first_err).c_str()).c_str());
		} else {
			std::cout << "  skip original MPQ sweep (no StarCraft.mpq in SC_DIR)\n";
		}
	} catch (const std::exception& e) { std::cout << "ERROR: " << e.what() << "\n"; return 1; }
	std::cout << (failures ? "CAMPAIGNTEST FAILED" : "CAMPAIGNTEST PASSED") << "\n";
	return failures ? 1 : 0;
}
