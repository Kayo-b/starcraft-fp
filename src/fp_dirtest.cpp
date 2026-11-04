// Headless tests of the production director (fp_director.h) and each race's tech table (fp_techtree.h): the tables agree
// with OpenBW's own rules, and from the melee start the director runs the economy, builds tech paths, keeps its list's
// order and modes, places buildings with room around them, expands, and puts the player's selection back. Also the
// command menu's model (fp_menu.h) and its icons (fp_icons.h).
//
//   fp_dirtest DATA_DIR MAP.scm
#include "fp_assets.h"
#include "fp_director.h"
#include "fp_menu.h"
#include "fp_squads.h"
#include <iostream>
#include <memory>

using namespace fp;

static int failures = 0;
static void check(bool ok, const std::string& what) { std::cout << (ok ? "  ok   " : "  FAIL ") << what << "\n"; if (!ok) ++failures; }
static std::string data_dir, map_path;

// A melee game: the player's Command Center and four SCVs (and the other player's base, idle: there is no AI).
static std::unique_ptr<Game> melee(race_t race = race_t::terran) { auto g = std::make_unique<Game>(); g->open(data_dir, map_path, race, race_t::terran, 1, false); return g; }
static void run(Game& g, Director& d, int frames, const std::function<bool()>& until = nullptr) { for (int i = 0; i < frames; ++i) { g.step(); d.tick(); if (until && until()) break; } }
static int have(Game& g, UnitTypes t, bool done = true) { int n = 0; for (unit_t& u : g.st().player_units[g.owner()]) if (u.unit_type->id == t && !g.fn().unit_dying(&u) && (!done || g.fn().u_completed(&u))) ++n; return n; }

// Every Terran building (and add-on on its building) for the player, completed, on open ground; `without` left out.
static void build_all(Game& g, UnitTypes without, std::map<UnitTypes, unit_t*>& at) {
	using U = UnitTypes; state_functions& fn = g.fn(); const int me = g.owner();
	struct P { U parent, addon; }; std::vector<U> plain = {U::Terran_Barracks, U::Terran_Engineering_Bay, U::Terran_Academy, U::Terran_Armory, U::Terran_Bunker, U::Terran_Missile_Turret, U::Terran_Supply_Depot};
	std::vector<P> with = {{U::Terran_Factory, U::Terran_Machine_Shop}, {U::Terran_Starport, U::Terran_Control_Tower}, {U::Terran_Science_Facility, U::Terran_Covert_Ops}, {U::Terran_Science_Facility, U::Terran_Physics_Lab}, {U::Terran_Command_Center, U::Terran_Comsat_Station}};
	int gx = 0, gy = 0; auto next_spot = [&](int w) { // a free spot on a coarse grid over the map
		for (;;) { int x = 160 + gx * 224, y = 160 + gy * 192; if (++gx * 224 + 320 > (int)g.st().game->map_width) { gx = 0; ++gy; } if (y > (int)g.st().game->map_height - 160) return xy{-1, -1};
			(void)w; return xy{x, y}; } };
	auto place = [&](U t, xy p) -> unit_t* { const unit_type_t* ut = fn.get_unit_type(t); xy c{(p.x / 32) * 32 + ut->placement_size.x / 2, (p.y / 32) * 32 + ut->placement_size.y / 2}; return g.spawn(t, c, me); };
	for (U t : plain) { if (t == without) continue; for (int k = 0; k < 400; ++k) { xy p = next_spot(3); if (p.x < 0) break; if (unit_t* u = place(t, p)) { at[t] = u; break; } } }
	for (P pa : with) {
		if (pa.parent == without) continue;
		for (int k = 0; k < 400; ++k) { xy p = next_spot(6); if (p.x < 0) break;
			const unit_type_t* pt = fn.get_unit_type(pa.parent); const unit_type_t* at2 = fn.get_unit_type(pa.addon);
			xy pc{(p.x / 32) * 32 + pt->placement_size.x / 2, (p.y / 32) * 32 + pt->placement_size.y / 2};
			xy ac{pc.x - pt->placement_size.x / 2 + at2->addon_position.x / 32 * 32 + at2->placement_size.x / 2, pc.y - pt->placement_size.y / 2 + at2->addon_position.y / 32 * 32 + at2->placement_size.y / 2};
			unit_t* a = pa.addon == without ? nullptr : g.spawn(pa.addon, ac, 11); // a free add-on is neutral until a building connects it if (pa.addon != without && !a) continue;
			unit_t* u = g.spawn(pa.parent, pc, me); if (!u) { if (a) fn.kill_unit(a); continue; }
			fn.find_and_connect_addon(u); at[pa.parent] = u; if (a) at[pa.addon] = a; break; } }
	for (P pa : with) { if (pa.parent == without || at.count((U)((int)pa.parent + 1000))) continue; // a bare one of each, for its add-ons
		for (int k = 0; k < 400; ++k) { xy p = next_spot(6); if (p.x < 0) break; if (unit_t* u = place(pa.parent, p)) { at[(U)((int)pa.parent + 1000)] = u; break; } } }
}

