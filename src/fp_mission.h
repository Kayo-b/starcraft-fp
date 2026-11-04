// Mission games: a Use Map Settings map's StarCraft triggers, run by our own engine (OpenBW runs the melee subset only,
// for human players only, and stops with an error on anything else).
//
// After Game::open_mission, a Mission takes the map's triggers over: OpenBW's per-player lists are emptied, so its
// process_triggers() finds nothing, and this engine runs right after each frame, where OpenBW's loop would (Game's
// after-frame hook). Every player in the game runs its triggers, computer players included. The loop, the 31-frame period,
// waits and preserve follow OpenBW's reimplementation of 1.16.1. Conditions and actions follow the public scenario format
// documentation; the parity maps (fp_trigtest, tools/parity_maps, docs/PARITY.md) check them against the real game.
// Behaviour notes where this differs from OpenBW's own trigger code:
//   - Command/Bring of a unit type count the counted player's units (OpenBW reads the triggering player's).
//   - Elapsed Time and the countdown timer count game seconds of 15 frames (OpenBW compares Elapsed Time with frames).
//   - Set Resources "subtract" subtracts (OpenBW tests "add" twice).
//   - Remove Unit at Location honours its count (0 = all).
// Death and kill counts per player and unit type are kept here (OpenBW keeps none): a unit that died since the last
// frame is a death for its owner and a kill for the player who last attacked it; units removed by a trigger are neither.
#pragma once
#include "fp_chk.h"
#include "fp_game.h"
#include <algorithm>
#include <array>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace fp {
using namespace bwgame;

class Mission {
public:
	enum class End { none, victory, defeat, draw };
	struct Message { std::string text; int frame; };
	static constexpr int kSecond = 15; // frames per game second (StarCraft's "normal" speed)

	// The scenario the game was opened with (for location names and strings, which OpenBW does not keep).
	Mission(Game& g, const chk::Scenario& sc) : g_(g) {
		read_strings(sc);
		state& st = g_.st();
		for (auto& l : st.running_triggers) l.clear(); // OpenBW's loop runs nothing from now on
		for (const auto& t : st.game->triggers) for (int i = 0; i < 8; ++i) {
			if (!in_game(i)) continue;
			int f = st.players[i].force;
			if (!t.enabled[i] && !(f >= 1 && f <= 4 && t.enabled.at(17 + f)) && !t.enabled[17]) continue;
			running_[i].push_back({&t, (int)t.execution_flags, 0, {}});
		}
		for (int i = 0; i < 12; ++i) { wait_ms_[i] = -1; waiting_[i] = false; }
		report_unsupported();
		snapshot_alive();
		g_.set_after_frame([this] { after_frame(); });
		g_.set_hash_mission([this] { return hash(); });
	}
	~Mission() { g_.set_after_frame(nullptr); g_.set_hash_mission(nullptr); }
	Mission(const Mission&) = delete; Mission& operator=(const Mission&) = delete;

	// ---- what the HUD and the tests read ----
	End end() const { return end_; }
	const std::vector<Message>& messages() const { return messages_; } // shown to the local player, oldest first
	const std::string& objectives() const { return objectives_; }
	int objectives_frame() const { return objectives_frame_; }
	int countdown() const { return countdown_; }         // seconds; < 0: not set
	bool countdown_paused() const { return timer_paused_; }
	bool switch_set(int i) const { return i >= 0 && i < 256 && switches_[i]; }
	int deaths(int player, int type) const { return deaths_.at(player).at(type); }
	int kills(int player, int type) const { return kills_.at(player).at(type); }
	const std::vector<std::string>& unsupported() const { return unsupported_; }
	struct Ping { int x, y, frame; };
	const std::vector<Ping>& pings() const { return pings_; } // Minimap Ping: the location's centre, when
	std::string location_name(int id) const { return id >= 1 && id <= (int)loc_names_.size() ? loc_names_[id - 1] : std::string(); }
	int location_id(const std::string& name) const { for (size_t i = 0; i < loc_names_.size(); ++i) if (loc_names_[i] == name) return (int)i + 1; return 0; }
	std::string string(int id) const { return id >= 1 && id <= (int)strings_.size() ? strings_[id - 1] : std::string(); }
	// The enemy behaviour's state (fp_behavior.h), hashed with the mission's.
	std::function<uint32_t()> behavior_hash;
	// A unit about to be removed by the first-person layer (support units leaving): its going is no death (as Remove Unit).
	void forget(unit_t* u) { removed_.insert(fn().get_unit_id(u).raw_value); }
	// Comment actions as they run (change 3's fp: directives): the player whose trigger ran it, and the text.
	std::function<void(int, const std::string&)> on_comment;
	// StarCraft's text with its control bytes (colours, alignment: 0x01-0x1F except line breaks) removed.
	static std::string plain(const std::string& s) { std::string r; for (char c : s) { unsigned char u = (unsigned char)c; if (u == '\n' || u >= 0x20) r += c; else if (u == '\r') continue; } return r; }

private:
	struct Running { const trigger* t; int flags; int index; std::array<uint8_t, 64> action_flags; };
	Game& g_;
	std::array<std::vector<Running>, 8> running_;
	int timer_ = 0; std::array<int, 12> wait_ms_{}; std::array<bool, 12> waiting_{};
	std::array<bool, 256> switches_{};
	std::array<std::array<int, 228>, 12> deaths_{}, kills_{};
	std::array<std::array<int, 8>, 12> score_add_{}; // Set Score's adjustments, per player and score type (score())
	int countdown_ = -1; bool timer_paused_ = false;
	End end_ = End::none;
	std::vector<Message> messages_; std::string objectives_; int objectives_frame_ = -1;
	std::vector<std::string> unsupported_, strings_, loc_names_;
	std::vector<Ping> pings_;
	struct Alive { int type, owner; };
	std::unordered_map<uint32_t, Alive> alive_;
	std::set<uint32_t> removed_;

