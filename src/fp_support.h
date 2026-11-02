// Support for a mission's hero (decision S3): `fp:` directives in trigger comments, support calls as charges with a
// cooldown each (Comsat scan, supply drop, Wraith airstrike), and the hero's kit.
//
// Directives come from Mission::on_comment, in the simulation step, for the player whose trigger ran the comment:
//   grant CALL [N] | cooldown CALL SECONDS | fire_rate PERCENT | range PERCENT | damage PERCENT | heal
// (CALL: scan, drop, airstrike; separated by ';' or line breaks). Unknown ones are reported once and skipped.
// A call is a command (Fps's channel); applied in the step it checks the charges, the cooldown and the hero again and
// creates the units. The calls in progress advance in tick(), once per frame after Fps::tick(), on frame counts and
// positions only, so every run and both games of a match agree. Support units are the player's own (OpenBW does the
// fighting), invincible, and removed when they leave, which counts as no death (Mission::forget).
// The units come from the caller's race (zerg-protoss-start): Terran a Comsat scan, a Dropship, Wraiths; Protoss an
// Observer, a Shuttle, Scouts; Zerg an Overlord, an Overlord, Mutalisks. An Observer or Overlord "scan" is a detector that
// stays over the point kEyeSeconds and is then removed. The calls and their directives (scan, drop, airstrike) are the same.
#pragma once
#include "fp_fps.h"
#include "fp_mission.h"
#include <array>
#include <cctype>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace fp {

class Support {
public:
	enum Call : int { kScan = 0, kDrop = 1, kAirstrike = 2, kCalls = 3 };
	static constexpr int kFrames = 24;                          // frames per second of game time (fastest speed)
	static constexpr int kDefaultCooldown[kCalls] = {10, 20, 30}; // seconds
	static constexpr int kStrikeRadius = 320;                   // px around the point the airstrike's Wraiths fight in
	static const char* name(int c) { static const char* n[kCalls] = {"scan", "drop", "airstrike"}; return c >= 0 && c < kCalls ? n[c] : "?"; }
	static constexpr int kEyeSeconds = 15;
	// What each call brings for a race (race_t: 0 Zerg, 1 Terran, 2 Protoss; others as Terran), and its title.
	struct RaceKit { UnitTypes eye, carrier, striker; const char* titles[kCalls]; };
	static const RaceKit& kit(int race) {
		static const RaceKit k[3] = {
			{UnitTypes::Zerg_Overlord, UnitTypes::Zerg_Overlord, UnitTypes::Zerg_Mutalisk, {"Overlord", "Overlord drop", "Mutalisk strike"}},
			{UnitTypes::Spell_Scanner_Sweep, UnitTypes::Terran_Dropship, UnitTypes::Terran_Wraith, {"Scan", "Supply drop", "Airstrike"}},
			{UnitTypes::Protoss_Observer, UnitTypes::Protoss_Shuttle, UnitTypes::Protoss_Scout, {"Observer", "Shuttle drop", "Scout strike"}}};
		return k[race == 0 || race == 2 ? race : 1];
	}
	static const char* title(int c, int race = 1) { return c >= 0 && c < kCalls ? kit(race).titles[c] : "?"; }
	int race(int slot) const { return slot >= 0 && slot < 8 ? (int)g_.st().players[slot].race : 1; }
	const char* title_of(int c) const { return title(c, race(g_.owner())); } // the local player's

	Support(Game& g, Fps& f, Mission* m) : g_(g), f_(f), m_(m) {
		for (auto& s : cooldown_) for (int c = 0; c < kCalls; ++c) s[c] = kDefaultCooldown[c];
		f_.on_support = [this](int slot, data_loading::data_reader_le& r) { apply(slot, r); };
		f_.support_hash = [this] { return hash(); };
		if (m_) m_->on_comment = [this](int slot, const std::string& t) { directive(slot, t); };
	}
	~Support() { f_.on_support = nullptr; f_.support_hash = nullptr; if (m_) m_->on_comment = nullptr; }
	Support(const Support&) = delete; Support& operator=(const Support&) = delete;

	// ---- directives (simulation side) ----
	void directive(int slot, const std::string& text) {
		size_t i = 0; while (i < text.size() && std::isspace((unsigned char)text[i])) ++i;
		if (text.size() < i + 3 || std::tolower((unsigned char)text[i]) != 'f' || std::tolower((unsigned char)text[i + 1]) != 'p' || text[i + 2] != ':') return; // a plain comment
		std::string rest = text.substr(i + 3), one;
		for (size_t k = 0; k <= rest.size(); ++k) {
			if (k == rest.size() || rest[k] == ';' || rest[k] == '\n' || rest[k] == '\r') { run(slot, one); one.clear(); }
			else one += rest[k];
		}
	}
	const std::vector<std::string>& reported() const { return reported_; }
	// Directives of other modules (fp_behavior.h): the player and the lower-case words; -1 not theirs, 0 done, 1 bad location.
	std::function<int(int, const std::vector<std::string>&)> extra;

