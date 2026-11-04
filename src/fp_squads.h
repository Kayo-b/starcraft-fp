// The player's three squads (decision G7): Escort follows the hero; Alpha and Bravo take orders aimed with the crosshair
// (attack here, move here, hold, follow me, defend the base). Units made for a production entry join its squad (the
// director's callback); any other combat unit of the player joins Bravo, which starts on "defend the base". Orders go out
// as the player's ordinary commands, to every member in selections of up to 12, from the player's own game; the selection
// is put back afterwards. In a mission (mission_squad, raynor-squad) the hero's squad is Alpha: the units the map puts in
// "FP Squad", following the hero from the start and taking every order; nobody else joins on their own.
#pragma once
#include "fp_fps.h"
#include "fp_game.h"
#include "fp_mission.h"
#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace fp {

class Squads {
public:
	enum : int { kEscort = 0, kAlpha = 1, kBravo = 2, kSquads = 3 };
	enum Order : int { kFollow = 0, kAttack = 1, kMove = 2, kHold = 3, kDefend = 4 };
	static constexpr int kEvery = 12;
	static const char* name(int s) { static const char* n[kSquads] = {"Escort", "Alpha", "Bravo"}; return s >= 0 && s < kSquads ? n[s] : "?"; }
	static const char* order_name(int o) { static const char* n[5] = {"follow me", "attack", "move", "hold", "defend the base"}; return o >= 0 && o < 5 ? n[o] : "?"; }

	Squads(Game& g, Fps* f, int player = -1) : g_(g), f_(f), me_(player < 0 ? g.owner() : player) { orders_[kEscort] = {kFollow, {0, 0}, true}; orders_[kAlpha] = {kDefend, {0, 0}, true}; orders_[kBravo] = {kDefend, {0, 0}, true}; }

	// Whether the player's other combat units join Bravo on their own (the multiplayer game; off in a mission).
	void set_auto_join(bool on) { auto_join_ = on; }
	void join(unit_t* u, int squad) { if (u && squad >= 0 && squad < kSquads) { member_[uid(u)] = squad; fresh_.push_back(uid(u)); } }
	void order(int squad, Order o, xy at) { if (squad < 0 || squad >= kSquads) return; if (squad == kEscort) o = kFollow; orders_[squad] = {o, at, true}; }
	int squad_of(unit_t* u) const { auto it = member_.find(uid(u)); return it == member_.end() ? -1 : it->second; }
	Order order_of(int squad) const { return orders_[squad].kind; }
	xy target_of(int squad) const { return orders_[squad].at; } // where an attack or move order aims
	std::vector<unit_t*> members(int squad) { std::vector<unit_t*> r; for (auto& [id, s] : member_) if (s == squad) if (unit_t* u = by_id(id)) if (!g_.fn().unit_dying(u)) r.push_back(u); return r; }
	int size(int squad) { return (int)members(squad).size(); }