	state& st() { return g_.st(); }
	state_functions& fn() { return g_.fn(); }
	bool in_game(int i) { int c = st().players[i].controller; return (c == player_t::controller_occupied || c == player_t::controller_computer_game) && st().players[i].victory_state == 0; }

	void read_strings(const chk::Scenario& sc0) {
		chk::Scenario sc = sc0;
		if (auto* s = sc.find("STR ")) { const auto& d = *s; if (d.size() >= 2) { size_t n = d[0] | d[1] << 8;
			for (size_t i = 0; i < n && 2 + 2 * i + 1 < d.size(); ++i) { size_t o = d[2 + 2 * i] | d[3 + 2 * i] << 8; std::string v; while (o < d.size() && d[o]) v += (char)d[o++]; strings_.push_back(v); } } }
		if (auto* m = sc.find("MRGN")) for (size_t o = 0; o + 20 <= m->size(); o += 20) loc_names_.push_back(string((*m)[o + 16] | (*m)[o + 17] << 8));
	}

	// ---- the loop ----
	void after_frame() {
		if (end_ != End::none) return;
		detect_deaths();
		if (countdown_ > 0 && !timer_paused_ && st().current_frame % kSecond == 0) --countdown_;
		for (int i = 0; i < 12; ++i) {
			if (!waiting_[i] || wait_ms_[i] == -1) continue;
			if (wait_ms_[i] < 42) { wait_ms_[i] = 0; waiting_[i] = false; timer_ = 0; } else wait_ms_[i] -= 42;
		}
		if (timer_) { --timer_; return; }
		timer_ = 30;
		std::array<int, 12> victory{}; for (int i = 0; i < 12; ++i) victory[i] = st().players[i].victory_state;
		bool ran = false, draw = false;
		for (int i = 0; i < 8; ++i) {
			if (!in_game(i)) continue;
			for (auto& rt : running_[i]) {
				if (rt.flags & 8) continue;
				bool now = true;
				if (~rt.flags & 1) for (const auto& c : rt.t->conditions) { if (c.type == 0) break; if (c.flags & 2) continue; if (!condition(c, i)) { now = false; break; } }
				if (now) { rt.index = 0; execute(i, rt, victory, draw); ran = true; }
			}
		}
		if (!ran) return;
		int me = g_.owner();
		if (draw) end_ = End::draw;
		for (int i = 0; i < 8; ++i) if (victory[i] != st().players[i].victory_state) st().players[i].victory_state = victory[i];
		if (victory[me] >= 3) end_ = End::victory; else if (victory[me] == 2) end_ = End::defeat;
	}
	void execute(int owner, Running& rt, std::array<int, 12>& victory, bool& draw) {
		rt.flags |= 1;
		int index = rt.index;
		for (; index != 64; ++index) {
			const auto& a = rt.t->actions[index];
			if (a.flags & 2) continue;
			if (a.type == 0) { index = 63; continue; }
			if (!action(owner, rt, rt.action_flags[index], a, victory, draw)) break;
		}
		rt.index = index;
		if (index == 64) { if (rt.flags & 4) { rt.index = 0; rt.flags &= ~0x51; } else rt.flags |= 8; }
	}

