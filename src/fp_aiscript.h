// Campaign and melee AI script interpreter (roadmap row 9.2): loads StarCraft's scripts/aiscript.bin (and optional
// scripts/bwscript.bin for Brood War) from DATA_DIR at runtime (local Blizzard game data, never committed) and runs
// per-player bytecode threads, driving the production director (fp_director.h) and squads (fp_squads.h) through ordinary
// StarCraft commands without touching the human player's selection.
//
// Clean-room implementation from public aiscript.bin bytecode documentation. All execution is deterministic (using
// OpenBW's lcg_rand) and hashed into Mission's per-frame state hash.
#pragma once
#include "fp_director.h"
#include "fp_mission.h"
#include "fp_squads.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace fp {

class AiScriptBin {
public:
	struct Entry { uint8_t bank = 0; uint16_t offset = 0; uint32_t str_idx = 0; uint32_t flags = 0; };

	bool load_dir(const std::string& data_dir) {
		index_.clear(); banks_[0].clear(); banks_[1].clear();
		bool ok = load_file(0, data_dir + "/scripts/aiscript.bin");
		load_file(1, data_dir + "/scripts/bwscript.bin"); // optional: Brood War campaign scripts (PB1A..ZB0F)
		return ok;
	}
	// Load Brood War campaign scripts directly from the local install's BrooDat.mpq (when not extracted in DATA_DIR).
	bool load_broodat(const std::string& install_dir) {
		if (!banks_[1].empty() || install_dir.empty()) return !banks_[1].empty();
		try {
			bwgame::data_loading::mpq_file<> mpq(install_dir + "/BrooDat.mpq");
			bwgame::a_vector<uint8_t> d; mpq(d, "scripts\\bwscript.bin");
			return load_bytes(1, std::vector<uint8_t>(d.begin(), d.end()));
		} catch (...) { return false; }
	}
	bool load_file(uint8_t bank, const std::string& path) {
		std::ifstream f(path, std::ios::binary); if (!f) return false;
		std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)), {});
		return load_bytes(bank, d);
	}
	bool load_bytes(uint8_t bank, const std::vector<uint8_t>& data) {
		if (bank >= 2 || data.size() < 4) return false;
		uint32_t tbl = u32(data, 0); if (tbl < 4 || tbl > data.size()) return false;
		banks_[bank] = data;
		// aiscript.bin uses 16-byte entries (id, offset, string, flags); bwscript.bin uses 8-byte entries (id, offset).
		const size_t stride = (bank == 1) ? 8 : 16;
		for (size_t pos = tbl; pos + stride <= data.size(); pos += stride) {
			uint32_t id = u32(data, pos); if (id == 0) break;
			uint32_t off = u32(data, pos + 4);
			uint32_t str = stride >= 12 ? u32(data, pos + 8) : 0, flags = stride >= 16 ? u32(data, pos + 12) : 0;
			if (off > 0 && off < tbl && off <= 0xffffu) index_[id] = {bank, (uint16_t)off, str, flags};
		}
		return true;
	}
	// Register a synthetic bytecode snippet for unit tests (placed in bank 0; offset is returned so tests can patch jumps).
	uint16_t add_custom(uint32_t id, const std::vector<uint8_t>& code) {
		if (banks_[0].size() < 4) banks_[0].assign(4, 0);
		uint16_t off = (uint16_t)banks_[0].size();
		banks_[0].insert(banks_[0].end(), code.begin(), code.end());
		index_[id] = {0, off, 0, 0};
		return off;
	}
	bool has(uint32_t id) const { return index_.count(id) != 0; }
	const Entry* find(uint32_t id) const { auto it = index_.find(id); return it == index_.end() ? nullptr : &it->second; }
	const std::vector<uint8_t>& bank(uint8_t b) const { return banks_[b & 1]; }
	size_t count() const { return index_.size(); }

	static constexpr uint32_t fourcc(const char s[5]) {
		return (uint32_t)(uint8_t)s[0] | ((uint32_t)(uint8_t)s[1] << 8) | ((uint32_t)(uint8_t)s[2] << 16) | ((uint32_t)(uint8_t)s[3] << 24);
	}
	static uint16_t u16(const std::vector<uint8_t>& d, size_t at) { return at + 2 <= d.size() ? (uint16_t)(d[at] | (d[at + 1] << 8)) : 0; }
	static uint32_t u32(const std::vector<uint8_t>& d, size_t at) {
		return at + 4 <= d.size() ? ((uint32_t)d[at] | ((uint32_t)d[at + 1] << 8) | ((uint32_t)d[at + 2] << 16) | ((uint32_t)d[at + 3] << 24)) : 0;
	}