	// ---- state (HUD, tests) ----
	int charges(int slot, int c) const { return slot >= 0 && slot < 8 && c >= 0 && c < kCalls ? charges_[slot][c] : 0; }
	int cooldown(int slot, int c) const { return cooldown_[slot][c]; }
	int seconds_left(int slot, int c) const { int f = ready_[slot][c] - g_.frame(); return f > 0 ? (f + kFrames - 1) / kFrames : 0; }
	// The unit each call of player `slot` brings (the menu's icons): the eye, the carrier, the striker.
	UnitTypes unit_of(int slot, int c) const { const RaceKit& k = kit(race(slot)); return c == kScan ? k.eye : c == kDrop ? k.carrier : k.striker; }
	bool any(int slot) const { for (int c = 0; c < kCalls; ++c) if (granted_[slot][c]) return true; return false; }
	int in_progress() const { return (int)active_.size(); }
	// The units of the calls in progress (tests).
	std::vector<unit_t*> units(int kind) { std::vector<unit_t*> r; for (auto& a : active_) if (a.kind == kind) for (auto id : a.units) if (unit_t* u = g_.fn().get_unit(unit_id((uint16_t)id))) r.push_back(u); return r; }

	// ---- the local player's calls ----
	// Send call `c` at map point (x, y) (the crosshair's floor point). Returns "" when sent, or why not (what the HUD says).
	std::string call(int c, double x, double y, bool on_floor = true) {
		int s = g_.owner();
		if (c < 0 || c >= kCalls) return "No such support";
		if (!f_.alive()) return "Your hero is dead";
		if (charges_[s][c] <= 0) return std::string("No ") + title_of(c) + "s left";
		if (seconds_left(s, c) > 0) return std::string(title_of(c)) + " ready in " + std::to_string(seconds_left(s, c)) + " s";
		if (!on_floor || x < 0 || y < 0 || x >= g_.st().game->map_width || y >= g_.st().game->map_height) return "Aim at the floor to call support";
		ActionWriter m; m.u8(Game::kChanFps).u8(Fps::kMsgSupportCall).u8(c).u16((int)x).u16((int)y); g_.custom(m);
		return "";
	}

	// Once per simulation frame, after Fps::tick().
	void tick() {
		const int now = g_.frame();
		for (size_t i = 0; i < active_.size();) {
			Active& a = active_[i]; bool done = false;
			if (a.kind == kDrop) done = tick_drop(a, now); else if (a.kind == kAirstrike) done = tick_strike(a, now); else done = tick_eye(a, now);
			if (done) active_.erase(active_.begin() + (long)i); else ++i;
		}
	}

private:
	struct Active { int kind, slot, x, y, ex, ey, start, phase, phase_start; std::vector<uint32_t> units; };
	Game& g_; Fps& f_; Mission* m_;
	std::array<std::array<int, kCalls>, 8> charges_{}, cooldown_{}, ready_{};
	std::array<std::array<bool, kCalls>, 8> granted_{};
	std::vector<Active> active_;
	std::vector<std::string> reported_; std::set<std::string> reported_set_;

	static int call_of(const std::string& n) { for (int c = 0; c < kCalls; ++c) if (n == name(c)) return c; return -1; }
	void report(const std::string& d, const char* why) { std::string r = "fp: " + d + " (" + why + ")"; if (reported_set_.insert(r).second) reported_.push_back(r); }
	void run(int slot, const std::string& d0) {
		std::istringstream in(d0); std::vector<std::string> w; std::string t; while (in >> t) { for (auto& ch : t) ch = (char)std::tolower((unsigned char)ch); w.push_back(t); }
		if (w.empty() || slot < 0 || slot >= 8) return;
		std::string d; for (size_t k = 0; k < w.size(); ++k) d += (k ? " " : "") + w[k];
		auto num = [&](size_t k, int& v) { if (k >= w.size()) return false; char* e = nullptr; long x = std::strtol(w[k].c_str(), &e, 10); if (!e || *e) return false; v = (int)x; return true; };
		int v = 0;
		if (w[0] == "grant" && w.size() >= 2 && w.size() <= 3) { int c = call_of(w[1]), n = 1; if (c < 0 || (w.size() == 3 && !num(2, n))) return report(d, "bad arguments");
			charges_[slot][c] = std::max(0, std::min(99, charges_[slot][c] + n)); granted_[slot][c] = true; }
		else if (w[0] == "cooldown" && w.size() == 3) { int c = call_of(w[1]); if (c < 0 || !num(2, v)) return report(d, "bad arguments"); cooldown_[slot][c] = std::max(0, std::min(600, v)); }
		else if ((w[0] == "fire_rate" || w[0] == "range" || w[0] == "damage") && w.size() == 2) { if (!num(1, v)) return report(d, "bad arguments");
			if (slot != g_.owner()) return; // the kit is the hero's, and only the local player has one
			f_.set_kit(w[0] == "fire_rate" ? v : 0, w[0] == "range" ? v : 0, w[0] == "damage" ? v : 0); }
		else if (w[0] == "heal" && w.size() == 1) f_.heal(slot);
		else { int r = extra ? extra(slot, w) : -1; if (r < 0) report(d, "unknown directive"); else if (r > 0) report(d, "unknown location"); }
	}