	// ---- counting ----
	bool compare(int cmp, int have, int want) const { return cmp == chk::kAtLeast ? have >= want : cmp == chk::kAtMost ? have <= want : cmp == chk::kExactly ? have == want : false; }
	bool type_in(int type, int uid) const {
		if (uid == chk::kAnyUnit) return true;
		const unit_type_t* ut = fn_c().get_unit_type((UnitTypes)type);
		if (uid == chk::kMen) return (ut->group_flags & GroupFlags::Men) != 0;
		if (uid == chk::kBuildings) return (ut->group_flags & GroupFlags::Building) != 0;
		if (uid == chk::kFactories) return (ut->group_flags & GroupFlags::Factory) != 0;
		return type == uid;
	}
	const state_functions& fn_c() const { return const_cast<Mission*>(this)->g_.fn(); }
	template<typename T> int unit_count(const T& c, int owner, int group, int uid, bool completed) {
		int r = 0;
		for (int p : fn().trigger_players(owner, group)) {
			if (uid == chk::kAnyUnit) r += completed ? c.completed_non_building_counts[p] + c.completed_building_counts[p] : c.non_building_counts[p] + c.building_counts[p];
			else if (uid == chk::kMen) r += completed ? c.completed_non_building_counts[p] : c.non_building_counts[p];
			else if (uid == chk::kBuildings) r += completed ? c.completed_building_counts[p] : c.building_counts[p];
			else if (uid == chk::kFactories) r += completed ? c.completed_factory_counts[p] : c.factory_counts[p];
			else if (uid >= 0 && uid < 228) r += completed ? c.completed_unit_counts[p].at((UnitTypes)uid) : c.unit_counts[p].at((UnitTypes)uid);
		}
		return r;
	}
	int table_sum(const std::array<std::array<int, 228>, 12>& t, int owner, int group, int uid) {
		int r = 0;
		for (int p : fn().trigger_players(owner, group)) for (int ty = 0; ty < 228; ++ty) if (t[p][ty] && type_in(ty, uid)) r += t[p][ty];
		return r;
	}

	bool condition(const trigger::condition& c, int owner) {
		switch (c.type) {
		case chk::kCountdown: return countdown_ >= 0 && compare(c.num_n, countdown_, (int)c.count_n);
		case chk::kCommand: return compare(c.num_n, unit_count(st(), owner, c.group, c.unit_id, c.num_n != chk::kAtMost), (int)c.count_n);
		case chk::kBring: { if (c.location < 1 || c.location > st().locations.size()) return false;
			auto counts = fn().trigger_bring_count(st().locations[c.location - 1]);
			return compare(c.num_n, unit_count(counts, owner, c.group, c.unit_id, c.num_n != chk::kAtMost), (int)c.count_n); }
		case chk::kAccumulate: { int r = 0; for (int p : fn().trigger_players(owner, c.group)) { if (p >= 8) continue; if (c.extra_n == 0 || c.extra_n == 2) r += st().current_minerals[p]; if (c.extra_n == 1 || c.extra_n == 2) r += st().current_gas[p]; } return compare(c.num_n, r, (int)c.count_n); }
		case chk::kKill: return compare(c.num_n, table_sum(kills_, owner, c.group, c.unit_id), (int)c.count_n);
		case chk::kDeaths: return compare(c.num_n, table_sum(deaths_, owner, c.group, c.unit_id), (int)c.count_n);
		case chk::kSwitch: return c.extra_n < 256 && (c.num_n == chk::kIsSet ? switches_[c.extra_n] : c.num_n == chk::kIsCleared ? !switches_[c.extra_n] : false);
		case chk::kElapsed: return compare(c.num_n, st().current_frame / kSecond, (int)c.count_n);
		case chk::kOpponents: return compare(c.num_n, fn().trigger_opponent_count(owner, c.group), (int)c.count_n);
		case chk::kScore: return compare(c.num_n, score(owner, c.extra_n), (int)c.count_n);
		// the current player against every other player in the game: strictly more or fewer (a tie holds for nobody)
		case chk::kCommandMost: case chk::kCommandLeast: return ranks(owner, c.type == chk::kCommandMost, [&](int p) { return unit_count(st(), p, p, c.unit_id, true); });
		case chk::kCommandMostAt: case chk::kCommandLeastAt: { if (c.location < 1 || c.location > st().locations.size()) return false;
			auto counts = fn().trigger_bring_count(st().locations[c.location - 1]);
			return ranks(owner, c.type == chk::kCommandMostAt, [&](int p) { return unit_count(counts, p, p, c.unit_id, true); }); }
		case chk::kMostKills: case chk::kLeastKills: return ranks(owner, c.type == chk::kMostKills, [&](int p) { return table_sum(kills_, p, p, c.unit_id); });
		case chk::kHighestScore: case chk::kLowestScore: return ranks(owner, c.type == chk::kHighestScore, [&](int p) { return score(p, c.extra_n); });
		case chk::kMostResources: case chk::kLeastResources: return ranks(owner, c.type == chk::kMostResources, [&](int p) {
			return (c.extra_n == 0 || c.extra_n == 2 ? st().current_minerals[p] : 0) + (c.extra_n == 1 || c.extra_n == 2 ? st().current_gas[p] : 0); });
		case chk::kAlways: return true;
		case chk::kNever: return false;
		default: return false; // unsupported: reported when the map loaded
		}
	}
	// Whether `owner`'s value is strictly above (most) or below (least) every other player's still in the game.
	template<typename F> bool ranks(int owner, bool most, F value) {
		const int mine = value(owner);
		for (int p = 0; p < 8; ++p) { if (p == owner || !in_game(p)) continue; int v = value(p); if (most ? v >= mine : v <= mine) return false; }
		return true;
	}
	// A player's score of a type: Units and Buildings are OpenBW's build scores, Kills and Razings the destroy score of
	// what the player killed (units, buildings), Custom 0; the sums are their parts; each type then plus Set Score's
	// adjustment of it.
	int score(int p, int type) {
		if (p < 0 || p >= 12 || type < 0 || type > 7) return 0;
		auto killed = [&](bool buildings) { int r = 0; for (int t = 0; t < 228; ++t) if (kills_[p][t]) { const unit_type_t* ut = fn().get_unit_type((UnitTypes)t);
			if (((ut->group_flags & GroupFlags::Building) != 0) == buildings) r += kills_[p][t] * ut->destroy_score; } return r; };
		int base = 0;
		switch (type) {
		case chk::kScoreUnits: base = st().unit_score[p]; break;
		case chk::kScoreBuildings: base = st().building_score[p]; break;
		case chk::kScoreKills: base = killed(false); break;
		case chk::kScoreRazings: base = killed(true); break;
		case chk::kScoreUnitsBuildings: base = score(p, chk::kScoreUnits) + score(p, chk::kScoreBuildings); break;
		case chk::kScoreKillsRazings: base = score(p, chk::kScoreKills) + score(p, chk::kScoreRazings); break;
		case chk::kScoreTotal: base = score(p, chk::kScoreUnits) + score(p, chk::kScoreBuildings) + score(p, chk::kScoreKills) + score(p, chk::kScoreRazings) + score(p, chk::kScoreCustom); break;
		default: break;
		}
		return base + score_add_[p][type];
	}