private:
	std::array<std::vector<uint8_t>, 2> banks_;
	std::map<uint32_t, Entry> index_;
};

class CampaignAi {
public:
	static constexpr int kMaxThreads = 64, kMaxSteps = 64;

	CampaignAi(Game& g, const AiScriptBin& bin, Mission* m = nullptr) : g_(g), bin_(bin), m_(m) {
		if (m_) m_->set_ai_scripts(
			[this](uint32_t id) { return bin_.has(id); },
			[this](int owner, uint32_t id, xy pt, rect area) { start(owner, id, pt, area); },
			[this] { return hash(); });
	}
	~CampaignAi() { if (m_) m_->set_ai_scripts(nullptr, nullptr, nullptr); }
	CampaignAi(const CampaignAi&) = delete; CampaignAi& operator=(const CampaignAi&) = delete;

	bool active(int player) const { return player >= 0 && player < 8 && players_[player] != nullptr; }
	int waves(int player) const { return active(player) ? players_[player]->waves : 0; }
	int threads(int player) const { return active(player) ? (int)players_[player]->threads.size() : 0; }
	int expansions(int player) const { return active(player) ? players_[player]->expansions : 0; }
	bool attacking(int player) const { return active(player) && players_[player]->attacking; }
	Director* director(int player) { return active(player) ? &players_[player]->dir : nullptr; }
	Squads* squads(int player) { return active(player) ? &players_[player]->sq : nullptr; }

	void start(int player, uint32_t script_id, xy pt = {0, 0}, rect area = {{0, 0}, {0, 0}}) {
		if (player < 0 || player >= 8) return;
		const AiScriptBin::Entry* e = bin_.find(script_id); if (!e) return;
		auto& pa = ensure_player(player);
		if ((int)pa.threads.size() < kMaxThreads) {
			Thread t; t.bank = e->bank; t.pc = e->offset; t.town_pos = pt; t.area = area;
			pa.threads.push_back(std::move(t));
		}
	}

	// Once per simulation frame.
	void tick() {
		const int now = g_.frame();
		for (int p = 0; p < 8; ++p) {
			if (!players_[p]) continue;
			if (g_.st().players[p].victory_state != 0) continue;
			PlayerAi& pa = *players_[p];
			const size_t n = pa.threads.size();
			for (size_t i = 0; i < n; ++i) step_thread(p, pa, i);
			pa.threads.erase(std::remove_if(pa.threads.begin(), pa.threads.end(), [](const Thread& t) { return t.dead; }), pa.threads.end());
			// panic trigger: town hall lost or badly damaged
			if (pa.panic_addr && !pa.panicked && now % 24 == 0) {
				bool danger = false; int halls = 0;
				for (unit_t& u : g_.st().player_units[p]) if (tech::satisfies(u.unit_type->id, pa.dir.race_kit().hall) && !g_.fn().unit_dying(&u)) {
					++halls; if (u.hp * 2 < u.unit_type->hitpoints) danger = true; }
				if ((pa.seen_hall && halls == 0) || danger) {
					pa.panicked = true;
					if ((int)pa.threads.size() < kMaxThreads) { Thread nt; nt.bank = pa.panic_bank; nt.pc = pa.panic_addr; pa.threads.push_back(std::move(nt)); }
				}
				if (halls > 0) pa.seen_hall = true;
			}
			// attack wave finish / return to base
			if (pa.attacking && now % 24 == 0) {
				int alpha = pa.sq.size(Squads::kAlpha);
				if (alpha == 0 || alpha * 4 <= pa.wave_size || now - pa.wave_start >= 120 * 24) {
					pa.attacking = false;
					if (alpha > 0) pa.sq.order(Squads::kAlpha, Squads::kDefend, {0, 0});
				}
			}
			pa.dir.tick();
			pa.sq.tick();
		}
	}

