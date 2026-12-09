// Enemy behaviour in missions (there is no AI): computer players' armed ground units keep a post and, while their player
// is not allied with the hero's (Set Alliance Status can change that), notice the hero (sight,
// unless it is on higher ground; its shots within 384 px; being hit by it), spread the alarm to their player's units within
// 320 px, attack-move to where the hero was last seen, and after 10 s without contact walk back to their posts (patrols
// resume). Directives (through Support): `fp: hunt LOCATION` (always chase the hero), `fp: hold LOCATION` (never leave the
// post). A cloaked hero that no detector of theirs sees is neither seen nor heard (its shots are silent), but a unit it hits
// still notices, and the alarm spreads to where the hero was. Runs in the simulation step after Support::tick, from
// simulation state only; its state is in the state hash.
#pragma once
#include "fp_fps.h"
#include "fp_mission.h"
#include "fp_support.h"
#include <cctype>
#include <map>
#include <string>
#include <vector>

namespace fp {

class Behavior {
public:
	enum State : uint8_t { kCalm = 0, kAlert = 1, kReturning = 2 };
	static constexpr int kEvery = 6, kHearPx = 384, kAlarmPx = 320, kForgetFrames = 10 * 24, kDetectedFrames = 3 * 24, kReorder = 24;

	Behavior(Game& g, Fps& f, Mission& m, Support* s) : g_(g), f_(f), m_(m), s_(s) {
		if (s_) s_->extra = [this](int slot, const std::vector<std::string>& w) { return directive(slot, w); };
		m_.behavior_hash = [this] { return hash(); };
	}
	~Behavior() { if (s_) s_->extra = nullptr; m_.behavior_hash = nullptr; }
	Behavior(const Behavior&) = delete; Behavior& operator=(const Behavior&) = delete;

	// Players controlled by CampaignAi (fp_aiscript.h) are skipped here so stealth behaviour does not fight script squads.
	std::function<bool(int)> ignore_player;
	// The HUD's indicator: an enemy has seen, heard or been hit by the hero in the last 3 s.
	bool detected() const { return g_.frame() - last_sensed_ <= kDetectedFrames; }
	// Tests.
	int state(const unit_t* u) const { auto it = units_.find(id(u)); return it == units_.end() ? -1 : it->second.state; }
	xy post(const unit_t* u) const { auto it = units_.find(id(u)); return it == units_.end() ? xy{-1, -1} : it->second.post; }
	bool hunting(const unit_t* u) const { auto it = units_.find(id(u)); return it != units_.end() && it->second.hunt; }

	// Once per simulation frame, after Support::tick().
	void tick() {
		const int now = g_.frame();
		unit_t* hero = f_.player(); bool shot = false;
		if (hero) { int cd = hero->ground_weapon_cooldown; if (cd > prev_cd_ && cd > 2) shot = true; prev_cd_ = cd; } // a shot sets the cooldown (direct and order mode)
		if (shot) pending_shot_ = true;
		if (now % kEvery) return;
		adopt(now);
		if (!hero || g_.fn().unit_dying(hero)) { pending_shot_ = false; return; }
		const xy hp = hero->sprite->position; const int hh = g_.fn().get_ground_height_at(hp), me = hero->owner;
		std::vector<uint32_t> raised;
		for (auto& [uid, u] : units_) {
			unit_t* e = g_.fn().get_unit(unit_id((uint16_t)uid)); if (!e || !g_.hostile(e->owner, me)) continue; // an ally of the hero's player (alliances change) senses nothing
			int64_t d2 = dist2(e->sprite->position, hp); bool sensed = false;
			const bool unseen = g_.fn().unit_is_undetected(hero, e->owner); // cloaked, and no detector of theirs sees it: neither seen nor heard
			int sight = g_.fn().unit_sight_range(e); if (!unseen && d2 <= (int64_t)sight * sight && hh <= g_.fn().get_ground_height_at(e->sprite->position)) sensed = true;
			if (!unseen && pending_shot_ && d2 <= (int64_t)kHearPx * kHearPx) sensed = true;
			int life = (int)e->hp.raw_value + (int)e->shield_points.raw_value; if (life < u.life && e->last_attacking_player == me) sensed = true; u.life = life;
			if (!sensed) continue;
			last_sensed_ = now; contact_[e->owner] = now; known_[e->owner] = hp;
			if (u.state != kAlert) { u.state = kAlert; raised.push_back(uid); }
		}
		pending_shot_ = false;
		// the alarm spreads: each newly alerted unit alerts its player's units within kAlarmPx, and they theirs
		for (size_t i = 0; i < raised.size(); ++i) {
			unit_t* a = g_.fn().get_unit(unit_id((uint16_t)raised[i])); if (!a) continue;
			for (auto& [uid, u] : units_) { if (u.state == kAlert) continue; unit_t* e = g_.fn().get_unit(unit_id((uint16_t)uid));
				if (!e || e->owner != a->owner || dist2(e->sprite->position, a->sprite->position) > (int64_t)kAlarmPx * kAlarmPx) continue;
				u.state = kAlert; raised.push_back(uid); if (contact_[e->owner] < now) { contact_[e->owner] = now; known_[e->owner] = known_[a->owner]; } }
		}
		// orders
		for (auto& [uid, u] : units_) {
			unit_t* e = g_.fn().get_unit(unit_id((uint16_t)uid)); if (!e) continue;
			if (!g_.hostile(e->owner, me) && u.state == kCalm && !u.hunt) continue; // allied with the hero's player: left alone
			if (u.hunt && !g_.hostile(e->owner, me)) { u.hunt = false; u.state = kReturning; order(e, Orders::Move, u.post); u.last_order = now; continue; } // allied since: the hunt is off
			if (u.hold) { if (e->order_type->id != Orders::HoldPosition && e->order_type->id != Orders::AttackUnit) order(e, Orders::HoldPosition, e->sprite->position); continue; }
			if (u.hunt) { u.state = kAlert; // hunters follow the hero while they can see it (a cloaked one: where they last did)
				if (now - u.last_order >= kReorder && e->order_type->id != Orders::AttackUnit && !g_.fn().unit_is_undetected(hero, e->owner)) { order(e, Orders::AttackMove, hp); u.last_order = now; } continue; }
			if (u.state == kAlert) {
				if (now - contact_[e->owner] > kForgetFrames) { u.state = kReturning; order(e, Orders::Move, u.post); u.last_order = now; continue; }
				if (now - u.last_order >= kReorder && e->order_type->id != Orders::AttackUnit) { order(e, Orders::AttackMove, known_[e->owner]); u.last_order = now; }
			} else if (u.state == kReturning) {
				if (dist2(e->sprite->position, u.post) <= 24 * 24) { u.state = kCalm; if (u.patrol) order(e, Orders::Patrol, u.patrol_to); else order(e, Orders::Stop, u.post); }
				else if (now - u.last_order >= 4 * kReorder && e->order_type->id != Orders::Move) { order(e, Orders::Move, u.post); u.last_order = now; }
			}
		}
	}