// Every Protoss or Zerg building of the table for the player, completed, on open ground (a Protoss one beside a Pylon of
// its own: unpowered it is disabled), plus a Hydralisk and a Mutalisk (morph producers); `without` and its later forms
// left out (no Lair: no Hive either). The town hall is the melee start's.
static void build_all_race(Game& g, int race, UnitTypes without, std::map<UnitTypes, unit_t*>& at) {
	using U = UnitTypes; state_functions& fn = g.fn(); const int me = g.owner();
	auto gone = [&](U t) { return without != U::None && tech::satisfies(t, without); };
	int gx = 0, gy = 0; auto next_spot = [&]() { int x = 160 + gx * 224, y = 160 + gy * 192; if (++gx * 224 + 320 > (int)g.st().game->map_width) { gx = 0; ++gy; } return y > (int)g.st().game->map_height - 160 ? xy{-1, -1} : xy{x, y}; };
	auto place = [&](U t, xy p) -> unit_t* { const unit_type_t* ut = fn.get_unit_type(t); xy c{(p.x / 32) * 32 + ut->placement_size.x / 2, (p.y / 32) * 32 + ut->placement_size.y / 2}; return g.spawn(t, c, me); };
	std::vector<U> todo;
	for (auto& it : tech::table(race)) if (it.kind == tech::Kind::unit && fn.ut_building(fn.get_unit_type((U)it.id)) && !fn.ut_resource_depot(fn.get_unit_type((U)it.id)) && !fn.unit_is_refinery(fn.get_unit_type((U)it.id)) && (U)it.id != U::Zerg_Nydus_Canal) todo.push_back((U)it.id);
	if (race == 0) for (U t : {U::Zerg_Lair, U::Zerg_Hive}) todo.push_back(t); // depots but buildings the tables need (morphed)
	for (U t : todo) { if (gone(t)) continue;
		for (int k = 0; k < 400; ++k) { xy p = next_spot(); if (p.x < 0) break;
			if (race == 2 && t != U::Protoss_Pylon && !place(U::Protoss_Pylon, xy{p.x + 96, p.y})) continue;
			if (unit_t* u = place(t, p)) { at[t] = u; break; } } }
	if (race == 0) for (U t : {U::Zerg_Hydralisk, U::Zerg_Mutalisk}) for (int k = 0; k < 400; ++k) { xy p = next_spot(); if (p.x < 0) break; if (unit_t* u = place(t, p)) { at[t] = u; break; } }
}