	// ---- actions ----
	std::vector<unit_t*> units_at(int where, int owner, int group, int uid, int count) {
		std::vector<unit_t*> r; if (where < 1 || where > (int)st().locations.size()) return r;
		const bwgame::location& loc = st().locations[where - 1];
		for (unit_t* u : fn().find_units(loc.area)) {
			if (fn().ut_turret(u) || fn().unit_dying(u) || fn().ut_powerup(u)) continue;
			if (!fn().unit_is_at_elevation_flags(u, loc.elevation_flags)) continue;
			if (!fn().trigger_players_pred(owner, group, u->owner) || !type_in((int)u->unit_type->id, uid)) continue;
			r.push_back(u); if (count > 0 && (int)r.size() >= count) break;
		}
		return r;
	}
	std::vector<unit_t*> units_of(int owner, int group, int uid) {
		std::vector<unit_t*> r;
		for (int p : fn().trigger_players(owner, group)) for (unit_t& u : st().player_units[p]) {
			if (fn().ut_turret(&u) || fn().unit_dying(&u) || fn().ut_powerup(&u) || u.owner != p) continue;
			if (type_in((int)u.unit_type->id, uid)) r.push_back(&u);
		}
		return r;
	}
	xy centre(int where) { if (where < 1 || where > (int)st().locations.size()) return {0, 0}; auto& l = st().locations[where - 1]; return (l.area.from + l.area.to) / 2; }
	void say(int owner, const std::string& text) { if (owner == g_.owner() && !text.empty()) messages_.push_back({plain(text), st().current_frame}); }
	static int modify(int v, int mod, int by) { return mod == chk::kSetTo ? by : mod == chk::kAdd ? v + by : mod == chk::kSubtract ? std::max(0, v - by) : v; }
	void remove(unit_t* u) { removed_.insert(fn().get_unit_id(u).raw_value); fn().hide_unit(u); fn().kill_unit(u); }
	bool wait(int owner, Running& rt, uint8_t& af, int ms) {
		if (waiting_[owner]) return false;
		if (af & 1) { af &= ~1; return true; }
		if (rt.flags & 0x10) return true;
		waiting_[owner] = true; wait_ms_[owner] = ms; af |= 1; return false;
	}

