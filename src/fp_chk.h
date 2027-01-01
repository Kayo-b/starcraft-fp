// Scenario files (staredit/scenario.chk) for mission tests and the 1.16.1 parity maps: read one out of a map file, swap
// sections, describe players, locations, strings, units and triggers in code, and write the result raw (for OpenBW's
// load_map_data) or as a one-file MPQ (.scm) that both OpenBW and StarCraft 1.16.1 read.
//
// Section layouts follow the public scenario format documentation (staredit "CHK format"):
//   OWNR/SIDE 12 bytes (controller / race per player), FORC 20 bytes (force per player 1-8, 4 name strings, 4 flags),
//   MRGN 20 bytes per location (left, top, right, bottom, name string, elevation flags), STR (u16 count, u16 offsets,
//   zero-terminated strings), UNIT 36 bytes per unit, TRIG 2400 bytes per trigger (16 conditions of 20 bytes, 64 actions
//   of 32 bytes, u32 execution flags, 28 player bytes), SPRP (name and description strings).
// Base terrain, tiles, VCOD and the unit/tech settings come from the map the scenario was read from (a stock map: local
// use only, like all Blizzard data; nothing built here is committed).
#pragma once
#include "bwgame.h"
#include <array>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace fp {
namespace chk {

// Condition types, action types, player groups and unit groups as the scenario format numbers them.
enum Cond : int { kCountdown = 1, kCommand = 2, kBring = 3, kAccumulate = 4, kKill = 5, kCommandMost = 6, kCommandMostAt = 7, kMostKills = 8,
	kHighestScore = 9, kMostResources = 10, kSwitch = 11, kElapsed = 12, kMissionBriefing = 13, kOpponents = 14, kDeaths = 15, kCommandLeast = 16,
	kCommandLeastAt = 17, kLeastKills = 18, kLowestScore = 19, kLeastResources = 20, kScore = 21, kAlways = 22, kNever = 23 };
// Score types (the condition's and Set Score's type byte).
enum ScoreType : int { kScoreTotal = 0, kScoreUnits = 1, kScoreBuildings = 2, kScoreUnitsBuildings = 3, kScoreKills = 4, kScoreRazings = 5, kScoreKillsRazings = 6, kScoreCustom = 7 };
enum Act : int {
	kVictory = 1, kDefeat = 2, kPreserve = 3, kWait = 4, kPauseGame = 5, kUnpauseGame = 6, kTransmission = 7, kPlayWav = 8, kText = 9, kCenterView = 10,
	kCreateWithProps = 11, kObjectives = 12, kSetSwitch = 13, kSetCountdown = 14, kAiScript = 15, kAiScriptAt = 16, kLeaderControl = 17,
	kLeaderControlAt = 18, kLeaderResources = 19, kLeaderKills = 20, kLeaderPoints = 21, kKillUnit = 22, kKillUnitAt = 23, kRemoveUnit = 24,
	kRemoveUnitAt = 25, kSetResources = 26, kSetScore = 27, kPing = 28, kPortrait = 29, kMute = 30, kUnmute = 31, kLeaderComputers = 32,
	kLeaderGoalControl = 33, kLeaderGoalControlAt = 34, kLeaderGoalResources = 35, kLeaderGoalKills = 36, kLeaderGoalPoints = 37,
	kMoveLocation = 38, kMoveUnit = 39, kLeaderGreed = 40, kNextScenario = 41, kDoodadState = 42, kInvincibility = 43, kCreateUnit = 44,
	kSetDeaths = 45, kOrder = 46, kComment = 47, kGiveUnits = 48, kModifyHp = 49, kModifyEnergy = 50, kModifyShields = 51,
	kModifyResources = 52, kModifyHangar = 53, kPauseTimer = 54, kUnpauseTimer = 55, kDraw = 56, kAlliance = 57
};
enum Group : int { kCurrentPlayer = 13, kFoes = 14, kAllies = 15, kNeutralPlayers = 16, kAllPlayers = 17, kForce1 = 18, kNonAlliedVictory = 26 };
enum UnitGroup : int { kAnyUnit = 229, kMen = 230, kBuildings = 231, kFactories = 232 };
// Comparisons (condition "comparison" byte) and modifiers (action "number" byte).
enum Cmp : int { kAtLeast = 0, kAtMost = 1, kIsSet = 2, kIsCleared = 3, kExactly = 10 };
enum Mod : int { kSetSwitchOn = 4, kClearSwitch = 5, kToggleSwitch = 6, kSetTo = 7, kAdd = 8, kSubtract = 9, kRandomize = 11 };
enum OrderKind : int { kMoveOrder = 0, kPatrolOrder = 1, kAttackOrder = 2 };
// OWNR controller codes and SIDE races.
enum Controller : int { kInactive = 0, kComputerGame = 1, kOccupied = 2, kRescue = 3, kComputer = 5, kHuman = 6, kNeutral = 7 };
enum Race : int { kZerg = 0, kTerran = 1, kProtoss = 2, kUserSelect = 5, kRaceInactive = 7 };

struct Scenario {
	std::vector<std::pair<std::string, std::vector<uint8_t>>> sections;