int main(int argc, char** argv) {
	std::cout << std::unitbuf;
	if (argc < 3) { std::cerr << "usage: fp_dirtest DATA_DIR MAP.scm\n"; return 2; }
	data_dir = argv[1]; map_path = argv[2];
	try {
		using U = UnitTypes;
		// 1. The tech table against OpenBW: all possible with everything; without each building, what needs it is not.
		auto possible = [&](Game& g, std::map<U, unit_t*>& at, const tech::Item& it, int level) -> int { // 1 yes, 0 no, -1 no producer here
			state_functions& fn = g.fn(); unit_t* p = nullptr;
			if (tech::is_worker(it.at) || it.at == U::Zerg_Larva || fn.ut_resource_depot(fn.get_unit_type(it.at))) { // the melee start's: workers, larvae, the town hall
				for (unit_t& u : g.st().player_units[g.owner()]) if (u.unit_type->id == it.at && fn.u_completed(&u)) { p = &u; break; }
				if (!p && at.count(it.at)) p = at[it.at]; }
			else if (tech::is_addon((U)it.id) && it.kind == tech::Kind::unit) { auto k = (U)((int)it.at + 1000); if (at.count(k)) p = at[k]; } // an add-on: on a building without one
			else if (at.count(it.at)) p = at[it.at];
			if (!p) return -1;
			if (it.kind == tech::Kind::unit) return fn.unit_can_build(p, fn.get_unit_type((U)it.id)) ? 1 : 0;
			if (it.kind == tech::Kind::research) { // as if not researched yet (the Lurker's check has Lurker Aspect researched)
				bool was = g.st().tech_researched[g.owner()][(TechTypes)it.id]; g.st().tech_researched[g.owner()][(TechTypes)it.id] = false;
				int r = fn.unit_can_research(p, fn.get_tech_type((TechTypes)it.id)) ? 1 : 0; g.st().tech_researched[g.owner()][(TechTypes)it.id] = was; return r; }
			g.st().upgrade_levels[g.owner()][(UpgradeTypes)it.id] = level; int r = fn.unit_can_upgrade(p, fn.get_upgrade_type((UpgradeTypes)it.id)) ? 1 : 0; g.st().upgrade_levels[g.owner()][(UpgradeTypes)it.id] = 0; return r;
		};
		{ auto g = melee(); std::map<U, unit_t*> at; build_all(*g, U::None, at); int bad = 0; std::string which;
		  for (auto& it : tech::terran()) { int r = possible(*g, at, it, 0); if (r != 1) { ++bad; which += std::string(" ") + it.name; } if (!it.needs_l2.empty() && possible(*g, at, it, 1) != 1) { ++bad; which += std::string(" ") + it.name + "(2)"; } }
		  check(bad == 0, bwgame::format("with every building, all %d entries of the tech table are possible by OpenBW's rules%s", (int)tech::terran().size(), which.empty() ? "" : (":" + which).c_str()).c_str()); }
		// The Protoss and Zerg tables the same way (levels 2 and 3 too; the Lurker's research as a requirement).
		for (int race : {2, 0}) {
			const char* rn = race == 2 ? "Protoss" : "Zerg"; const auto& T = tech::table(race);
			auto game = [&](U without, TechTypes no_tech) { auto g = melee(race == 2 ? race_t::protoss : race_t::zerg); std::map<U, unit_t*> at; build_all_race(*g, race, without, at);
				for (auto& it : T) if (it.tech != TechTypes::None && it.tech != no_tech) g->st().tech_researched[g->owner()][it.tech] = true;
				return std::make_pair(std::move(g), at); };
			{ auto [g, at] = game(U::None, TechTypes::None); int bad = 0; std::string which;
			  for (auto& it : T) { int r = possible(*g, at, it, 0); if (r != 1) { ++bad; which += std::string(" ") + it.name + (r < 0 ? "(no producer)" : ""); }
				if (!it.needs_l2.empty() && possible(*g, at, it, 1) != 1) { ++bad; which += std::string(" ") + it.name + "(2)"; }
				if (!it.needs_l3.empty() && possible(*g, at, it, 2) != 1) { ++bad; which += std::string(" ") + it.name + "(3)"; } }
			  check(bad == 0, bwgame::format("%s: with every building, all %d entries of the tech table are possible by OpenBW's rules%s", rn, (int)T.size(), which.empty() ? "" : (":" + which).c_str()).c_str()); }
			std::set<U> reqs; std::set<TechTypes> techs;
			for (auto& it : T) { for (U n : it.needs) reqs.insert(n); for (U n : it.needs_l2) reqs.insert(n); for (U n : it.needs_l3) reqs.insert(n); if (it.tech != TechTypes::None) techs.insert(it.tech); }
			int bad = 0; std::string which;
			for (U x : reqs) { if (x == U::Protoss_Nexus || x == U::Zerg_Hatchery) continue; auto [g, at] = game(x, TechTypes::None);
				for (auto& it : T) { auto has = [&](const std::vector<U>& v) { return std::find(v.begin(), v.end(), x) != v.end(); };
					if (has(it.needs) && possible(*g, at, it, 0) == 1) { ++bad; which += std::string(" ") + it.name; }
					if (has(it.needs_l2) && possible(*g, at, it, 1) == 1) { ++bad; which += std::string(" ") + it.name + "(2)"; }
					if (has(it.needs_l3) && possible(*g, at, it, 2) == 1) { ++bad; which += std::string(" ") + it.name + "(3)"; } } }
			for (TechTypes x : techs) { auto [g, at] = game(U::None, x); for (auto& it : T) if (it.tech == x && possible(*g, at, it, 0) == 1) { ++bad; which += std::string(" ") + it.name + "(research)"; } }
			check(bad == 0, bwgame::format("%s: without each of its %d required buildings and %d researches, every entry needing it is impossible by OpenBW's rules too%s", rn, (int)reqs.size(), (int)techs.size(), which.empty() ? "" : (":" + which).c_str()).c_str());
		}
		{ std::set<U> reqs; for (auto& it : tech::terran()) { for (U n : it.needs) reqs.insert(n); for (U n : it.needs_l2) reqs.insert(n); if (it.addon != U::None) reqs.insert(it.addon); }
		  int bad = 0; std::string which;
		  for (U x : reqs) { if (x == U::Terran_Command_Center) continue; auto g = melee(); std::map<U, unit_t*> at; build_all(*g, x, at);
			for (auto& it : tech::terran()) { bool needs = it.addon == x || std::find(it.needs.begin(), it.needs.end(), x) != it.needs.end(); int r = possible(*g, at, it, 0);
				if (needs && r == 1) { ++bad; which += std::string(" ") + it.name; }
				if (std::find(it.needs_l2.begin(), it.needs_l2.end(), x) != it.needs_l2.end() && possible(*g, at, it, 1) == 1) { ++bad; which += std::string(" ") + it.name + "(2)"; } } }
		  check(bad == 0, bwgame::format("without each of its %d required buildings, every entry needing it is impossible by OpenBW's rules too%s", (int)reqs.size(), which.empty() ? "" : (":" + which).c_str()).c_str()); }

		// 2. Economy from the melee start, an empty list.
		{ auto g = melee(); Director d(*g); run(*g, d, 6 * 60 * 24);
		  int scv = have(*g, U::Terran_SCV), depots = have(*g, U::Terran_Supply_Depot);
		  check(scv >= 16 && d.supply_blocked_frames() < 20 * 24, bwgame::format("six minutes from the melee start: %d SCVs, %d Supply Depots, supply blocked %.1f s", scv, depots, d.supply_blocked_frames() / 24.0).c_str()); }

		// 3. A tech path from a bare base: Siege Tanks and Siege Mode; buildings placed with room.
		{ auto g = melee(); Director d(*g); d.add("siege_tank", 2); d.add("siege_mode");
		  run(*g, d, 12 * 60 * 24, [&] { return d.entries().empty(); }); int t = g->frame(); run(*g, d, 60 * 24); // the last tank started: let it finish
		  int tanks = have(*g, U::Terran_Siege_Tank_Tank_Mode) + have(*g, U::Terran_Siege_Tank_Siege_Mode);
		  bool siege = g->fn().player_has_researched(g->owner(), TechTypes::Tank_Siege_Mode);
		  check(tanks >= 2 && siege && have(*g, U::Terran_Barracks) && have(*g, U::Terran_Refinery) && have(*g, U::Terran_Factory) && have(*g, U::Terran_Machine_Shop) && d.entries().empty(),
		        bwgame::format("Siege Tank x2 and Siege Mode from a bare base: Barracks, Refinery, Factory, Machine Shop, %d tanks, Siege Mode %s, done at %d:%02d", tanks, siege ? "researched" : "not researched", t / 24 / 60, t / 24 % 60).c_str());
		  // placement: the director's buildings do not touch, and keep away from minerals
		  std::vector<unit_t*> b; for (unit_t& u : g->st().player_units[g->owner()]) if (g->fn().ut_building(&u) && u.unit_type->id != U::Terran_Command_Center && u.unit_type->id != U::Terran_Refinery && !g->fn().ut_addon(&u)) b.push_back(&u);
		  int touching = 0, near_min = 0;
		  for (size_t i = 0; i < b.size(); ++i) { rect ri = g->fn().unit_sprite_bounding_box(b[i]);
			for (size_t j = i + 1; j < b.size(); ++j) { rect rj = g->fn().unit_sprite_bounding_box(b[j]); if (ri.from.x < rj.to.x + 8 && rj.from.x < ri.to.x + 8 && ri.from.y < rj.to.y + 8 && rj.from.y < ri.to.y + 8) ++touching; }
			for (unit_t& m : g->st().player_units[11]) if (g->fn().unit_is_mineral_field(&m)) { xy c = b[i]->sprite->position; int dx = std::max(0, std::max(ri.from.x - m.sprite->position.x, m.sprite->position.x - ri.to.x)), dy = std::max(0, std::max(ri.from.y - m.sprite->position.y, m.sprite->position.y - ri.to.y)); (void)c; if (dx * dx + dy * dy < 128 * 128) { ++near_min; break; } } }
		  check(b.size() >= 4 && touching == 0 && near_min == 0, bwgame::format("%d buildings placed: %d pairs touching, %d near the mineral line", (int)b.size(), touching, near_min).c_str()); }

		// 4. List order: Marines before Firebats on one Barracks.
		{ auto g = melee(); Director d(*g); d.add("academy"); run(*g, d, 8 * 60 * 24, [&] { return have(*g, U::Terran_Academy) > 0; });
		  d.add("marine", 3); d.add("firebat", 3); int last_marine = -1, first_firebat = -1; std::set<uint32_t> seen;
		  for (int i = 0; i < 6 * 60 * 24 && !d.entries().empty(); ++i) { g->step(); d.tick();
			for (unit_t& u : g->st().player_units[g->owner()]) { uint32_t id = g->fn().get_unit_id(&u).raw_value; if (seen.count(id)) continue;
				if (u.unit_type->id == U::Terran_Marine) { seen.insert(id); last_marine = g->frame(); } else if (u.unit_type->id == U::Terran_Firebat) { seen.insert(id); if (first_firebat < 0) first_firebat = g->frame(); } } }
		  check(last_marine > 0 && first_firebat > 0 && last_marine <= first_firebat,
		        bwgame::format("list order: the third Marine starts (frame %d) before the first Firebat (frame %d), on %d Barracks", last_marine, first_firebat, have(*g, U::Terran_Barracks, false)).c_str()); }

		// 5. Maintain: a lost Marine is replaced.
		{ auto g = melee(); Director d(*g); d.add("marine", 3, true); run(*g, d, 8 * 60 * 24, [&] { return have(*g, U::Terran_Marine) >= 3; });
		  bool three = have(*g, U::Terran_Marine) == 3; for (unit_t& u : g->st().player_units[g->owner()]) if (u.unit_type->id == U::Terran_Marine) { g->fn().kill_unit(&u); break; }
		  run(*g, d, 60 * 24, [&] { return have(*g, U::Terran_Marine) >= 3; });
		  check(three && have(*g, U::Terran_Marine) == 3 && d.entries().size() == 1, "maintain: three Marines, one killed, replaced, and the entry stays"); }

		// 6. Expansion.
		{ auto g = melee(); Director d(*g); run(*g, d, 4 * 60 * 24); d.expand(); run(*g, d, 5 * 60 * 24);
		  unit_t* main = nullptr; double far = 0; int ccs = 0; for (unit_t& u : g->st().player_units[g->owner()]) if (u.unit_type->id == U::Terran_Command_Center) { ++ccs; if (!main) main = &u; else far = std::max(far, std::hypot(u.sprite->position.x - main->sprite->position.x, u.sprite->position.y - main->sprite->position.y)); }
		  check(ccs == 2 && far > 600, bwgame::format("expand: a second Command Center %.0f px from the main", far).c_str()); }

		// 7. The selection is put back.
		{ auto g = melee(); Director d(*g); unit_t* scv = nullptr; for (unit_t& u : g->st().player_units[g->owner()]) if (u.unit_type->id == U::Terran_SCV) scv = &u;
		  d.add("marine", 1); g->select(scv); bool acted = false, kept = true;
		  for (int i = 0; i < 4 * 60 * 24; ++i) { g->step(); int before = g->st().current_minerals[g->owner()]; d.tick(); if (g->frame() % Director::kEvery == 0) { auto s = g->selection(); if (s.size() != 1 || s[0] != scv) kept = false; if (g->st().current_minerals[g->owner()] != before) acted = true; } }
		  check(acted && kept, "the player's selection (an SCV) is put back after the director acts"); }
		// 8. Squads (fp_squads.h) with the director: production fills a squad, orders reach every member (12 at a time),
		// Escort follows the hero, Bravo defends the base, the selection is kept.
		{ auto g = melee(); state_functions& fn = g->fn(); const int me = g->owner(); xy start = g->start_location(me);
		  unit_t* hero = g->spawn(U::Hero_Jim_Raynor_Marine, xy{start.x, start.y + 96}, me); Fps f(*g, 7, 200, 200, 90, true); f.start_mission(hero);
		  Squads sq(*g, &f); Director d(*g); d.on_produced = [&](unit_t* u, int s) { sq.join(u, s); };
		  auto step = [&](int n) { for (int i = 0; i < n; ++i) { g->step(); f.tick(); d.tick(); sq.tick(); } };
		  d.add("marine", 4, false, Squads::kAlpha); for (int i = 0; i < 8 * 60 * 24 && have(*g, U::Terran_Marine) < 4; ++i) step(1); step(24);
		  int in_alpha = 0; for (unit_t& u : g->st().player_units[me]) if (u.unit_type->id == U::Terran_Marine && sq.squad_of(&u) == Squads::kAlpha) ++in_alpha;
		  check(in_alpha == 4, bwgame::format("Marine x4 listed for Alpha: %d Marines in Alpha", in_alpha).c_str());
		  auto far_point = [&](xy from, int dist) { for (int k = 0; k < 32; ++k) { double a = k * 0.19635; xy p{from.x + (int)(std::cos(a) * dist), from.y + (int)(std::sin(a) * dist)};
				if (p.x > 64 && p.y > 64 && p.x < (int)g->st().game->map_width - 64 && p.y < (int)g->st().game->map_height - 64 && fn.is_walkable(p) && fn.is_reachable(from, p)) return p; } return xy{-1, -1}; };
		  xy target = far_point(start, 800); sq.order(Squads::kAlpha, Squads::kAttack, target); step(24); int attacking = 0;
		  for (unit_t* u : sq.members(Squads::kAlpha)) if (u->order_type->id == Orders::AttackMove && std::hypot(u->order_target.pos.x - target.x, u->order_target.pos.y - target.y) < 160) ++attacking; // a group's targets are spread around the point
		  check(target.x > 0 && attacking == 4, bwgame::format("attack here: %d of 4 Alpha Marines attack-move to (%d,%d)", attacking, target.x, target.y).c_str());
		  std::vector<unit_t*> many; for (int i = 0; i < 16; ++i) if (unit_t* u = g->spawn(U::Terran_Marine, xy{start.x - 160 + (i % 4) * 24, start.y + 160 + (i / 4) * 24}, me)) many.push_back(u);
		  step(24); g->select(hero); sq.order(Squads::kBravo, Squads::kHold, xy{0, 0}); step(24); int holding = 0; for (unit_t* u : many) if (u->order_type->id == Orders::HoldPosition) ++holding;
		  auto sel = g->selection();
		  check(many.size() == 16 && holding == 16 && sq.squad_of(many[0]) == Squads::kBravo, bwgame::format("16 Marines joined Bravo on their own; told to hold, %d of 16 hold (sent 12 at a time)", holding).c_str());
		  check(sel.size() == 1 && sel[0] == hero, "the hero is selected again after the squad order");
		  std::vector<unit_t*> esc; for (int i = 0; i < 3; ++i) if (unit_t* u = g->spawn(U::Terran_Marine, xy{hero->sprite->position.x + 40 + i * 20, hero->sprite->position.y}, me)) { sq.join(u, Squads::kEscort); esc.push_back(u); }
		  xy away = far_point(hero->sprite->position, 600); f.place(away.x, away.y); step(15 * 24); int near = 0;
		  for (unit_t* u : esc) if (std::hypot(u->sprite->position.x - hero->sprite->position.x, u->sprite->position.y - hero->sprite->position.y) <= 256) ++near;
		  check(away.x > 0 && near == 3, bwgame::format("the hero walks 600 px away: %d of 3 Escort Marines are within 256 px 15 s later", near).c_str());
		  sq.order(Squads::kBravo, Squads::kDefend, xy{0, 0}); xy out = far_point(start, 900); unit_t* stray = out.x > 0 ? g->spawn(U::Terran_Marine, out, me) : nullptr; step(30 * 24);
		  check(stray && sq.squad_of(stray) == Squads::kBravo && std::hypot(stray->sprite->position.x - start.x, stray->sprite->position.y - start.y) < 420, "a Marine 900 px out joins Bravo and walks back to defend the base"); }

		// 9. Placements by hand: a Bunker on a chosen tile (its Barracks first); a Missile Turret (its Engineering Bay first).
		{ auto g = melee(); state_functions& fn = g->fn(); const int me = g->owner(); Director d(*g);
		  unit_t* scv = nullptr; for (unit_t& u : g->st().player_units[me]) if (u.unit_type->id == U::Terran_SCV) scv = &u;
		  unit_t* cc = nullptr; for (unit_t& u : g->st().player_units[me]) if (u.unit_type->id == U::Terran_Command_Center) cc = &u;
		  auto spot = [&](U t, int ring) { const unit_type_t* ut = fn.get_unit_type(t); int bx = cc->sprite->position.x / 32, by = cc->sprite->position.y / 32;
			for (int r = ring; r <= ring + 6; ++r) for (int dy = -r; dy <= r; ++dy) for (int dx = -r; dx <= r; ++dx) { if (std::max(std::abs(dx), std::abs(dy)) != r) continue;
				xy c{(bx + dx) * 32 + ut->placement_size.x / 2, (by + dy) * 32 + ut->placement_size.y / 2}; bool res = false;
				for (unit_t* n : fn.find_units({c - xy(200, 200), c + xy(200, 200)})) if (fn.ut_resource(n)) res = true;
				if (!res && fn.can_place_building(scv, me, ut, c, false, false)) return xy_t<size_t>{(size_t)(bx + dx), (size_t)(by + dy)}; }
			return xy_t<size_t>{0, 0}; };
		  xy_t<size_t> bt = spot(U::Terran_Bunker, 6), tt = spot(U::Terran_Missile_Turret, 9);
		  d.place(U::Terran_Bunker, bt); d.place(U::Terran_Missile_Turret, tt);
		  run(*g, d, 10 * 60 * 24, [&] { return have(*g, U::Terran_Bunker, false) && have(*g, U::Terran_Missile_Turret, false); });
		  auto at_tile = [&](U t, xy_t<size_t> tile) { const unit_type_t* ut = fn.get_unit_type(t); xy c{(int)tile.x * 32 + ut->placement_size.x / 2, (int)tile.y * 32 + ut->placement_size.y / 2};
			for (unit_t& u : g->st().player_units[me]) if (u.unit_type->id == t && std::abs(u.sprite->position.x - c.x) <= 2 && std::abs(u.sprite->position.y - c.y) <= 2) return true; return false; };
		  if (getenv("FP_DEBUG_PLACE")) { std::cout << "bunker tile " << bt.x << "," << bt.y << " turret tile " << tt.x << "," << tt.y << " placements left " << d.placements() << " frame " << g->frame() << "\n";
			for (auto& n : d.notes) std::cout << "note: " << n << "\n"; for (unit_t& u : g->st().player_units[me]) if (fn.ut_building(&u)) std::cout << "  " << (int)u.unit_type->id << " at " << u.sprite->position.x << "," << u.sprite->position.y << "\n";
			for (auto& e : d.entries()) std::cout << "entry " << e.item->name << " " << e.status << "\n"; }
		  check(bt.x && at_tile(U::Terran_Bunker, bt) && have(*g, U::Terran_Barracks, false), "a Bunker placed by hand goes up on its tile, after the Barracks it needs");
		  check(tt.x && at_tile(U::Terran_Missile_Turret, tt) && have(*g, U::Terran_Engineering_Bay, false), "a Missile Turret placed by hand goes up on its tile, after an Engineering Bay"); }
		// 10. Protoss and Zerg (fp_director.h's Kit): the economy, a tech path each, larvae, morphs, fighters, placements by hand.
		std::cout << "Protoss and Zerg\n";
		auto workers = [&](Game& g, U w) { return have(g, w, false); };
		for (race_t r : {race_t::protoss, race_t::zerg}) { const bool z = r == race_t::zerg; auto g = melee(r); Director d(*g); run(*g, d, 6 * 60 * 24);
		  U w = z ? U::Zerg_Drone : U::Protoss_Probe, sup = z ? U::Zerg_Overlord : U::Protoss_Pylon;
		  check(workers(*g, w) >= 14 && d.supply_blocked_frames() < 30 * 24, bwgame::format("%s: six minutes from the melee start: %d workers, %d %s, supply blocked %.1f s", z ? "Zerg" : "Protoss", workers(*g, w), have(*g, sup, false), z ? "Overlords" : "Pylons", d.supply_blocked_frames() / 24.0).c_str()); }
		{ auto g = melee(race_t::protoss); Director d(*g); d.add("dragoon", 2); d.add("singularity_charge");
		  run(*g, d, 12 * 60 * 24, [&] { return d.entries().empty(); }); int t = g->frame(); run(*g, d, 60 * 24);
		  int dr = have(*g, U::Protoss_Dragoon); int sc = g->st().upgrade_levels[g->owner()][UpgradeTypes::Singularity_Charge];
		  check(dr >= 2 && sc >= 1 && have(*g, U::Protoss_Pylon) && have(*g, U::Protoss_Gateway) && have(*g, U::Protoss_Assimilator) && have(*g, U::Protoss_Cybernetics_Core) && d.entries().empty(),
		        bwgame::format("Protoss: Dragoon x2 and Singularity Charge from a bare base: Pylon, Gateway, Assimilator, Cybernetics Core, %d Dragoons, Singularity Charge %d, done at %d:%02d", dr, sc, t / 24 / 60, t / 24 % 60).c_str()); }
		{ auto g = melee(race_t::zerg); Director d(*g); d.add("lurker", 1);
		  run(*g, d, 16 * 60 * 24, [&] { return have(*g, U::Zerg_Lurker) >= 1; }); int t = g->frame();
		  bool aspect = g->fn().player_has_researched(g->owner(), TechTypes::Lurker_Aspect);
		  check(have(*g, U::Zerg_Lurker) >= 1 && aspect && have(*g, U::Zerg_Spawning_Pool) && have(*g, U::Zerg_Extractor) && have(*g, U::Zerg_Hydralisk_Den) && (have(*g, U::Zerg_Lair) || have(*g, U::Zerg_Hive)),
		        bwgame::format("Zerg: a Lurker from a bare base: Spawning Pool, Extractor, Hydralisk Den, Lair, Lurker Aspect %s, %d Lurker, at %d:%02d", aspect ? "researched" : "not researched", have(*g, U::Zerg_Lurker), t / 24 / 60, t / 24 % 60).c_str()); }
		{ auto g = melee(race_t::zerg); const int me = g->owner(); xy start = g->start_location(me);
		  g->spawn(U::Zerg_Spawning_Pool, xy{start.x + 160, start.y + 96}, me); g->st().current_minerals[me] = 1000; Director d(*g); d.add("zergling", 4);
		  run(*g, d, 3 * 60 * 24, [&] { return d.entries().empty(); }); int t = g->frame(); run(*g, d, 30 * 24);
		  check(have(*g, U::Zerg_Zergling) >= 4 && have(*g, U::Zerg_Zergling) <= 6 && d.entries().empty(), bwgame::format("Zerg: Zergling x4 from larvae: %d Zerglings (two to an egg), done at %d:%02d", have(*g, U::Zerg_Zergling), t / 24 / 60, t / 24 % 60).c_str()); }
		{ auto g = melee(race_t::protoss); const int me = g->owner(); xy start = g->start_location(me);
		  unit_t* carrier = g->spawn(U::Protoss_Carrier, xy{start.x, start.y + 192}, me); unit_t* reaver = g->spawn(U::Protoss_Reaver, xy{start.x + 96, start.y + 192}, me);
		  g->st().current_minerals[me] = 2000; Director d(*g); run(*g, d, 150 * 24);
		  size_t ic = carrier ? g->fn().unit_interceptor_count(carrier) : 0, sc = reaver ? g->fn().unit_scarab_count(reaver) : 0;
		  check(carrier && reaver && ic >= 4 && sc >= 5, bwgame::format("Protoss: a Carrier and a Reaver are armed: %d Interceptors, %d Scarabs", (int)ic, (int)sc).c_str()); }
		// placements by hand: a Photon Cannon on an unpowered tile (a Pylon beside it first, a Forge for it), a Sunken Colony on creep
		auto open_tile = [&](Game& g, U check_as, int ring) { state_functions& fn = g.fn(); const int me = g.owner(); unit_t* w = nullptr; unit_t* hall = nullptr;
			for (unit_t& u : g.st().player_units[me]) { if (tech::is_worker(u.unit_type->id)) w = &u; if (fn.ut_resource_depot(&u)) hall = &u; }
			const unit_type_t* ut = fn.get_unit_type(check_as); int bx = hall->sprite->position.x / 32, by = hall->sprite->position.y / 32;
			for (int r = ring; r <= ring + 6; ++r) for (int dy = -r; dy <= r; ++dy) for (int dx = -r; dx <= r; ++dx) { if (std::max(std::abs(dx), std::abs(dy)) != r) continue;
				xy c{(bx + dx) * 32 + ut->placement_size.x / 2, (by + dy) * 32 + ut->placement_size.y / 2}; bool res = false;
				for (unit_t* n : fn.find_units({c - xy(200, 200), c + xy(200, 200)})) if (fn.ut_resource(n)) res = true;
				if (!res && fn.can_place_building(w, me, ut, c, false, false)) return xy_t<size_t>{(size_t)(bx + dx), (size_t)(by + dy)}; }
			return xy_t<size_t>{0, 0}; };
		auto at_tile = [&](Game& g, U t, xy_t<size_t> tile) { const unit_type_t* ut = g.fn().get_unit_type(t); xy c{(int)tile.x * 32 + ut->placement_size.x / 2, (int)tile.y * 32 + ut->placement_size.y / 2};
			for (unit_t& u : g.st().player_units[g.owner()]) if (u.unit_type->id == t && std::abs(u.sprite->position.x - c.x) <= 2 && std::abs(u.sprite->position.y - c.y) <= 2) return true; return false; };
		{ auto g = melee(race_t::protoss); Director d(*g); xy_t<size_t> tile = open_tile(*g, U::Protoss_Pylon, 7); // open ground, unpowered
		  bool took = tile.x && d.place(U::Protoss_Photon_Cannon, tile); run(*g, d, 9 * 60 * 24, [&] { return at_tile(*g, U::Protoss_Photon_Cannon, tile); });
		  check(took && at_tile(*g, U::Protoss_Photon_Cannon, tile) && have(*g, U::Protoss_Forge, false), bwgame::format("Protoss: a Photon Cannon placed by hand on an unpowered tile goes up there, after its Pylon and a Forge (%d Pylons)", have(*g, U::Protoss_Pylon, false)).c_str()); }
		{ auto g = melee(race_t::zerg); Director d(*g); xy_t<size_t> tile = open_tile(*g, U::Zerg_Creep_Colony, 4); // on creep
		  bool took = tile.x && d.place(U::Zerg_Sunken_Colony, tile); run(*g, d, 8 * 60 * 24, [&] { return at_tile(*g, U::Zerg_Sunken_Colony, tile); });
		  check(took && at_tile(*g, U::Zerg_Sunken_Colony, tile) && have(*g, U::Zerg_Spawning_Pool, false), "Zerg: a Sunken Colony placed by hand on creep: a Creep Colony goes up there and morphs, after a Spawning Pool"); }
		{ auto g = melee(race_t::zerg); Director d(*g); run(*g, d, 4 * 60 * 24); d.expand(); run(*g, d, 5 * 60 * 24);
		  unit_t* main = nullptr; double far = 0; int halls = 0; for (unit_t& u : g->st().player_units[g->owner()]) if (tech::satisfies(u.unit_type->id, U::Zerg_Hatchery)) { ++halls; if (!main) main = &u; else far = std::max(far, std::hypot(u.sprite->position.x - main->sprite->position.x, u.sprite->position.y - main->sprite->position.y)); }
		  check(halls >= 2 && far > 600, bwgame::format("Zerg: expand: a second Hatchery %.0f px from the main", far).c_str()); }
		{ auto g = melee(race_t::protoss); Director d(*g); check(!d.add("marine") && !d.add("zergling") && d.add("zealot"), "a Protoss director takes Zealots, not Marines or Zerglings"); }
		// The command icons (fp_icons.h): the game's GRP in its yellow, grey and white ramps; malformed files refused.
		std::cout << "command icons\n";
		{ Assets assets(data_dir); const Icons* ic = assets.icons();
		  if (!ic) check(false, "the command icons load (unit/cmdicons/cmdicons.grp and game/ticon.pcx in the data directory; README)");
		  else {
			check(ic->count() == 390 && ic->width() == 36 && ic->height() == 34, bwgame::format("390 frames of 36x34 (%d of %dx%d)", ic->count(), ic->width(), ic->height()));
			std::vector<uint32_t> y = ic->rgba(0, Icons::kReady), gr = ic->rgba(0, Icons::kOff); int opaque = 0, outside = 0, grey = 0;
			for (size_t i = 0; i < y.size(); ++i) if (y[i] >> 24) { ++opaque; int r = y[i] >> 16 & 255, g = y[i] >> 8 & 255, b = y[i] & 255; if (!(r >= b && g >= b) && (r | g | b)) ++outside;
				int R = gr[i] >> 16 & 255, G = gr[i] >> 8 & 255, B = gr[i] & 255; if (std::abs(R - G) <= 24 && std::abs(G - B) <= 24) ++grey; }
			check(opaque > 600 && outside == 0, bwgame::format("the Marine's icon (frame 0): %d opaque pixels, all yellow or dark (%d are not)", opaque, outside));
			check(grey == opaque, bwgame::format("and in the grey ramp all grey (%d of %d)", grey, opaque));
			check(ic->rgba(390, 0).empty() && ic->rgba(0, 9).empty(), "a frame or ramp that does not exist gives nothing");
			a_vector<uint8_t> grp, pcx; assets.files()(grp, "unit/cmdicons/cmdicons.grp"); assets.files()(pcx, "game/ticon.pcx");
			std::vector<uint8_t> G(grp.begin(), grp.end()), P(pcx.begin(), pcx.end()); Icons t;
			check(t.load(G, P), "the files load again");
			check(!t.load(std::vector<uint8_t>(G.begin(), G.begin() + (long)G.size() / 2), P) && !t.ok(), "a GRP cut in half is refused");
			check(!t.load(G, std::vector<uint8_t>(P.begin(), P.end() - 100)), "a PCX without its palette is refused");
			std::vector<uint8_t> bad = G; bad[6 + 8 * 3 + 2] = 200; check(!t.load(bad, P), "a frame wider than the GRP is refused"); } }

		// The command menu's model (fp_menu.h): digits on the first page, letters below; counts; back and close.
		std::cout << "command menu\n";
		{ Menu m; auto leaf = [](const char* l, int a, bool counted = false) { MenuItem i; i.label = l; i.action = a; i.counted = counted; return i; };
		  MenuItem produce; produce.label = "Produce"; produce.children = {leaf("Marine", 1, true), leaf("Firebat", 2, true), leaf("Remove last", 3)};
		  MenuItem squads; squads.label = "Squads"; MenuItem alpha; alpha.label = "Alpha"; alpha.children = {leaf("Attack here", 10), leaf("Move here", 11)}; squads.children = {alpha};
		  m.root.children = {produce, squads, leaf("Expand", 20)};
		  m.begin(); check(m.open && m.numbered() && m.key(0) == '1' && m.key(2) == '3', "the first page is numbered");
		  check(!m.press('a', false).item && m.depth() == 1 && !m.press('4', false).item && m.depth() == 1, "letters, and numbers past the entries, pick nothing on it");
		  Menu::Pick p = m.press('3', false); check(p.item && p.item->action == 20 && m.open, "a number does its action (Expand), and the menu stays open for the caller to close");
		  m.close(); m.begin(); m.press('2', false); check(m.depth() == 2 && !m.numbered() && m.key(0) == 'A' && m.page().label == "Squads", "a number opens its page, lettered");
		  m.press('a', false); p = m.press('A', false); check(m.depth() == 3 && p.item && p.item->action == 10, "letters in either case: Squads, Alpha, attack here");
		  m.close(); m.begin(); m.press('1', false); p = m.press('a', false);
		  check(!p.item && m.counting() && m.counting()->label == "Marine", "a counted entry waits for its count");
		  check(!m.press('b', false).item && m.counting(), "a letter is no count");
		  p = m.press('6', false); check(p.item && p.item->action == 1 && p.count == 6 && !p.keep, "a digit is the count (Marine x6)");
		  m.close(); m.begin(); m.press('1', false); m.press('b', false); p = m.press('0', true); check(p.item && p.item->action == 2 && p.count == 10 && p.keep, "0 is ten, Shift keeps that many");
		  m.close(); m.begin(); m.press('1', false); m.press('a', false); m.back(); check(m.open && !m.counting() && m.depth() == 2, "back leaves the count");
		  m.back(); check(m.open && m.depth() == 1, "then goes one page back"); m.back(); check(!m.open, "and closes on the first page"); }
	} catch (const std::exception& e) { std::cout << "ERROR: " << e.what() << "\n"; return 1; }
	std::cout << (failures ? "DIRTEST FAILED" : "DIRTEST PASSED") << "\n";
	return failures ? 1 : 0;
}