	bool action(int owner, Running& rt, uint8_t& af, const trigger::action& a, std::array<int, 12>& victory, bool& draw) {
		bool player = st().players[owner].controller == player_t::controller_occupied || st().players[owner].controller == player_t::controller_computer_game;
		switch (a.type) {
		case chk::kVictory: if (player) victory[owner] = 3; return true;
		case chk::kDefeat: if (player) victory[owner] = 2; return true;
		case chk::kDraw: draw = true; return true;
		case chk::kPreserve: rt.flags |= 4; return true;
		case chk::kWait: return wait(owner, rt, af, (int)a.time_n);
		case chk::kTransmission: if (!(af & 1) && !waiting_[owner]) say(owner, string((int)a.string_index)); return wait(owner, rt, af, modify(0, a.num_n, (int)a.time_n));
		case chk::kText: say(owner, string((int)a.string_index)); return true;
		case chk::kObjectives: if (owner == g_.owner()) { objectives_ = plain(string((int)a.string_index)); objectives_frame_ = st().current_frame; } return true;
		case chk::kSetSwitch: { int i = (int)a.group2_n; if (i < 0 || i >= 256) return true;
			if (a.num_n == chk::kSetSwitchOn) switches_[i] = true; else if (a.num_n == chk::kClearSwitch) switches_[i] = false;
			else if (a.num_n == chk::kToggleSwitch) switches_[i] = !switches_[i]; else if (a.num_n == chk::kRandomize) switches_[i] = (fn().lcg_rand(14) & 1) != 0;
			return true; }
		case chk::kSetCountdown: countdown_ = modify(std::max(0, countdown_), a.num_n, (int)a.time_n); return true;
		case chk::kPauseTimer: timer_paused_ = true; return true;
		case chk::kUnpauseTimer: timer_paused_ = false; return true;
		case chk::kPing: { xy c = centre((int)a.location); pings_.push_back({c.x, c.y, st().current_frame}); return true; }
		case chk::kComment: if (on_comment) on_comment(owner, string((int)a.string_index)); return true;
		case chk::kCenterView: case chk::kPlayWav: case chk::kPortrait: case chk::kMute: case chk::kUnmute: case chk::kNextScenario:
		case chk::kLeaderControl: case chk::kLeaderControlAt: case chk::kLeaderResources: case chk::kLeaderKills: case chk::kLeaderPoints:
		case chk::kLeaderComputers: case chk::kLeaderGoalControl: case chk::kLeaderGoalControlAt: case chk::kLeaderGoalResources:
		case chk::kLeaderGoalKills: case chk::kLeaderGoalPoints: case chk::kLeaderGreed: return true;
		case chk::kAiScript: case chk::kAiScriptAt: {
			uint32_t id = a.group2_n; if (id >= 0x3069562b && id <= 0x3769562b && (id & 0xffffff) == 0x69562b) st().shared_vision[(id >> 24) - 0x30] |= 1 << owner; // "+Vi0".."+Vi7": shared vision
			return true; }
		case chk::kCreateUnit: case chk::kCreateWithProps: {
			if (a.extra_n >= 228) return true;
			for (int p : fn().trigger_players(owner, a.group_n)) {
				const unit_type_t* ut = fn().get_unit_type((UnitTypes)a.extra_n);
				int q = p; if (fn().unit_is_mineral_field(ut) || fn().unit_is(ut, UnitTypes::Resource_Vespene_Geyser)) q = 11;
				for (int i = 0; i < std::max(1, (int)a.num_n); ++i) fn().trigger_create_unit(ut, centre((int)a.location), q);
			}
			return true; }
		case chk::kKillUnit: for (unit_t* u : units_of(owner, a.group_n, a.extra_n)) fn().kill_unit(u); return true;
		case chk::kKillUnitAt: for (unit_t* u : units_at((int)a.location, owner, a.group_n, a.extra_n, a.num_n)) fn().kill_unit(u); return true;
		case chk::kRemoveUnit: for (unit_t* u : units_of(owner, a.group_n, a.extra_n)) remove(u); return true;
		case chk::kRemoveUnitAt: for (unit_t* u : units_at((int)a.location, owner, a.group_n, a.extra_n, a.num_n)) remove(u); return true;
		case chk::kSetResources: for (int p : fn().trigger_players(owner, a.group_n)) { if (p >= 8) continue;
			if (a.extra_n == 0 || a.extra_n == 2) st().current_minerals[p] = modify(st().current_minerals[p], a.num_n, (int)a.group2_n);
			if (a.extra_n == 1 || a.extra_n == 2) st().current_gas[p] = modify(st().current_gas[p], a.num_n, (int)a.group2_n); }
			return true;
		case chk::kSetDeaths: if (a.extra_n < 228) for (int p : fn().trigger_players(owner, a.group_n)) deaths_[p][a.extra_n] = modify(deaths_[p][a.extra_n], a.num_n, (int)a.group2_n); return true;
		case chk::kMoveLocation: { // the location's centre onto the unit (or stays), as OpenBW moves it
			if (a.location < 1 || a.location > st().locations.size() || a.group2_n < 1 || a.group2_n > st().locations.size()) return true;
			auto& loc = st().locations[a.location - 1]; xy pos = (loc.area.from + loc.area.to) / 2;
			if (unit_t* u = fn().trigger_find_unit(owner, loc, a.group_n, a.extra_n)) pos = u->sprite->position;
			auto& t = st().locations[a.group2_n - 1]; xy half = (t.area.to - t.area.from) / 2, c = (t.area.from + t.area.to) / 2, d = pos - c;
			xy from = t.area.from + d, to = t.area.to + d; (void)half;
			if (from.x < 0) { to.x -= from.x; from.x = 0; } if (from.y < 0) { to.y -= from.y; from.y = 0; }
			if (to.x >= (int)st().game->map_width) { from.x += (int)st().game->map_width - 1 - to.x; to.x = (int)st().game->map_width - 1; }
			if (to.y >= (int)st().game->map_height) { from.y += (int)st().game->map_height - 1 - to.y; to.y = (int)st().game->map_height - 1; }
			t.area.from = from; t.area.to = to; return true; }
		case chk::kMoveUnit: { xy to = centre((int)a.group2_n);
			for (unit_t* u : units_at((int)a.location, owner, a.group_n, a.extra_n, a.num_n)) { xy p = fn().restrict_move_target_to_valid_bounds(u, to); fn().move_unit(u, p); }
			return true; }
		case chk::kOrder: {
			xy to = centre((int)a.group2_n); Orders o = a.num_n == chk::kPatrolOrder ? Orders::Patrol : a.num_n == chk::kAttackOrder ? Orders::AttackMove : Orders::Move;
			for (unit_t* u : units_at((int)a.location, owner, a.group_n, a.extra_n, 0)) {
				if (fn().ut_building(u) || !fn().u_can_move(u) || fn().unit_is_fighter(u)) continue;
				const order_type_t* ot = fn().get_order_type(o);
				if (fn().u_burrowed(u)) { fn().unburrow_unit(u); fn().set_queued_order(u, false, ot, to); }
				else if (fn().unit_can_receive_order(u, ot, u->owner)) fn().set_unit_order(u, ot, to);
			}
			return true; }
		case chk::kGiveUnits: { int to = -1; for (int p : fn().trigger_players(owner, a.group2_n)) { to = p; break; } if (to < 0) return true;
			for (unit_t* u : units_at((int)a.location, owner, a.group_n, a.extra_n, a.num_n)) fn().trigger_give_unit_to(u, to); return true; }
		case chk::kInvincibility:
			for (unit_t* u : units_at((int)a.location, owner, a.group_n, a.extra_n, 0)) {
				bool on = a.num_n == chk::kSetSwitchOn ? true : a.num_n == chk::kClearSwitch ? false : !fn().u_invincible(u);
				fn().u_set_status_flag(u, unit_t::status_flag_invincible, on); }
			return true;
		case chk::kModifyHp: for (unit_t* u : units_at((int)a.location, owner, a.group_n, a.extra_n, a.num_n)) {
			int64_t v = (int64_t)u->unit_type->hitpoints.raw_value * std::min<int64_t>(100, a.group2_n) / 100; fn().set_unit_hp(u, fp8::from_raw((int32_t)std::max<int64_t>(256, v))); } return true;
		case chk::kModifyShields: for (unit_t* u : units_at((int)a.location, owner, a.group_n, a.extra_n, a.num_n))
			fn().set_unit_shield_points(u, fp8::integer(u->unit_type->shield_points * std::min<int>(100, (int)a.group2_n) / 100)); return true;
		case chk::kModifyEnergy: for (unit_t* u : units_at((int)a.location, owner, a.group_n, a.extra_n, a.num_n))
			fn().set_unit_energy(u, fp8::from_raw((int32_t)((int64_t)fn().unit_max_energy(u).raw_value * std::min<int>(100, (int)a.group2_n) / 100))); return true;
		case chk::kModifyResources: for (unit_t* u : units_at((int)a.location, owner, a.group_n, chk::kAnyUnit, a.num_n)) if (fn().ut_resource(u)) fn().set_unit_resources(u, (int)a.group2_n); return true;
		case chk::kAlliance: for (int p : fn().trigger_players(owner, a.group_n)) if (p != owner && p < 12) st().alliances[owner][p] = std::min<int>(2, a.extra_n); return true;
		case chk::kSetScore: if (a.extra_n <= 7) for (int p : fn().trigger_players(owner, a.group_n)) { if (p >= 8) continue;
			int now = score(p, (int)a.extra_n); score_add_[p][a.extra_n] += modify(now, a.num_n, (int)a.group2_n) - now; }
			return true;
		case chk::kModifyHangar: // Interceptors or Scarabs made and stored as OpenBW's hangar order stores a finished one
			for (unit_t* u : units_at((int)a.location, owner, a.group_n, a.extra_n, a.num_n)) {
				const bool carrier = fn().unit_is_carrier(u); if (!carrier && !fn().unit_is_reaver(u)) continue;
				const unit_type_t* ft = fn().get_unit_type(carrier ? UnitTypes::Protoss_Interceptor : UnitTypes::Protoss_Scarab);
				for (int k = 0; k < (int)a.group2_n; ++k) {
					size_t have = (carrier ? fn().unit_interceptor_count(u) : fn().unit_scarab_count(u)) + fn().unit_queued_fighter_units(u);
					if (have >= (carrier ? fn().unit_max_interceptor_count(u) : fn().unit_max_scarab_count(u))) break;
					unit_t* n = fn().create_unit(ft, u->sprite->position, u->owner); if (!n) break;
					fn().finish_building_unit(n); fn().complete_unit(n); fn().hide_unit(n);
					n->fighter.parent = u; n->fighter.is_outside = false;
					if (carrier) { u->carrier.inside_units.push_front(*n); ++u->carrier.inside_count; } else { u->reaver.inside_units.push_front(*n); ++u->reaver.inside_count; } } }
			return true;
		case chk::kPauseGame: case chk::kUnpauseGame: return true; // the player keeps control in first person
		default: return true; // unsupported: reported when the map loaded, skipped here
		}
	}