	// `hunt LOCATION` / `hold LOCATION` for player `slot`'s units in the location. -1: not a behaviour directive;
	// 0: done; 1: bad (unknown location).
	int directive(int slot, const std::vector<std::string>& w) {
		if (w.empty() || (w[0] != "hunt" && w[0] != "hold")) return -1;
		std::string name; for (size_t k = 1; k < w.size(); ++k) name += (k > 1 ? " " : "") + w[k];
		int loc = 0; for (int i = 1; i <= 255; ++i) { std::string n = m_.location_name(i); if (n.empty()) continue; std::string l; for (char c : n) l += (char)std::tolower((unsigned char)c); if (l == name) { loc = i; break; } }
		if (!loc || loc > (int)g_.st().locations.size()) return 1;
		adopt(g_.frame());
		const auto& area = g_.st().locations[loc - 1].area;
		for (auto& [uid, u] : units_) { unit_t* e = g_.fn().get_unit(unit_id((uint16_t)uid)); if (!e || e->owner != slot) continue;
			xy p = e->sprite->position; if (p.x < area.from.x || p.y < area.from.y || p.x > area.to.x || p.y > area.to.y) continue;
			if (w[0] == "hunt") { u.hunt = true; u.hold = false; u.last_order = -1000; } else { u.hold = true; u.hunt = false; u.post = p; } }
		return 0;
	}

private:
	struct U { xy post; uint8_t state = kCalm; bool hold = false, hunt = false, patrol = false; xy patrol_to{}; int last_order = -1000, life = 0; };
	Game& g_; Fps& f_; Mission& m_; Support* s_;
	std::map<uint32_t, U> units_; // by unit id: the same order in every run
	std::array<int, 12> contact_{}; std::array<xy, 12> known_{};
	int last_sensed_ = -100000, prev_cd_ = 0; bool pending_shot_ = false;

	uint32_t id(const unit_t* u) const { return u ? g_.fn().get_unit_id(const_cast<unit_t*>(u)).raw_value : 0; }
	static int64_t dist2(xy a, xy b) { int64_t dx = a.x - b.x, dy = a.y - b.y; return dx * dx + dy * dy; }
	void order(unit_t* u, Orders o, xy to) { g_.fn().set_unit_order(u, g_.fn().get_order_type(o), to); }
	bool eligible(unit_t* u) {
		if (g_.fn().unit_dying(u) || g_.fn().ut_turret(u) || g_.fn().ut_building(u) || g_.fn().ut_worker(u) || g_.fn().u_flying(u) || !u->sprite) return false;
		const unit_type_t* t = u->unit_type; bool armed = t->ground_weapon.operator->() != nullptr || (u->subunit && u->subunit->unit_type->ground_weapon.operator->() != nullptr);
		return armed;
	}
	// New units of computer players get a post; dead ones are dropped.
	void adopt(int now) {
		for (auto it = units_.begin(); it != units_.end();) { unit_t* e = g_.fn().get_unit(unit_id((uint16_t)it->first)); if (!e || g_.fn().unit_dying(e) || (ignore_player && ignore_player(e->owner))) it = units_.erase(it); else ++it; }
		for (int p = 0; p < 8; ++p) {
			if (g_.st().players[p].controller != player_t::controller_computer_game || (ignore_player && ignore_player(p))) continue;
			for (unit_t& u : g_.st().player_units[p]) {
				if (!eligible(&u)) continue; uint32_t i = id(&u); if (units_.count(i)) continue;
				U n; n.post = u.sprite->position; n.life = (int)u.hp.raw_value + (int)u.shield_points.raw_value;
				if (u.order_type->id == Orders::Patrol) { n.patrol = true; n.patrol_to = u.order_target.pos; }
				(void)now; units_[i] = n;
			}
		}
	}
	uint32_t hash() const {
		uint32_t v = 2166136261u; auto add = [&](uint32_t x) { v ^= x; v *= 16777619u; };
		for (auto& [i, u] : units_) { add(i); add(u.state); add(u.hold); add(u.hunt); add(u.patrol); add(u.post.x); add(u.post.y); add(u.last_order); add(u.life); }
		for (int p = 0; p < 12; ++p) { add(contact_[p]); add(known_[p].x); add(known_[p].y); }
		add(last_sensed_); add(prev_cd_); add(pending_shot_);
		return v;
	}
};

} // namespace fp
