// The production director (decisions G2-G8, G10, G11): a player says what to produce and how many; the director builds
// the tech path (buildings, add-ons, morphs, research, a gas building), places the buildings, runs the economy (workers,
// minerals, gas, supply) and expands on request. Each race plays its own way (its Kit and its table in fp_techtree.h):
// - Terran: SCVs build, buildings train and take add-ons, Supply Depots;
// - Protoss: Probes warp buildings in where a Pylon powers them (another Pylon when there is no powered room), Pylons
//   for supply; Carriers and Reavers are kept armed (Interceptors, Scarabs);
// - Zerg: a Drone becomes the building (on creep), larvae morph into units, Overlords for supply, buildings morph into
//   their later forms (Lair, Hive, Greater Spire, Sunken and Spore Colony), Hydralisks into Lurkers and Mutalisks into
//   Guardians and Devourers; another Hatchery when the larvae cannot keep up.
//
// It acts every kEvery frames, only through the player's ordinary StarCraft commands from the player's own game (select,
// build, train, morph, building morph, train fighter, research, upgrade, orders), so multiplayer, recordings and the other
// player see nothing new. In a two-player game a command lands a few frames later; what it ordered is remembered (a
// producer's "busy until", a building plan's "pending until") so it is not ordered twice. It puts the player's selection
// back after acting. List order is funding priority: an entry short of minerals stops the ones below from spending; one
// short of gas only holds the gas back from them (they may still spend minerals).
#pragma once
#include "fp_game.h"
#include "fp_techtree.h"
#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace fp {

class Director {
public:
	static constexpr int kEvery = 12;
	struct Entry {
		const tech::Item* item = nullptr; int count = 1; bool maintain = false; int squad = 0;
		int produced = 0; std::set<uint32_t> known; // batch: units of the type there were when it was added, and new ones seen since
		std::string status;                       // what it is doing or waiting for (HUD)
	};
	// What a race builds its base with: the worker, the town hall (and its later forms), the gas building, the supply
	// provider (a building, or for Zerg a unit from a larva) and the order a worker builds with.
	struct Kit { int race; UnitTypes worker, hall, gas, supply; Orders build; };
	static Kit kit(int race) {
		using U = UnitTypes;
		if (race == 2) return {2, U::Protoss_Probe, U::Protoss_Nexus, U::Protoss_Assimilator, U::Protoss_Pylon, Orders::PlaceProtossBuilding};
		if (race == 0) return {0, U::Zerg_Drone, U::Zerg_Hatchery, U::Zerg_Extractor, U::Zerg_Overlord, Orders::DroneStartBuild};
		return {1, U::Terran_SCV, U::Terran_Command_Center, U::Terran_Refinery, U::Terran_Supply_Depot, Orders::PlaceBuilding};
	}

	explicit Director(Game& g, int player = -1) : g_(g), me_(player < 0 ? g.owner() : player), k_(kit((int)g.st().players[me_].race)) {} // the player it acts for (default: the local player)
	const Kit& race_kit() const { return k_; }

	// ---- the list ----
	// Adds an entry (unit, research, or upgrade up to level `count`). False if the name is not in the player's race's table.
	bool add(const std::string& name, int count = 1, bool maintain = false, int squad = 2) { // squad: 0 Escort, 1 Alpha, 2 Bravo (fp_squads.h)
		const tech::Item* it = tech::find(name); if (!it || count < 1 || tech::race_of(it) != k_.race) return false;
		Entry e; e.item = it; e.count = std::min(99, count); e.maintain = maintain && it->kind == tech::Kind::unit; e.squad = squad;
		if (it->kind == tech::Kind::unit) for (unit_t& u : mine()) if (same_type(&u, it->id)) e.known.insert(uid(&u));
		entries_.push_back(std::move(e)); return true;
	}
	// "siege_tank:4,marine:12:maintain,stim_packs" (--produce).
	bool add_list(const std::string& spec, std::string& bad) {
		size_t a = 0; bool ok = true;
		while (a <= spec.size()) { size_t b = spec.find(',', a); if (b == std::string::npos) b = spec.size(); std::string one = spec.substr(a, b - a); a = b + 1;
			if (one.empty()) { if (b == spec.size()) break; continue; }
			std::vector<std::string> f; size_t c = 0; while (c <= one.size()) { size_t d = one.find(':', c); if (d == std::string::npos) d = one.size(); f.push_back(one.substr(c, d - c)); c = d + 1; }
			int n = f.size() > 1 && !f[1].empty() ? std::atoi(f[1].c_str()) : 1; bool m = f.size() > 2 && f[2] == "maintain";
			if (!add(f[0], n, m)) { ok = false; bad += (bad.empty() ? "" : ", ") + one; }
			if (b == spec.size()) break; }
		return ok;
	}
	void remove(size_t i) { if (i < entries_.size()) entries_.erase(entries_.begin() + (long)i); }
	// Adds an entry at the top of the list: first to be funded.
	bool add_front(const std::string& name, int count = 1, bool maintain = false, int squad = 2) { if (!add(name, count, maintain, squad)) return false; std::rotate(entries_.begin(), entries_.end() - 1, entries_.end()); return true; }
	// Merge or raise a goal by tech kind and id (for CampaignAi): updates an existing entry's count/maintain/squad in place
	// so repeated script instructions do not duplicate entries.
	bool set_goal(tech::Kind kind, int id, int count, bool maintain, int squad = 2, bool front = false) {
		const tech::Item* it = tech::find(kind, id); if (!it || count < 1 || tech::race_of(it) != k_.race) return false;
		count = std::min(99, count);
		for (size_t i = 0; i < entries_.size(); ++i) {
			if (entries_[i].item != it) continue;
			entries_[i].count = std::max(entries_[i].count, count);
			if (maintain && it->kind == tech::Kind::unit) entries_[i].maintain = true;
			if (squad == 1) entries_[i].squad = 1; // promote to attack squad
			if (front && i > 0) std::rotate(entries_.begin(), entries_.begin() + (long)i, entries_.begin() + (long)i + 1);
			return true;
		}
		if (front) return add_front(it->name, count, maintain, squad);
		return add(it->name, count, maintain, squad);
	}
	// Cap automatic worker training (-1: automatic worker_target(); >= 0: fixed target, for defaultbuild_off scripts).
	void set_worker_cap(int cap) { worker_cap_ = cap; }
	int worker_cap() const { return worker_cap_; }
	bool has_pending_upgrades() {
		for (const auto& e : entries_) if (e.item->kind == tech::Kind::research || e.item->kind == tech::Kind::upgrade) return true;
		for (unit_t& u : mine()) if (!fn().unit_dying(&u) && (u.building.researching_type || u.building.upgrading_type)) return true;
		return false;
	}
	void raise(size_t i) { if (i > 0 && i < entries_.size()) std::swap(entries_[i], entries_[i - 1]); }
	const std::vector<Entry>& entries() const { return entries_; }
	// A defence the player placed by hand on `tile` (its top-left): its requirements first, then a worker builds it there.
	// Photon Cannon and Shield Battery get a Pylon beside them first when the tile is not powered; a Sunken or Spore Colony
	// goes up as a Creep Colony there and morphs once that is done. False if it is not such a building of the player's race.
	bool place(UnitTypes t, xy_t<size_t> tile) { const tech::Item* it = tech::find(tech::Kind::unit, (int)t);
		if (!it || tech::race_of(it) != k_.race || (!tech::is_worker(it->at) && it->at != UnitTypes::Zerg_Creep_Colony)) return false;
		placements_.push_back({t, tile, 0}); return true; }
	int placements() const { return (int)placements_.size(); }
	// A unit made for an entry (its squad), for fp_squads.h; and what the HUD should say (placements dropped, ...).
	std::function<void(unit_t*, int)> on_produced;
	std::vector<std::string> notes;
	// Expand to the nearest free base (a worker goes there and builds a town hall).
	void expand() { expand_ = true; }
	bool expanding() const { return expand_; }
	// The main base's minerals, as a share of what they were (the HUD's expand prompt below 0.25).
	double main_minerals_left() const { return main_minerals0_ > 0 ? (double)main_minerals_ / main_minerals0_ : 1; }
	// Tests and the HUD.
	int workers() { int n = 0; for (unit_t& u : mine()) if (u.unit_type->id == k_.worker && !fn().unit_dying(&u)) ++n; return n; }
	int supply_blocked_frames() const { return blocked_frames_; }
	std::vector<xy> buildings_placed() const { return placed_; }

