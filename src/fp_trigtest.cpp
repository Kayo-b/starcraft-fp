// Headless tests of mission games (fp_mission.h, fp_chk.h) and the parity maps (fp_parity.h): scenarios built over a
// stock map load both raw and as .scm, a mission sets up its players, picks its hero and reports what it cannot run, and
// every parity map ends in Victory for player 1 in our engine.
//
//   fp_trigtest DATA_DIR BASE_MAP.scm
#include "fp_fps.h"
#include "fp_mission.h"
#include "fp_parity.h"
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <memory>

using namespace fp;

static int failures = 0;
static void check(bool ok, const std::string& what) { std::cout << (ok ? "  ok   " : "  FAIL ") << what << "\n"; if (!ok) ++failures; }

struct Run { std::unique_ptr<Game> g; std::unique_ptr<Mission> m; };
static std::string data_dir, base_map;
static Run open_run(const chk::Scenario& sc) {
	std::vector<uint8_t> bytes = sc.bytes(); Run r; r.g = std::make_unique<Game>(); r.g->open_mission(data_dir, base_map, 1, &bytes);
	r.m = std::make_unique<Mission>(*r.g, sc); return r;
}
static Mission::End play(Run& r, int frames, std::vector<uint32_t>* hashes = nullptr) {
	for (int i = 0; i < frames && r.m->end() == Mission::End::none; ++i) { r.g->step(); if (hashes) hashes->push_back(r.g->state_hash()); }
	return r.m->end();
}
static const char* end_name(Mission::End e) { return e == Mission::End::victory ? "Victory" : e == Mission::End::defeat ? "Defeat" : e == Mission::End::draw ? "Draw" : "no result"; }

