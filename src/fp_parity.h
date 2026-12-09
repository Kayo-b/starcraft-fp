// The parity maps: small self-checking missions built on a stock map's terrain. Each one ends in Victory for player 1 when
// the trigger behaviour it tests holds, and in Defeat on a timeout otherwise, so the same .scm played in StarCraft 1.16.1
// shows whether the real game agrees with our engine (docs/PARITY.md). fp_trigtest plays them headless; tools/parity_maps
// writes them out. Player 1 (slot 0) is the human, player 8 (slot 7) a computer player; A and B are two open spots
// near player 1's start location, chosen by the caller (walkable, reachable from each other, 96 px squares).
#pragma once
#include "fp_chk.h"
#include "fp_game.h"
#include <functional>
#include <string>
#include <vector>

namespace fp {

struct ParityMap { std::string id, what; chk::Scenario sc; };

// Player 1's start location in the base scenario (UNIT entries of the start-location type, owner 0), and the two spots:
// A on it, B 160-260 px away in open ground reachable from A (the map loaded in OpenBW tells walkability).
inline bool parity_spots(const std::string& data_dir, const std::string& base_map, int& ax, int& ay, int& bx, int& by) {
	chk::Scenario sc = chk::Scenario::from_map(base_map); auto* u = sc.find("UNIT"); if (!u) return false;
	ax = ay = -1;
	for (size_t o = 0; o + 36 <= u->size(); o += 36) { int type = (*u)[o + 8] | (*u)[o + 9] << 8, owner = (*u)[o + 16]; if (type == 214 && owner == 0) { ax = (*u)[o + 4] | (*u)[o + 5] << 8; ay = (*u)[o + 6] | (*u)[o + 7] << 8; break; } }
	if (ax < 0) return false;
	Game g; g.open(data_dir, base_map, bwgame::race_t::terran, bwgame::race_t::zerg, 1, true);
	auto open = [&](int x, int y) { for (int dy = -48; dy <= 48; dy += 8) for (int dx = -48; dx <= 48; dx += 8) { int px = x + dx, py = y + dy;
		if (px < 0 || py < 0 || px >= (int)g.st().game->map_width || py >= (int)g.st().game->map_height || !g.fn().is_walkable(bwgame::xy{px, py})) return false; } return true; };
	if (!open(ax, ay)) return false;
	for (int d = 160; d <= 260; d += 20) for (int k = 0; k < 16; ++k) { double a = k * 3.14159265358979323846 / 8; int x = ax + (int)(std::cos(a) * d), y = ay + (int)(std::sin(a) * d);
		if (open(x, y) && g.fn().is_reachable(bwgame::xy{ax, ay}, bwgame::xy{x, y})) { bx = x; by = y; return true; } }
	return false;
}

inline std::vector<ParityMap> parity_maps(const chk::Scenario& base, int ax, int ay, int bx, int by) {
	using namespace chk;
	std::vector<ParityMap> out;
	auto make = [&](const std::string& id, const std::string& what, const std::function<void(MissionMap&, int A, int B)>& body) {
		MissionMap m; m.name = "fp parity " + id; m.description = what;
		m.players[0] = {kHuman, kTerran, 0}; m.players[7] = {kComputer, kZerg, 1};
		int A = m.loc("A", ax - 48, ay - 48, ax + 48, ay + 48), B = m.loc("B", bx - 48, by - 48, bx + 48, by + 48);
		body(m, A, B);
		// the timeout: 60 game seconds without the result, Defeat
		auto& t = m.trigger({0}); t.conditions.push_back({kElapsed, 0, 0, 60, 0, kAtLeast});
		t.actions.push_back({kText, 0, m.str("FAIL: " + id + " (timeout)")}); t.actions.push_back({kDefeat});
		ParityMap pm{id, what, base}; m.write_into(pm.sc); out.push_back(std::move(pm));
	};
	auto win = [](MissionMap& m, MissionMap::Trigger& t, const std::string& id) { t.actions.push_back({kText, 0, m.str("PASS: " + id)}); t.actions.push_back({kVictory}); };
	const int P1 = 0, P8 = 7, Marine = 0, Ghost = 1, Zergling = 37, Hydralisk = 38;

	make("switch-order", "a trigger sees a switch an earlier trigger set in the same pass", [&](MissionMap& m, int, int) {
		auto& a = m.trigger({P1}); a.conditions.push_back({kAlways}); a.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 0, 0, kSetSwitchOn});
		auto& b = m.trigger({P1}); b.conditions.push_back({kSwitch, 0, 0, 0, 0, kIsSet, 0}); b.conditions.push_back({kElapsed, 0, 0, 2, 0, kAtMost}); win(m, b, "switch-order"); });
	make("computer", "a computer player's trigger runs", [&](MissionMap& m, int, int) {
		auto& a = m.trigger({P8}); a.conditions.push_back({kAlways}); a.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 1, 0, kSetSwitchOn});
		auto& b = m.trigger({P1}); b.conditions.push_back({kSwitch, 0, 0, 0, 0, kIsSet, 1}); win(m, b, "computer"); });
	make("preserve", "a trigger runs once; with Preserve Trigger it runs every time", [&](MissionMap& m, int, int) {
		auto& a = m.trigger({P1}); a.conditions.push_back({kAlways}); a.actions.push_back({kSetDeaths, 0, 0, 0, 0, P1, 1, Marine, kAdd});
		auto& b = m.trigger({P1}); b.conditions.push_back({kAlways}); b.actions.push_back({kSetDeaths, 0, 0, 0, 0, P1, 1, Ghost, kAdd}); b.actions.push_back({kPreserve});
		auto& c = m.trigger({P1}); c.conditions.push_back({kDeaths, 0, P1, 3, Ghost, kAtLeast}); c.conditions.push_back({kDeaths, 0, P1, 1, Marine, kExactly}); win(m, c, "preserve"); });
	make("wait", "Wait holds a trigger's next action until a later pass", [&](MissionMap& m, int, int) {
		auto& a = m.trigger({P1}); a.conditions.push_back({kAlways});
		a.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 3, 0, kSetSwitchOn}); a.actions.push_back({kWait, 0, 0, 0, 2000}); a.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 4, 0, kSetSwitchOn});
		auto& b = m.trigger({P1}); b.conditions.push_back({kSwitch, 0, 0, 0, 0, kIsSet, 3}); b.conditions.push_back({kSwitch, 0, 0, 0, 0, kIsCleared, 4}); b.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 5, 0, kSetSwitchOn});
		auto& c = m.trigger({P1}); c.conditions.push_back({kSwitch, 0, 0, 0, 0, kIsSet, 4}); c.conditions.push_back({kSwitch, 0, 0, 0, 0, kIsSet, 5}); win(m, c, "wait"); });
	make("elapsed", "Elapsed Time counts game seconds (15 frames each)", [&](MissionMap& m, int, int) {
		auto& a = m.trigger({P1}); a.conditions.push_back({kElapsed, 0, 0, 10, 0, kAtLeast}); a.conditions.push_back({kElapsed, 0, 0, 11, 0, kAtMost}); win(m, a, "elapsed"); });
	make("countdown", "the countdown timer counts down game seconds", [&](MissionMap& m, int, int) {
		auto& a = m.trigger({P1}); a.conditions.push_back({kAlways}); a.actions.push_back({kSetCountdown, 0, 0, 0, 5, 0, 0, 0, kSetTo});
		auto& b = m.trigger({P1}); b.conditions.push_back({kCountdown, 0, 0, 2, 0, kAtMost}); b.conditions.push_back({kElapsed, 0, 0, 2, 0, kAtLeast}); win(m, b, "countdown"); });
	make("bring", "Bring counts a player's units in a location", [&](MissionMap& m, int A, int) {
		m.units.push_back({Marine, ax, ay, P1});
		auto& a = m.trigger({P1}); a.conditions.push_back({kBring, A, kCurrentPlayer, 1, Marine, kExactly}); win(m, a, "bring"); });
	make("command", "Command counts a named player's units, and Foes' men", [&](MissionMap& m, int, int) {
		m.units.push_back({Zergling, bx - 16, by, P8}); m.units.push_back({Zergling, bx + 16, by, P8});
		auto& a = m.trigger({P1}); a.conditions.push_back({kCommand, 0, P8, 2, Zergling, kExactly}); a.conditions.push_back({kCommand, 0, kFoes, 2, kMen, kAtLeast}); win(m, a, "command"); });
	make("create-order", "Create Unit and Order: units made at A walk to B", [&](MissionMap& m, int A, int B) {
		auto& a = m.trigger({P1}); a.conditions.push_back({kAlways}); a.actions.push_back({kCreateUnit, A, 0, 0, 0, P8, 0, Zergling, 3}); a.actions.push_back({kOrder, A, 0, 0, 0, P8, (int)B, Zergling, kMoveOrder});
		auto& b = m.trigger({P1}); b.conditions.push_back({kBring, B, P8, 3, Zergling, kExactly}); win(m, b, "create-order"); });
	make("remove-not-death", "Kill Unit counts as a death, Remove Unit does not", [&](MissionMap& m, int A, int) {
		m.units.push_back({Zergling, ax - 16, ay, P8}); m.units.push_back({Hydralisk, ax + 16, ay, P8});
		auto& a = m.trigger({P1}); a.conditions.push_back({kAlways}); a.actions.push_back({kKillUnitAt, A, 0, 0, 0, P8, 0, Zergling, 1}); a.actions.push_back({kRemoveUnitAt, A, 0, 0, 0, P8, 0, Hydralisk, 0});
		auto& b = m.trigger({P1}); b.conditions.push_back({kDeaths, 0, P8, 1, Zergling, kExactly}); b.conditions.push_back({kDeaths, 0, P8, 0, Hydralisk, kExactly});
		b.conditions.push_back({kCommand, 0, P8, 0, Hydralisk, kExactly}); b.conditions.push_back({kElapsed, 0, 0, 3, 0, kAtLeast}); win(m, b, "remove-not-death"); });
	make("kill-credit", "a kill counts for the killer's player, a death for the victim's", [&](MissionMap& m, int, int) {
		m.units.push_back({Marine, ax - 20, ay, P1}); m.units.push_back({Zergling, ax + 20, ay, P8, 1});
		auto& a = m.trigger({P1}); a.conditions.push_back({kKill, 0, kCurrentPlayer, 1, Zergling, kAtLeast}); a.conditions.push_back({kDeaths, 0, P8, 1, Zergling, kAtLeast}); win(m, a, "kill-credit"); });
	make("accumulate", "Set Resources adds and Accumulate sees it", [&](MissionMap& m, int, int) {
		auto& a = m.trigger({P1}); a.conditions.push_back({kAlways}); a.actions.push_back({kSetResources, 0, 0, 0, 0, kCurrentPlayer, 500, 0, kAdd});
		auto& b = m.trigger({P1}); b.conditions.push_back({kAccumulate, 0, kCurrentPlayer, 500, 0, kAtLeast, 0}); win(m, b, "accumulate"); });
	make("opponents", "Opponents counts the players still against you", [&](MissionMap& m, int, int) {
		m.units.push_back({Zergling, bx, by, P8});
		auto& a = m.trigger({P1}); a.conditions.push_back({kOpponents, 0, kCurrentPlayer, 1, 0, kExactly}); win(m, a, "opponents"); });
	make("text-comment", "Display Text, objectives and Comment run and the trigger goes on", [&](MissionMap& m, int, int) {
		auto& a = m.trigger({P1}); a.conditions.push_back({kAlways});
		a.actions.push_back({kText, 0, m.str("\x04" "Hello \x06" "from the parity map")}); a.actions.push_back({kObjectives, 0, m.str("Win the parity map")});
		a.actions.push_back({kComment, 0, m.str("fp: nothing")}); a.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 6, 0, kSetSwitchOn});
		auto& b = m.trigger({P1}); b.conditions.push_back({kSwitch, 0, 0, 0, 0, kIsSet, 6}); win(m, b, "text-comment"); });
	make("give", "Give Units to Player hands a unit over", [&](MissionMap& m, int A, int) {
		m.units.push_back({Zergling, ax, ay, P8});
		auto& a = m.trigger({P1}); a.conditions.push_back({kAlways}); a.actions.push_back({kGiveUnits, A, 0, 0, 0, P8, kCurrentPlayer, Zergling, 0});
		auto& b = m.trigger({P1}); b.conditions.push_back({kCommand, 0, kCurrentPlayer, 1, Zergling, kExactly}); win(m, b, "give"); });
	make("move-unit", "Move Unit puts a unit at another location", [&](MissionMap& m, int A, int B) {
		m.units.push_back({Marine, ax, ay, P1});
		auto& a = m.trigger({P1}); a.conditions.push_back({kAlways}); a.actions.push_back({kMoveUnit, A, 0, 0, 0, kCurrentPlayer, (int)B, Marine, 0});
		auto& b = m.trigger({P1}); b.conditions.push_back({kBring, B, kCurrentPlayer, 1, Marine, kExactly}); win(m, b, "move-unit"); });
	// the "most / least / score" family (trigger-engine-full): strictly more or fewer than every other player in the game
	make("most-least", "Command the Most and Command the Least compare with the other players", [&](MissionMap& m, int, int) {
		m.units.push_back({Marine, ax - 16, ay, P1}); m.units.push_back({Marine, ax + 16, ay, P1}); m.units.push_back({Zergling, bx, by, P8});
		auto& a = m.trigger({P1}); a.conditions.push_back({kCommandMost, 0, 0, 0, kMen}); a.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 10, 0, kSetSwitchOn});
		auto& b = m.trigger({P8}); b.conditions.push_back({kCommandLeast, 0, 0, 0, kMen}); b.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 11, 0, kSetSwitchOn});
		auto& c = m.trigger({P1}); c.conditions.push_back({kSwitch, 0, 0, 0, 0, kIsSet, 10}); c.conditions.push_back({kSwitch, 0, 0, 0, 0, kIsSet, 11}); win(m, c, "most-least"); });
	make("most-tie", "a tie: Command the Most holds for nobody", [&](MissionMap& m, int, int) {
		m.units.push_back({Marine, ax, ay, P1}); m.units.push_back({Zergling, bx, by, P8});
		auto& a = m.trigger({P1}); a.conditions.push_back({kCommandMost, 0, 0, 0, kMen}); a.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 12, 0, kSetSwitchOn});
		auto& b = m.trigger({P1}); b.conditions.push_back({kElapsed, 0, 0, 3, 0, kAtLeast}); b.conditions.push_back({kSwitch, 0, 0, 0, 0, kIsCleared, 12}); win(m, b, "most-tie"); });
	make("most-at", "Commands the Most At counts only the location", [&](MissionMap& m, int A, int) {
		m.units.push_back({Marine, ax, ay, P1}); m.units.push_back({Zergling, bx - 16, by, P8}); m.units.push_back({Zergling, bx + 16, by, P8});
		auto& a = m.trigger({P1}); a.conditions.push_back({kCommandMostAt, A, 0, 0, kMen}); win(m, a, "most-at"); });
	make("resources-most", "Most and Least Resources after Set Resources", [&](MissionMap& m, int, int) {
		auto& a = m.trigger({P1}); a.conditions.push_back({kAlways}); a.actions.push_back({kSetResources, 0, 0, 0, 0, kCurrentPlayer, 500, 0, kAdd});
		auto& b = m.trigger({P1}); b.conditions.push_back({kMostResources, 0, 0, 0, 0, 0, 0}); b.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 13, 0, kSetSwitchOn});
		auto& c = m.trigger({P8}); c.conditions.push_back({kLeastResources, 0, 0, 0, 0, 0, 0}); c.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 14, 0, kSetSwitchOn});
		auto& d = m.trigger({P1}); d.conditions.push_back({kSwitch, 0, 0, 0, 0, kIsSet, 13}); d.conditions.push_back({kSwitch, 0, 0, 0, 0, kIsSet, 14}); win(m, d, "resources-most"); });
	make("score", "Set Score, Score, Highest and Lowest Score (custom), and Total", [&](MissionMap& m, int, int) {
		auto& a = m.trigger({P1}); a.conditions.push_back({kAlways}); a.actions.push_back({kSetScore, 0, 0, 0, 0, kCurrentPlayer, 100, kScoreCustom, kAdd});
		auto& b = m.trigger({P8}); b.conditions.push_back({kLowestScore, 0, 0, 0, 0, 0, kScoreCustom}); b.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 15, 0, kSetSwitchOn});
		auto& c = m.trigger({P1}); c.conditions.push_back({kScore, 0, kCurrentPlayer, 100, 0, kAtLeast, kScoreCustom}); c.conditions.push_back({kScore, 0, kCurrentPlayer, 100, 0, kAtLeast, kScoreTotal});
		c.conditions.push_back({kHighestScore, 0, 0, 0, 0, 0, kScoreCustom}); c.conditions.push_back({kSwitch, 0, 0, 0, 0, kIsSet, 15}); win(m, c, "score"); });
	make("kills-score", "a kill: Most Kills and the Kills score", [&](MissionMap& m, int, int) {
		m.units.push_back({Marine, ax - 20, ay, P1}); m.units.push_back({Zergling, ax + 20, ay, P8, 1});
		auto& a = m.trigger({P1}); a.conditions.push_back({kMostKills, 0, 0, 0, kAnyUnit}); a.conditions.push_back({kScore, 0, kCurrentPlayer, 1, 0, kAtLeast, kScoreKills}); win(m, a, "kills-score"); });
	// trigger utility AI scripts (trigger-ai-scripts)
	auto fcc = [](const char s[5]) -> int { return (int)((uint32_t)(uint8_t)s[0] | ((uint32_t)(uint8_t)s[1] << 8) | ((uint32_t)(uint8_t)s[2] << 16) | ((uint32_t)(uint8_t)s[3] << 24)); };
	const int Dropship = 11, Civilian = 15, Zealot = 65, Arbiter = 71, HeroDT = 74, Silo = 108, Bunker = 125;
	make("ai-suicide", "Suic sends computer units to attack enemies", [&](MissionMap& m, int, int) {
		m.units.push_back({Marine, ax, ay, P1}); m.units.push_back({Zergling, bx, by, P8, 1});
		auto& a = m.trigger({P8}); a.conditions.push_back({kAlways}); a.actions.push_back({kAiScript, 0, 0, 0, 0, 0, fcc("Suic")});
		auto& b = m.trigger({P1}); b.conditions.push_back({kDeaths, 0, P8, 1, Zergling, kAtLeast}); win(m, b, "ai-suicide"); });
	make("ai-rescue", "Rscu switches a computer player to Rescue Passive", [&](MissionMap& m, int A, int B) {
		m.units.push_back({Marine, ax, ay, P1}); m.units.push_back({Marine, bx, by, P8});
		auto& a = m.trigger({P8}); a.conditions.push_back({kAlways}); a.actions.push_back({kAiScript, 0, 0, 0, 0, 0, fcc("Rscu")});
		auto& b = m.trigger({P1}); b.conditions.push_back({kAlways}); b.actions.push_back({kOrder, A, 0, 0, 0, kCurrentPlayer, B, Marine, kMoveOrder});
		auto& c = m.trigger({P1}); c.conditions.push_back({kCommand, 0, kCurrentPlayer, 2, Marine, kAtLeast}); win(m, c, "ai-rescue"); });
	make("ai-bunker", "EnBk sends infantry into the closest Bunker", [&](MissionMap& m, int A, int B) {
		m.players[7].race = kTerran;
		m.units.push_back({Marine, ax, ay, P8}); m.units.push_back({Bunker, bx, by, P8});
		auto& a = m.trigger({P8}); a.conditions.push_back({kAlways}); a.actions.push_back({kAiScriptAt, A, 0, 0, 0, 0, fcc("EnBk")});
		auto& b = m.trigger({P1}); b.conditions.push_back({kBring, B, P8, 1, Marine, kAtLeast}); win(m, b, "ai-bunker"); });
	make("ai-transport", "EnTr boards a transport and ExTr unloads it", [&](MissionMap& m, int A, int B) {
		m.players[7].race = kTerran;
		m.units.push_back({Dropship, ax, ay - 20, P8}); m.units.push_back({Marine, ax, ay + 20, P8});
		auto& a = m.trigger({P8}); a.conditions.push_back({kAlways});
		a.actions.push_back({kAiScriptAt, A, 0, 0, 0, 0, fcc("EnTr")}); a.actions.push_back({kWait, 0, 0, 0, 4000});
		a.actions.push_back({kOrder, A, 0, 0, 0, kCurrentPlayer, B, Dropship, kMoveOrder});
		auto& b = m.trigger({P8}); b.conditions.push_back({kBring, B, kCurrentPlayer, 1, Dropship, kAtLeast});
		b.actions.push_back({kAiScriptAt, B, 0, 0, 0, 0, fcc("ExTr")}); b.actions.push_back({kWait, 0, 0, 0, 2500});
		b.actions.push_back({kOrder, B, 0, 0, 0, kCurrentPlayer, A, Dropship, kMoveOrder});
		auto& c = m.trigger({P1}); c.conditions.push_back({kBring, B, P8, 1, Marine, kAtLeast}); c.conditions.push_back({kBring, A, P8, 1, Dropship, kAtLeast}); win(m, c, "ai-transport"); });
	make("ai-patrol", "StTg sets the target and StPt patrols units there", [&](MissionMap& m, int A, int B) {
		m.units.push_back({Marine, ax, ay, P8});
		auto& a = m.trigger({P8}); a.conditions.push_back({kAlways});
		a.actions.push_back({kAiScriptAt, B, 0, 0, 0, 0, fcc("StTg")}); a.actions.push_back({kAiScriptAt, A, 0, 0, 0, 0, fcc("StPt")});
		auto& b = m.trigger({P1}); b.conditions.push_back({kBring, B, P8, 1, Marine, kAtLeast}); win(m, b, "ai-patrol"); });
	make("ai-diplomacy", "Ally and Enmy switch alliance for players with units in the location", [&](MissionMap& m, int A, int) {
		m.units.push_back({Marine, ax, ay, P1}); m.units.push_back({Zergling, bx, by, P8});
		auto& a = m.trigger({P8}); a.conditions.push_back({kAlways}); a.actions.push_back({kAiScriptAt, A, 0, 0, 0, 0, fcc("Ally")});
		auto& b = m.trigger({P8}); b.conditions.push_back({kCommand, 0, kFoes, 0, Marine, kExactly});
		b.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 20, 0, kSetSwitchOn}); b.actions.push_back({kAiScriptAt, A, 0, 0, 0, 0, fcc("Enmy")});
		auto& c = m.trigger({P8}); c.conditions.push_back({kSwitch, 0, 0, 0, 0, kIsSet, 20}); c.conditions.push_back({kCommand, 0, kFoes, 1, Marine, kAtLeast});
		c.actions.push_back({kSetSwitch, 0, 0, 0, 0, 0, 21, 0, kSetSwitchOn});
		auto& d = m.trigger({P1}); d.conditions.push_back({kSwitch, 0, 0, 0, 0, kIsSet, 20}); d.conditions.push_back({kSwitch, 0, 0, 0, 0, kIsSet, 21}); win(m, d, "ai-diplomacy"); });
	make("ai-junkyard", "JYDg makes units wander out of their location", [&](MissionMap& m, int A, int) {
		m.units.push_back({Zergling, ax - 16, ay, P8}); m.units.push_back({Zergling, ax, ay, P8}); m.units.push_back({Zergling, ax + 16, ay, P8});
		auto& a = m.trigger({P8}); a.conditions.push_back({kAlways}); a.actions.push_back({kAiScriptAt, A, 0, 0, 0, 0, fcc("JYDg")});
		auto& b = m.trigger({P1}); b.conditions.push_back({kBring, A, P8, 2, Zergling, kAtMost}); win(m, b, "ai-junkyard"); });
	make("ai-move-dt", "MvTe moves Dark Templars to the location", [&](MissionMap& m, int, int B) {
		m.players[7].race = kProtoss; m.units.push_back({HeroDT, ax, ay, P8});
		auto& a = m.trigger({P8}); a.conditions.push_back({kAlways}); a.actions.push_back({kAiScriptAt, B, 0, 0, 0, 0, fcc("MvTe")});
		auto& b = m.trigger({P1}); b.conditions.push_back({kBring, B, P8, 1, HeroDT, kAtLeast}); win(m, b, "ai-move-dt"); });
	make("ai-nuke", "NuHe orders a Ghost to launch a Nuclear Strike from a ready Silo", [&](MissionMap& m, int A, int B) {
		m.players[7].race = kTerran;
		m.units.push_back({Silo, ax, ay, P8}); m.units.push_back({Ghost, ax - 44, ay, P8}); m.units.push_back({Civilian, bx, by, P1});
		auto& a = m.trigger({P8}); a.conditions.push_back({kAlways});
		a.actions.push_back({kModifyHangar, A, 0, 0, 0, kCurrentPlayer, 1, Silo, 0});
		a.actions.push_back({kAiScriptAt, B, 0, 0, 0, 0, fcc("NuHe")});
		auto& b = m.trigger({P1}); b.conditions.push_back({kDeaths, 0, kCurrentPlayer, 1, Civilian, kAtLeast}); win(m, b, "ai-nuke"); });
	make("ai-recall", "ReHe orders an Arbiter to recall friendly units from the location", [&](MissionMap& m, int A, int B) {
		m.players[7].race = kProtoss; m.researched.push_back({P8, 20}); // Recall
		m.units.push_back({Zealot, ax, ay, P8}); m.units.push_back({Arbiter, bx, by, P8});
		auto& a = m.trigger({P8}); a.conditions.push_back({kAlways}); a.actions.push_back({kAiScriptAt, A, 0, 0, 0, 0, fcc("ReHe")});
		auto& b = m.trigger({P1}); b.conditions.push_back({kBring, B, P8, 1, Zealot, kAtLeast}); win(m, b, "ai-recall"); });
	return out;
}

} // namespace fp