	// Once per simulation frame, after the step.
	void tick() {
		const int now = g_.frame(); if (now % kEvery) return;
		if (g_.st().players[me_].victory_state != 0) return;
		minerals_ = g_.st().current_minerals[me_]; gas_ = g_.st().current_gas[me_];
		issued_ = false; std::vector<unit_t*> sel = g_.selection_of(me_);
		track(now);
		// Reserve minerals and gas for workers currently walking to place a planned building (OpenBW deducts cost on arrival).
		for (const auto& p : plans_) { const unit_type_t* ut = type(p.type); minerals_ = std::max(0, minerals_ - ut->mineral_cost); gas_ = std::max(0, gas_ - ut->gas_cost); }
		workers_to_work(now);
		bool supply_wait = supply(now); // supply due but not affordable yet: the money is kept for it
		if (!supply_wait) train_workers(now);
		if (expand_) do_expand(now);
		do_placements(now);
		fighters(now);
		bool money_block = supply_wait || (expand_ && minerals_ < type(k_.hall)->mineral_cost);
		for (size_t i = 0; i < entries_.size() && !money_block;) {
			Entry& e = entries_[i]; int r = serve(e, now);
			if (r == kDone) { entries_.erase(entries_.begin() + (long)i); continue; }
			if (r == kNeedMoney) money_block = true;
			++i;
		}
		for (size_t i = 0; i < entries_.size(); ++i) if (money_block && entries_[i].status.empty()) entries_[i].status = "waiting (an entry above needs the money)";
		if (issued_ && !sel.empty()) g_.select_as(me_, sel); // the player's selection back (the hero, typically)
		larva_wanted_ = false; for (auto& e : entries_) if (e.status == "waiting for larvae" || (zerg() && e.status == "producing" && tech::make(*e.item) == tech::Make::larva)) larva_wanted_ = true;
	}

private:
	enum { kWait = 0, kDone = 1, kNeedMoney = 2, kProduced = 3 };
	struct Plan { UnitTypes type; xy_t<size_t> tile; uint32_t worker; int until; bool moving; };
	Game& g_; int me_; Kit k_;
	std::vector<Entry> entries_;
	std::vector<Plan> plans_;
	std::map<uint32_t, int> busy_; // producer -> frame its last order lands by
	std::map<uint32_t, std::set<uint32_t>> gas_workers_;
	int minerals_ = 0, gas_ = 0; bool issued_ = false, expand_ = false;
	int blocked_frames_ = 0, main_minerals0_ = 0, main_minerals_ = 0;
	std::vector<xy> placed_; std::vector<xy> sites_; bool sites_done_ = false;
	struct Placement { UnitTypes type; xy_t<size_t> tile; int stage; }; // stage 1: its Pylon or Creep Colony is going up
	std::vector<Placement> placements_;
	// Zerg larvae are shared: while a list entry waits for one (larva_wanted_, from the last pass), Drones and the list
	// take turns (larvae given to each since it began waiting).
	bool larva_wanted_ = false; int drone_turns_ = 0, list_turns_ = 0;
	int worker_cap_ = -1; // -1: automatic worker_target()