	static Scenario parse(const uint8_t* d, size_t n) {
		Scenario s; size_t i = 0;
		while (i + 8 <= n) {
			std::string name((const char*)d + i, 4); int32_t len; std::memcpy(&len, d + i + 4, 4); i += 8;
			if (len < 0 || i + (size_t)len > n) break; // StarCraft ignores a trailing partial section
			s.sections.push_back({name, std::vector<uint8_t>(d + i, d + i + len)}); i += (size_t)len;
		}
		return s;
	}
	// The scenario inside a map file (.scm / .scx).
	static Scenario from_map(const std::string& path) {
		bwgame::a_vector<uint8_t> data; bwgame::data_loading::mpq_file<> file(path); file(data, "staredit/scenario.chk");
		return parse(data.data(), data.size());
	}
	std::vector<uint8_t>* find(const std::string& name) { for (auto it = sections.rbegin(); it != sections.rend(); ++it) if (it->first == name) return &it->second; return nullptr; }
	// Replace every section of this name by one holding `data` (where the first one was; at the end if there was none).
	void set(const std::string& name, std::vector<uint8_t> data) {
		bool placed = false;
		for (size_t i = 0; i < sections.size();) {
			if (sections[i].first != name) { ++i; continue; }
			if (!placed) { sections[i].second = std::move(data); placed = true; ++i; } else sections.erase(sections.begin() + (long)i);
		}
		if (!placed) sections.push_back({name, std::move(data)});
	}
	std::vector<uint8_t> bytes() const {
		std::vector<uint8_t> out;
		for (auto& s : sections) { out.insert(out.end(), s.first.begin(), s.first.end()); int32_t len = (int32_t)s.second.size(); const uint8_t* l = (const uint8_t*)&len; out.insert(out.end(), l, l + 4); out.insert(out.end(), s.second.begin(), s.second.end()); }
		return out;
	}
	// Map size in pixels (DIM: width and height in tiles).
	std::pair<int, int> size_px() const { auto* d = find("DIM "); if (!d || d->size() < 4) throw std::runtime_error("scenario has no DIM section"); return {((*d)[0] | (*d)[1] << 8) * 32, ((*d)[2] | (*d)[3] << 8) * 32}; }
	std::pair<int, int> size_tiles() const { auto p = size_px(); return {p.first / 32, p.second / 32}; }
	int tileset() const { auto* d = find("ERA "); if (!d || d->size() < 2) return 0; return (d->at(0) | (d->at(1) << 8)) & 7; }
	const std::vector<uint8_t>* find(const std::string& name) const { for (auto it = sections.rbegin(); it != sections.rend(); ++it) if (it->first == name) return &it->second; return nullptr; }

