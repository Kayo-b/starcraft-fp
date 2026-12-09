// Headless tests of mission games (fp_mission.h, fp_chk.h) and the parity maps (fp_parity.h): scenarios built over a
// stock map load both raw and as .scm, a mission sets up its players, picks its hero and reports what it cannot run, and
// every parity map ends in Victory for player 1 in our engine.
//
//   fp_trigtest DATA_DIR BASE_MAP.scm
#include "fp_fps.h"
#include "fp_mission.h"
#include "fp_parity.h"
#include "fp_support.h"
#include "fp_behavior.h"
#include "fp_squads.h"
#include "fp_missions.h"
#include "fp_aiscript.h"
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <set>
#include <memory>

using namespace fp;

static int failures = 0;
static void check(bool ok, const std::string& what) { std::cout << (ok ? "  ok   " : "  FAIL ") << what << "\n"; if (!ok) ++failures; }

struct Run { std::unique_ptr<Game> g; std::unique_ptr<Mission> m; };
static std::string data_dir, base_map; static int g_hero_hp_max = 0;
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
		  // Run AI Script with a town/melee script ('TMCu', twice: listed once), and the briefing-only condition Mission Briefing
		  auto& t = m.trigger({0}); t.conditions.push_back({kAlways}); t.actions.push_back({kAiScript, 0, 0, 0, 0, 0, 0x75434d54}); t.actions.push_back({kAiScript, 0, 0, 0, 0, 0, 0x75434d54}); t.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 2, 0, kSetSwitchOn});
		  auto& u = m.trigger({0}); u.conditions.push_back({kMissionBriefing, 0, 0, 0, 0, kAtLeast});  u.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 3, 0, kSetSwitchOn});
		  auto& v = m.trigger({0}); v.conditions.push_back({kAlways}); v.actions.push_back({kCenterView}); v.actions.push_back({kPauseGame}); v.actions.push_back({kUnpauseGame}); v.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 4, 0, kSetSwitchOn});
		  Scenario sc = base; m.write_into(sc); Run r = open_run(sc); play(r, 40);
		  std::string rep; for (auto& s : r.m->unsupported()) rep += (rep.empty() ? "" : "; ") + s;
		  check(r.m->unsupported().size() == 2 && rep.find("TMCu") != std::string::npos && rep.find("Mission Briefing") != std::string::npos, "unsupported kinds are listed once at load: " + rep);
		  check(r.m->switch_set(2) && !r.m->switch_set(3) && r.m->switch_set(4), "the map plays: an unsupported action is skipped, an unsupported condition is false, Center View and Pause / Unpause Game do nothing and are not reported"); }
		// 4b. Modify Unit Hangar Count: a Carrier armed, and launching them.
		{ chk::MissionMap m; m.players[0] = {kHuman, kProtoss, 0}; m.players[7] = {kComputer, kZerg, 1};
		  const int Carrier = (int)UnitTypes::Protoss_Carrier;
		  int A = m.loc("A", ax - 48, ay - 48, ax + 48, ay + 48); m.units.push_back({Carrier, ax, ay, 0});
		  auto& t = m.trigger({0}); t.conditions.push_back({kAlways}); t.actions.push_back({kModifyHangar, A, 0, 0, 0, kCurrentPlayer, 4, Carrier, 0}); t.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 2, 0, kSetSwitchOn});
		  auto& d = m.trigger({0}); d.conditions.push_back({kNever}); d.actions.push_back({kDoodadState, A, 0, 0, 0, 7, 0, (int)UnitTypes::Special_Pit_Door, kToggleSwitch});
		  Scenario sc = base; m.write_into(sc); Run r = open_run(sc); state_functions& fn = r.g->fn();
		  unit_t* carrier = nullptr; for (unit_t& u : r.g->st().player_units[0]) if (fn.unit_is_carrier(&u)) carrier = &u;
		  play(r, 40); size_t ic = carrier ? fn.unit_interceptor_count(carrier) : 0;
		  check(carrier && ic == 4 && r.m->switch_set(2), bwgame::format("Modify Unit Hangar Count +4: the Carrier holds %d Interceptors", (int)ic).c_str());
		  std::string rep; for (auto& s : r.m->unsupported()) rep += s + "; ";
		  check(rep.find("Set Doodad State (OpenBW runs no traps or doors)") != std::string::npos, "Set Doodad State is reported: " + rep);
		  unit_t* z = r.g->spawn((UnitTypes)Zergling, xy{ax + 120, ay}, 7); int out = 0;
		  if (carrier && z) { fn.set_unit_order(carrier, fn.get_order_type(Orders::CarrierAttack), z); for (int i = 0; i < 240; ++i) { r.g->step(); out = std::max(out, (int)carrier->carrier.outside_count); } }
		  check(out > 0, bwgame::format("and launches them when it attacks (%d out at once)", out).c_str()); }

		// 4c. Trigger utility AI scripts not covered directly by SC1 .scm parity maps: shared vision on/off (+Vi/-Vi),
		// SuiR, HaHe, DWHe (Brood War Corsair), StPt-before-StTg ordering, Bunker occupancy check, ClrC/VluA, and determinism.
		{ auto fcc = [](const char s[5]) -> int { return (int)((uint32_t)(uint8_t)s[0] | ((uint32_t)(uint8_t)s[1] << 8) | ((uint32_t)(uint8_t)s[2] << 16) | ((uint32_t)(uint8_t)s[3] << 24)); };
		  // Shared vision on (+Vi7) and off (-Vi7), plus ClrC and VluA accepted without warning
		  { chk::MissionMap m; m.players[0] = {kHuman, kTerran, 0}; m.players[7] = {kComputer, kZerg, 1};
		    int A = m.loc("A", ax - 48, ay - 48, ax + 48, ay + 48);
		    auto& t1 = m.trigger({0}); t1.conditions.push_back({kAlways}); t1.actions.push_back({kAiScript, 0, 0, 0, 0, 0, fcc("+Vi7")});
		    t1.actions.push_back({kAiScript, 0, 0, 0, 0, 0, fcc("ClrC")}); t1.actions.push_back({kAiScriptAt, A, 0, 0, 0, 0, fcc("VluA")});
		    auto& t2 = m.trigger({0}); t2.conditions.push_back({kElapsed, 0, 0, 3, 0, kAtLeast}); t2.actions.push_back({kAiScript, 0, 0, 0, 0, 0, fcc("-Vi7")});
		    Scenario sc = base; m.write_into(sc); Run r = open_run(sc);
		    play(r, 10); bool on = (r.g->st().shared_vision[7] & 1u) != 0;
		    play(r, 80); bool off = (r.g->st().shared_vision[7] & 1u) == 0;
		    check(on && off && r.m->unsupported().empty(), "shared vision +Vi7 / -Vi7 toggles vision and ClrC / VluA are accepted without warning"); }
		  // SuiR (random suicide) and HaHe (harass)
		  { chk::MissionMap m; m.players[0] = {kHuman, kTerran, 0}; m.players[7] = {kComputer, kZerg, 1};
		    m.units.push_back({Marine, ax, ay, 0}); m.units.push_back({Zergling, bx, by, 7, 1});
		    auto& t = m.trigger({7}); t.conditions.push_back({kAlways}); t.actions.push_back({kAiScript, 0, 0, 0, 0, 0, fcc("SuiR")});
		    Scenario sc = base; m.write_into(sc); Run r = open_run(sc); play(r, 400);
		    check(r.m->deaths(7, Zergling) >= 1, "SuiR sends player 8's Zergling to attack player 1"); }
		  { chk::MissionMap m; m.players[0] = {kHuman, kTerran, 0}; m.players[7] = {kComputer, kZerg, 1};
		    int A = m.loc("A", ax - 48, ay - 48, ax + 48, ay + 48);
		    m.units.push_back({Marine, ax, ay, 0}); m.units.push_back({Zergling, bx, by, 7, 1});
		    auto& t = m.trigger({7}); t.conditions.push_back({kAlways}); t.actions.push_back({kAiScriptAt, A, 0, 0, 0, 0, fcc("HaHe")});
		    Scenario sc = base; m.write_into(sc); Run r = open_run(sc); play(r, 400);
		    check(r.m->deaths(7, Zergling) >= 1, "HaHe sends player 8's combat units to attack-move to the location"); }
		  // DWHe (Brood War Corsair casts Disruption Web) and trainable Dark Templar (61) with MvTe
		  { chk::MissionMap m; m.players[0] = {kHuman, kTerran, 0}; m.players[7] = {kComputer, kProtoss, 1};
		    int B = m.loc("B", bx - 48, by - 48, bx + 48, by + 48);
		    m.units.push_back({(int)UnitTypes::Protoss_Corsair, ax, ay, 7});
		    m.units.push_back({(int)UnitTypes::Protoss_Dark_Templar, ax, ay, 7});
		    auto& t = m.trigger({7}); t.conditions.push_back({kAlways});
		    t.actions.push_back({kAiScriptAt, B, 0, 0, 0, 0, fcc("DWHe")});
		    t.actions.push_back({kAiScriptAt, B, 0, 0, 0, 0, fcc("MvTe")});
		    Scenario sc = base; m.write_into(sc); Run r = open_run(sc);
		    int webs = 0; bool dt_at_b = false;
		    for (int i = 0; i < 400; ++i) { r.g->step();
		      webs = std::max(webs, (int)r.g->st().unit_counts[11][UnitTypes::Spell_Disruption_Web]);
		      for (unit_t& u : r.g->st().player_units[7]) if (u.unit_type->id == UnitTypes::Protoss_Dark_Templar && std::hypot(u.sprite->position.x - bx, u.sprite->position.y - by) < 48) dt_at_b = true; }
		    check(webs >= 1 && dt_at_b, bwgame::format("DWHe casts Disruption Web (%d) and MvTe moves trainable Dark Templars (61) to B", webs).c_str()); }
		  // StPt listed BEFORE StTg in the same trigger still patrols to B (aiscript.bin wait 1 semantics)
		  { chk::MissionMap m; m.players[0] = {kHuman, kTerran, 0}; m.players[7] = {kComputer, kTerran, 1};
		    int A = m.loc("A", ax - 48, ay - 48, ax + 48, ay + 48), B = m.loc("B", bx - 48, by - 48, bx + 48, by + 48);
		    m.units.push_back({Marine, ax, ay, 7});
		    auto& t = m.trigger({7}); t.conditions.push_back({kAlways});
		    t.actions.push_back({kAiScriptAt, A, 0, 0, 0, 0, fcc("StPt")});
		    t.actions.push_back({kAiScriptAt, B, 0, 0, 0, 0, fcc("StTg")});
		    Scenario sc = base; m.write_into(sc); Run r = open_run(sc); play(r, 10);
		    bool patrolling = false; for (unit_t& u : r.g->st().player_units[7]) if (u.order_type->id == Orders::Patrol) patrolling = true;
		    check(patrolling, "StPt followed by StTg in the same trigger still starts patrolling to B"); }
		  // EnBk actually loads Marines inside the Bunker (and spreads across two bunkers if needed)
		  { chk::MissionMap m; m.players[0] = {kHuman, kTerran, 0}; m.players[7] = {kComputer, kTerran, 1};
		    int A = m.loc("A", ax - 48, ay - 48, ax + 48, ay + 48);
		    m.units.push_back({Marine, ax - 16, ay, 7}); m.units.push_back({Marine, ax + 16, ay, 7});
		    m.units.push_back({(int)UnitTypes::Terran_Bunker, bx, by, 7});
		    auto& t = m.trigger({7}); t.conditions.push_back({kAlways}); t.actions.push_back({kAiScriptAt, A, 0, 0, 0, 0, fcc("EnBk")});
		    Scenario sc = base; m.write_into(sc); Run r = open_run(sc); play(r, 400);
		    int loaded = 0; for (unit_t& u : r.g->st().player_units[7]) if (u.unit_type->id == UnitTypes::Terran_Bunker) for (unit_t* c : r.g->fn().loaded_units(&u)) { (void)c; ++loaded; }
		    check(loaded == 2, bwgame::format("EnBk loads both Marines inside the Bunker (%d loaded)", loaded).c_str()); } }
		// 4d. CampaignAi attached to Mission: real aiscript.bin script runs with no unsupported warning, deterministic hashes;
		// unknown script id ('XXXX') is still reported.
		{ AiScriptBin bin; bin.load_dir(data_dir);
		  auto run_cai = [&](uint32_t sid, std::vector<uint32_t>* hashes) {
		    chk::MissionMap m; m.players[0] = {kHuman, kTerran, 0}; m.players[7] = {kComputer, kZerg, 1};
		    m.units.push_back({Marine, ax, ay, 0}); m.units.push_back({(int)UnitTypes::Zerg_Hatchery, bx, by, 7});
		    auto& t = m.trigger({7}); t.conditions.push_back({kAlways}); t.actions.push_back({kAiScript, 0, 0, 0, 0, 0, (int)sid});
		    Scenario sc = base; m.write_into(sc); Run r = open_run(sc);
		    CampaignAi cai(*r.g, bin, r.m.get());
		    std::vector<std::string> uns = r.m->unsupported();
		    for (int i = 0; i < 300; ++i) { r.g->step(); cai.tick(); if (hashes) hashes->push_back(r.g->state_hash()); }
		    return std::pair<bool, std::vector<std::string>>{cai.active(7), uns};
		  };
		  std::vector<uint32_t> h1, h2;
		  auto [act1, uns1] = run_cai(AiScriptBin::fourcc("Ter3"), &h1);
		  auto [act2, uns2] = run_cai(AiScriptBin::fourcc("Ter3"), &h2);
		  check(act1 && uns1.empty() && act2 && h1 == h2 && h1.size() == 300, "CampaignAi attached to Mission runs 'Ter3' with no unsupported warning and deterministic hashes (300 frames)");
		  auto [actx, unsx] = run_cai(AiScriptBin::fourcc("XXXX"), nullptr);
		  std::string repx; for (auto& s : unsx) repx += s;
		  check(!actx && unsx.size() == 1 && repx.find("XXXX") != std::string::npos, "an unknown AI script id ('XXXX') is still reported as unsupported: " + repx); }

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

		// 6. Determinism: two runs of a parity map (and an AI-script map using RNG) hold the same state on every frame.
		{ for (auto& pm : maps) if (pm.id == "create-order" || pm.id == "ai-junkyard") {
			Run a = open_run(pm.sc), b = open_run(pm.sc); std::vector<uint32_t> ha, hb; // the game goes on after the result too
			for (int i = 0; i < 300; ++i) { a.g->step(); ha.push_back(a.g->state_hash()); b.g->step(); hb.push_back(b.g->state_hash()); }
			check(!ha.empty() && ha == hb, bwgame::format("two runs of %s agree on all %d frames' state hashes", pm.id.c_str(), (int)ha.size()).c_str()); } }
		// 7. Support (fp_support.h): directives, the kit, stim, the three calls, their charges and cooldowns.
		auto support_run = [&](std::vector<uint32_t>* hashes) {
			chk::MissionMap m; m.players[0] = {kHuman, kTerran, 0}; m.players[7] = {kComputer, kZerg, 1};
			m.loc("FP Hero", ax - 24, ay - 24, ax + 24, ay + 24); int B = m.loc("B", bx - 24, by - 24, bx + 24, by + 24);
			m.units.push_back({Marine, ax, ay, 0}); m.units.push_back({Zergling, ax + 60, ay, 7});
			auto& t = m.trigger({0}); t.conditions.push_back({kAlways});
			t.actions.push_back({kComment, 0, m.str("fp: grant scan 2; cooldown scan 5")}); t.actions.push_back({kComment, 0, m.str("remember to add a briefing")});
			t.actions.push_back({kComment, 0, m.str("fp: grnat scan; grant drop")}); t.actions.push_back({kComment, 0, m.str("  FP: damage 150")});
			auto& u = m.trigger({0}); u.conditions.push_back({kBring, B, kCurrentPlayer, 1, Marine, kAtLeast}); u.actions.push_back({kComment, 0, m.str("fp: grant airstrike")});
			Scenario sc = base; m.write_into(sc); Run r = open_run(sc); Fps f(*r.g, 7, 200, 200, 90, true); f.start_mission(mission_hero(*r.g, *r.m)); Support sup(*r.g, f, r.m.get());
			auto step = [&](int n) { for (int i = 0; i < n; ++i) { r.g->step(); f.tick(); sup.tick(); if (hashes) hashes->push_back(r.g->state_hash()); } };
			struct Out { bool directives, plain, late, typo, damage, heal, no_stim, stim, no_charge, scan, cooldown, again, drop, drop_gone, strike, strike_gone; std::string why; } o{};
			unit_t* h = f.player(); g_hero_hp_max = h->unit_type->hitpoints.integer_part();
			step(3);
			o.directives = sup.charges(0, Support::kScan) == 2 && sup.cooldown(0, Support::kScan) == 5 && sup.charges(0, Support::kDrop) == 1;
			o.plain = sup.reported().size() == 1; o.typo = o.plain && sup.reported()[0].find("grnat scan") != std::string::npos;
			o.late = sup.charges(0, Support::kAirstrike) == 0;
			// damage 150: the Gauss Rifle's 6 is 9 on an unarmoured Zergling
			unit_t* z = nullptr; for (unit_t& e : r.g->st().player_units[7]) z = &e;
			r.g->fn().u_set_status_flag(h, unit_t::status_flag_invincible, true);
			int z0 = z ? (int)z->hp.integer_part() : 0; if (z) f.fire(z); int z1 = z ? (int)z->hp.integer_part() : 0;
			o.damage = f.damage_percent() == 150 && z && z0 - z1 == 9; o.why += bwgame::format("damage %d->%d; ", z0, z1).c_str();
			if (z) r.g->fn().kill_unit(z); step(2);
			r.g->fn().set_unit_hp(h, fp8::integer(10)); sup.directive(0, "fp: heal"); o.heal = (int)h->hp.integer_part() == g_hero_hp_max;
			int hp0 = (int)h->hp.integer_part(); o.no_stim = !f.stim_researched() && !f.can_stim(); f.stim(); step(1); o.no_stim = o.no_stim && (int)h->hp.integer_part() == hp0 && !f.stimmed();
			r.g->st().tech_researched[0][TechTypes::Stim_Packs] = true;
			f.stim(); step(1); double top = 0; for (int i = 0; i < 12; ++i) { f.drive(1, 0); step(1); top = std::max(top, f.speed()); } f.drive(0, 0); f.halt();
			o.stim = f.stimmed() && (int)h->hp.integer_part() == hp0 - 10 && top > 270; o.why += bwgame::format("stim hp %d->%d top %.0f px/s; ", hp0, (int)h->hp.integer_part(), top).c_str();
			o.no_charge = !sup.call(Support::kAirstrike, bx, by).empty();
			o.scan = sup.call(Support::kScan, bx, by).empty(); step(2);
			o.scan = o.scan && r.g->st().unit_counts[0][UnitTypes::Spell_Scanner_Sweep] == 1;
			std::string again = sup.call(Support::kScan, bx, by); o.cooldown = again.find("ready in") != std::string::npos; o.why += "second scan: " + again + "; ";
			step(5 * Support::kFrames); o.again = sup.call(Support::kScan, bx, by).empty() && sup.charges(0, Support::kScan) == 0 + 0; step(1); o.again = o.again && sup.charges(0, Support::kScan) == 0;
			// the drop: the hero at half HP, the drop at its feet
			r.g->fn().set_unit_hp(h, fp8::integer(g_hero_hp_max / 2)); bool sent = sup.call(Support::kDrop, h->sprite->position.x, h->sprite->position.y).empty(); int healed_at = -1;
			for (int i = 0; i < 40 * Support::kFrames && (sup.in_progress() || i < 2); ++i) { step(1); if (healed_at < 0 && (int)h->hp.integer_part() == g_hero_hp_max) healed_at = i; }
			auto alive_of = [&](UnitTypes t) { int n = 0; for (unit_t& e : r.g->st().player_units[0]) if (e.unit_type->id == t && !r.g->fn().unit_dying(&e)) ++n; return n; };
			step(4); o.drop = sent && healed_at > 0; o.drop_gone = sup.in_progress() == 0 && alive_of(UnitTypes::Terran_Dropship) == 0 && r.m->deaths(0, (int)UnitTypes::Terran_Dropship) == 0;
			o.why += bwgame::format("healed after %d frames; ", healed_at).c_str();
			// the airstrike: the hero walks to B (the objective grants one), two Zerglings at A get the strike
			f.place(bx, by); step(40); bool got = sup.charges(0, Support::kAirstrike) == 1; o.late = o.late && got;
			unit_t* z2 = r.g->spawn(UnitTypes::Zerg_Zergling, xy{ax - 10, ay}, 7); unit_t* z3 = r.g->spawn(UnitTypes::Zerg_Zergling, xy{ax + 10, ay + 10}, 7);
			int k0 = r.m->kills(0, Zergling); bool called = z2 && z3 && sup.call(Support::kAirstrike, ax, ay).empty(); int wraiths = 0;
			for (int i = 0; i < 60 * Support::kFrames && (sup.in_progress() || i < 2); ++i) { step(1); wraiths = std::max(wraiths, (int)sup.units(Support::kAirstrike).size());
				if (getenv("FP_DEBUG_STRIKE") && i % 24 == 0) { std::cout << "t" << i; for (unit_t* w : sup.units(Support::kAirstrike)) std::cout << " W(" << w->sprite->position.x << "," << w->sprite->position.y << " o" << (int)w->order_type->id << ")";
					for (unit_t& e : r.g->st().player_units[7]) if (!r.g->fn().unit_dying(&e)) std::cout << " Z(" << e.sprite->position.x << "," << e.sprite->position.y << " hp" << (int)e.hp.integer_part() << ")"; std::cout << " hero(" << h->sprite->position.x << "," << h->sprite->position.y << ")\n"; } }
			int zl = 0; for (unit_t& e : r.g->st().player_units[7]) if (!r.g->fn().unit_dying(&e)) ++zl;
			o.strike = called && wraiths == 3 && zl == 0 && r.m->kills(0, Zergling) - k0 >= 2;
			step(4); o.strike_gone = sup.in_progress() == 0 && alive_of(UnitTypes::Terran_Wraith) == 0 && r.m->deaths(0, (int)UnitTypes::Terran_Wraith) == 0;
			o.why += bwgame::format("%d Wraiths, %d Zerglings left, kills +%d", wraiths, zl, r.m->kills(0, Zergling) - k0).c_str();
			return o; };
		{ std::vector<uint32_t> ha, hb; auto o = support_run(&ha); support_run(&hb);
		  check(o.directives, "fp: directives: \"grant scan 2; cooldown scan 5\" gives 2 scans with a 5 s cooldown, the next comment's grant a drop");
		  check(o.plain && o.typo, "a plain comment does nothing; \"grnat scan\" is reported once (" + (std::string)(o.typo ? "" : "not ") + "found) and the grant after it applies");
		  check(o.late, "a grant on an objective's trigger applies only once its conditions hold (the airstrike when the hero reaches B)");
		  check(o.damage, "kit: after \"fp: damage 150\" a Gauss Rifle shot takes 9 HP off a Zergling (" + o.why.substr(0, o.why.find(';')) + ")");
		  check(o.heal, "kit: \"fp: heal\" restores the hero to full HP");
		  check(o.no_stim, "Stim Packs without the research: G does nothing");
		  check(o.stim, "Stim Packs researched: G costs 10 HP and the hero runs half again as fast (" + o.why + ")");
		  check(o.no_charge, "a call without charges is refused");
		  check(o.scan, "a scan puts the player's Scanner Sweep at the point");
		  check(o.cooldown && o.again, "a second scan during its cooldown is refused, and accepted once the cooldown is over");
		  check(o.drop && o.drop_gone, "a supply drop heals the hero, and the Dropship leaves without counting as a unit or a death");
		  check(o.strike && o.strike_gone, "an airstrike's Wraiths kill the Zerglings (kills for the player) and leave without a trace");
		  check(!ha.empty() && ha == hb, bwgame::format("two runs with the same calls agree on all %d frames", (int)ha.size()).c_str()); }
		// 8. Enemy behaviour (fp_behavior.h): posts, sight, hearing, the alarm, losing contact, patrols, hunt and hold.
		{ MapProbe probe(data_dir, base_map);
		  int hx = ax, hy = ay; xy from{ax, ay};
		  int cx = ax - 640, cy = ay; bool okc = probe.snap(cx, cy, 64, from, [&](int x, int y) { return probe.height(x, y) == probe.height(ax, ay) && std::hypot(x - ax, y - ay) > 500; });
		  int dx = cx - 900, dy = cy; bool okd = probe.snap(dx, dy, 32, from, [&](int x, int y) { return std::hypot(x - cx, y - cy) > 800; });
		  int sx = cx + 200, sy = cy; bool oks = probe.snap(sx, sy, 16, from, [&](int x, int y) { double d = std::hypot(x - cx, y - cy); return d > 150 && d < 200 && probe.height(x, y) == probe.height(cx, cy); });
		  check(okc && okd && oks, bwgame::format("behaviour spots: squad (%d,%d), far post (%d,%d), seen from (%d,%d)", cx, cy, dx, dy, sx, sy).c_str());
		  struct BRun { Run r; std::unique_ptr<Fps> f; std::unique_ptr<Support> sup; std::unique_ptr<Behavior> b; void step(int n, std::vector<uint32_t>* h = nullptr) { for (int i = 0; i < n; ++i) { r.g->step(); f->tick(); sup->tick(); b->tick(); if (h) h->push_back(r.g->state_hash()); } } };
		  auto make = [&](const std::function<void(chk::MissionMap&)>& extra) {
			chk::MissionMap m; m.players[0] = {kHuman, kTerran, 0}; m.players[7] = {kComputer, kTerran, 1};
			m.loc("FP Hero", hx - 24, hy - 24, hx + 24, hy + 24); m.loc("Squad", cx - 80, cy - 80, cx + 80, cy + 80); m.loc("Far", dx - 64, dy - 64, dx + 64, dy + 64);
			m.units.push_back({Marine, hx, hy, 0});
			for (int i = 0; i < 4; ++i) m.units.push_back({Marine, cx + (i % 2) * 30 - 15, cy + (i / 2) * 30 - 15, 7});
			m.units.push_back({Marine, dx - 15, dy, 7}); m.units.push_back({Marine, dx + 15, dy, 7});
			if (extra) extra(m);
			Scenario sc = base; m.write_into(sc); BRun b{open_run(sc)}; b.f = std::make_unique<Fps>(*b.r.g, 7, 200, 200, 90, true); unit_t* h = mission_hero(*b.r.g, *b.r.m); b.f->start_mission(h);
			b.r.g->fn().u_set_status_flag(h, unit_t::status_flag_invincible, true);
			b.sup = std::make_unique<Support>(*b.r.g, *b.f, b.r.m.get()); b.b = std::make_unique<Behavior>(*b.r.g, *b.f, *b.r.m, b.sup.get()); return b; };
		  auto near_xy = [](unit_t* u, int x, int y, int r) { return u && std::hypot(u->sprite->position.x - x, u->sprite->position.y - y) <= r; };
		  auto group = [&](BRun& b, int x, int y, int r) { std::vector<unit_t*> v; for (unit_t& u : b.r.g->st().player_units[7]) if (!b.r.g->fn().unit_dying(&u) && near_xy(&u, x, y, r)) v.push_back(&u); return v; };
		  { BRun b = make(nullptr); auto sq = group(b, cx, cy, 80), far = group(b, dx, dy, 64); b.step(30 * 24);
			bool calm = sq.size() == 4; for (unit_t* u : sq) calm = calm && b.b->state(u) == Behavior::kCalm && near_xy(u, b.b->post(u).x, b.b->post(u).y, 32);
			check(calm, "a squad the hero stays away from stays calm at its posts for 30 s");
			b.f->place(sx, sy); b.step(12); int alert = 0; for (unit_t* u : sq) alert += b.b->state(u) == Behavior::kAlert; int far_alert = 0; for (unit_t* u : far) far_alert += b.b->state(u) == Behavior::kAlert;
			check(alert == 4 && far_alert == 0 && b.b->detected(), bwgame::format("seen within sight range: the whole squad is alert (%d of 4), the far post stays calm (%d alert), the hero is DETECTED", alert, far_alert).c_str());
			b.f->place(hx, hy); b.step(36 * 24); int home = 0; for (unit_t* u : sq) home += b.b->state(u) == Behavior::kCalm && near_xy(u, b.b->post(u).x, b.b->post(u).y, 40);
			check(home == 4 && !b.b->detected(), bwgame::format("contact lost: they search, walk back and are calm at their posts again (%d of 4), UNDETECTED", home).c_str()); }
		  { // heard: the hero 300 px from the squad, out of its sight, shoots a Zergling on its far side
			int zx = cx + 420, zy = cy; BRun b = make([&](chk::MissionMap& m) { m.units.push_back({Zergling, zx, zy, 7}); });
			int px = cx + 300, py = cy; probe.snap(px, py, 8, from); b.f->place(px, py); b.step(24); auto sq = group(b, cx, cy, 80);
			int before = 0; for (unit_t* u : sq) before += b.b->state(u) == Behavior::kAlert;
			unit_t* z = nullptr; for (unit_t& u : b.r.g->st().player_units[7]) if (u.unit_type->id == UnitTypes::Zerg_Zergling) z = &u;
			if (z) b.f->fire(z); b.step(12); int after = 0; for (unit_t* u : sq) after += b.b->state(u) == Behavior::kAlert;
			check(z && before == 0 && after == 4, bwgame::format("heard: the hero's shot 300 px away alerts the squad (%d alert before, %d after)", before, after).c_str()); }
		  { // cloaked (ghost-spec-ops): a Ghost hero cloaked within the squad's sight is not seen, its shot 300 px off is not heard,
			// and the Zergling it hits notices it
			int zx = cx + 420, zy = cy; BRun b = make([&](chk::MissionMap& m) { m.units[0].type = 1; m.researched.push_back({0, 10}); m.units.push_back({Zergling, zx, zy, 7}); });
			unit_t* h = b.f->player(); if (h) h->energy = fp8::integer(200); b.f->cloak(true); b.step(12); auto sq = group(b, cx, cy, 80);
			b.f->place(sx, sy); b.step(48); int seen = 0; for (unit_t* u : sq) seen += b.b->state(u) == Behavior::kAlert;
			check(b.f->ghost() && b.f->cloaked() && seen == 0 && !b.b->detected(), bwgame::format("cloaked: a Ghost in the squad's sight is not seen (%d of %d alert), UNDETECTED", seen, (int)sq.size()).c_str());
			int px = cx + 300, py = cy; probe.snap(px, py, 8, from); b.f->place(px, py); b.step(24);
			unit_t* z = nullptr; for (unit_t& u : b.r.g->st().player_units[7]) if (u.unit_type->id == UnitTypes::Zerg_Zergling) z = &u;
			if (z) b.r.g->fn().set_unit_hp(z, fp8::integer(35)); if (z) b.f->fire(z); b.step(12); int heard = 0; for (unit_t* u : sq) heard += b.b->state(u) == Behavior::kAlert;
			check(z && heard == 0 && b.b->state(z) == Behavior::kAlert, bwgame::format("cloaked: its shot 300 px from the squad is not heard (%d alert), the Zergling it hit notices (%s)", heard, z && b.b->state(z) == Behavior::kAlert ? "alert" : "calm").c_str()); }
		  { // allied: a computer player allied with the hero's player (Set Alliance Status) leaves the hero alone in its sight
			BRun b = make([&](chk::MissionMap& m) { auto& t = m.trigger({7}); t.conditions.push_back({kAlways}); t.actions.push_back({kAlliance, 0, 0, 0, 0, 0, 0, 1}); });
			b.step(12); auto sq = group(b, cx, cy, 80); b.f->place(sx, sy); b.step(48); int alert = 0; for (unit_t* u : sq) alert += b.b->state(u) == Behavior::kAlert;
			check(sq.size() == 4 && alert == 0 && !b.b->detected() && b.r.g->st().alliances[7][0] == 1, bwgame::format("allied: a squad whose player is allied with the hero's does not notice it in its sight (%d of %d alert)", alert, (int)sq.size()).c_str()); }
		  { // from below: a Marine below a plateau's edge does not see the hero on top, within sight range
			int lx = -1, ly = -1, ux = -1, uy = -1;
			for (int y = 64; y < 4032 && lx < 0; y += 32) for (int x = 64; x < 4032 && lx < 0; x += 32) {
				if (!probe.open(x, y, 16) || probe.height(x, y) == 0) continue;
				for (int k = 0; k < 8 && lx < 0; ++k) { int qx = x + (int)(std::cos(k * 0.785) * 160), qy = y + (int)(std::sin(k * 0.785) * 160);
					if (qx > 0 && qy > 0 && qx < 4096 && qy < 4096 && probe.open(qx, qy, 16) && probe.height(qx, qy) < probe.height(x, y)) { ux = x; uy = y; lx = qx; ly = qy; } } }
			BRun b = make([&](chk::MissionMap& m) { if (lx >= 0) m.units.push_back({Marine, lx, ly, 7}); }); b.f->place(ux, uy); b.step(48);
			unit_t* low = nullptr; for (unit_t& u : b.r.g->st().player_units[7]) if (near_xy(&u, lx, ly, 24)) low = &u;
			check(lx >= 0 && low && b.b->state(low) == Behavior::kCalm, bwgame::format("from below: a Marine 160 px below the hero's plateau (%d,%d -> %d,%d) does not see it", lx, ly, ux, uy).c_str()); }
		  { // hold, hunt, an unknown location, and a patrol that resumes
			BRun b = make([&](chk::MissionMap& m) { auto& t = m.trigger({7}); t.conditions.push_back({kAlways});
				t.actions.push_back({kComment, 0, m.str("fp: hold Squad; hunt Far; hunt Nowhere")}); });
			b.step(12); auto sq = group(b, cx, cy, 80), far = group(b, dx, dy, 64);
			double d0 = 0; for (unit_t* u : far) d0 += std::hypot(u->sprite->position.x - hx, u->sprite->position.y - hy);
			b.f->place(sx, sy); b.step(10 * 24); bool held = sq.size() == 4; for (unit_t* u : sq) held = held && near_xy(u, b.b->post(u).x, b.b->post(u).y, 16);
			double d1 = 0; bool hunting = far.size() == 2; for (unit_t* u : far) { hunting = hunting && b.b->hunting(u); d1 += std::hypot(u->sprite->position.x - sx, u->sprite->position.y - sy); }
			std::string rep; for (auto& x : b.sup->reported()) rep += x;
			check(held, "fp: hold: the squad stays at its posts while the hero stands in its sight");
			check(hunting && d1 < d0 * 0.6, bwgame::format("fp: hunt: the far post heads for the hero (%.0f px away in total, from %.0f)", d1, d0).c_str());
			check(rep.find("hunt nowhere") != std::string::npos && rep.find("unknown location") != std::string::npos, "an unknown location is reported: " + rep); }
		  { BRun b = make([&](chk::MissionMap& m) { int A2 = m.loc("Pa", cx - 40, cy - 40, cx + 40, cy + 40), B2 = m.loc("Pb", cx + 260, cy - 40, cx + 340, cy + 40);
				auto& t = m.trigger({7}); t.conditions.push_back({kAlways}); t.actions.push_back({kOrder, A2, 0, 0, 0, kCurrentPlayer, B2, Marine, kPatrolOrder}); });
			b.step(12); auto sq = group(b, cx, cy, 80); unit_t* u0 = sq.empty() ? nullptr : sq[0];
			b.f->place(sx, sy); b.step(12); bool was_alert = u0 && b.b->state(u0) == Behavior::kAlert; b.f->place(hx, hy); b.step(40 * 24);
			check(u0 && was_alert && b.b->state(u0) == Behavior::kCalm && u0->order_type->id == Orders::Patrol, "a patrol alerted and calmed down patrols again"); }
		  { std::vector<uint32_t> h1, h2; for (auto* h : {&h1, &h2}) { BRun b = make(nullptr); b.step(48, h); b.f->place(sx, sy); b.step(24 * 24, h); b.f->place(hx, hy); b.step(12 * 24, h); }
			check(!h1.empty() && h1 == h2, bwgame::format("two runs of the same behaviour agree on all %d frames", (int)h1.size()).c_str()); } }

		// 9. Outpost Raid: written, loaded, played through by script.
		{ chk::Scenario sc; std::string why; bool built = outpost_raid(data_dir, base_map, sc, why);
		  check(built, "Outpost Raid builds over the base map" + (why.empty() ? std::string() : ": " + why));
		  if (built) {
			auto play_outpost = [&](bool die) {
				Run r = open_run(sc); Fps f(*r.g, 7, 200, 200, 90, true); unit_t* h = mission_hero(*r.g, *r.m); f.start_mission(h);
				Support sup(*r.g, f, r.m.get()); Behavior beh(*r.g, f, *r.m, &sup); r.g->fn().u_set_status_flag(h, unit_t::status_flag_invincible, true);
				auto step = [&](int n) { for (int i = 0; i < n && r.m->end() == Mission::End::none && f.alive(); ++i) { r.g->step(); f.tick(); sup.tick(); beh.tick(); } };
				auto said = [&](const char* t) { for (auto& m : r.m->messages()) if (m.text.find(t) != std::string::npos) return true; return false; };
				auto loc_centre = [&](const char* n) { int id = r.m->location_id(n); auto& a = r.g->st().locations.at(id - 1).area; return xy{(a.from.x + a.to.x) / 2, (a.from.y + a.to.y) / 2}; };
				step(4);
				int marines = r.g->st().unit_counts[7][UnitTypes::Terran_Marine], firebats = r.g->st().unit_counts[7][UnitTypes::Terran_Firebat], turret = r.g->st().unit_counts[7][UnitTypes::Terran_Missile_Turret], depots = r.g->st().unit_counts[7][UnitTypes::Terran_Supply_Depot];
				if (die) { r.g->fn().u_set_status_flag(h, unit_t::status_flag_invincible, false); r.g->fn().kill_unit(h); step(30);
					check(!f.alive() && r.m->end() == Mission::End::none, "Outpost Raid: the hero's death ends the mission as a failure (no trigger needed)"); return; }
				check(marines == 9 && firebats == 2 && turret == 1 && depots == 2 && said("Get up on that ridge") && sup.charges(0, Support::kScan) == 1 && h->unit_type->id == UnitTypes::Terran_Ghost && f.can_cloak(),
				      bwgame::format("Outpost Raid loads: %d Marines, %d Firebats, the relay turret (%d), %d depots; the briefing; a scan; the hero a Ghost with Personnel Cloaking", marines, firebats, turret, depots).c_str());
				xy evac = loc_centre("Evac"), ridge = loc_centre("Ridge");
				f.place(evac.x, evac.y); step(4 * 24); check(r.m->end() == Mission::End::none, "Outpost Raid: the evac point before the relay is down does not end the mission");
				f.place(ridge.x, ridge.y); step(3 * 24); check(said("Good view") && sup.charges(0, Support::kAirstrike) == 1, "Outpost Raid: the ridge grants an airstrike");
				for (unit_t& u : r.g->st().player_units[7]) if (u.unit_type->id == UnitTypes::Terran_Missile_Turret) r.g->fn().kill_unit(&u);
				r.g->fn().set_unit_hp(h, fp8::integer(5)); step(3 * 24);
				int hunters = 0; for (unit_t& u : r.g->st().player_units[7]) hunters += beh.hunting(&u);
				check(said("Relay's down") && sup.charges(0, Support::kDrop) == 1 && (int)h->hp.integer_part() == (int)h->unit_type->hitpoints.integer_part() && hunters >= 6,
				      bwgame::format("Outpost Raid: the relay down grants a drop, heals the hero, and the outpost hunts it (%d hunters)", hunters).c_str());
				f.place(evac.x, evac.y); step(4 * 24);
				check(r.m->end() == Mission::End::victory && said("Dropship's here"), "Outpost Raid: the evac point after that is Victory");
			};
			play_outpost(false); play_outpost(true);
		  } }

		// 10. The squad missions (raynor-squad, zerg-protoss-start): Raynor's Raiders (Terran), Fenix's Vanguard (Protoss), Hunter
		// Killer (Zerg), each written, loaded and played through by script; the support calls bring the player's race's units.
		for (const SquadMission& spec : {raynors_raiders_spec(), fenix_spec(), hunter_killer_spec()}) {
		  chk::Scenario sc; std::string why; bool built = squad_mission(spec, data_dir, base_map, sc, why); const std::string N = spec.name.substr(3); // "fp raynor's raiders" -> "raynor's raiders"
		  check(built, N + " builds over the base map" + (why.empty() ? std::string() : ": " + why));
		  if (!built) continue;
		  auto play = [&](bool die) {
			Run r = open_run(sc); Fps f(*r.g, 7, 200, 200, 90, true); unit_t* h = mission_hero(*r.g, *r.m); f.start_mission(h);
			Support sup(*r.g, f, r.m.get()); Behavior beh(*r.g, f, *r.m, &sup); std::unique_ptr<Squads> sq = mission_squad(*r.g, f, *r.m);
			r.g->fn().u_set_status_flag(h, unit_t::status_flag_invincible, true);
			auto step = [&](int n) { for (int i = 0; i < n && r.m->end() == Mission::End::none && f.alive(); ++i) { r.g->step(); f.tick(); sup.tick(); beh.tick(); if (sq) sq->tick(); } };
			auto said = [&](const std::string& t) { std::string k = Mission::plain(t).substr(0, 24); for (auto& m : r.m->messages()) if (m.text.find(k) != std::string::npos) return true; return false; };
			auto loc = [&](const char* n) { int id = r.m->location_id(n); auto& a = r.g->st().locations.at(id - 1).area; return xy{(a.from.x + a.to.x) / 2, (a.from.y + a.to.y) / 2}; };
			auto count_of = [&](int owner, UnitTypes t) { int n = 0; for (unit_t& u : r.g->st().player_units[owner]) n += u.unit_type->id == t && !r.g->fn().unit_dying(&u); return n; };
			step(4);
			if (die) { r.g->fn().u_set_status_flag(h, unit_t::status_flag_invincible, false); r.g->fn().kill_unit(h); step(30);
				check(!f.alive() && r.m->end() == Mission::End::none, N + ": the hero's death ends the mission as a failure"); return; }
			bool squad_ok = sq != nullptr; std::string comp; for (auto [type, n] : spec.squad) { int have = 0; if (sq) for (unit_t* u : sq->members(Squads::kAlpha)) have += (int)u->unit_type->id == type; squad_ok = squad_ok && have == n; comp += bwgame::format("%s%d x %d", comp.empty() ? "" : ", ", have, type); }
			check(h->unit_type->id == (UnitTypes)spec.hero && squad_ok && sq->order_of(Squads::kAlpha) == Squads::kFollow && said(spec.briefing) && sup.charges(0, Support::kDrop) == 1 && sup.charges(0, Support::kScan) == 1,
			      bwgame::format("%s loads: the hero (type %d), its squad (%s) following it, the briefing, a drop and a scan", N.c_str(), spec.hero, comp.c_str()).c_str());
			if (spec.hero == (int)UnitTypes::Hero_Jim_Raynor_Marine) { const unit_type_t* mt = r.g->fn().get_unit_type(UnitTypes::Terran_Marine);
				check(h->unit_type->hitpoints > mt->hitpoints && h->unit_type->ground_weapon->damage_amount > mt->ground_weapon->damage_amount,
				      bwgame::format("%s: Jim Raynor is stronger than a Marine (%d HP and %d damage; a Marine %d and %d)", N.c_str(), (int)h->unit_type->hitpoints.integer_part(), h->unit_type->ground_weapon->damage_amount, (int)mt->hitpoints.integer_part(), mt->ground_weapon->damage_amount).c_str()); }
			// the scan, by race: a Comsat scan, or an Observer / Overlord over the point that leaves after 15 s
			const Support::RaceKit& rk = Support::kit((int)r.g->st().players[0].race); xy hp = h->sprite->position;
			std::string why2 = sup.call(Support::kScan, hp.x + 96, hp.y); step(2); int eyes = count_of(0, rk.eye);
			step(16 * 24); int eyes_after = count_of(0, rk.eye);
			check(why2.empty() && eyes == 1 && (rk.eye == UnitTypes::Spell_Scanner_Sweep || (eyes_after == 0 && r.g->fn().ut_detector(r.g->fn().get_unit_type(rk.eye)))),
			      bwgame::format("%s: the scan brings the race's own (%s: %d, then %d after 16 s)", N.c_str(), Support::title(Support::kScan, (int)r.g->st().players[0].race), eyes, eyes_after).c_str());
			// he walks off: the squad follows
			MapProbe pr(data_dir, base_map); xy at = h->sprite->position; int tx = at.x + 420, ty = at.y + 160; pr.snap(tx, ty, 24, at);
			f.place(tx, ty); step(12 * 24); int near = 0, total = sq ? sq->size(Squads::kAlpha) : 0; if (sq) for (unit_t* u : sq->members(Squads::kAlpha)) near += std::hypot(u->sprite->position.x - tx, u->sprite->position.y - ty) < 260;
			check(total > 0 && near >= total - 1, bwgame::format("%s: the hero walks 450 px off and its squad follows (%d of %d within 260 px after 12 s)", N.c_str(), near, total).c_str());
			// an order: hold, then attack the crossing (the way first leads away from it, around a wall: the orders tell, then the distance)
			if (sq) sq->order(Squads::kAlpha, Squads::kHold, {0, 0}); step(2 * 24); int holding = 0; if (sq) for (unit_t* u : sq->members(Squads::kAlpha)) holding += u->order_type->id == Orders::HoldPosition || u->unit_type->id == UnitTypes::Terran_Medic;
			xy c = loc("Crossing"); double d0 = 0, d1 = 0; if (sq) for (unit_t* u : sq->members(Squads::kAlpha)) d0 += std::hypot(u->sprite->position.x - c.x, u->sprite->position.y - c.y);
			if (sq) sq->order(Squads::kAlpha, Squads::kAttack, c); step(24); int aimed = 0; if (sq) for (unit_t* u : sq->members(Squads::kAlpha)) aimed += u->order_type->id == Orders::AttackMove || u->order_type->id == Orders::AttackUnit || u->unit_type->id == UnitTypes::Terran_Medic;
			step(24 * 24); if (sq) for (unit_t* u : sq->members(Squads::kAlpha)) d1 += std::hypot(u->sprite->position.x - c.x, u->sprite->position.y - c.y);
			check(holding >= total - 1 && aimed >= total - 1 && d1 < d0 * 0.6, bwgame::format("%s: the squad holds (%d holding), then attacks the crossing (%d attack-moving; %.0f -> %.0f px in total after 25 s)", N.c_str(), holding, aimed, d0, d1).c_str());
			// the crossing cleared: an airstrike of the race's units; the waves hunt; the main building down: Victory
			{ auto& area = r.g->st().locations.at(r.m->location_id("Crossing") - 1).area; // everything of theirs in the location (Bring counts it so)
			  for (unit_t* u : r.g->fn().find_units(area)) if (u->owner == 7 && !r.g->fn().ut_building(u)) r.g->fn().kill_unit(u); }
			step(3 * 24); check(said(spec.cleared) && sup.charges(0, Support::kAirstrike) == 1, N + ": the crossing cleared grants an airstrike");
			xy hp2 = h->sprite->position; std::string why3 = sup.call(Support::kAirstrike, hp2.x + 64, hp2.y); step(2); int strikers = count_of(0, rk.striker);
			check(why3.empty() && strikers == 3, bwgame::format("%s: the airstrike is three of the race's own (%s: %d)", N.c_str(), Support::title(Support::kAirstrike, (int)r.g->st().players[0].race), strikers).c_str());
			int made = 0, hunting = 0; { std::set<uint32_t> seen; for (unit_t& u : r.g->st().player_units[7]) seen.insert(r.g->fn().get_unit_id(&u).raw_value);
			  for (int sec = 0; sec < 45; ++sec) { step(24); for (unit_t& u : r.g->st().player_units[7]) if ((int)u.unit_type->id == spec.hunter && !r.g->fn().unit_dying(&u) && seen.insert(r.g->fn().get_unit_id(&u).raw_value).second) { ++made; hunting += beh.hunting(&u); } } }
			check(made >= 3 && hunting >= 3, bwgame::format("%s: three hunters come from the base within 45 s (%d new, %d hunting)", N.c_str(), made, hunting).c_str());
			for (unit_t& u : r.g->st().player_units[7]) if ((int)u.unit_type->id == spec.base) r.g->fn().kill_unit(&u);
			step(3 * 24); check(r.m->end() == Mission::End::victory && said(spec.won), N + ": the main building destroyed is Victory");
		  };
		  play(false); play(true);
		}
	} catch (const std::exception& e) { std::cout << "ERROR: " << e.what() << "\n"; return 1; }
	std::cout << (failures ? "TRIGTEST FAILED" : "TRIGTEST PASSED") << "\n";
	return failures ? 1 : 0;
}