	state_functions& fn() { return g_.fn(); }
	decltype(std::declval<state&>().player_units[0])& mine() { return g_.st().player_units[me_]; }
	uint32_t uid(unit_t* u) { return fn().get_unit_id(u).raw_value; }
	unit_t* by_id(uint32_t id) { return fn().get_unit(unit_id((uint16_t)id)); }
	static int64_t d2(xy a, xy b) { int64_t x = a.x - b.x, y = a.y - b.y; return x * x + y * y; }
	bool same_type(unit_t* u, int id) { int t = (int)u->unit_type->id; return t == id || (id == (int)UnitTypes::Terran_Siege_Tank_Tank_Mode && t == (int)UnitTypes::Terran_Siege_Tank_Siege_Mode); }
	const unit_type_t* type(UnitTypes t) { return fn().get_unit_type(t); }
	bool completed(unit_t* u) { return fn().u_completed(u) && !fn().unit_dying(u); }
	int count(UnitTypes t, bool done_only) { int n = 0; for (unit_t& u : mine()) if (u.unit_type->id == t && !fn().unit_dying(&u) && (!done_only || fn().u_completed(&u))) ++n; return n; }
	// Units that meet a requirement of t: t itself or a later form of it (a Lair or Hive for a Hatchery).
	int have(UnitTypes t, bool done_only) { int n = 0; for (unit_t& u : mine()) if (tech::satisfies(u.unit_type->id, t) && !fn().unit_dying(&u) && (!done_only || fn().u_completed(&u))) ++n; return n; }
	bool planned(UnitTypes t) { for (auto& p : plans_) if (p.type == t) return true; return false; }
	bool is_hall(unit_t* u) { return tech::satisfies(u->unit_type->id, k_.hall); }
	unit_t* main_base() { unit_t* b = nullptr; for (unit_t& u : mine()) if (is_hall(&u) && !fn().unit_dying(&u) && (!b || uid(&u) < uid(b))) b = &u; return b; }
	void order_select(unit_t* u) { g_.select_as(me_, u); issued_ = true; }
	bool zerg() const { return k_.race == 0; }
	// A building that needs a Pylon's power (every Protoss building but the Nexus, Pylon and Assimilator).
	bool powered(UnitTypes t) { return fn().ut_requires_psionic_matrix(type(t)); }
	// Being made now, not yet out: eggs and cocoons morphing into t (Zerglings and Scourge come two to an egg).
	int in_production(UnitTypes t) { int n = 0; for (unit_t& u : mine()) { UnitTypes k = u.unit_type->id;
		if ((k == UnitTypes::Zerg_Egg || k == UnitTypes::Zerg_Lurker_Egg || k == UnitTypes::Zerg_Cocoon) && !u.build_queue.empty() && u.build_queue.front()->id == t && !fn().unit_dying(&u))
			n += t == UnitTypes::Zerg_Zergling || t == UnitTypes::Zerg_Scourge ? 2 : 1; }
		return n; }
	// A building morphing into t (Lair, Hive, Greater Spire, Sunken or Spore Colony): ordered, or under way (OpenBW keeps
	// the old type while it morphs, the new one at the front of its build queue, order IncompleteMorphing).
	bool morphing_into(UnitTypes t) { for (unit_t& u : mine()) { Orders o = u.order_type->id;
		if ((u.unit_type->id == t && !fn().u_completed(&u)) || (!u.build_queue.empty() && u.build_queue.front()->id == t && (o == Orders::ZergBuildingMorph || o == Orders::IncompleteMorphing))) return true; }
		return false; }
	unit_t* free_larva() { for (unit_t& u : mine()) if (u.unit_type->id == UnitTypes::Zerg_Larva && completed(&u) && !busy_.count(uid(&u))) return &u; return nullptr; }
	// Morph one larva into t (a Drone, an Overlord, a combat unit).
	bool larva_morph(UnitTypes t, int now) { unit_t* l = free_larva(); if (!l) return false; order_select(l); g_.morph_as(me_, t); busy_[uid(l)] = now + 24; return true; }

	// ---- bookkeeping ----
	void track(int now) {
		plans_.erase(std::remove_if(plans_.begin(), plans_.end(), [&](const Plan& p) {
			if (now > p.until) { unit_t* w = p.worker ? by_id(p.worker) : nullptr; // it did not take (planned again if still needed), unless its worker is still on its way
				Orders o = w ? w->order_type->id : Orders::None;
				if (!w || fn().unit_dying(w) || (o != Orders::PlaceBuilding && o != Orders::PlaceProtossBuilding && o != Orders::DroneStartBuild && !p.moving) || now > p.until + 60 * 24) return true; }
			for (unit_t& u : mine()) if (u.unit_type->id == p.type && !fn().u_completed(&u) && std::abs((int)(u.sprite->position.x / 32) - (int)p.tile.x) <= 4 && std::abs((int)(u.sprite->position.y / 32) - (int)p.tile.y) <= 4) return true; // it went up
			return false; }), plans_.end());
		for (auto it = busy_.begin(); it != busy_.end();) if (it->second < now) it = busy_.erase(it); else ++it;
		for (Entry& e : entries_) { e.status.clear(); if (e.item->kind == tech::Kind::unit) for (unit_t& u : mine()) if (same_type(&u, e.item->id) && !e.known.count(uid(&u))) { e.known.insert(uid(&u)); ++e.produced; if (on_produced) on_produced(&u, e.squad); } }
		if (g_.supply_used(me_) >= g_.supply_available(me_) && g_.supply_available(me_) < 200) blocked_frames_ += kEvery;
		if (unit_t* m = main_base()) { int left = 0; for (unit_t* r : fn().find_units({m->sprite->position - xy(400, 400), m->sprite->position + xy(400, 400)})) if (fn().unit_is_mineral_field(r)) left += r->building.resource.resource_count;
			if (!main_minerals0_) main_minerals0_ = std::max(1, left); main_minerals_ = left; }
	}