	// Decode STR section (1-based string ids -> 0-based vector).
	std::vector<std::string> read_strings() const {
		std::vector<std::string> out;
		const auto* d = find("STR "); if (!d || d->size() < 2) return out;
		size_t n = (*d)[0] | ((*d)[1] << 8);
		out.resize(n);
		for (size_t i = 0; i < n && 2 + (i + 1) * 2 <= d->size(); ++i) {
			size_t off = (*d)[2 + i * 2] | ((*d)[3 + i * 2] << 8);
			if (off >= d->size()) continue;
			size_t end = off; while (end < d->size() && (*d)[end] != 0) ++end;
			out[i].assign((const char*)d->data() + off, end - off);
		}
		return out;
	}
	// Read MTXM tile matrix (W*H u16 values).
	std::vector<uint16_t> read_mtxm() const {
		auto [tw, th] = size_tiles();
		std::vector<uint16_t> out((size_t)tw * th, 0);
		const auto* d = find("MTXM"); if (!d) return out;
		size_t n = std::min(out.size(), d->size() / 2);
		for (size_t i = 0; i < n; ++i) out[i] = (uint16_t)((*d)[i * 2] | ((*d)[i * 2 + 1] << 8));
		return out;
	}
	void set_mtxm(const std::vector<uint16_t>& tiles) {
		std::vector<uint8_t> raw(tiles.size() * 2);
		for (size_t i = 0; i < tiles.size(); ++i) { raw[i * 2] = (uint8_t)(tiles[i] & 0xff); raw[i * 2 + 1] = (uint8_t)(tiles[i] >> 8); }
		set("MTXM", raw);
		set("TILE", raw);
	}

	// Build a standalone Brood War (v205) blank scenario filled with `fill_tile` on tileset `ts` (0..7).
	static Scenario make_blank(int ts, int tw, int th, uint16_t fill_tile) {
		Scenario sc;
		auto u16v = [](std::initializer_list<uint16_t> vals) {
			std::vector<uint8_t> v; for (uint16_t x : vals) { v.push_back((uint8_t)(x & 0xff)); v.push_back((uint8_t)(x >> 8)); } return v; };
		sc.set("TYPE", {'R', 'A', 'W', 'B'});
		sc.set("VER ", u16v({205}));
		sc.set("VCOD", std::vector<uint8_t>(1040, 0));
		sc.set("DIM ", u16v({(uint16_t)tw, (uint16_t)th}));
		sc.set("ERA ", u16v({(uint16_t)(ts & 7)}));
		std::vector<uint8_t> ownr(12, kInactive), side(12, kRaceInactive);
		ownr[0] = kHuman; side[0] = kTerran;
		ownr[7] = kComputer; side[7] = kZerg;
		for (int i = 8; i < 12; ++i) { ownr[i] = kNeutral; side[i] = 4; }
		sc.set("OWNR", ownr); sc.set("IOWN", ownr); sc.set("SIDE", side);
		sc.set("FORC", std::vector<uint8_t>(20, 0));
		std::vector<uint16_t> mtxm((size_t)tw * th, fill_tile);
		sc.set_mtxm(mtxm);
		sc.set("THG2", {});
		sc.set("MASK", std::vector<uint8_t>((size_t)tw * th, 0xff));
		// Default unit/upgrade/tech tables (all uses_default_settings = 1, all units/upgrades/techs enabled)
		std::vector<uint8_t> unix_(4168, 0); std::fill(unix_.begin(), unix_.begin() + 228, 1); sc.set("UNIx", unix_);
		std::vector<uint8_t> upgx(794, 0); std::fill(upgx.begin(), upgx.begin() + 61, 1); sc.set("UPGx", upgx);
		std::vector<uint8_t> tecx(396, 0); std::fill(tecx.begin(), tecx.begin() + 44, 1); sc.set("TECx", tecx);
		sc.set("PUNI", std::vector<uint8_t>(5700, 1));
		std::vector<uint8_t> pupx(2318, 0);
		std::fill(pupx.begin(), pupx.begin() + 12 * 61, 3);
		std::fill(pupx.begin() + 24 * 61, pupx.begin() + 25 * 61, 3);
		std::fill(pupx.begin() + 26 * 61, pupx.end(), 1);
		sc.set("PUPx", pupx);
		std::vector<uint8_t> ptex(1672, 0);
		std::fill(ptex.begin(), ptex.begin() + 12 * 44, 1);
		std::fill(ptex.begin() + 24 * 44, ptex.begin() + 25 * 44, 1);
		std::fill(ptex.begin() + 26 * 44, ptex.end(), 1);
		sc.set("PTEx", ptex);
		sc.set("UPRP", std::vector<uint8_t>(64 * 20, 0));
		sc.set("COLR", {0, 1, 2, 3, 4, 5, 6, 7});
		sc.set("UNIT", {});
		sc.set("MRGN", std::vector<uint8_t>(255 * 20, 0));
		sc.set("TRIG", {});
		sc.set("SPRP", std::vector<uint8_t>(4, 0));
		sc.set("STR ", {0, 4, 0, 0}); // rewritten cleanly by MissionMap::write_into
		return sc;
	}
};

// A mission map described in code: players, forces, locations, strings, units and triggers, written over a base scenario.
struct MissionMap {
	struct Player { int controller = kInactive, race = kRaceInactive, force = 0; };
	struct Force { std::string name; int flags = 0; };
	struct Location { std::string name; int x0, y0, x1, y1; int elevation = 0; };
	struct Unit { int type, x, y, owner; int hp = 100, shields = 100, energy = 100, resources = 0, flags = 0; };
	struct Condition { int type, location = 0, group = 0, count = 0, unit = 0, cmp = 0, extra = 0, flags = 0; };
	struct Action { int type, location = 0, string = 0, wav = 0, time = 0, group = 0, group2 = 0, extra = 0, num = 0, flags = 0; };
	struct Trigger { std::vector<Condition> conditions; std::vector<Action> actions; std::array<bool, 28> players{}; };