	// ---- deaths and kills ----
	void snapshot_alive() {
		alive_.clear();
		for (int p = 0; p < 12; ++p) for (unit_t& u : st().player_units[p]) if (!fn().unit_dying(&u) && !fn().ut_turret(&u)) alive_[fn().get_unit_id(&u).raw_value] = {(int)u.unit_type->id, u.owner};
	}
	void detect_deaths() {
		std::unordered_map<uint32_t, Alive> now;
		for (int p = 0; p < 12; ++p) for (unit_t& u : st().player_units[p]) if (!fn().unit_dying(&u) && !fn().ut_turret(&u)) now[fn().get_unit_id(&u).raw_value] = {(int)u.unit_type->id, u.owner};
		for (auto& [id, was] : alive_) {
			if (now.count(id)) continue;
			if (removed_.erase(id)) continue;
			unit_t* u = fn().get_unit(unit_id((uint16_t)id));
			int type = u ? (int)u->unit_type->id : was.type, owner = u ? u->owner : was.owner;
			if (u && fn().unit_dying(u) == false && u->sprite) continue; // morphed into something not counted (e.g. a building's turret), not a death
			if (type < 228 && owner < 12) ++deaths_[owner][type];
			int by = u ? u->last_attacking_player : 8;
			if (type < 228 && by >= 0 && by < 8) ++kills_[by][type];
		}
		alive_ = std::move(now);
	}