	// ---- economy ----
	bool mining(unit_t* w) { Orders o = w->order_type->id; return o == Orders::MoveToMinerals || o == Orders::WaitForMinerals || o == Orders::MiningMinerals || o == Orders::ReturnMinerals; }
	bool idle(unit_t* w) { Orders o = w->order_type->id; return o == Orders::PlayerGuard || o == Orders::Guard || o == Orders::Nothing || o == Orders::Stop; }
	bool taken(unit_t* w) { for (auto& p : plans_) if (p.worker == uid(w)) return true; return false; }
	unit_t* nearest_mineral(xy at) { unit_t* best = nullptr; for (unit_t& u : g_.st().player_units[11]) if (fn().unit_is_mineral_field(&u) && (!best || d2(u.sprite->position, at) < d2(best->sprite->position, at))) best = &u; return best; }
	void workers_to_work(int now) {
		(void)now;
		for (unit_t& w : mine()) { if (w.unit_type->id != k_.worker || !completed(&w) || !idle(&w) || taken(&w) || busy_.count(uid(&w))) continue;
			unit_t* m = nearest_mineral(w.sprite->position); if (!m) continue;
			order_select(&w); g_.smart_as(me_, m->sprite->position, m); busy_[uid(&w)] = now + 48; }
		// gas buildings: up to three workers each (counting any worker already harvesting gas, e.g. the Refinery's builder)
		auto gassing = [](unit_t* w) { Orders o = w->order_type->id; return o == Orders::MoveToGas || o == Orders::WaitForGas || o == Orders::HarvestGas || o == Orders::ReturnGas; };
		const size_t gas_want = (size_t)std::min(3, std::max(1, workers() / 2));
		for (unit_t& r : mine()) { if (r.unit_type->id != k_.gas || !completed(&r)) continue;
			auto& set = gas_workers_[uid(&r)];
			for (auto it = set.begin(); it != set.end();) { unit_t* w = by_id(*it); if (!w || fn().unit_dying(w) || w->unit_type->id != k_.worker) it = set.erase(it); else ++it; }
			for (unit_t& w : mine()) if (w.unit_type->id == k_.worker && completed(&w) && gassing(&w) && !in_gas(uid(&w)) && d2(w.sprite->position, r.sprite->position) < 400 * 400) set.insert(uid(&w));
			while (set.size() < gas_want) { unit_t* best = nullptr; for (unit_t& w : mine()) if (w.unit_type->id == k_.worker && completed(&w) && mining(&w) && !taken(&w) && !in_gas(uid(&w)) && (!best || d2(w.sprite->position, r.sprite->position) < d2(best->sprite->position, r.sprite->position))) best = &w;
				if (!best) break; order_select(best); g_.smart_as(me_, r.sprite->position, &r); set.insert(uid(best)); busy_[uid(best)] = now + 48; } }
	}
	bool in_gas(uint32_t w) { for (auto& [r, s] : gas_workers_) if (s.count(w)) return true; return false; }
	int worker_target() {
		int fields = 0, gas = 0;
		for (unit_t& cc : mine()) if (is_hall(&cc) && !fn().unit_dying(&cc))
			for (unit_t* r : fn().find_units({cc.sprite->position - xy(320, 320), cc.sprite->position + xy(320, 320)})) if (fn().unit_is_mineral_field(r)) ++fields;
		for (unit_t& r : mine()) if (r.unit_type->id == k_.gas) ++gas;
		return std::min(60, fields * 5 / 2 + 3 * gas);
	}
	void train_workers(int now) {
		int have_n = count(k_.worker, false) + in_production(k_.worker), want = worker_cap_ >= 0 ? worker_cap_ : worker_target();
		const int cost = type(k_.worker)->mineral_cost;
		if (zerg()) { // a larva at a time becomes a Drone; while the list waits for larvae, every other one
			if (!larva_wanted_) drone_turns_ = list_turns_ = 0;
			while (have_n < want && minerals_ >= cost && g_.supply_used(me_) + 1 <= g_.supply_available(me_) && (!larva_wanted_ || drone_turns_ <= list_turns_) && larva_morph(k_.worker, now)) { minerals_ -= cost; ++have_n; ++drone_turns_; }
			return; }
		for (unit_t& cc : mine()) { if (have_n >= want) break; if (!is_hall(&cc) || !completed(&cc) || !cc.build_queue.empty() || busy_.count(uid(&cc))) continue;
			if (minerals_ < cost || g_.supply_used(me_) + 1 > g_.supply_available(me_)) break;
			order_select(&cc); g_.train_as(me_, k_.worker); minerals_ -= cost; busy_[uid(&cc)] = now + 24; ++have_n; }
	}
	bool supply(int now) {
		int avail = g_.supply_available(me_), used = g_.supply_used(me_); if (avail >= 200) return false;
		int producers = 0; for (unit_t& u : mine()) if (completed(&u) && producer_kind(u.unit_type->id)) ++producers;
		int coming = 8 * (count(k_.supply, false) - count(k_.supply, true) + in_production(k_.supply)); for (auto& p : plans_) if (p.type == k_.supply) coming += 8;
		if (avail + coming - used > 2 + 2 * producers) return false; // ahead of need (a town hall alone: the first supply at about 6/10)
		if (minerals_ < type(k_.supply)->mineral_cost) return true;
		if (zerg()) { if (larva_morph(k_.supply, now)) minerals_ -= type(k_.supply)->mineral_cost; return false; }
		build(k_.supply, now); return false;
	}
	// The buildings whose production the supply has to keep up with.
	bool producer_kind(UnitTypes t) { using U = UnitTypes;
		return tech::satisfies(t, k_.hall) || t == U::Terran_Barracks || t == U::Terran_Factory || t == U::Terran_Starport
			|| t == U::Protoss_Gateway || t == U::Protoss_Robotics_Facility || t == U::Protoss_Stargate; }