	std::string name = "fp mission", description = "";
	std::array<Player, 12> players{};
	std::array<Force, 4> forces{{{"Force 1", 0}, {"Force 2", 0}, {"Force 3", 0}, {"Force 4", 0}}};
	std::vector<Location> locations; // locations 1..63; 64 is "Anywhere", added on write
	std::vector<std::string> strings; // string ids are 1-based
	std::vector<Unit> units;
	std::vector<Trigger> triggers;
	std::vector<std::pair<int, int>> researched; // (player, tech id): researched from the start (PTEC / PTEx of the base map)

	static MissionMap from_scenario(const Scenario& sc) {
		MissionMap m;
		auto rd16 = [](const std::vector<uint8_t>& v, size_t o) -> uint16_t { return o + 2 <= v.size() ? (uint16_t)(v[o] | (v[o + 1] << 8)) : 0; };
		auto rd32 = [](const std::vector<uint8_t>& v, size_t o) -> uint32_t {
			return o + 4 <= v.size() ? (uint32_t)(v[o] | (v[o + 1] << 8) | (v[o + 2] << 16) | ((uint32_t)v[o + 3] << 24)) : 0; };
		m.strings = sc.read_strings();
		auto get_str = [&](int id) -> std::string { return id >= 1 && id <= (int)m.strings.size() ? m.strings[(size_t)id - 1] : std::string(); };
		if (auto* d = sc.find("SPRP"); d && d->size() >= 4) { m.name = get_str(rd16(*d, 0)); m.description = get_str(rd16(*d, 2)); }
		if (auto* d = sc.find("OWNR")) for (size_t i = 0; i < 12 && i < d->size(); ++i) m.players[i].controller = (*d)[i];
		if (auto* d = sc.find("SIDE")) for (size_t i = 0; i < 12 && i < d->size(); ++i) m.players[i].race = (*d)[i];
		if (auto* d = sc.find("FORC"); d && d->size() >= 20) {
			for (size_t i = 0; i < 8; ++i) m.players[i].force = (*d)[i];
			for (size_t f = 0; f < 4; ++f) { m.forces[f].name = get_str(rd16(*d, 8 + f * 2)); if (m.forces[f].name.empty()) m.forces[f].name = "Force " + std::to_string(f + 1); m.forces[f].flags = (*d)[16 + f]; }
		}
		if (auto* d = sc.find("MRGN")) {
			size_t n = d->size() / 20;
			// Preserve indices 1..N (skipping trailing empty slots, keeping 64 "Anywhere" out of user list if it's slot 64)
			size_t last_used = 0;
			for (size_t i = 0; i < n && i < 255; ++i) {
				if (i == 63) continue; // slot 64 is Anywhere
				size_t o = i * 20;
				int x0 = (int)rd32(*d, o), y0 = (int)rd32(*d, o + 4), x1 = (int)rd32(*d, o + 8), y1 = (int)rd32(*d, o + 12);
				int sid = rd16(*d, o + 16), el = rd16(*d, o + 18);
				if (x0 || y0 || x1 || y1 || sid || el) last_used = i + 1;
			}
			m.locations.resize(std::min<size_t>(last_used, 63));
			for (size_t i = 0; i < m.locations.size(); ++i) {
				size_t o = i * 20;
				m.locations[i] = {get_str(rd16(*d, o + 16)), (int)rd32(*d, o), (int)rd32(*d, o + 4), (int)rd32(*d, o + 8), (int)rd32(*d, o + 12), rd16(*d, o + 18)};
			}
		}
		if (auto* d = sc.find("UNIT")) {
			for (size_t o = 0; o + 36 <= d->size(); o += 36) {
				Unit u{}; u.x = rd16(*d, o + 4); u.y = rd16(*d, o + 6); u.type = rd16(*d, o + 8);
				u.owner = (*d)[o + 16]; u.hp = (*d)[o + 17]; u.shields = (*d)[o + 18]; u.energy = (*d)[o + 19];
				u.resources = (int)rd32(*d, o + 20); u.flags = rd16(*d, o + 26);
				m.units.push_back(u);
			}
		}
		if (auto* d = sc.find("TRIG")) {
			for (size_t base = 0; base + 2400 <= d->size(); base += 2400) {
				Trigger T;
				for (size_t c = 0; c < 16; ++c) {
					size_t o = base + c * 20; int type = (*d)[o + 15]; if (!type) break;
					T.conditions.push_back({type, (int)rd32(*d, o), (int)rd32(*d, o + 4), (int)rd32(*d, o + 8), rd16(*d, o + 12), (*d)[o + 14], (*d)[o + 16], (*d)[o + 17]});
				}
				for (size_t a = 0; a < 64; ++a) {
					size_t o = base + 320 + a * 32; int type = (*d)[o + 26]; if (!type) break;
					T.actions.push_back({type, (int)rd32(*d, o), (int)rd32(*d, o + 4), (int)rd32(*d, o + 8), (int)rd32(*d, o + 12), (int)rd32(*d, o + 16), (int)rd32(*d, o + 20), rd16(*d, o + 24), (*d)[o + 27], (*d)[o + 28]});
				}
				for (size_t p = 0; p < 28; ++p) T.players[p] = (*d)[base + 2372 + p] != 0;
				m.triggers.push_back(std::move(T));
			}
		}
		for (auto [tname, n] : {std::pair<const char*, int>{"PTEx", 44}, {"PTEC", 24}}) {
			const auto* t = sc.find(tname); if (!t || t->size() < (size_t)(12 * n * 3 + 2 * n)) continue;
			for (int p = 0; p < 12; ++p) for (int tech = 0; tech < n; ++tech) {
				bool ug = (*t)[(size_t)(24 * n + 2 * n + p * n + tech)] != 0;
				bool res = ug ? ((*t)[(size_t)(24 * n + n + tech)] != 0) : ((*t)[(size_t)(12 * n + p * n + tech)] != 0);
				if (res) m.researched.push_back({p, tech});
			}
			break;
		}
		return m;
	}