	// ---- unsupported kinds, once ----
	void report_unsupported() {
		static const std::set<int> conds = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23}; // all but Mission Briefing (13)
		static std::set<int> acts; if (acts.empty()) for (int k = 1; k <= 57; ++k) if (k != chk::kDoodadState) acts.insert(k); // all but Set Doodad State (AI scripts are reported below)
		static const char* cname[24] = {"", "Countdown Timer", "Command", "Bring", "Accumulate", "Kill", "Command the Most", "Commands the Most At", "Most Kills", "Highest Score", "Most Resources", "Switch", "Elapsed Time", "Mission Briefing", "Opponents", "Deaths", "Command the Least", "Command the Least At", "Least Kills", "Lowest Score", "Least Resources", "Score", "Always", "Never"};
		// Set Doodad State: OpenBW runs neither traps nor doors (their orders HiddenGun, OpenDoor... stop it with an error)
		static const char* aname[58] = {"", "Victory", "Defeat", "Preserve Trigger", "Wait", "Pause Game", "Unpause Game", "Transmission", "Play WAV", "Display Text Message", "Center View", "Create Unit with Properties", "Set Mission Objectives", "Set Switch", "Set Countdown Timer", "Run AI Script", "Run AI Script At Location", "Leader Board (Control)", "Leader Board (Control At Location)", "Leader Board (Resources)", "Leader Board (Kills)", "Leader Board (Points)", "Kill Unit", "Kill Unit At Location", "Remove Unit", "Remove Unit At Location", "Set Resources", "Set Score", "Minimap Ping", "Talking Portrait", "Mute Unit Speech", "Unmute Unit Speech", "Leaderboard Computer Players", "Leaderboard Goal (Control)", "Leaderboard Goal (Control At Location)", "Leaderboard Goal (Resources)", "Leaderboard Goal (Kills)", "Leaderboard Goal (Points)", "Move Location", "Move Unit", "Leaderboard (Greed)", "Set Next Scenario", "Set Doodad State (OpenBW runs no traps or doors)", "Set Invincibility", "Create Unit", "Set Deaths", "Order", "Comment", "Give Units to Player", "Modify Unit Hit Points", "Modify Unit Energy", "Modify Unit Shield Points", "Modify Unit Resource Amount", "Modify Unit Hanger Count", "Pause Timer", "Unpause Timer", "Draw", "Set Alliance Status"};
		std::set<std::string> seen;
		for (int i = 0; i < 8; ++i) for (auto& rt : running_[i]) {
			for (const auto& c : rt.t->conditions) { if (c.type == 0) break; if (!conds.count(c.type)) seen.insert(std::string("condition ") + (c.type < 24 ? cname[c.type] : ("#" + std::to_string(c.type)).c_str())); }
			for (const auto& a : rt.t->actions) { if (a.type == 0) break; if (!acts.count(a.type)) seen.insert(std::string("action ") + (a.type < 58 ? aname[a.type] : ("#" + std::to_string(a.type)).c_str()));
				if ((a.type == chk::kAiScript || a.type == chk::kAiScriptAt) && !(a.group2_n >= 0x3069562b && a.group2_n <= 0x3769562b && (a.group2_n & 0xffffff) == 0x69562b)) {
					char id[5] = {(char)(a.group2_n & 0xff), (char)(a.group2_n >> 8 & 0xff), (char)(a.group2_n >> 16 & 0xff), (char)(a.group2_n >> 24), 0}; seen.insert(std::string("AI script '") + id + "' (no AI yet)"); } }
		}
		unsupported_.assign(seen.begin(), seen.end());
	}

	uint32_t hash() const {
		uint32_t v = 2166136261u; auto add = [&](uint32_t x) { v ^= x; v *= 16777619u; };
		add(timer_); add(countdown_); add(timer_paused_); add((uint32_t)end_);
		for (int i = 0; i < 12; ++i) { add(wait_ms_[i]); add(waiting_[i]); }
		for (int i = 0; i < 256; ++i) if (switches_[i]) add(i);
		for (int p = 0; p < 12; ++p) for (int t = 0; t < 228; ++t) { if (deaths_[p][t]) { add(p * 1000 + t); add(deaths_[p][t]); } if (kills_[p][t]) { add(p * 1000 + t + 500); add(kills_[p][t]); } }
		for (int p = 0; p < 12; ++p) for (int t = 0; t < 8; ++t) if (score_add_[p][t]) { add(p * 16 + t + 900000); add((uint32_t)score_add_[p][t]); }
		for (int i = 0; i < 8; ++i) for (auto& rt : running_[i]) { add(rt.flags); add(rt.index); }
		if (behavior_hash) add(behavior_hash());
		return v;
	}
};

// The mission's hero: the local player's unit standing in a location named "FP Hero", or else the player's first ground
// unit with a ground weapon, in map order (the order the map created them). nullptr if the map gives the player none.
inline unit_t* mission_hero(Game& g, const Mission& m) {
	state_functions& fn = g.fn(); unit_t* best = nullptr;
	auto armed = [&](unit_t* u) { return !fn.ut_building(u) && !fn.u_flying(u) && !fn.ut_turret(u) && u->unit_type->ground_weapon.operator->() != nullptr && !fn.unit_dying(u); };
	if (int id = m.location_id("FP Hero")) {
		const bwgame::location& loc = g.st().locations.at(id - 1);
		for (unit_t* u : fn.find_units(loc.area)) if (u->owner == g.owner() && armed(u)) return u;
	}
	for (unit_t& u : g.st().player_units[g.owner()]) if (armed(&u) && (!best || fn.get_unit_id(&u).raw_value < fn.get_unit_id(best).raw_value)) best = &u;
	return best;
}

} // namespace fp