	// ---- building ----
	bool tile_ok(int x, int y) { if (x < 0 || y < 0 || x >= (int)g_.st().game->map_tile_width || y >= (int)g_.st().game->map_tile_height) return false;
		return (g_.st().tiles[(size_t)y * g_.st().game->map_tile_width + x].flags & (tile_t::flag_unbuildable | tile_t::flag_partially_walkable)) == 0; }
	bool area_free(int x0, int y0, int x1, int y1) { // tiles [x0, x1) x [y0, y1): buildable, no buildings or resources
		for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) if (!tile_ok(x, y)) return false;
		for (unit_t* n : fn().find_units({xy(x0 * 32, y0 * 32), xy(x1 * 32, y1 * 32)})) if (fn().ut_building(n) || fn().ut_resource(n)) return false;
		for (auto& p : plans_) { const unit_type_t* t = type(p.type); int px1 = (int)p.tile.x + t->placement_size.x / 32, py1 = (int)p.tile.y + t->placement_size.y / 32;
			if ((int)p.tile.x < x1 && px1 > x0 && (int)p.tile.y < y1 && py1 > y0) return false; }
		for (auto& p : placements_) { const unit_type_t* t = type(p.type); int px1 = (int)p.tile.x + t->placement_size.x / 32, py1 = (int)p.tile.y + t->placement_size.y / 32; // the player's spots are kept
			if ((int)p.tile.x - 1 < x1 && px1 + 1 > x0 && (int)p.tile.y - 1 < y1 && py1 + 1 > y0) return false; }
		return true; }
	// A site near the main base (a ring search): a tile of space around, away from resources, where the building may go
	// (OpenBW's check: Protoss ones in a Pylon's power, Zerg ones on creep).
	bool site(UnitTypes t, unit_t* worker, xy_t<size_t>& out) {
		unit_t* base = main_base(); if (!base) return false; const unit_type_t* ut = type(t);
		int w = ut->placement_size.x / 32, h = ut->placement_size.y / 32, bx = base->sprite->position.x / 32, by = base->sprite->position.y / 32, extra = tech::takes_addon(t) ? 2 : 0;
		for (int r = 3; r <= 24; ++r) for (int dy = -r; dy <= r; ++dy) for (int dx = -r; dx <= r; ++dx) { if (std::max(std::abs(dx), std::abs(dy)) != r) continue;
			int x = bx + dx, y = by + dy; if (!area_free(x - 1, y - 1, x + w + 1 + extra, y + h + 1)) continue;
			xy c{x * 32 + ut->placement_size.x / 2, y * 32 + ut->placement_size.y / 2}; bool near_res = false;
			for (unit_t* n : fn().find_units({c - xy(160 + w * 16, 160 + h * 16), c + xy(160 + w * 16, 160 + h * 16)})) if (fn().ut_resource(n)) { near_res = true; break; }
			if (near_res || !fn().can_place_building(worker, me_, ut, c, false, false)) continue;
			out = {(size_t)x, (size_t)y}; return true; }
		return false;
	}
	unit_t* builder(xy near) { unit_t* best = nullptr;
		for (unit_t& w : mine()) if (w.unit_type->id == k_.worker && completed(&w) && (mining(&w) || idle(&w)) && !taken(&w) && !in_gas(uid(&w)) && !w.worker.powerup && (!best || d2(w.sprite->position, near) < d2(best->sprite->position, near))) best = &w;
		return best; }
	void order_build(unit_t* w, UnitTypes t, xy_t<size_t> tile, int now, bool moving = false) {
		const unit_type_t* ut = type(t); order_select(w); g_.build_as(me_, k_.build, t, tile);
		plans_.push_back({t, tile, uid(w), now + 20 * 24, moving}); placed_.push_back(xy((int)tile.x * 32 + ut->placement_size.x / 2, (int)tile.y * 32 + ut->placement_size.y / 2));
		minerals_ -= ut->mineral_cost; gas_ -= ut->gas_cost;
	}
	// Plan and order one building (a worker builds it); false if not now (no money, no worker, no site).
	bool build(UnitTypes t, int now) {
		if (planned(t)) return false; const unit_type_t* ut = type(t);
		if (minerals_ < ut->mineral_cost || gas_ < ut->gas_cost) return false;
		unit_t* base = main_base(); if (!base) return false;
		if (t == k_.gas) return build_gas(now);
		unit_t* w = builder(base->sprite->position); if (!w) return false;
		xy_t<size_t> tile;
		if (!site(t, w, tile)) { // no room: Protoss power more ground (another Pylon), Zerg spread the creep (another Hatchery)
			if (powered(t) && !planned(k_.supply) && count(k_.supply, false) == count(k_.supply, true)) build(k_.supply, now);
			else if (zerg() && t != UnitTypes::Zerg_Hatchery && !planned(UnitTypes::Zerg_Hatchery)) build(UnitTypes::Zerg_Hatchery, now);
			return false; }
		order_build(w, t, tile, now); return true;
	}
	bool build_gas(int now) {
		unit_t* base = main_base(); unit_t* geyser = nullptr;
		for (unit_t& u : g_.st().player_units[11]) if (u.unit_type->id == UnitTypes::Resource_Vespene_Geyser && d2(u.sprite->position, base->sprite->position) < 480 * 480 && (!geyser || d2(u.sprite->position, base->sprite->position) < d2(geyser->sprite->position, base->sprite->position))) geyser = &u;
		if (!geyser) return false; unit_t* w = builder(geyser->sprite->position); if (!w) return false;
		const unit_type_t* ut = type(k_.gas); xy_t<size_t> tile{(size_t)((geyser->sprite->position.x - ut->placement_size.x / 2) / 32), (size_t)((geyser->sprite->position.y - ut->placement_size.y / 2) / 32)};
		order_select(w); g_.build_as(me_, k_.build, k_.gas, tile);
		plans_.push_back({k_.gas, tile, uid(w), now + 20 * 24, false}); minerals_ -= ut->mineral_cost; return true;
	}
	bool build_addon(UnitTypes addon, UnitTypes parent, int now) {
		if (planned(addon)) return false; const unit_type_t* at = type(addon);
		if (minerals_ < at->mineral_cost || gas_ < at->gas_cost) return false;
		for (unit_t& p : mine()) { if (p.unit_type->id != parent || !completed(&p) || p.building.addon || !p.build_queue.empty() || busy_.count(uid(&p))) continue;
			const unit_type_t* pt = p.unit_type; xy_t<size_t> tile{(size_t)((p.sprite->position.x - pt->placement_size.x / 2 + at->addon_position.x / 32 * 32) / 32), (size_t)((p.sprite->position.y - pt->placement_size.y / 2 + at->addon_position.y / 32 * 32) / 32)};
			order_select(&p); g_.build_as(me_, Orders::PlaceAddon, addon, tile); busy_[uid(&p)] = now + 24;
			plans_.push_back({addon, tile, 0, now + 10 * 24, false}); minerals_ -= at->mineral_cost; gas_ -= at->gas_cost; return true; }
		return false;
	}
	// A Zerg building morphs into t (Lair, Hive, Greater Spire; a Creep Colony into a Sunken or Spore Colony): one of type
	// `from` that is done and doing nothing else; `only` that one.
	bool morph_building(UnitTypes t, UnitTypes from, int now, unit_t* only = nullptr) {
		const unit_type_t* ut = type(t); if (minerals_ < ut->mineral_cost || gas_ < ut->gas_cost) return false;
		for (unit_t& p : mine()) { if ((only && &p != only) || p.unit_type->id != from || !completed(&p) || !p.build_queue.empty() || busy_.count(uid(&p)) || p.building.researching_type || p.building.upgrading_type) continue;
			order_select(&p); g_.morph_building_as(me_, t); busy_[uid(&p)] = now + 24; minerals_ -= ut->mineral_cost; gas_ -= ut->gas_cost; return true; }
		return false;
	}

	// ---- the tech path ----
	// Make sure building `t` exists (planning it and what it needs). True when it (or a later form) is there and complete.
	bool ensure(UnitTypes t, int now, std::string& why, int depth = 0) {
		if (have(t, true) > 0) return true;
		if (have(t, false) > 0 || planned(t) || morphing_into(t)) { why = std::string("waiting for ") + nice(t); return false; }
		if (depth > 8) return false;
		const tech::Item* it = tech::find(tech::Kind::unit, (int)t); if (!it) { why = std::string("cannot get ") + nice(t); return false; }
		for (UnitTypes n : it->needs) if (!ensure(n, now, why, depth + 1)) return false;
		if (type(t)->gas_cost > 0 && !gas_ok(now, why)) return false;
		if (powered(t) && have(k_.supply, true) == 0) { if (!ensure(k_.supply, now, why, depth + 1)) return false; } // a Pylon's power first
		if (tech::is_addon(t)) { if (!ensure(it->at, now, why, depth + 1)) return false; if (!build_addon(t, it->at, now)) { why = std::string("adding ") + nice(t); return false; } }
		else if (tech::make(*it) == tech::Make::morph_building) { if (!ensure(it->at, now, why, depth + 1)) return false;
			if (!morph_building(t, it->at, now)) { why = std::string("needs ") + nice(t) + (minerals_ < type(t)->mineral_cost ? " (minerals)" : ""); return false; } }
		else if (!build(t, now)) { why = std::string("needs ") + nice(t) + (minerals_ < type(t)->mineral_cost ? " (minerals)" : ""); return false; }
		why = std::string("building ") + nice(t); return false;
	}
	bool gas_ok(int now, std::string& why) {
		if (count(k_.gas, false) > 0 || planned(k_.gas)) return true;
		if (!build(k_.gas, now)) why = std::string("needs ") + nice(k_.gas); else why = std::string("building ") + nice(k_.gas);
		return count(k_.gas, false) > 0;
	}
	std::string nice(UnitTypes t) { const tech::Item* i = tech::find(tech::Kind::unit, (int)t); std::string n = i ? i->name : "?"; for (auto& c : n) if (c == '_') c = ' '; return n; }
	bool has_addon(unit_t* u, UnitTypes a) { return u->building.addon && u->building.addon->unit_type->id == a && fn().u_completed(u->building.addon); }
	// A research an entry needs (the Lurker: Lurker Aspect): researched, under way, or ordered now. True when researched.
	bool ensure_tech(TechTypes t, int now, std::string& why) {
		if (fn().player_has_researched(me_, t)) return true;
		const tech::Item* r = tech::find(tech::Kind::research, (int)t); if (!r) { why = "cannot research it"; return false; }
		Entry tmp; tmp.item = r; serve(tmp, now); why = tmp.status; return false;
	}

	int serve(Entry& e, int now) {
		const tech::Item& it = *e.item; std::string why;
		if (it.kind == tech::Kind::unit) {
			const tech::Make how = tech::make(it);
			int need = e.maintain ? e.count - count_type(it.id) : e.count - e.produced;
			if (need <= 0) { if (!e.maintain) return kDone; e.status = "kept up"; return kWait; }
			need -= in_production((UnitTypes)it.id); // eggs and cocoons on their way
			if (need <= 0) { e.status = "being made"; return kWait; }
			const unit_type_t* ut = fn().get_unit_type((UnitTypes)it.id);
			if (how == tech::Make::place || how == tech::Make::morph_building || how == tech::Make::addon) { // a building as the goal
				const UnitTypes bt = (UnitTypes)it.id;
				int in_prog = (planned(bt) ? 1 : 0) + (morphing_into(bt) ? 1 : 0);
				if (need <= in_prog) { e.status = std::string("building ") + nice(bt); return kWait; }
				for (UnitTypes n : it.needs) if (!ensure(n, now, why)) { e.status = why; return kWait; }
				if (ut->gas_cost > 0 && !gas_ok(now, why)) { e.status = why; return kWait; }
				if (powered(bt) && have(k_.supply, true) == 0) { if (!ensure(k_.supply, now, why)) { e.status = why; return kWait; } }
				if ((how == tech::Make::addon || how == tech::Make::morph_building) && !ensure(it.at, now, why)) { e.status = why; return kWait; }
				if (minerals_ < ut->mineral_cost || gas_ < ut->gas_cost) return short_of(ut->mineral_cost, e);
				bool ok = how == tech::Make::addon ? build_addon(bt, it.at, now)
				        : how == tech::Make::morph_building ? morph_building(bt, it.at, now)
				        : build(bt, now);
				e.status = ok ? (std::string("building ") + nice(bt)) : (std::string("needs ") + nice(bt));
				return ok ? kProduced : kWait; }
			for (UnitTypes n : it.needs) if (!ensure(n, now, why)) { e.status = why; return kWait; }
			if (it.tech != TechTypes::None && !ensure_tech(it.tech, now, why)) { e.status = why; return kWait; }
			if (how == tech::Make::larva) { if (!ensure(k_.hall, now, why)) { e.status = why; return kWait; } }
			else if (how == tech::Make::morph_unit) { // a Hydralisk or a Mutalisk to morph: one is made first if there is none
				if (count(it.at, true) == 0) { e.status = std::string("needs a ") + nice(it.at);
					const tech::Item* src = tech::find(tech::Kind::unit, (int)it.at); bool ok = true;
					for (UnitTypes n : src->needs) if (!ensure(n, now, why)) { e.status = why; ok = false; break; }
					const unit_type_t* st = type(it.at);
					if (ok && count(it.at, false) + in_production(it.at) == 0 && minerals_ >= st->mineral_cost && gas_ >= st->gas_cost && larva_morph(it.at, now)) { minerals_ -= st->mineral_cost; gas_ -= st->gas_cost; }
					return kWait; } }
			else if (!ensure(it.at, now, why)) { e.status = why; return kWait; }
			if (it.addon != UnitTypes::None && count(it.addon, true) == 0) { ensure(it.addon, now, why); e.status = why.empty() ? std::string("adding ") + nice(it.addon) : why; return kWait; }
			if (ut->gas_cost > 0 && !gas_ok(now, why)) { e.status = why; return kWait; }
			int idle_producers = 0, made = 0;
			auto afford = [&]() { return minerals_ >= ut->mineral_cost && gas_ >= ut->gas_cost; };
			auto supply_ok = [&]() { return g_.supply_used(me_) + (int)ut->supply_required.integer_part() <= g_.supply_available(me_); };
			if (how == tech::Make::larva || how == tech::Make::morph_unit) { // each larva (Hydralisk, Mutalisk) selected and morphed
				for (unit_t& p : mine()) { if (p.unit_type->id != it.at || !completed(&p) || busy_.count(uid(&p)) || p.order_type->id == Orders::ZergUnitMorph) continue;
					++idle_producers; if (made >= need) break;
					if (!afford()) return short_of(ut->mineral_cost, e);
					if (!supply_ok()) { e.status = "needs supply"; return kWait; }
					order_select(&p); g_.morph_as(me_, (UnitTypes)it.id); busy_[uid(&p)] = now + 24; minerals_ -= ut->mineral_cost; gas_ -= ut->gas_cost;
					made += it.id == (int)UnitTypes::Zerg_Zergling || it.id == (int)UnitTypes::Zerg_Scourge ? 2 : 1; if (how == tech::Make::larva) ++list_turns_; }
				if (!idle_producers && how == tech::Make::larva && minerals_ >= 300 && have(k_.hall, false) < 3 && !planned(k_.hall)) build(k_.hall, now); // larvae cannot keep up: another Hatchery
				e.status = made ? "producing" : how == tech::Make::larva ? "waiting for larvae" : "producers busy"; return made ? kProduced : kWait;
			}
			for (unit_t& p : mine()) { if (p.unit_type->id != it.at || !completed(&p) || (it.addon != UnitTypes::None && !has_addon(&p, it.addon)) || p.build_queue.size() >= 2 || busy_.count(uid(&p)) || fn().unit_is_building_addon(&p) || fn().unit_is_disabled(&p)) continue;
				++idle_producers; if (made >= need) break;
				if (!afford()) return short_of(ut->mineral_cost, e);
				if (!supply_ok()) { e.status = "needs supply"; return kWait; }
				order_select(&p); g_.train_as(me_, (UnitTypes)it.id); busy_[uid(&p)] = now + 24; minerals_ -= ut->mineral_cost; gas_ -= ut->gas_cost; ++made; }
			if (!idle_producers && minerals_ >= 400 && count(it.at, false) < 3 && !planned(it.at)) build(it.at, now); // more production when it cannot keep up
			e.status = made ? "producing" : "producers busy"; return made ? kProduced : kWait;
		}
		if (it.kind == tech::Kind::research) {
			if (fn().player_has_researched(me_, (TechTypes)it.id)) return kDone;
			for (unit_t& u : mine()) if (u.building.researching_type && (int)u.building.researching_type->id == it.id) { e.status = "researching"; return kWait; }
			for (UnitTypes n : it.needs) if (!ensure(n, now, why)) { e.status = why; return kWait; }
			if (!ensure(it.at, now, why)) { e.status = why; return kWait; }
			const tech_type_t* tt = fn().get_tech_type((TechTypes)it.id);
			if (tt->gas_cost > 0 && !gas_ok(now, why)) { e.status = why; return kWait; }
			for (unit_t& u : mine()) { if (!tech::satisfies(u.unit_type->id, it.at) || !completed(&u) || u.building.researching_type || u.building.upgrading_type || !u.build_queue.empty() || busy_.count(uid(&u))) continue;
				if (minerals_ < tt->mineral_cost || gas_ < tt->gas_cost) return short_of(tt->mineral_cost, e);
				order_select(&u); g_.research_as(me_, (TechTypes)it.id); busy_[uid(&u)] = now + 24; minerals_ -= tt->mineral_cost; gas_ -= tt->gas_cost; e.status = "researching"; return kProduced; }
			e.status = "waiting for a free " + nice(it.at); return kWait;
		}
		// upgrade, up to level e.count
		int level = g_.st().upgrade_levels[me_][(UpgradeTypes)it.id];
		if (level >= e.count) return kDone;
		for (unit_t& u : mine()) if (u.building.upgrading_type && (int)u.building.upgrading_type->id == it.id) { e.status = "upgrading"; return kWait; }
		for (UnitTypes n : it.needs) if (!ensure(n, now, why)) { e.status = why; return kWait; }
		if (level >= 1) for (UnitTypes n : it.needs_l2) if (!ensure(n, now, why)) { e.status = why; return kWait; }
		if (level >= 2) for (UnitTypes n : it.needs_l3) if (!ensure(n, now, why)) { e.status = why; return kWait; }
		if (!ensure(it.at, now, why)) { e.status = why; return kWait; }
		const upgrade_type_t* gt = fn().get_upgrade_type((UpgradeTypes)it.id);
		int mc = gt->mineral_cost_base + gt->mineral_cost_factor * level, gc = gt->gas_cost_base + gt->gas_cost_factor * level;
		if (gc > 0 && !gas_ok(now, why)) { e.status = why; return kWait; }
		for (unit_t& u : mine()) { if (!tech::satisfies(u.unit_type->id, it.at) || !completed(&u) || u.building.researching_type || u.building.upgrading_type || !u.build_queue.empty() || busy_.count(uid(&u))) continue;
			if (minerals_ < mc || gas_ < gc) return short_of(mc, e);
			order_select(&u); g_.upgrade_as(me_, (UpgradeTypes)it.id); busy_[uid(&u)] = now + 24; minerals_ -= mc; gas_ -= gc; e.status = "upgrading"; return kProduced; }
		e.status = "waiting for a free " + nice(it.at); return kWait;
	}
	int count_type(int id) { int n = 0; for (unit_t& u : mine()) if (same_type(&u, id) && !fn().unit_dying(&u)) ++n; return n; }
	// An entry that could go ahead but cannot afford it: short of minerals, it stops the entries below from spending
	// (kNeedMoney); short of gas only, it holds back the gas (the entries below may still spend minerals).
	int short_of(int minerals, Entry& e) {
		if (minerals_ < minerals) { e.status = "needs money"; return kNeedMoney; }
		e.status = "needs gas"; gas_ = 0; return kWait;
	}

	// ---- Carriers and Reavers armed ----
	void fighters(int now) {
		for (unit_t& u : mine()) { const bool carrier = fn().unit_is_carrier(&u), reaver = fn().unit_is_reaver(&u);
			if ((!carrier && !reaver) || !completed(&u) || busy_.count(uid(&u))) continue;
			size_t have_n = (carrier ? fn().unit_interceptor_count(&u) : fn().unit_scarab_count(&u)) + fn().unit_queued_fighter_units(&u);
			size_t cap = carrier ? fn().unit_max_interceptor_count(&u) : fn().unit_max_scarab_count(&u);
			const unit_type_t* ft = type(carrier ? UnitTypes::Protoss_Interceptor : UnitTypes::Protoss_Scarab);
			if (have_n >= cap || !u.build_queue.empty() || minerals_ < ft->mineral_cost) continue;
			order_select(&u); g_.train_fighter_as(me_); busy_[uid(&u)] = now + 24; minerals_ -= ft->mineral_cost; }
	}

	// ---- placements by hand ----
	unit_t* at_tile(UnitTypes t, xy_t<size_t> tile, bool done) { const unit_type_t* ut = type(t); xy c{(int)tile.x * 32 + ut->placement_size.x / 2, (int)tile.y * 32 + ut->placement_size.y / 2};
		for (unit_t& u : mine()) if (u.unit_type->id == t && std::abs(u.sprite->position.x - c.x) <= 2 && std::abs(u.sprite->position.y - c.y) <= 2 && (!done || completed(&u))) return &u; return nullptr; }
	// A free 2x2 tile next to the spot, its centre within 200 px of the spot's (a Pylon's power reaches it).
	bool pylon_beside(Placement& p, unit_t* w, xy_t<size_t>& out) {
		const unit_type_t* ut = type(p.type), * pt = type(k_.supply); xy c{(int)p.tile.x * 32 + ut->placement_size.x / 2, (int)p.tile.y * 32 + ut->placement_size.y / 2};
		for (int r = 1; r <= 3; ++r) for (int dy = -r; dy <= r; ++dy) for (int dx = -r; dx <= r; ++dx) { if (std::max(std::abs(dx), std::abs(dy)) != r) continue;
			int x = (int)p.tile.x + dx * 2, y = (int)p.tile.y + dy * 2;
			if (x < (int)p.tile.x + ut->placement_size.x / 32 && x + 2 > (int)p.tile.x && y < (int)p.tile.y + ut->placement_size.y / 32 && y + 2 > (int)p.tile.y) continue; // not on the spot
			xy pc{x * 32 + pt->placement_size.x / 2, y * 32 + pt->placement_size.y / 2};
			if (!fn().can_place_building(w, me_, pt, pc, false, false)) continue;
			int64_t ddx = pc.x - c.x, ddy = pc.y - c.y; if (ddx * ddx + ddy * ddy > 200 * 200) continue;
			out = {(size_t)x, (size_t)y}; return true; }
		return false;
	}
	void do_placements(int now) {
		for (size_t i = 0; i < placements_.size();) {
			Placement& p = placements_[i]; const tech::Item* it = tech::find(tech::Kind::unit, (int)p.type); std::string why; bool ready = true;
			const bool colony = it->at == UnitTypes::Zerg_Creep_Colony; const UnitTypes builds = colony ? UnitTypes::Zerg_Creep_Colony : p.type;
			if (colony) { // a Creep Colony there first, then it morphs
				if (unit_t* cc = at_tile(UnitTypes::Zerg_Creep_Colony, p.tile, true)) {
					for (UnitTypes n : it->needs) if (!ensure(n, now, why)) { ready = false; break; }
					if (ready && morph_building(p.type, UnitTypes::Zerg_Creep_Colony, now, cc)) { placements_.erase(placements_.begin() + (long)i); continue; }
					++i; continue; }
				if (p.stage == 1) { if (!at_tile(UnitTypes::Zerg_Creep_Colony, p.tile, false) && !planned(UnitTypes::Zerg_Creep_Colony)) p.stage = 0; ++i; continue; } // going up
			} else for (UnitTypes n : it->needs) if (!ensure(n, now, why)) { ready = false; break; }
			const unit_type_t* ut = type(builds);
			if (!ready || minerals_ < ut->mineral_cost) { ++i; continue; }
			xy c{(int)p.tile.x * 32 + ut->placement_size.x / 2, (int)p.tile.y * 32 + ut->placement_size.y / 2};
			unit_t* w = builder(c);
			if (!w) { ++i; continue; }
			if (powered(builds) && !fn().is_in_psionic_matrix(me_, c)) { // its Pylon first; its power comes when it is done
				if (p.stage == 0 && minerals_ >= type(k_.supply)->mineral_cost) { xy_t<size_t> pt;
					if (pylon_beside(p, w, pt)) { order_build(w, k_.supply, pt, now); p.stage = 1; }
					else { notes.push_back(nice(p.type) + ": no room for a Pylon beside that spot"); placements_.erase(placements_.begin() + (long)i); continue; } }
				++i; continue; }
			if (!fn().can_place_building(w, me_, ut, c, false, false)) { notes.push_back(nice(p.type) + ": that spot is not free any more"); placements_.erase(placements_.begin() + (long)i); continue; }
			order_build(w, builds, p.tile, now);
			if (colony) { p.stage = 1; ++i; continue; }
			placements_.erase(placements_.begin() + (long)i);
		}
	}

	// ---- expansion ----
	void find_sites() {
		sites_done_ = true; std::vector<unit_t*> fields; for (unit_t& u : g_.st().player_units[11]) if (fn().unit_is_mineral_field(&u)) fields.push_back(&u);
		std::vector<int> group(fields.size(), -1); int groups = 0;
		for (size_t i = 0; i < fields.size(); ++i) { if (group[i] >= 0) continue; std::vector<size_t> q{i}; group[i] = groups;
			for (size_t k = 0; k < q.size(); ++k) for (size_t j = 0; j < fields.size(); ++j) if (group[j] < 0 && d2(fields[q[k]]->sprite->position, fields[j]->sprite->position) <= 320 * 320) { group[j] = groups; q.push_back(j); }
			++groups; }
		const unit_type_t* cc = type(k_.hall); int w = cc->placement_size.x / 32, h = cc->placement_size.y / 32;
		for (int gi = 0; gi < groups; ++gi) { int64_t sx = 0, sy = 0, n = 0; for (size_t i = 0; i < fields.size(); ++i) if (group[i] == gi) { sx += fields[i]->sprite->position.x; sy += fields[i]->sprite->position.y; ++n; }
			if (n < 4) continue; int cx = (int)(sx / n) / 32, cy = (int)(sy / n) / 32; bool found = false;
			for (int r = 3; r <= 12 && !found; ++r) for (int dy = -r; dy <= r && !found; ++dy) for (int dx = -r; dx <= r && !found; ++dx) { if (std::max(std::abs(dx), std::abs(dy)) != r) continue;
				int x = cx + dx - w / 2, y = cy + dy - h / 2; bool ok = true;
				for (int ty = y; ty < y + h && ok; ++ty) for (int tx = x; tx < x + w && ok; ++tx) ok = tile_ok(tx, ty);
				if (!ok) continue;
				for (unit_t* n2 : fn().find_units({xy((x - 3) * 32, (y - 3) * 32), xy((x + w + 3) * 32, (y + h + 3) * 32)})) if (fn().ut_resource(n2) || fn().ut_building(n2)) { ok = false; break; }
				if (ok) { sites_.push_back(xy(x * 32 + cc->placement_size.x / 2, y * 32 + cc->placement_size.y / 2)); found = true; } } }
	}
	void do_expand(int now) {
		if (!sites_done_) find_sites();
		const int cost = type(k_.hall)->mineral_cost;
		for (auto& p : plans_) if (p.type == k_.hall) { // on its way: build once the site is explored
			unit_t* w = by_id(p.worker); if (!w) { p.until = 0; return; }
			size_t ti = (size_t)p.tile.y * g_.st().game->map_tile_width + p.tile.x;
			if (p.moving && (g_.st().tiles[ti].explored & (1 << me_)) == 0 && minerals_ >= cost) { order_select(w); g_.build_as(me_, k_.build, k_.hall, p.tile); p.moving = false; p.until = now + 20 * 24; minerals_ -= cost; }
			return; }
		for (unit_t& u : mine()) if (u.unit_type->id == k_.hall && !fn().u_completed(&u)) { expand_ = false; return; } // it went up
		unit_t* base = main_base(); if (!base) return; xy best{-1, -1};
		for (xy s : sites_) { bool taken_site = false; for (int p = 0; p < 8 && !taken_site; ++p) for (unit_t& u : g_.st().player_units[p]) if (fn().ut_resource_depot(&u) && d2(u.sprite->position, s) < 400 * 400) { taken_site = true; break; }
			if (!taken_site && (best.x < 0 || d2(s, base->sprite->position) < d2(best, base->sprite->position))) best = s; }
		if (best.x < 0) { expand_ = false; return; }
		unit_t* w = builder(best); if (!w) return;
		const unit_type_t* cc = type(k_.hall); xy_t<size_t> tile{(size_t)((best.x - cc->placement_size.x / 2) / 32), (size_t)((best.y - cc->placement_size.y / 2) / 32)};
		order_select(w); g_.order_as(me_, Orders::Move, best, nullptr); plans_.push_back({k_.hall, tile, uid(w), now + 90 * 24, true});
	}
};

} // namespace fp