int main(int argc, char** argv) {
	std::cout << std::unitbuf;
	if (argc < 3) { std::cerr << "usage: fp_trigtest DATA_DIR BASE_MAP.scm\n"; return 2; }
	data_dir = argv[1]; base_map = argv[2];
	try {
		using namespace chk;
		Scenario base = Scenario::from_map(base_map);
		int ax, ay, bx, by;
		bool spots = parity_spots(data_dir, base_map, ax, ay, bx, by);
		check(spots, bwgame::format("two open spots near player 1's start: A (%d,%d), B (%d,%d)", ax, ay, bx, by).c_str());
		const int Marine = 0, Zergling = 37;

		// 1. A rebuilt scenario loads raw and as an .scm, with what was put in.
		{ chk::MissionMap m; m.players[0] = {kHuman, kTerran, 0}; m.players[7] = {kComputer, kZerg, 1};
		  m.loc("Here", ax - 32, ay - 32, ax + 32, ay + 32); m.units.push_back({Marine, ax, ay, 0}); m.units.push_back({Zergling, bx, by, 7});
		  Scenario sc = base; m.write_into(sc);
		  Run raw = open_run(sc);
		  int mar = raw.g->st().unit_counts[0][UnitTypes::Terran_Marine], zl = raw.g->st().unit_counts[7][UnitTypes::Zerg_Zergling];
		  check(mar == 1 && zl == 1 && raw.m->location_name(1) == "Here" && raw.m->location_name(64) == "Anywhere",
		        bwgame::format("a scenario rebuilt over the base map loads raw: player 1's Marine (%d), player 8's Zergling (%d), locations \"%s\" and \"%s\"", mar, zl, raw.m->location_name(1).c_str(), raw.m->location_name(64).c_str()).c_str());
		  std::string path = (std::filesystem::temp_directory_path() / "fp_trigtest_rebuilt.scm").string(); write_scm(path, sc);
		  Game g; g.open_mission(data_dir, path); Mission mm(g, Scenario::from_map(path));
		  check(g.st().unit_counts[0][UnitTypes::Terran_Marine] == 1 && g.st().unit_counts[7][UnitTypes::Zerg_Zergling] == 1 && mm.location_name(1) == "Here",
		        "written as a one-file .scm, it loads through the map file reader the same");
		  check(g.owner() == 0 && g.st().players[0].controller == player_t::controller_occupied && g.st().players[7].controller == player_t::controller_computer_game,
		        "mission setup: player 1 is the local (human) player, player 8 a computer player");
		  std::filesystem::remove(path); }

		// 2. The hero: the unit in "FP Hero", else the first armed ground unit; a map with none is refused.
		{ chk::MissionMap m; m.players[0] = {kHuman, kTerran, 0}; m.players[7] = {kComputer, kZerg, 1};
		  m.units.push_back({Marine, ax - 30, ay, 0}); m.units.push_back({Marine, ax + 30, ay, 0}); m.loc("FP Hero", ax + 10, ay - 20, ax + 50, ay + 20);
		  Scenario sc = base; m.write_into(sc); Run r = open_run(sc); unit_t* h = mission_hero(*r.g, *r.m);
		  check(h && h->sprite->position.x > ax, "the hero is the player's unit standing in location \"FP Hero\"");
		  chk::MissionMap n; n.players[0] = {kHuman, kTerran, 0}; n.players[7] = {kComputer, kZerg, 1}; n.units.push_back({Marine, ax - 30, ay, 0}); n.units.push_back({Marine, ax + 30, ay, 0});
		  Scenario sn = base; n.write_into(sn); Run rn = open_run(sn); unit_t* hn = mission_hero(*rn.g, *rn.m);
		  check(hn && hn->sprite->position.x < ax, "without one, the first armed ground unit in map order");
		  chk::MissionMap d; d.players[0] = {kHuman, kTerran, 0}; d.players[7] = {kComputer, kZerg, 1}; d.units.push_back({109 /* Supply Depot */, ax, ay, 0});
		  Scenario sd = base; d.write_into(sd); Run rd = open_run(sd);
		  check(mission_hero(*rd.g, *rd.m) == nullptr, "a map that gives the player no armed unit has no hero (the mission is refused)"); }

		// 3. Per-hero tuning: a Marine hero reaches twice the Gauss Rifle's range; the enemy's Marines keep theirs.
		{ chk::MissionMap m; m.players[0] = {kHuman, kTerran, 0}; m.players[7] = {kComputer, kTerran, 1};
		  m.units.push_back({Marine, ax, ay, 0}); m.units.push_back({Marine, bx, by, 7});
		  Scenario sc = base; m.write_into(sc); Run r = open_run(sc); Fps f(*r.g, 7, 200, 200, 90, true);
		  unit_t* h = mission_hero(*r.g, *r.m); f.start_mission(h); unit_t* e = nullptr; for (unit_t& u : r.g->st().player_units[7]) e = &u;
		  const weapon_type_t* w = h->unit_type->ground_weapon.operator->(); int base_range = r.g->fn().weapon_max_range(h, w);
		  check(e && (int)f.range(h) == base_range * 2 && r.g->fn().weapon_max_range(e, w) == base_range && f.range(e) == base_range,
		        bwgame::format("mission hero tuning: the hero reaches %.0f px, an enemy Marine %d (the Gauss Rifle's own %d)", f.range(h), e ? r.g->fn().weapon_max_range(e, w) : -1, base_range).c_str()); }

		// 4. Unsupported kinds are reported once and skipped; the rest of the trigger runs.
		{ chk::MissionMap m; m.players[0] = {kHuman, kTerran, 0}; m.players[7] = {kComputer, kZerg, 1};
		  auto& t = m.trigger({0}); t.conditions.push_back({kAlways}); t.actions.push_back({kDoodadState}); t.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 2, 0, kSetSwitchOn});
		  auto& u = m.trigger({0}); u.conditions.push_back({21 /* Score */, 0, 0, 0, 0, kAtLeast});  u.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 3, 0, kSetSwitchOn});
		  auto& v = m.trigger({0}); v.conditions.push_back({kAlways}); v.actions.push_back({kCenterView}); v.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 4, 0, kSetSwitchOn});
		  Scenario sc = base; m.write_into(sc); Run r = open_run(sc); play(r, 40);
		  std::string rep; for (auto& s : r.m->unsupported()) rep += (rep.empty() ? "" : "; ") + s;
		  check(r.m->unsupported().size() == 2 && rep.find("Set Doodad State") != std::string::npos && rep.find("Score") != std::string::npos, "unsupported kinds are listed once at load: " + rep);
		  check(r.m->switch_set(2) && !r.m->switch_set(3) && r.m->switch_set(4), "the map plays: an unsupported action is skipped, an unsupported condition is false, Center View does nothing and is not reported"); }

		// 5. The parity set: every map ends in Victory in our engine.
		auto maps = parity_maps(base, ax, ay, bx, by);
		for (auto& pm : maps) {
			Run r = open_run(pm.sc); int switch3 = -1, switch4 = -1; Mission::End e = Mission::End::none;
			for (int i = 0; i < 1200 && e == Mission::End::none; ++i) { r.g->step(); e = r.m->end(); if (switch3 < 0 && r.m->switch_set(3)) switch3 = r.g->frame(); if (switch4 < 0 && r.m->switch_set(4)) switch4 = r.g->frame(); }
			std::string extra;
			if (pm.id == "wait") extra = bwgame::format(" (the action after the 2000 ms wait ran %d frames later)", switch4 - switch3).c_str();
			if (pm.id == "elapsed") extra = bwgame::format(" (at frame %d)", r.g->frame()).c_str();
			if (pm.id == "kill-credit") extra = bwgame::format(" (player 1 kills %d, player 8 deaths %d)", r.m->kills(0, Zergling), r.m->deaths(7, Zergling)).c_str();
			if (pm.id == "text-comment") { std::string t = r.m->messages().empty() ? "" : r.m->messages()[0].text;
				check(t == "Hello from the parity map" && r.m->objectives() == "Win the parity map", "text and objectives reach the HUD with StarCraft's control codes removed (\"" + t + "\", \"" + r.m->objectives() + "\")"); }
			check(e == Mission::End::victory && (pm.id != "wait" || (switch4 - switch3 >= 45 && switch4 - switch3 <= 80)),
			      "parity " + pm.id + ": " + pm.what + " -> " + end_name(e) + extra);
		}

		// 6. Determinism: two runs of a parity map hold the same state on every frame.
		{ for (auto& pm : maps) if (pm.id == "create-order") {
			Run a = open_run(pm.sc), b = open_run(pm.sc); std::vector<uint32_t> ha, hb; // the game goes on after the result too
			for (int i = 0; i < 300; ++i) { a.g->step(); ha.push_back(a.g->state_hash()); b.g->step(); hb.push_back(b.g->state_hash()); }
			check(!ha.empty() && ha == hb, bwgame::format("two runs of the create-order map agree on all %d frames' state hashes", (int)ha.size()).c_str()); } }
	} catch (const std::exception& e) { std::cout << "ERROR: " << e.what() << "\n"; return 1; }
	std::cout << (failures ? "TRIGTEST FAILED" : "TRIGTEST PASSED") << "\n";
	return failures ? 1 : 0;
}
