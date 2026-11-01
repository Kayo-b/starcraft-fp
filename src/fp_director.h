// The production director (decisions G2-G8, G10, G11): a player says what to produce and how many; the director builds
// the tech path (buildings, add-ons, research, a Refinery), places the buildings, runs the economy (SCVs, minerals, gas,
// supply) and expands on request. Terran only for now.
//
// It acts every kEvery frames, only through the player's ordinary StarCraft commands from the player's own game (select,
// build, train, research, upgrade, orders), so multiplayer, recordings and the other player see nothing new. In a
// two-player game a command lands a few frames later; what it ordered is remembered (a producer's "busy until", a building
// plan's "pending until") so it is not ordered twice. It puts the player's selection back after acting.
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

	explicit Director(Game& g, int player = -1) : g_(g), me_(player < 0 ? g.owner() : player) {} // the player it acts for (default: the local player)

	// ---- the list ----
	// Adds an entry (unit, research, or upgrade up to level `count`). False if the name is not in the Terran tech table.
	bool add(const std::string& name, int count = 1, bool maintain = false, int squad = 2) { // squad: 0 Escort, 1 Alpha, 2 Bravo (fp_squads.h)
		const tech::Item* it = tech::find(name); if (!it || count < 1) return false;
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
	void raise(size_t i) { if (i > 0 && i < entries_.size()) std::swap(entries_[i], entries_[i - 1]); }
	const std::vector<Entry>& entries() const { return entries_; }
	// A building the player placed by hand (Bunker, Missile Turret) on `tile` (its top-left): its requirements first, then an
	// SCV builds it there. False if it is not a building the director knows.
	bool place(UnitTypes t, xy_t<size_t> tile) { const tech::Item* it = tech::find(tech::Kind::unit, (int)t); if (!it || it->at != UnitTypes::Terran_SCV) return false; placements_.push_back({t, tile}); return true; }
	int placements() const { return (int)placements_.size(); }
	// A unit made for an entry (its squad), for fp_squads.h; and what the HUD should say (placements dropped, ...).
	std::function<void(unit_t*, int)> on_produced;
	std::vector<std::string> notes;
	// Expand to the nearest free base (an SCV goes there and builds a Command Center).
	void expand() { expand_ = true; }
	bool expanding() const { return expand_; }
	// The main base's minerals, as a share of what they were (the HUD's expand prompt below 0.25).
	double main_minerals_left() const { return main_minerals0_ > 0 ? (double)main_minerals_ / main_minerals0_ : 1; }
	// Tests and the HUD.
	int workers() { int n = 0; for (unit_t& u : mine()) if (u.unit_type->id == UnitTypes::Terran_SCV && !fn().unit_dying(&u)) ++n; return n; }
	int supply_blocked_frames() const { return blocked_frames_; }
	std::vector<xy> buildings_placed() const { return placed_; }

	// Once per simulation frame, after the step.
	void tick() {
		const int now = g_.frame(); if (now % kEvery) return;
		if (g_.st().players[me_].victory_state != 0) return;
		minerals_ = g_.st().current_minerals[me_]; gas_ = g_.st().current_gas[me_];
		issued_ = false; std::vector<unit_t*> sel = g_.selection_of(me_);
		track(now);
		workers_to_work(now);
		bool supply_wait = supply(now); // a Supply Depot due but not affordable yet: the money is kept for it
		if (!supply_wait) train_workers(now);
		if (expand_) do_expand(now);
		do_placements(now);
		bool money_block = supply_wait || (expand_ && minerals_ < 400);
		for (size_t i = 0; i < entries_.size() && !money_block;) {
			Entry& e = entries_[i]; int r = serve(e, now);
			if (r == kDone) { entries_.erase(entries_.begin() + (long)i); continue; }
			if (r == kNeedMoney) money_block = true;
			++i;
		}
		for (size_t i = 0; i < entries_.size(); ++i) if (money_block && entries_[i].status.empty()) entries_[i].status = "waiting (an entry above needs the money)";
		if (issued_ && !sel.empty()) g_.select_as(me_, sel); // the player's selection back (the hero, typically)
	}

private:
	enum { kWait = 0, kDone = 1, kNeedMoney = 2, kProduced = 3 };
	struct Plan { UnitTypes type; xy_t<size_t> tile; uint32_t worker; int until; bool moving; };
	Game& g_; int me_;
	std::vector<Entry> entries_;
	std::vector<Plan> plans_;
	std::map<uint32_t, int> busy_; // producer -> frame its last order lands by
	std::map<uint32_t, std::set<uint32_t>> gas_workers_;
	int minerals_ = 0, gas_ = 0; bool issued_ = false, expand_ = false;
	int blocked_frames_ = 0, main_minerals0_ = 0, main_minerals_ = 0;
	std::vector<xy> placed_; std::vector<xy> sites_; bool sites_done_ = false;
	struct Placement { UnitTypes type; xy_t<size_t> tile; };
	std::vector<Placement> placements_;

	state_functions& fn() { return g_.fn(); }
	decltype(std::declval<state&>().player_units[0])& mine() { return g_.st().player_units[me_]; }
	uint32_t uid(unit_t* u) { return fn().get_unit_id(u).raw_value; }
	unit_t* by_id(uint32_t id) { return fn().get_unit(unit_id((uint16_t)id)); }
	static int64_t d2(xy a, xy b) { int64_t x = a.x - b.x, y = a.y - b.y; return x * x + y * y; }
	bool same_type(unit_t* u, int id) { int t = (int)u->unit_type->id; return t == id || (id == (int)UnitTypes::Terran_Siege_Tank_Tank_Mode && t == (int)UnitTypes::Terran_Siege_Tank_Siege_Mode); }
	const unit_type_t* type(UnitTypes t) { return fn().get_unit_type(t); }
	bool completed(unit_t* u) { return fn().u_completed(u) && !fn().unit_dying(u); }
	int count(UnitTypes t, bool done_only) { int n = 0; for (unit_t& u : mine()) if (u.unit_type->id == t && !fn().unit_dying(&u) && (!done_only || fn().u_completed(&u))) ++n; return n; }
	bool planned(UnitTypes t) { for (auto& p : plans_) if (p.type == t) return true; return false; }
	unit_t* main_base() { unit_t* b = nullptr; for (unit_t& u : mine()) if (u.unit_type->id == UnitTypes::Terran_Command_Center && !fn().unit_dying(&u) && (!b || uid(&u) < uid(b))) b = &u; return b; }
	void order_select(unit_t* u) { g_.select_as(me_, u); issued_ = true; }

	// ---- bookkeeping ----
	void track(int now) {
		plans_.erase(std::remove_if(plans_.begin(), plans_.end(), [&](const Plan& p) {
			if (now > p.until) { unit_t* w = p.worker ? by_id(p.worker) : nullptr; // it did not take (planned again if still needed), unless its SCV is still on its way
				if (!w || fn().unit_dying(w) || (w->order_type->id != Orders::PlaceBuilding && !p.moving) || now > p.until + 60 * 24) return true; }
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
		for (unit_t& w : mine()) { if (w.unit_type->id != UnitTypes::Terran_SCV || !completed(&w) || !idle(&w) || taken(&w) || busy_.count(uid(&w))) continue;
			unit_t* m = nearest_mineral(w.sprite->position); if (!m) continue;
			order_select(&w); g_.smart_as(me_, m->sprite->position, m); busy_[uid(&w)] = now + 48; }
		// Refineries: three workers each
		for (unit_t& r : mine()) { if (r.unit_type->id != UnitTypes::Terran_Refinery || !completed(&r)) continue;
			auto& set = gas_workers_[uid(&r)];
			for (auto it = set.begin(); it != set.end();) { unit_t* w = by_id(*it); if (!w || fn().unit_dying(w)) it = set.erase(it); else ++it; }
			while (set.size() < 3) { unit_t* best = nullptr; for (unit_t& w : mine()) if (w.unit_type->id == UnitTypes::Terran_SCV && completed(&w) && mining(&w) && !taken(&w) && !in_gas(uid(&w)) && (!best || d2(w.sprite->position, r.sprite->position) < d2(best->sprite->position, r.sprite->position))) best = &w;
				if (!best) break; order_select(best); g_.smart_as(me_, r.sprite->position, &r); set.insert(uid(best)); busy_[uid(best)] = now + 48; } }
	}
	bool in_gas(uint32_t w) { for (auto& [r, s] : gas_workers_) if (s.count(w)) return true; return false; }
	int worker_target() {
		int fields = 0, refineries = 0;
		for (unit_t& cc : mine()) if (cc.unit_type->id == UnitTypes::Terran_Command_Center && !fn().unit_dying(&cc))
			for (unit_t* r : fn().find_units({cc.sprite->position - xy(320, 320), cc.sprite->position + xy(320, 320)})) if (fn().unit_is_mineral_field(r)) ++fields;
		for (unit_t& r : mine()) if (r.unit_type->id == UnitTypes::Terran_Refinery) ++refineries;
		return std::min(60, fields * 5 / 2 + 3 * refineries);
	}
	void train_workers(int now) {
		int have = count(UnitTypes::Terran_SCV, false), want = worker_target();
		for (unit_t& cc : mine()) { if (have >= want) break; if (cc.unit_type->id != UnitTypes::Terran_Command_Center || !completed(&cc) || !cc.build_queue.empty() || busy_.count(uid(&cc))) continue;
			if (minerals_ < 50 || g_.supply_used(me_) + 1 > g_.supply_available(me_)) break;
			order_select(&cc); g_.train_as(me_, UnitTypes::Terran_SCV); minerals_ -= 50; busy_[uid(&cc)] = now + 24; ++have; }
	}
	bool supply(int now) {
		int avail = g_.supply_available(me_), used = g_.supply_used(me_); if (avail >= 200) return false;
		int producers = 0; for (unit_t& u : mine()) if (completed(&u) && (u.unit_type->id == UnitTypes::Terran_Command_Center || u.unit_type->id == UnitTypes::Terran_Barracks || u.unit_type->id == UnitTypes::Terran_Factory || u.unit_type->id == UnitTypes::Terran_Starport)) ++producers;
		int coming = 8 * (count(UnitTypes::Terran_Supply_Depot, false) - count(UnitTypes::Terran_Supply_Depot, true)); for (auto& p : plans_) if (p.type == UnitTypes::Terran_Supply_Depot) coming += 8;
		if (avail + coming - used > 2 + 2 * producers) return false; // ahead of need (a Command Center alone: the first depot at about 6/10)
		if (minerals_ < 100) return true;
		build(UnitTypes::Terran_Supply_Depot, now); return false;
	}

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
		for (unit_t& w : mine()) if (w.unit_type->id == UnitTypes::Terran_SCV && completed(&w) && (mining(&w) || idle(&w)) && !taken(&w) && !in_gas(uid(&w)) && !w.worker.powerup && (!best || d2(w.sprite->position, near) < d2(best->sprite->position, near))) best = &w;
		return best; }
	// Plan and order one building (an SCV builds it); false if not now (no money, no worker, no site).
	bool build(UnitTypes t, int now) {
		if (planned(t)) return false; const unit_type_t* ut = type(t);
		if (minerals_ < ut->mineral_cost || gas_ < ut->gas_cost) return false;
		unit_t* base = main_base(); if (!base) return false;
		if (t == UnitTypes::Terran_Refinery) return build_refinery(now);
		unit_t* w = builder(base->sprite->position); if (!w) return false;
		xy_t<size_t> tile; if (!site(t, w, tile)) return false;
		order_select(w); g_.build_as(me_, Orders::PlaceBuilding, t, tile);
		plans_.push_back({t, tile, uid(w), now + 20 * 24, false}); placed_.push_back(xy((int)tile.x * 32 + ut->placement_size.x / 2, (int)tile.y * 32 + ut->placement_size.y / 2));
		minerals_ -= ut->mineral_cost; gas_ -= ut->gas_cost; return true;
	}
	bool build_refinery(int now) {
		unit_t* base = main_base(); unit_t* geyser = nullptr;
		for (unit_t& u : g_.st().player_units[11]) if (u.unit_type->id == UnitTypes::Resource_Vespene_Geyser && d2(u.sprite->position, base->sprite->position) < 480 * 480 && (!geyser || d2(u.sprite->position, base->sprite->position) < d2(geyser->sprite->position, base->sprite->position))) geyser = &u;
		if (!geyser) return false; unit_t* w = builder(geyser->sprite->position); if (!w) return false;
		const unit_type_t* ut = type(UnitTypes::Terran_Refinery); xy_t<size_t> tile{(size_t)((geyser->sprite->position.x - ut->placement_size.x / 2) / 32), (size_t)((geyser->sprite->position.y - ut->placement_size.y / 2) / 32)};
		order_select(w); g_.build_as(me_, Orders::PlaceBuilding, UnitTypes::Terran_Refinery, tile);
		plans_.push_back({UnitTypes::Terran_Refinery, tile, uid(w), now + 20 * 24, false}); minerals_ -= ut->mineral_cost; return true;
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

	// ---- the tech path ----
	// Make sure building `t` exists (planning it and what it needs). True when it is there and complete.
	bool ensure(UnitTypes t, int now, std::string& why, int depth = 0) {
		if (count(t, true) > 0) return true;
		if (count(t, false) > 0 || planned(t)) { why = std::string("waiting for ") + nice(t); return false; }
		if (depth > 8) return false;
		const tech::Item* it = tech::find(tech::Kind::unit, (int)t); if (!it) { why = std::string("cannot get ") + nice(t); return false; }
		for (UnitTypes n : it->needs) if (!ensure(n, now, why, depth + 1)) return false;
		if (type(t)->gas_cost > 0 && !gas_ok(now, why)) return false;
		if (tech::is_addon(t)) { if (!ensure(it->at, now, why, depth + 1)) return false; if (!build_addon(t, it->at, now)) { why = std::string("adding ") + nice(t); return false; } }
		else if (!build(t, now)) { why = std::string("needs ") + nice(t) + (minerals_ < type(t)->mineral_cost ? " (minerals)" : ""); return false; }
		why = std::string("building ") + nice(t); return false;
	}
	bool gas_ok(int now, std::string& why) {
		if (count(UnitTypes::Terran_Refinery, false) > 0 || planned(UnitTypes::Terran_Refinery)) return true;
		if (!build(UnitTypes::Terran_Refinery, now)) why = "needs a Refinery"; else why = "building a Refinery";
		return count(UnitTypes::Terran_Refinery, false) > 0;
	}
	std::string nice(UnitTypes t) { const tech::Item* i = tech::find(tech::Kind::unit, (int)t); std::string n = i ? i->name : "?"; for (auto& c : n) if (c == '_') c = ' '; return n; }
	bool has_addon(unit_t* u, UnitTypes a) { return u->building.addon && u->building.addon->unit_type->id == a && fn().u_completed(u->building.addon); }

	int serve(Entry& e, int now) {
		const tech::Item& it = *e.item; std::string why;
		if (it.kind == tech::Kind::unit) {
			int need = e.maintain ? e.count - count_type(it.id) : e.count - e.produced;
			if (need <= 0) { if (!e.maintain) return kDone; e.status = "kept up"; return kWait; }
			const unit_type_t* ut = fn().get_unit_type((UnitTypes)it.id);
			if (it.at == UnitTypes::Terran_SCV) { // a building as the goal
				if (!ensure((UnitTypes)it.id, now, why) && count((UnitTypes)it.id, false) < count_type(it.id) + need) { e.status = why; } return kWait; }
			for (UnitTypes n : it.needs) if (!ensure(n, now, why)) { e.status = why; return kWait; }
			if (!ensure(it.at, now, why)) { e.status = why; return kWait; }
			if (it.addon != UnitTypes::None && count(it.addon, true) == 0) { ensure(it.addon, now, why); e.status = why.empty() ? std::string("adding ") + nice(it.addon) : why; return kWait; }
			if (ut->gas_cost > 0 && !gas_ok(now, why)) { e.status = why; return kWait; }
			int idle_producers = 0, made = 0;
			for (unit_t& p : mine()) { if (p.unit_type->id != it.at || !completed(&p) || (it.addon != UnitTypes::None && !has_addon(&p, it.addon)) || p.build_queue.size() >= 2 || busy_.count(uid(&p)) || fn().unit_is_building_addon(&p)) continue;
				++idle_producers; if (made >= need) break;
				if (minerals_ < ut->mineral_cost || gas_ < ut->gas_cost) { e.status = "needs money"; return kNeedMoney; }
				if (g_.supply_used(me_) + (int)ut->supply_required.integer_part() > g_.supply_available(me_)) { e.status = "needs supply"; return kWait; }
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
			for (unit_t& u : mine()) { if (u.unit_type->id != it.at || !completed(&u) || u.building.researching_type || u.building.upgrading_type || busy_.count(uid(&u))) continue;
				if (minerals_ < tt->mineral_cost || gas_ < tt->gas_cost) { e.status = "needs money"; return kNeedMoney; }
				order_select(&u); g_.research_as(me_, (TechTypes)it.id); busy_[uid(&u)] = now + 24; minerals_ -= tt->mineral_cost; gas_ -= tt->gas_cost; e.status = "researching"; return kProduced; }
			e.status = "waiting for a free " + nice(it.at); return kWait;
		}
		// upgrade, up to level e.count
		int level = g_.st().upgrade_levels[me_][(UpgradeTypes)it.id];
		if (level >= e.count) return kDone;
		for (unit_t& u : mine()) if (u.building.upgrading_type && (int)u.building.upgrading_type->id == it.id) { e.status = "upgrading"; return kWait; }
		for (UnitTypes n : it.needs) if (!ensure(n, now, why)) { e.status = why; return kWait; }
		if (level >= 1) for (UnitTypes n : it.needs_l2) if (!ensure(n, now, why)) { e.status = why; return kWait; }
		if (!ensure(it.at, now, why)) { e.status = why; return kWait; }
		const upgrade_type_t* gt = fn().get_upgrade_type((UpgradeTypes)it.id);
		int mc = gt->mineral_cost_base + gt->mineral_cost_factor * level, gc = gt->gas_cost_base + gt->gas_cost_factor * level;
		for (unit_t& u : mine()) { if (u.unit_type->id != it.at || !completed(&u) || u.building.researching_type || u.building.upgrading_type || busy_.count(uid(&u))) continue;
			if (minerals_ < mc || gas_ < gc) { e.status = "needs money"; return kNeedMoney; }
			order_select(&u); g_.upgrade_as(me_, (UpgradeTypes)it.id); busy_[uid(&u)] = now + 24; minerals_ -= mc; gas_ -= gc; e.status = "upgrading"; return kProduced; }
		e.status = "waiting for a free " + nice(it.at); return kWait;
	}
	int count_type(int id) { int n = 0; for (unit_t& u : mine()) if (same_type(&u, id) && !fn().unit_dying(&u)) ++n; return n; }

	// ---- placements by hand ----
	void do_placements(int now) {
		for (size_t i = 0; i < placements_.size();) {
			Placement& p = placements_[i]; const tech::Item* it = tech::find(tech::Kind::unit, (int)p.type); std::string why; bool ready = true;
			for (UnitTypes n : it->needs) if (!ensure(n, now, why)) { ready = false; break; }
			const unit_type_t* ut = type(p.type);
			if (!ready || minerals_ < ut->mineral_cost) { ++i; continue; }
			xy c{(int)p.tile.x * 32 + ut->placement_size.x / 2, (int)p.tile.y * 32 + ut->placement_size.y / 2};
			unit_t* w = builder(c);
			if (!w) { ++i; continue; }
			if (!fn().can_place_building(w, me_, ut, c, false, false)) { notes.push_back(nice(p.type) + ": that spot is not free any more"); placements_.erase(placements_.begin() + (long)i); continue; }
			order_select(w); g_.build_as(me_, Orders::PlaceBuilding, p.type, p.tile); plans_.push_back({p.type, p.tile, uid(w), now + 20 * 24, false}); minerals_ -= ut->mineral_cost;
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
		const unit_type_t* cc = type(UnitTypes::Terran_Command_Center); int w = cc->placement_size.x / 32, h = cc->placement_size.y / 32;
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
		for (auto& p : plans_) if (p.type == UnitTypes::Terran_Command_Center) { // on its way: build once the site is explored
			unit_t* w = by_id(p.worker); if (!w) { p.until = 0; return; }
			xy c{(int)p.tile.x * 32 + 64, (int)p.tile.y * 32 + 48}; size_t ti = (size_t)p.tile.y * g_.st().game->map_tile_width + p.tile.x;
			if (p.moving && (g_.st().tiles[ti].explored & (1 << me_)) == 0 && minerals_ >= 400) { order_select(w); g_.build_as(me_, Orders::PlaceBuilding, UnitTypes::Terran_Command_Center, p.tile); p.moving = false; p.until = now + 20 * 24; minerals_ -= 400; }
			(void)c; return; }
		for (unit_t& u : mine()) if (u.unit_type->id == UnitTypes::Terran_Command_Center && !fn().u_completed(&u)) { expand_ = false; return; } // it went up
		unit_t* base = main_base(); if (!base) return; xy best{-1, -1};
		for (xy s : sites_) { bool taken_site = false; for (int p = 0; p < 8 && !taken_site; ++p) for (unit_t& u : g_.st().player_units[p]) if (fn().ut_resource_depot(&u) && d2(u.sprite->position, s) < 400 * 400) { taken_site = true; break; }
			if (!taken_site && (best.x < 0 || d2(s, base->sprite->position) < d2(best, base->sprite->position))) best = s; }
		if (best.x < 0) { expand_ = false; return; }
		unit_t* w = builder(best); if (!w) return;
		const unit_type_t* cc = type(UnitTypes::Terran_Command_Center); xy_t<size_t> tile{(size_t)((best.x - cc->placement_size.x / 2) / 32), (size_t)((best.y - cc->placement_size.y / 2) / 32)};
		order_select(w); g_.order_as(me_, Orders::Move, best, nullptr); plans_.push_back({UnitTypes::Terran_Command_Center, tile, uid(w), now + 90 * 24, true});
	}
};

} // namespace fp