	uint32_t hash() const {
		uint32_t v = 2166136261u; auto add = [&](uint32_t x) { v ^= x; v *= 16777619u; };
		for (int p = 0; p < 8; ++p) {
			if (!players_[p]) { add(0); continue; }
			const PlayerAi& pa = *players_[p];
			add(1); add((uint32_t)pa.threads.size());
			for (const auto& t : pa.threads) {
				add(t.bank); add(t.pc); add((uint32_t)t.wait); add(t.wait_kind); add(t.wait_unit); add(t.wait_count);
				add((uint32_t)t.stack.size()); for (uint16_t s : t.stack) add(s);
			}
			add((uint32_t)pa.attack_plan.size()); for (const auto& [u, c] : pa.attack_plan) { add(u); add((uint32_t)c); }
			add(pa.attacking); add((uint32_t)pa.waves); add((uint32_t)pa.wave_start); add((uint32_t)pa.wave_size);
			add((uint32_t)pa.expansions); add(pa.target_exp); add(pa.campaign); add(pa.default_build);
			add(pa.panic_addr); add(pa.panicked); add((uint32_t)pa.dir.worker_cap());
		}
		return v;
	}

private:
	enum WaitKind : uint8_t { kWaitNone = 0, kWaitBuild = 1, kWaitBuildStart = 2, kWaitForce = 3, kWaitUpgrades = 4, kWaitFinishAttack = 5 };
	struct Thread {
		uint8_t bank = 0; uint16_t pc = 0;
		std::vector<uint16_t> stack;
		int wait = 0;
		uint8_t wait_kind = kWaitNone; uint16_t wait_unit = 0; uint8_t wait_count = 0;
		bool killable = false, dead = false;
		xy town_pos{0, 0}; rect area{{0, 0}, {0, 0}};
	};
	struct PlayerAi {
		Director dir; Squads sq;
		std::vector<Thread> threads;
		std::map<uint16_t, int> attack_plan, define_max;
		bool attacking = false, target_exp = false, campaign = false, default_build = true, panicked = false, seen_hall = false;
		int wave_start = 0, wave_size = 0, waves = 0, expansions = 0, max_force = 0;
		uint16_t panic_addr = 0; uint8_t panic_bank = 0;
		PlayerAi(Game& g, int p) : dir(g, p), sq(g, nullptr, p) {
			dir.on_produced = [this](unit_t* u, int s) { sq.join(u, s); };
		}
	};

	Game& g_; const AiScriptBin& bin_; Mission* m_;
	std::array<std::unique_ptr<PlayerAi>, 8> players_;