	int str(const std::string& s) { for (size_t i = 0; i < strings.size(); ++i) if (strings[i] == s) return (int)i + 1; strings.push_back(s); return (int)strings.size(); }
	// A location by name (1-based id), added if new.
	int loc(const std::string& name, int x0, int y0, int x1, int y1) { locations.push_back({name, x0, y0, x1, y1}); return (int)locations.size(); }
	static constexpr int kAnywhere = 64;
	Trigger& trigger(std::initializer_list<int> for_players) { triggers.emplace_back(); for (int p : for_players) triggers.back().players.at((size_t)p) = true; return triggers.back(); }

	void write_into(Scenario& sc) {
		auto px = sc.size_px();
		std::vector<uint8_t> ownr(12), side(12);
		for (int i = 0; i < 12; ++i) { ownr[i] = (uint8_t)players[i].controller; side[i] = (uint8_t)players[i].race; }
		for (int i = 8; i < 12; ++i) { if (!players[i].controller) ownr[i] = kNeutral; if (players[i].race == kRaceInactive) side[i] = 4; }
		sc.set("OWNR", ownr); sc.set("IOWN", ownr); sc.set("SIDE", side);
		std::vector<uint8_t> forc(20, 0);
		for (int i = 0; i < 8; ++i) forc[i] = (uint8_t)players[i].force;
		for (int f = 0; f < 4; ++f) {
			std::string fn = forces[f].name.empty() ? ("Force " + std::to_string(f + 1)) : forces[f].name;
			int s = str(fn); forc[8 + f * 2] = (uint8_t)s; forc[9 + f * 2] = (uint8_t)(s >> 8); forc[16 + f] = (uint8_t)forces[f].flags;
		}
		sc.set("FORC", forc);
		std::vector<uint8_t> mrgn(64 * 20, 0);
		auto put32 = [](std::vector<uint8_t>& v, size_t at, uint32_t x) { for (int b = 0; b < 4; ++b) v[at + b] = (uint8_t)(x >> (8 * b)); };
		auto put16 = [](std::vector<uint8_t>& v, size_t at, uint32_t x) { v[at] = (uint8_t)x; v[at + 1] = (uint8_t)(x >> 8); };
		if (locations.size() > 63) throw std::runtime_error("more than 63 locations");
		for (size_t i = 0; i < locations.size(); ++i) { auto& l = locations[i]; size_t o = i * 20; put32(mrgn, o, l.x0); put32(mrgn, o + 4, l.y0); put32(mrgn, o + 8, l.x1); put32(mrgn, o + 12, l.y1); put16(mrgn, o + 16, str(l.name)); put16(mrgn, o + 18, l.elevation); }
		{ size_t o = 63 * 20; put32(mrgn, o, 0); put32(mrgn, o + 4, 0); put32(mrgn, o + 8, px.first); put32(mrgn, o + 12, px.second); put16(mrgn, o + 16, str("Anywhere")); }
		sc.set("MRGN", mrgn);
		std::vector<uint8_t> unit(units.size() * 36, 0);
		for (size_t i = 0; i < units.size(); ++i) { auto& u = units[i]; size_t o = i * 36;
			put32(unit, o, (uint32_t)(i + 1)); put16(unit, o + 4, u.x); put16(unit, o + 6, u.y); put16(unit, o + 8, u.type);
			put16(unit, o + 12, 0x1F); put16(unit, o + 14, 0x3F); unit[o + 16] = (uint8_t)u.owner; unit[o + 17] = (uint8_t)u.hp; unit[o + 18] = (uint8_t)u.shields; unit[o + 19] = (uint8_t)u.energy;
			put32(unit, o + 20, (uint32_t)u.resources); put16(unit, o + 26, (uint16_t)u.flags); }
		sc.set("UNIT", unit);
		std::vector<uint8_t> trig(triggers.size() * 2400, 0);
		for (size_t t = 0; t < triggers.size(); ++t) { auto& T = triggers[t]; size_t base = t * 2400;
			if (T.conditions.size() > 16 || T.actions.size() > 64) throw std::runtime_error("trigger too large");
			for (size_t c = 0; c < T.conditions.size(); ++c) { auto& C = T.conditions[c]; size_t o = base + c * 20;
				put32(trig, o, C.location); put32(trig, o + 4, C.group); put32(trig, o + 8, C.count); put16(trig, o + 12, C.unit); trig[o + 14] = (uint8_t)C.cmp; trig[o + 15] = (uint8_t)C.type; trig[o + 16] = (uint8_t)C.extra; trig[o + 17] = (uint8_t)C.flags; }
			for (size_t a = 0; a < T.actions.size(); ++a) { auto& A = T.actions[a]; size_t o = base + 320 + a * 32;
				put32(trig, o, A.location); put32(trig, o + 4, A.string); put32(trig, o + 8, A.wav); put32(trig, o + 12, A.time); put32(trig, o + 16, A.group); put32(trig, o + 20, A.group2);
				put16(trig, o + 24, A.extra); trig[o + 26] = (uint8_t)A.type; trig[o + 27] = (uint8_t)A.num; trig[o + 28] = (uint8_t)A.flags; }
			for (size_t p = 0; p < 28; ++p) trig[base + 2372 + p] = T.players[p] ? 1 : 0; }
		sc.set("TRIG", trig);
		// player tech settings: availability[12][n], researched[12][n], global availability[n], global researched[n], uses the global[12][n]
		for (auto [name, n] : {std::pair<const char*, int>{"PTEC", 24}, {"PTEx", 44}}) {
			std::vector<uint8_t>* t = sc.find(name); if (!t || t->size() < (size_t)(12 * n * 3 + 2 * n)) continue;
			for (auto [p, tech] : researched) { if (p < 0 || p >= 12 || tech < 0 || tech >= n) continue;
				(*t)[p * n + tech] = 1; (*t)[12 * n + p * n + tech] = 1; (*t)[24 * n + 2 * n + p * n + tech] = 0; }
		}
		std::vector<uint8_t> sprp(4, 0); { int a = str(name), b = str(description.empty() ? name : description); put16(sprp, 0, a); put16(sprp, 2, b); }
		sc.set("SPRP", sprp);
		// STR last: every string above has its id by now. 1024 entries, as StarEdit writes; unused ones point at an empty string.
		const size_t n = std::max<size_t>(1024, strings.size()); std::vector<uint8_t> s(2 + 2 * n, 0);
		size_t empty_at = s.size(); s.push_back(0);
		std::vector<size_t> at(n, empty_at);
		for (size_t i = 0; i < strings.size(); ++i) { at[i] = s.size(); s.insert(s.end(), strings[i].begin(), strings[i].end()); s.push_back(0); }
		if (s.size() > 65535) throw std::runtime_error("strings too long");
		put16(s, 0, (uint32_t)n); for (size_t i = 0; i < n; ++i) put16(s, 2 + 2 * i, (uint32_t)at[i]);
		sc.set("STR ", s);
	}
};

// A one-file MPQ holding `name`: header, the file (its sector offset table, then its sectors stored raw under the
// compress flag, which OpenBW's reader and Storm both accept), then the encrypted hash and block tables.
inline std::vector<uint8_t> mpq_with(const std::string& name, const std::vector<uint8_t>& data) {
	const auto table = bwgame::data_loading::get_crypt_table();
	auto hash = [&](const char* s, int n) { return bwgame::data_loading::string_hash(s, n, table); };
	const uint32_t sector = 4096, sectors = (uint32_t)((data.size() + sector - 1) / sector);
	std::vector<uint8_t> out(32, 0);
	auto put32 = [&](std::vector<uint8_t>& v, uint32_t x) { for (int b = 0; b < 4; ++b) v.push_back((uint8_t)(x >> (8 * b))); };
	const uint32_t file_at = 32, table_bytes = 4 * (sectors + 1), file_bytes = table_bytes + (uint32_t)data.size();
	for (uint32_t i = 0; i <= sectors; ++i) put32(out, table_bytes + std::min<uint32_t>(i * sector, (uint32_t)data.size()));
	out.insert(out.end(), data.begin(), data.end());
	auto encrypt = [&](std::vector<uint32_t> words, uint32_t key) {
		uint32_t add = 0xeeeeeeee;
		for (auto& w : words) { add += table[1024 + (key & 0xff)]; uint32_t p = w; w = p ^ (key + add); add = add * 33 + p + 3; key = ((~key << 21) + 0x11111111) | key >> 11; }
		return words; };
	const uint32_t hash_n = 16; std::vector<uint32_t> ht(hash_n * 4, 0xffffffffu);
	size_t slot = hash(name.c_str(), 0) % hash_n; ht[slot * 4] = hash(name.c_str(), 1); ht[slot * 4 + 1] = hash(name.c_str(), 2); ht[slot * 4 + 2] = 0; ht[slot * 4 + 3] = 0;
	std::vector<uint32_t> bt = {file_at, file_bytes, (uint32_t)data.size(), 0x80000200u};
	const uint32_t hash_at = (uint32_t)out.size(); for (uint32_t w : encrypt(ht, hash("(hash table)", 3))) put32(out, w);
	const uint32_t block_at = (uint32_t)out.size(); for (uint32_t w : encrypt(bt, hash("(block table)", 3))) put32(out, w);
	std::vector<uint8_t> head; head.reserve(32);
	put32(head, 0x1a51504d); put32(head, 32); put32(head, (uint32_t)out.size()); head.push_back(0); head.push_back(0); head.push_back(3); head.push_back(0); // format 0, sectors of 512 << 3
	put32(head, hash_at); put32(head, block_at); put32(head, hash_n); put32(head, 1);
	std::copy(head.begin(), head.end(), out.begin());
	return out;
}
inline void write_scm(const std::string& path, const Scenario& sc) {
	std::vector<uint8_t> m = mpq_with("staredit\\scenario.chk", sc.bytes());
	FILE* f = std::fopen(path.c_str(), "wb"); if (!f) throw std::runtime_error("cannot write " + path);
	std::fwrite(m.data(), 1, m.size(), f); std::fclose(f);
}

} // namespace chk
} // namespace fp