	// ---- applying a call (both games, in the step) ----
	void apply(int slot, data_loading::data_reader_le& r) {
		int c = r.get<uint8_t>(), x = r.get<uint16_t>(), y = r.get<uint16_t>();
		if (slot < 0 || slot >= 8 || c < 0 || c >= kCalls) return;
		unit_t* hero = f_.hero(slot);
		if (!hero || g_.fn().unit_dying(hero) || charges_[slot][c] <= 0 || g_.frame() < ready_[slot][c]) return;
		--charges_[slot][c]; ready_[slot][c] = g_.frame() + cooldown_[slot][c] * kFrames;
		xy at{x, y}; const RaceKit& k = kit(race(slot));
		if (c == kScan && k.eye == UnitTypes::Spell_Scanner_Sweep) {
			const unit_type_t* st = g_.fn().get_unit_type(UnitTypes::Spell_Scanner_Sweep);
			if (unit_t* u = g_.fn().create_unit(st, g_.fn().restrict_move_target_to_valid_bounds(st, at), slot)) { g_.fn().finish_building_unit(u); g_.fn().complete_unit(u); }
			return;
		}
		if (c == kScan) { // an Observer or Overlord over the point: a detector, for kEyeSeconds
			unit_t* u = g_.spawn(k.eye, at, slot); if (!u) return;
			g_.fn().u_set_status_flag(u, unit_t::status_flag_invincible, true);
			active_.push_back({c, slot, x, y, x, y, g_.frame(), 0, g_.frame(), {g_.fn().get_unit_id(u).raw_value}});
			return;
		}
		// from beyond the target, seen from the hero
		int64_t dx = x - hero->sprite->position.x, dy = y - hero->sprite->position.y, len = (int64_t)std::sqrt((double)(dx * dx + dy * dy));
		if (len < 16) { dx = 0; dy = -1; len = 1; }
		int far = c == kDrop ? 480 : 640, mw = (int)g_.st().game->map_width, mh = (int)g_.st().game->map_height;
		int ex = std::max(64, std::min(mw - 64, x + (int)(dx * far / len))), ey = std::max(64, std::min(mh - 64, y + (int)(dy * far / len)));
		Active a{c, slot, x, y, ex, ey, g_.frame(), 0, g_.frame(), {}};
		int n = c == kDrop ? 1 : 3; UnitTypes type = c == kDrop ? k.carrier : k.striker;
		for (int i = 0; i < n; ++i) {
			int side = (i - (n - 1) / 2) * 28; xy p{std::max(32, std::min(mw - 32, ex + (int)(-dy * side / len))), std::max(32, std::min(mh - 32, ey + (int)(dx * side / len)))};
			unit_t* u = g_.spawn(type, p, slot); if (!u) continue;
			g_.fn().u_set_status_flag(u, unit_t::status_flag_invincible, true);
			order(u, c == kDrop ? Orders::Move : Orders::AttackMove, at);
			a.units.push_back(g_.fn().get_unit_id(u).raw_value);
		}
		if (!a.units.empty()) active_.push_back(std::move(a));
	}
	void order(unit_t* u, Orders o, xy to) { g_.fn().set_unit_order(u, g_.fn().get_order_type(o), to); }
	static int64_t dist2(xy a, xy b) { int64_t dx = a.x - b.x, dy = a.y - b.y; return dx * dx + dy * dy; }
	void leave(Active& a, int now) { a.phase = 2; a.phase_start = now; for (auto id : a.units) if (unit_t* u = g_.fn().get_unit(unit_id((uint16_t)id))) order(u, Orders::Move, xy{a.ex, a.ey}); }
	bool gone(Active& a, int now, int timeout) { // removed on reaching the entry point (or after timeout frames)
		bool all = true;
		for (auto& id : a.units) { unit_t* u = g_.fn().get_unit(unit_id((uint16_t)id)); if (!u || g_.fn().unit_dying(u)) { id = 0; continue; }
			if (dist2(u->sprite->position, xy{a.ex, a.ey}) <= 24 * 24 || now - a.phase_start >= timeout) { if (m_) m_->forget(u); g_.fn().hide_unit(u); g_.fn().kill_unit(u); id = 0; }
			else all = false; }
		a.units.erase(std::remove(a.units.begin(), a.units.end(), 0u), a.units.end());
		return all;
	}
	bool tick_eye(Active& a, int now) { return now - a.start >= kEyeSeconds * kFrames && gone(a, now, 0); }
	bool tick_drop(Active& a, int now) {
		if (a.phase == 0) {
			unit_t* d = a.units.empty() ? nullptr : g_.fn().get_unit(unit_id((uint16_t)a.units[0]));
			if (!d || dist2(d->sprite->position, xy{a.x, a.y}) <= 16 * 16 || now - a.start >= 10 * kFrames) { // arrived: heal the player's ground units at the point
				for (unit_t& u : g_.st().player_units[a.slot]) if (!g_.fn().u_flying(&u) && !g_.fn().ut_building(&u) && !g_.fn().unit_dying(&u) && dist2(u.sprite->position, xy{a.x, a.y}) <= 128 * 128) {
					g_.fn().set_unit_hp(&u, u.unit_type->hitpoints); if (u.unit_type->has_shield) g_.fn().set_unit_shield_points(&u, fp8::integer(u.unit_type->shield_points)); }
				leave(a, now);
			}
			return false;
		}
		return gone(a, now, 12 * kFrames);
	}
	// The nearest enemy of the caller within kStrikeRadius of the point (nullptr: none), for `from`.
	unit_t* enemy_near(const Active& a, xy from) {
		unit_t* best = nullptr; int64_t bd = 0;
		for (int p = 0; p < 8; ++p) { if (p == a.slot || g_.st().alliances[a.slot][p] != 0) continue;
			for (unit_t& u : g_.st().player_units[p]) { if (!u.sprite || g_.fn().unit_dying(&u) || g_.fn().ut_turret(&u) || g_.fn().us_hidden(&u) || g_.fn().u_invincible(&u) || g_.fn().unit_is_undetected(&u, a.slot) // what the Wraiths can attack: not loaded, hidden or undetected
					|| dist2(u.sprite->position, xy{a.x, a.y}) > (int64_t)kStrikeRadius * kStrikeRadius) continue;
				int64_t d = dist2(u.sprite->position, from); if (!best || d < bd) { best = &u; bd = d; } } }
		return best;
	}
	bool tick_strike(Active& a, int now) {
		if (a.phase == 0) { // inbound
			for (auto id : a.units) if (unit_t* u = g_.fn().get_unit(unit_id((uint16_t)id))) if (dist2(u->sprite->position, xy{a.x, a.y}) <= 96 * 96) { a.phase = 1; a.phase_start = now; break; }
			if (a.phase == 0 && now - a.start >= 12 * kFrames) { a.phase = 1; a.phase_start = now; }
			return false;
		}
		if (a.phase == 1) { // the strike: fight at the point, attack-moving back to it when idle
			if (now - a.phase_start >= 10 * kFrames || (now - a.phase_start >= 2 * kFrames && !enemy_near(a, xy{a.x, a.y}))) { leave(a, now); return false; }
			if ((now - a.phase_start) % 12 == 0) for (auto id : a.units) if (unit_t* u = g_.fn().get_unit(unit_id((uint16_t)id))) { // idle: the nearest enemy at the point, else back to it
				Orders o = u->order_type->id; if (o != Orders::Guard && o != Orders::PlayerGuard && o != Orders::Nothing && o != Orders::Stop) continue; // busy fighting or flying in
				if (unit_t* e = enemy_near(a, u->sprite->position)) g_.fn().set_unit_order(u, g_.fn().get_order_type(Orders::AttackUnit), e); else order(u, Orders::AttackMove, xy{a.x, a.y}); }
			return false;
		}
		return gone(a, now, 15 * kFrames);
	}

	uint32_t hash() const {
		uint32_t v = 2166136261u; auto add = [&](uint32_t x) { v ^= x; v *= 16777619u; };
		for (int s = 0; s < 8; ++s) for (int c = 0; c < kCalls; ++c) { add(charges_[s][c]); add(cooldown_[s][c]); add(ready_[s][c]); add(granted_[s][c]); }
		for (auto& a : active_) { add(a.kind); add(a.slot); add(a.phase); add(a.phase_start); for (auto id : a.units) add(id); }
		return v;
	}
};

} // namespace fp