	PlayerAi& ensure_player(int p) {
		if (!players_[p]) players_[p] = std::make_unique<PlayerAi>(g_, p);
		return *players_[p];
	}
	static int64_t dist2(xy a, xy b) { int64_t dx = a.x - b.x, dy = a.y - b.y; return dx * dx + dy * dy; }
	bool same_unit(const unit_t* u, uint16_t id) const {
		int t = (int)u->unit_type->id;
		if (t == (int)id) return true;
		if (id == (uint16_t)UnitTypes::Terran_Siege_Tank_Tank_Mode && t == (int)UnitTypes::Terran_Siege_Tank_Siege_Mode) return true;
		return tech::satisfies(u->unit_type->id, (UnitTypes)id);
	}
	int count_units(int p, uint16_t uid, bool completed_only) {
		int n = 0;
		for (unit_t& u : g_.st().player_units[p]) {
			if (g_.fn().unit_dying(&u)) continue;
			if (same_unit(&u, uid) && (!completed_only || g_.fn().u_completed(&u))) ++n;
		}
		return n;
	}
	bool hostile_owns(int me, uint16_t uid) {
		for (int p = 0; p < 8; ++p) {
			if (p == me || g_.st().alliances[me][p] != 0) continue;
			if (count_units(p, uid, false) > 0) return true;
		}
		return false;
	}
	int primary_enemy(int me) {
		for (int p = 0; p < 8; ++p) {
			int c = g_.st().players[p].controller;
			if (p != me && g_.st().alliances[me][p] == 0 && (c == player_t::controller_occupied || c == player_t::controller_computer_game) && g_.st().players[p].victory_state == 0)
				return p;
		}
		return me == g_.owner() ? g_.enemy() : g_.owner();
	}
	xy base_pos(int p) {
		for (unit_t& u : g_.st().player_units[p]) if (g_.fn().ut_resource_depot(&u) && !g_.fn().unit_dying(&u)) return u.sprite->position;
		for (unit_t& u : g_.st().player_units[p]) if (!g_.fn().unit_dying(&u) && !g_.fn().us_hidden(&u)) return u.sprite->position;
		return g_.start_location(p);
	}
	xy pick_attack_target(int me, bool exp_pref) {
		xy from = base_pos(me);
		unit_t* best = nullptr; int64_t best_score = -1;
		if (exp_pref) {
			for (int p = 0; p < 8; ++p) {
				if (p == me || g_.st().alliances[me][p] != 0) continue;
				xy sl = g_.start_location(p);
				for (unit_t& u : g_.st().player_units[p]) {
					if (g_.fn().unit_dying(&u) || g_.fn().us_hidden(&u) || !g_.fn().ut_resource_depot(&u)) continue;
					int64_t d = dist2(u.sprite->position, sl);
					if (d > 256 * 256 && (!best || d > best_score)) { best = &u; best_score = d; }
				}
			}
		}
		if (!best) {
			for (int p = 0; p < 8; ++p) {
				if (p == me || g_.st().alliances[me][p] != 0) continue;
				for (unit_t& u : g_.st().player_units[p]) {
					if (g_.fn().unit_dying(&u) || g_.fn().us_hidden(&u) || g_.fn().ut_turret(&u) || g_.fn().ut_powerup(&u)) continue;
					int64_t d = dist2(u.sprite->position, from);
					if (!best || d < best_score) { best = &u; best_score = d; }
				}
			}
		}
		if (best) return best->sprite->position;
		return base_pos(primary_enemy(me));
	}
	int capped(const PlayerAi& pa, uint16_t uid, int want) const {
		auto it = pa.define_max.find(uid);
		return it != pa.define_max.end() && it->second > 0 ? std::min(want, it->second) : want;
	}
	void request_unit(PlayerAi& pa, uint16_t uid, int count, bool maintain, int squad, bool front) {
		if (count <= 0) return;
		if (uid == (uint16_t)pa.dir.race_kit().worker) {
			if (pa.dir.worker_cap() >= 0) pa.dir.set_worker_cap(std::max(pa.dir.worker_cap(), count));
			return;
		}
		pa.dir.set_goal(tech::Kind::unit, (int)uid, capped(pa, uid, count), maintain, squad, front);
	}
	void draft_attackers(PlayerAi& pa) {
		auto bravo = pa.sq.members(Squads::kBravo);
		auto alpha = pa.sq.members(Squads::kAlpha);
		for (const auto& [uid, want] : pa.attack_plan) {
			int have = 0; for (unit_t* u : alpha) if (same_unit(u, uid)) ++have;
			for (unit_t* u : bravo) {
				if (have >= want) break;
				if (same_unit(u, uid)) { pa.sq.join(u, Squads::kAlpha); ++have; }
			}
		}
		if (pa.sq.size(Squads::kAlpha) == 0 && !bravo.empty()) {
			size_t take = std::max<size_t>(1, bravo.size() / 2);
			for (size_t i = 0; i < take && i < bravo.size(); ++i) pa.sq.join(bravo[i], Squads::kAlpha);
		}
	}
	void launch_attack(int me, PlayerAi& pa) {
		draft_attackers(pa);
		int n = pa.sq.size(Squads::kAlpha);
		if (n > 0) {
			xy target = pick_attack_target(me, pa.target_exp);
			pa.sq.order(Squads::kAlpha, Squads::kAttack, target);
			pa.attacking = true; pa.wave_start = g_.frame(); pa.wave_size = n; ++pa.waves;
		}
		pa.target_exp = false;
	}
	void arm_silo(int p) {
		for (unit_t& u : g_.st().player_units[p]) {
			if (!g_.fn().unit_is(&u, UnitTypes::Terran_Nuclear_Silo) || g_.fn().unit_dying(&u) || u.building.silo.nuke) continue;
			unit_t* n = g_.fn().create_unit(g_.fn().get_unit_type(UnitTypes::Terran_Nuclear_Missile), u.sprite->position, p);
			if (n) { g_.fn().finish_building_unit(n); g_.fn().complete_unit(n); g_.fn().hide_unit(n); u.building.silo.nuke = n; u.building.silo.ready = true; n->connected_unit = &u; }
			break;
		}
	}