	// Once per simulation frame.
	void tick() {
		const int now = g_.frame(); if (now % kEvery) return;
		std::vector<unit_t*> sel = g_.selection_of(me_); issued_ = false;
		for (auto it = member_.begin(); it != member_.end();) { unit_t* u = by_id(it->first); // gone, or no soldier any more (a Drone became a building)
			if (!u || g_.fn().unit_dying(u) || u->owner != me_ || g_.fn().ut_worker(u) || g_.fn().ut_building(u)) it = member_.erase(it); else ++it; }
		if (auto_join_) for (unit_t& u : g_.st().player_units[me_]) if (combat(&u) && !member_.count(uid(&u))) join(&u, kBravo);
		unit_t* hero = f_ ? f_->hero(me_) : nullptr;
		for (int s = 0; s < kSquads; ++s) {
			Ord& o = orders_[s]; std::vector<unit_t*> all = members(s); if (all.empty()) { o.pending = false; continue; } // nobody to tell: newcomers get the standing order
			xy target = o.at; Orders kind = o.kind == kMove ? Orders::Move : o.kind == kHold ? Orders::HoldPosition : Orders::AttackMove;
			if (o.kind == kFollow) { if (!hero) continue; target = hero->sprite->position; }
			if (o.kind == kDefend) { unit_t* b = base(); if (!b) continue; target = b->sprite->position; }
			std::vector<unit_t*> to;
			if (o.pending) to = all; // a new order: everyone
			else { for (uint32_t id : fresh_) if (unit_t* u = by_id(id)) if (member_.count(id) && member_[id] == s) to.push_back(u); // new members get the standing order
				if ((o.kind == kFollow || o.kind == kDefend) && now % 48 == 0) // follow and defend: those that drifted, unless fighting
					for (unit_t* u : all) { int64_t dx = u->sprite->position.x - target.x, dy = u->sprite->position.y - target.y, far = o.kind == kFollow ? 192 : 320;
						if (dx * dx + dy * dy > far * far && u->order_type->id != Orders::AttackUnit && std::find(to.begin(), to.end(), u) == to.end()) to.push_back(u); } }
			for (size_t i = 0; i < to.size(); i += 12) {
				std::vector<unit_t*> group(to.begin() + (long)i, to.begin() + (long)std::min(to.size(), i + 12));
				g_.select_as(me_, group); issued_ = true;
				if (kind == Orders::HoldPosition) g_.hold_as(me_); else g_.order_as(me_, kind, target, nullptr);
			}
			o.pending = false;
		}
		fresh_.clear();
		if (issued_ && !sel.empty()) g_.select_as(me_, sel);
	}

private:
	struct Ord { Order kind; xy at; bool pending; };
	Game& g_; Fps* f_; int me_;
	std::map<uint32_t, int> member_; std::vector<uint32_t> fresh_;
	std::array<Ord, kSquads> orders_{};
	bool issued_ = false, auto_join_ = true;

	uint32_t uid(const unit_t* u) const { return u ? g_.fn().get_unit_id(const_cast<unit_t*>(u)).raw_value : 0; }
	unit_t* by_id(uint32_t id) { return g_.fn().get_unit(unit_id((uint16_t)id)); }
	unit_t* base() { unit_t* b = nullptr; for (unit_t& u : g_.st().player_units[me_]) if (g_.fn().ut_resource_depot(&u) && !g_.fn().unit_dying(&u) && (!b || uid(&u) < uid(b))) b = &u; return b; }
	bool combat(unit_t* u) {
		if (g_.fn().unit_dying(u) || !g_.fn().u_completed(u) || g_.fn().ut_worker(u) || g_.fn().ut_building(u) || g_.fn().ut_turret(u)) return false;
		if (f_ && u == f_->hero(me_)) return false;
		UnitTypes t = u->unit_type->id; if (t == UnitTypes::Spell_Scanner_Sweep || t == UnitTypes::Spell_Dark_Swarm || t == UnitTypes::Spell_Disruption_Web || t == UnitTypes::Terran_Nuclear_Missile) return false;
		// Zerg: what is still to hatch (a larva can become a Drone, and stays the same unit) and the Overlords (supply)
		if (t == UnitTypes::Zerg_Larva || t == UnitTypes::Zerg_Egg || t == UnitTypes::Zerg_Cocoon || t == UnitTypes::Zerg_Lurker_Egg || t == UnitTypes::Zerg_Overlord) return false;
		return true;
	}
public:
	bool is_combat(unit_t* u) { return combat(u); }
};

// A mission's squad (raynor-squad): the local player's combat units standing in the location "FP Squad" when the mission
// starts join Alpha, which follows the hero (and takes every order: follow, attack, move, hold); no other unit joins on its
// own. nullptr if the map has no "FP Squad" or nobody of the player's is in it.
inline std::unique_ptr<Squads> mission_squad(Game& g, Fps& f, const Mission& m) {
	int id = m.location_id("FP Squad"); if (!id || id > (int)g.st().locations.size()) return nullptr;
	auto sq = std::make_unique<Squads>(g, &f); sq->set_auto_join(false); sq->order(Squads::kAlpha, Squads::kFollow, {0, 0}); int n = 0;
	for (unit_t* u : g.fn().find_units(g.st().locations[id - 1].area)) if (u->owner == g.owner() && sq->is_combat(u)) { sq->join(u, Squads::kAlpha); ++n; }
	return n ? std::move(sq) : nullptr;
}

} // namespace fp
