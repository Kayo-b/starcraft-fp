// Headless tests of mission games (fp_mission.h, fp_chk.h) and the parity maps (fp_parity.h): scenarios built over a
// stock map load both raw and as .scm, a mission sets up its players, picks its hero and reports what it cannot run, and
// every parity map ends in Victory for player 1 in our engine.
//
//   fp_trigtest DATA_DIR BASE_MAP.scm
#include "fp_fps.h"
#include "fp_mission.h"
#include "fp_parity.h"
#include "fp_support.h"
#include <cstdio>
#include <filesystem>
#include <iostream>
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
	} catch (const std::exception& e) { std::cout << "ERROR: " << e.what() << "\n"; return 1; }
	std::cout << (failures ? "TRIGTEST FAILED" : "TRIGTEST PASSED") << "\n";
	return failures ? 1 : 0;
}