	void step_thread(int p, PlayerAi& pa, size_t idx) {
		Thread& t = pa.threads[idx];
		if (t.dead) return;
		if (t.wait > 0) { --t.wait; return; }
		if (t.wait_kind != kWaitNone) {
			bool ready = false;
			if (t.wait_kind == kWaitBuild) ready = count_units(p, t.wait_unit, true) >= t.wait_count;
			else if (t.wait_kind == kWaitBuildStart) ready = count_units(p, t.wait_unit, false) >= t.wait_count;
			else if (t.wait_kind == kWaitForce) ready = count_units(p, t.wait_unit, true) >= t.wait_count;
			else if (t.wait_kind == kWaitUpgrades) ready = !pa.dir.has_pending_upgrades();
			else if (t.wait_kind == kWaitFinishAttack) ready = !pa.attacking;
			if (!ready) return;
			t.wait_kind = kWaitNone;
		}
		const auto& d = bin_.bank(t.bank);
		for (int steps = 0; steps < kMaxSteps && !t.dead; ++steps) {
			if (t.pc >= d.size()) { t.dead = true; return; }
			uint8_t op = d[t.pc++];
			auto u8 = [&]() -> uint8_t { return t.pc < d.size() ? d[t.pc++] : 0; };
			auto u16 = [&]() -> uint16_t { uint8_t lo = u8(), hi = u8(); return (uint16_t)(lo | (hi << 8)); };
			auto u32 = [&]() -> uint32_t { uint16_t lo = u16(), hi = u16(); return (uint32_t)lo | ((uint32_t)hi << 16); };
			auto can_make = [&](uint16_t uid) {
				const tech::Item* it = tech::find(tech::Kind::unit, (int)uid);
				return it && tech::race_of(it) == pa.dir.race_kit().race;
			};
			auto spawn_thread = [&](uint16_t addr) {
				if ((int)pa.threads.size() < kMaxThreads) {
					Thread nt; nt.bank = t.bank; nt.pc = addr; nt.town_pos = t.town_pos; nt.area = t.area;
					pa.threads.push_back(std::move(nt)); // note: may reallocate pa.threads!
				}
			};
			switch (op) {
			case 0x00: t.pc = u16(); break; // goto
			case 0x01: { uint16_t u = u16(), a = u16(); if (count_units(p, u, false) == 0) t.pc = a; break; } // notowns_jump
			case 0x02: { t.wait = (int)u16(); return; } // wait
			case 0x03: case 0x04: break; // start_town / start_area_town
			case 0x05: { uint8_t mx = u8(); uint16_t a = u16(); // expand
				if (pa.expansions < (int)mx) { ++pa.expansions; pa.dir.expand(); spawn_thread(a); return; } break; }
			case 0x06: { uint8_t cnt = u8(); uint16_t u = u16(); uint8_t prio = u8(); request_unit(pa, u, cnt, true, Squads::kBravo, prio >= 100); break; } // build
			case 0x07: { uint8_t lv = u8(); uint16_t upg = u16(); uint8_t prio = u8(); pa.dir.set_goal(tech::Kind::upgrade, upg, lv, false, Squads::kBravo, prio >= 80); break; } // upgrade
			case 0x08: { uint16_t tk = u16(); uint8_t prio = u8(); pa.dir.set_goal(tech::Kind::research, tk, 1, false, Squads::kBravo, prio >= 80); break; } // tech
			case 0x09: { uint8_t cnt = u8(); uint16_t u = u16(); // wait_build
				if (can_make(u) && count_units(p, u, true) < cnt) { t.wait_kind = kWaitBuild; t.wait_unit = u; t.wait_count = cnt; return; } break; }
			case 0x0a: { uint8_t cnt = u8(); uint16_t u = u16(); // wait_buildstart
				if (can_make(u) && count_units(p, u, false) < cnt) { t.wait_kind = kWaitBuildStart; t.wait_unit = u; t.wait_count = cnt; return; } break; }
			case 0x0b: pa.attack_plan.clear(); break; // attack_clear
			case 0x0c: case 0x60: { uint8_t cnt = u8(); uint16_t u = u16(); // attack_add / easy_attack
				pa.attack_plan[u] += cnt; break; }
			case 0x0d: { // attack_prepare: queue a finite batch for each wave unit we are still short of
				for (const auto& [u, cnt] : pa.attack_plan) {
					int need = capped(pa, u, cnt) - count_units(p, u, false);
					if (need > 0) pa.dir.set_goal(tech::Kind::unit, (int)u, need, /*maintain=*/false, Squads::kAlpha, /*front=*/true);
				}
				draft_attackers(pa); break; }
			case 0x0e: case 0x64: launch_attack(p, pa); break; // attack_do / quick_attack
			case 0x0f: case 0x12: case 0x35: break; // wait_secure / wait_bunkers / wait_turrets
			case 0x10: pa.dir.expand(); break; // capt_expand
			case 0x11: request_unit(pa, (uint16_t)UnitTypes::Terran_Bunker, 1, true, Squads::kBravo, false); break; // build_bunkers
			case 0x34: request_unit(pa, (uint16_t)UnitTypes::Terran_Missile_Turret, 1, true, Squads::kBravo, false); break; // build_turrets
			case 0x13: case 0x14: case 0x15: case 0x16: { uint8_t cnt = u8(); uint16_t u = u16(); // defensebuild_*
				request_unit(pa, u, std::min<int>(cnt, 4), true, Squads::kBravo, false); break; }
			case 0x17: case 0x18: case 0x19: case 0x1a: (void)u8(); (void)u16(); break; // defenseuse_*
			case 0x1b: case 0x1c: case 0x1d: case 0x1e: break; // defenseclear_*
			case 0x1f: { uint8_t mode = u8(); // send_suicide
				xy target = pick_attack_target(p, false);
				for (unit_t& u : g_.st().player_units[p]) if (!g_.fn().ut_building(&u) && g_.fn().u_can_move(&u) && !g_.fn().unit_dying(&u)) pa.sq.join(&u, Squads::kAlpha);
				pa.sq.order(Squads::kAlpha, Squads::kAttack, target); (void)mode; break; }
			case 0x20: case 0x21: case 0x25: case 0x26: case 0x29: case 0x2a: case 0x2f:
			case 0x50: case 0x51: case 0x55: case 0x56: case 0x59: case 0x5a: case 0x65: case 0x67: case 0x68: break; // standalone utility opcodes
			case 0x22: (void)u8(); break; // default_min
			case 0x23: pa.default_build = false; pa.dir.set_worker_cap(std::max(0, pa.dir.worker_cap())); break; // defaultbuild_off
			case 0x24: case 0x28: case 0x61: t.dead = true; return; // stop / fatal_error / kill_thread
			case 0x27: { uint16_t a = u16(); while (t.pc < d.size() && d[t.pc]) ++t.pc; if (t.pc < d.size()) ++t.pc; t.pc = a; break; } // debug
			case 0x2b: case 0x2c: case 0x32: case 0x33: case 0x5b: case 0x5c: case 0x66: case 0x6e: break; // transports / farms / implode / guard_all / fake_nuke / help_iftrouble
			case 0x2d: case 0x3b: case 0x43: case 0x4f: (void)u8(); break; // nuke_rate / get_oldpeons / creep / set_attacks
			case 0x2e: pa.max_force = (int)u16(); break; // max_force
			case 0x30: { uint8_t ch = u8(); uint16_t a = u16(); if ((int)(g_.fn().lcg_rand(14) & 0xff) < (int)ch) t.pc = a; break; } // random_jump
			case 0x31: { uint8_t mins = u8(); uint16_t a = u16(); if (g_.frame() >= (int)mins * 60 * Mission::kSecond) t.pc = a; break; } // time_jump
			case 0x36: pa.default_build = true; pa.dir.set_worker_cap(-1); break; // default_build
			case 0x37: case 0x3f: case 0x4a: (void)u16(); break; // harass_factor / guard_resources / scout_with
			case 0x38: pa.campaign = true; break; // start_campaign
			case 0x39: { uint16_t ta = u16(), za = u16(), pra = u16(); // race_jump
				race_t r = g_.st().players[primary_enemy(p)].race;
				t.pc = r == race_t::zerg ? za : r == race_t::protoss ? pra : ta; break; }
			case 0x3a: case 0x49: case 0x6f: case 0x70: (void)u8(); (void)u16(); break; // region_size / rush / allies_watch / try_townpoint
			case 0x3c: { uint16_t a = u16(); if (g_.fn().is_reachable(base_pos(p), base_pos(primary_enemy(p)))) t.pc = a; break; } // groundmap_jump
			case 0x3d: (void)u16(); (void)u8(); break; // place_guard
			case 0x3e: case 0x4e: { uint8_t cnt = u8(); uint16_t u = u16(); // wait_force / wait_train
				request_unit(pa, u, cnt, true, Squads::kAlpha, false);
				if (can_make(u) && count_units(p, u, true) < cnt) { t.wait_kind = kWaitForce; t.wait_unit = u; t.wait_count = cnt; return; } break; }
			case 0x40: { uint16_t a = u16(); if (t.stack.size() < 16) { t.stack.push_back(t.pc); t.pc = a; } break; } // call
			case 0x41: { if (t.stack.empty()) { t.dead = true; return; } t.pc = t.stack.back(); t.stack.pop_back(); break; } // return
			case 0x42: (void)u16(); break; // eval_harass
			case 0x44: pa.panic_addr = u16(); pa.panic_bank = t.bank; break; // panic
			case 0x45: { uint8_t cnt = u8(); uint16_t u = u16(); request_unit(pa, u, cnt, true, Squads::kBravo, false); break; } // player_need
			case 0x46: case 0x4c: { uint8_t cnt = u8(); uint16_t u = u16(); request_unit(pa, u, cnt, true, Squads::kAlpha, false); break; } // do_morph / train
			case 0x47: if (pa.dir.has_pending_upgrades()) { t.wait_kind = kWaitUpgrades; return; } break; // wait_upgrades
			case 0x48: { uint16_t a = u16(); spawn_thread(a); return; } // multirun (return so vector reallocation cannot invalidate t)
			case 0x4b: { uint8_t cnt = u8(); uint16_t u = u16(); pa.define_max[u] = cnt; break; } // define_max
			case 0x4d: pa.target_exp = true; break; // target_expansion
			case 0x52: { if (g_.st().current_minerals[p] < 500) g_.st().current_minerals[p] += 2000; if (g_.st().current_gas[p] < 500) g_.st().current_gas[p] += 2000; break; } // give_money
			case 0x53: { uint8_t cnt = u8(), mn = u8(); uint16_t u = u16(); pa.attack_plan[u] += std::max<int>(cnt, mn); break; } // prep_down
			case 0x54: { uint16_t mn = u16(), gs = u16(), a = u16(); if (g_.st().current_minerals[p] >= (int)mn && g_.st().current_gas[p] >= (int)gs) t.pc = a; break; } // resources_jump
			case 0x57: { uint8_t who = u8(); if (who < 8) g_.st().shared_vision[who] |= 1u << p; break; } // sharedvision_on
			case 0x58: { uint8_t who = u8(); if (who < 8) g_.st().shared_vision[who] &= ~(1u << p); break; } // sharedvision_off
			case 0x5d: { uint16_t u = u16(), a = u16(); if (hostile_owns(p, u)) t.pc = a; break; } // enemyowns_jump
			case 0x5e: { uint16_t mn = u16(), gs = u16(), a = u16();
				for (int q = 0; q < 8; ++q) if (q != p && g_.st().alliances[p][q] == 0 && g_.st().current_minerals[q] >= (int)mn && g_.st().current_gas[q] >= (int)gs) { t.pc = a; break; } break; }
			case 0x5f: { uint8_t cmp = u8(), val = u8(); uint16_t a = u16(); int dif = 1; // normal
				if ((cmp == 0 && dif < val) || (cmp == 1 && dif > val) || (cmp == 2 && dif == val)) t.pc = a; break; }
			case 0x62: t.killable = true; break; // killable
			case 0x63: if (pa.attacking) { t.wait_kind = kWaitFinishAttack; return; } break; // wait_finishattack
			case 0x69: (void)u32(); break; // set_randomseed
			case 0x6a: { uint16_t u = u16(), a = u16(); if (count_units(p, u, false) > 0) t.pc = a; break; } // if_owned
			case 0x6b: arm_silo(p); break; // create_nuke
			case 0x6c: { uint16_t u = u16(), x = u16(), y = u16(); if (u < 228) g_.fn().trigger_create_unit(g_.fn().get_unit_type((UnitTypes)u), xy{(int)x, (int)y}, p); break; } // create_unit
			case 0x6d: { uint16_t x = u16(), y = u16(); // nuke_pos
				for (unit_t& u : g_.st().player_units[p]) if (g_.fn().unit_is_ghost(&u) && !g_.fn().unit_dying(&u)) { g_.fn().set_unit_order(&u, g_.fn().get_order_type(Orders::NukePaint), xy{(int)x, (int)y}); break; } break; }
			default: t.dead = true; return;
			}
		}
	}
};

} // namespace fp
