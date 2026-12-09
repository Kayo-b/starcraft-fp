// Live melee game over OpenBW: set up players on a stock melee map, step the simulation and issue orders
// for the human player through OpenBW's action API. No rendering or SDL here.
//
// Every command of the human player goes through command()/custom() as OpenBW replay-format bytes: a single-player
// game applies it at once; a two-player game (open_net, fp_net.h) sends it to both games, which apply it on the same
// frame, `latency` frames later. Code that changes the simulation any other way must run inside a frame step, in
// both players' games alike (Fps::tick does).
//
// Every command of either player is applied in one place (apply), so a game can be recorded there and played back
// (record, open_recording; fp_replay.h). A two-player game sends OpenBW's own commands as one of our messages too
// (kChanCmd): OpenBW's sync layer applies its standard commands where we cannot see them.
//
// Not covered: computer opponents (OpenBW has no AI), campaign/UMS map triggers.
#pragma once
#include "bwgame.h"
#include "actions.h"
#include "dir_loader.h"
#include "fp_chk.h"
#include "fp_net.h"
#include "fp_replay.h"
#include <array>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace fp {
using namespace bwgame;

class Game {
public:
	// Custom message channels (first byte of a custom command).
	enum : uint8_t { kChanGame = 1, kChanFps = 2, kChanCmd = 3 };
	enum : uint8_t { kHello = 1, kHash = 2 };
	static constexpr int kProtocol = 16;  // bump when commands, the lobby or the simulation-side code change incompatibly
	// Every frame each game sends a hash of its state; the other compares it with its own for that frame (kept for the
	// last kHashRing frames). OpenBW's own check (sync.h, every 32 frames) drops the connection on a mismatch; this one
	// comes first and says why.
	static constexpr int kHashRing = 64;

	~Game() { leave(); }

	// human/enemy take the first two open or computer slots of the map. Both are ordinary human-style players
	// (OpenBW does not run AI); the enemy only acts if the caller issues orders for it.
	void open(const std::string& data_dir, const std::string& map, race_t human_race, race_t enemy_race, uint32_t seed = 1, bool fps = false) {
		reset(); player_ = std::make_unique<game_player>();
		player_->init(dir_loader(data_dir));
		state& st = player_->st();
		game_load_functions load(st);
		int slots[2] = {-1, -1}; int found = 0;
		load.load_map_file(map, [&]() {
			if (fps) { // "use map settings": the map's own (neutral) units only, no bases or workers, no melee triggers
				load.setup_info.victory_condition = 0; load.setup_info.starting_units = 0; load.setup_info.tournament_mode = 0;
			} else {
				load.setup_info.victory_condition = 1;  // melee: runs the standard melee triggers
				load.setup_info.starting_units = 2;     // not "use map settings"; base + workers are created per slot
				load.setup_info.tournament_mode = 0;
				load.setup_info.resource_type = 1;      // fixed starting minerals
				load.setup_info.starting_minerals = 50;
			}
			for (int i = 0; i < 8; ++i) {
				int c = st.players[i].controller;
				if (found < 2 && (c == player_t::controller_open || c == player_t::controller_computer || c == player_t::controller_occupied || c == player_t::controller_computer_game)) {
					slots[found++] = i;
					st.players[i].controller = player_t::controller_occupied;
					st.players[i].race = found == 1 ? human_race : enemy_race;
					st.players[i].force = found;
				} else if (c != player_t::controller_neutral) {
					st.players[i].controller = player_t::controller_closed;
				}
			}
			for (int i = 8; i < 12; ++i) st.players[i].force = 0;
			st.lcg_rand_state = seed;
			capture(fps ? 2 : 1);
		}, true);
		if (found < 2) error("map has fewer than two player slots");
		owner_ = slots[0]; enemy_ = slots[1]; map_crc_ = file_crc(map); captured(map, "", "");
		action_st_ = std::make_unique<action_state>();
		own_act_ = std::make_unique<action_functions>(st, *action_st_); act_ = own_act_.get();
	}

	// A Use Map Settings game (fp_mission.h): the map's own players, races, forces, units, locations, strings and triggers.
	// The local player takes the first human slot; other human slots are closed; computer slots stay computer players (they
	// act only through their triggers: OpenBW has no AI). "User select" and "random" races become Terran. `chk`: a scenario
	// to load instead of the map file's (tests); the map path still names it.
	void open_mission(const std::string& data_dir, const std::string& map, uint32_t seed = 1, const std::vector<uint8_t>* chk = nullptr) {
		reset(); player_ = std::make_unique<game_player>();
		player_->init(dir_loader(data_dir));
		state& st = player_->st();
		game_load_functions load(st);
		int human = -1, other = -1;
		// The races the map sets (SIDE) and any Rescue Passive slots (OWNR == 3): OpenBW makes open/computer slots
		// "user select" by setup time and throws on Rescue Passive units, so rescue slots are recorded in rescue_mask_
		// and rewritten in-memory to computer slots for OpenBW while Mission runs their passive/rescue behaviour.
		std::array<int, 12> side; side.fill(5);
		bool has_forc = false;
		rescue_mask_ = 0;
		std::vector<uint8_t> patched;
		{ fp::chk::Scenario sc = chk ? fp::chk::Scenario::parse(chk->data(), chk->size()) : fp::chk::Scenario::from_map(map);
		  if (auto* sd = sc.find("SIDE")) for (size_t i = 0; i < 12 && i < sd->size(); ++i) side[i] = (*sd)[i];
		  if (auto* fc = sc.find("FORC")) has_forc = fc->size() >= 8;
		  if (auto* ow = sc.find("OWNR")) for (size_t i = 0; i < 8 && i < ow->size(); ++i) if ((*ow)[i] == fp::chk::kRescue) { rescue_mask_ |= (uint8_t)(1u << i); (*ow)[i] = fp::chk::kComputer; }
		  if (rescue_mask_) patched = sc.bytes(); }
		auto setup = [&]() {
			load.setup_info.victory_condition = 0; load.setup_info.starting_units = 0; load.setup_info.tournament_mode = 0;
			// CHK FORC stores 0-based force indices (0..3), whereas OpenBW's trigger_players_pred, alliance setup and Mission expect 1..4.
			if (has_forc) for (int i = 0; i < 8; ++i) st.players[i].force = st.players[i].force < 4 ? st.players[i].force + 1 : 0;
			for (int i = 0; i < 8; ++i) {
				int c = st.players[i].controller;
				if (c == player_t::controller_open || c == player_t::controller_occupied) {
					if (human < 0) { human = i; st.players[i].controller = player_t::controller_occupied; }
					else st.players[i].controller = player_t::controller_closed;
				} else if (c == player_t::controller_computer || c == player_t::controller_computer_game) {
					st.players[i].controller = player_t::controller_computer_game; if (other < 0 && !(rescue_mask_ & (1u << i))) other = i;
				}
				if (st.players[i].controller == player_t::controller_occupied || st.players[i].controller == player_t::controller_computer_game)
					st.players[i].race = side[i] >= 0 && side[i] <= 2 ? (race_t)side[i] : race_t::terran;
			}
			st.lcg_rand_state = seed;
			// Computer players act through triggers, fp_aiscript.h and fp_behavior.h (OpenBW has no AI): their units idle
			// as a human player's do, and flag 0x800 (mission carryable powerups) is cleared so OpenBW does not abort.
			for (auto& t : const_cast<game_state&>(*st.game).unit_types.vec) {
				t.computer_ai_idle = t.human_ai_idle;
				t.flags = (unit_type_t::flags_t)((uint32_t)t.flags & ~0x800u);
			}
			capture(3);
		};
		if (!patched.empty()) load.load_map_data(patched.data(), patched.size(), setup, true);
		else if (chk) { std::vector<uint8_t> data(*chk); load.load_map_data(data.data(), data.size(), setup, true); }
		else load.load_map_file(map, setup, true);
		if (human < 0) error("the map has no human player slot for you");
		// Standard StarCraft UMS initial alliances (OpenBW only initializes self and slot 11):
		//  - Neutral and Rescue Passive slots start neutral (non-hostile) to everyone.
		//  - Computer players start allied with each other unless a trigger sets them to Enemy.
		//  - Forces with the Allies flag (0x02) ally their members (0x04: allied victory), and Shared Vision (0x08) shares vision.
		for (int a = 0; a < 8; ++a) {
			int ca = st.players[a].controller;
			bool neut_a = ca == player_t::controller_neutral || (rescue_mask_ & (1u << a)) != 0;
			if (neut_a) for (int b = 0; b < 12; ++b) { st.alliances[a][b] = 1; st.alliances[b][a] = 1; }
			for (int b = 0; b < 8; ++b) {
				if (a == b) continue;
				int cb = st.players[b].controller;
				bool neut_b = cb == player_t::controller_neutral || (rescue_mask_ & (1u << b)) != 0;
				if (!neut_a && !neut_b && ca == player_t::controller_computer_game && cb == player_t::controller_computer_game)
					st.alliances[a][b] = 1;
				int fa = st.players[a].force;
				if (fa >= 1 && fa <= 4 && fa == st.players[b].force) {
					uint8_t fl = st.game->forces[fa - 1].flags;
					if (fl & 2) st.alliances[a][b] = (fl & 4) ? 2 : 1;
					if (fl & 8) st.shared_vision[a] |= (1u << b);
				}
			}
		}
		owner_ = human; enemy_ = other >= 0 ? other : (human == 0 ? 1 : 0); map_crc_ = chk ? 0 : file_crc(map); captured(map, "", "");
		action_st_ = std::make_unique<action_state>();
		own_act_ = std::make_unique<action_functions>(st, *action_st_); act_ = own_act_.get();
	}

	// Two-player melee game (fp_net.h): blocks in the lobby until the host starts it; throws if the lobby gives up.
	// `settings`: a hash of everything else that changes the simulation (e.g. FPS tuning); both players must agree.
	void open_net(const std::string& data_dir, const std::string& map, race_t race, const NetOptions& o, const std::function<void(const std::string&)>& status, uint32_t settings = 0) {
		reset(); player_ = std::make_unique<game_player>();
		player_->init(dir_loader(data_dir));
		state& st = player_->st();
		action_st_ = std::make_unique<action_state>();
		net_ = std::make_unique<Net>();
		sync_functions& sf = net_->attach(st, *action_st_); act_ = &sf;
		sf.on_custom_action = [this](int slot, data_loading::data_reader_le& r) { on_custom(slot, r); };
		game_load_functions load(st);
		load.load_map_file(map, [&]() {
			if (!net_->lobby(load, race, o, status)) error("%s", net_->error().c_str());
			int f = 0; // each player in a force of their own (no shared vision); the slots are the same in both games here
			for (int i = 0; i < 12; ++i) st.players[i].force = i < 8 && st.players[i].controller == player_t::controller_occupied ? ++f : 0;
			capture(0);
		}, true);
		owner_ = net_->local_slot(); enemy_ = net_->peer_slot();
		if (owner_ < 0 || enemy_ < 0) error("the game started without two players");
		settings_ = settings; map_crc_ = file_crc(map); captured(map, o.name, net_->peer_name());
		ActionWriter w; w.u8(kChanGame).u8(kHello).u8(kProtocol).u8(net_->latency()).u32(map_crc_).u32(settings_);
		custom(w);
	}

	// A recorded game (fp_replay.h), to be stepped again: the same setup, then the recorded commands on their frames.
	// map: where the map file is now ("": where it was when recording). Throws if the recording does not fit.
	void open_recording(const std::string& data_dir, const std::string& path, const std::string& map = "") {
		reset(); auto rec = std::make_unique<Recording>(); rec->load(path);
		const RecordingSetup& s = rec->setup(); std::string m = map.empty() ? s.map : map;
		if (s.protocol != (uint32_t)kProtocol) error("the recording was made by another version of this program (protocol %d; this one: %d)", (int)s.protocol, kProtocol);
		if (file_crc(m) != s.map_crc) error("the map file %s is not the one the game was recorded on (or is missing; --game MAP names it)", m.c_str());
		player_ = std::make_unique<game_player>(); player_->init(dir_loader(data_dir));
		state& st = player_->st(); game_load_functions load(st);
		load.load_map_file(m, [&]() {
			if (s.mode == 2) { load.setup_info.victory_condition = 0; load.setup_info.starting_units = 0; load.setup_info.tournament_mode = 0; }
			else { load.setup_info.victory_condition = 1; load.setup_info.starting_units = 2; load.setup_info.tournament_mode = 0; load.setup_info.resource_type = 1; load.setup_info.starting_minerals = 50; }
			st.players = s.players; st.lcg_rand_state = s.seed;
		}, true);
		owner_ = s.owner; enemy_ = s.enemy; map_crc_ = s.map_crc; setup_ = s;
		action_st_ = std::make_unique<action_state>();
		own_act_ = std::make_unique<action_functions>(st, *action_st_); act_ = own_act_.get();
		play_ = std::move(rec); play_pos_ = 0;
	}
	// Record this game from now on (call right after open/open_net, before any command). settings: the FPS layer's, for
	// playback (Recording::setup().settings). False if the file cannot be written.
	bool record(const std::string& path, const std::vector<int32_t>& settings) {
		RecordingSetup s = setup_; s.settings = settings; rec_ = std::make_unique<RecordingWriter>();
		if (!rec_->open(path, s)) { rec_.reset(); return false; }
		return true;
	}
	std::string recording_path() const { return rec_ ? rec_->path() : std::string(); }
	// Playback: the recording, and whether it is over (the game stepped as far as the recording goes).
	bool playing() const { return play_ != nullptr; }
	const Recording* recording() const { return play_.get(); }
	bool playback_done() const { return play_ && (play_pos_ >= play_->records().size() || play_->records()[play_pos_].kind == 'e'); }

	// One simulation frame. Two-player game: false, with nothing changed, while the other player has not caught up,
	// and for good once the games disagree (failure()). Playback: false at the end and once it went its own way.
	bool step() {
		if (play_) return play_step();
		if (before_step_) before_step_();
		if (net_) {
			if (!failure_.empty()) return false;
			try { bool ok = net_->poll_frame(); note_leave(); if (!ok) return false; }
			catch (const std::exception& e) { failure_ = std::string("network: ") + e.what(); return false; }
			if (!failure_.empty()) return false; // a mismatch found by this frame's messages
		}
		static_cast<game_player&>(*player_).next_frame();
		if (after_frame_) after_frame_();
		if (net_ || rec_) { uint32_t h = state_hash(); if (net_) send_hash(h); if (rec_) rec_->hash(frame(), h); }
		return true;
	}
	int frame() { return player_->st().current_frame; }
	// The frame whose step applies a command given now: the next one in single player, `latency` frames on in a
	// two-player game (one more while this game waits for the other player's: its next frame is already announced).
	int command_frame() { return frame() + (net_ ? net_->latency() + (net_->announced() ? 1 : 0) : 1); }
	int owner() const { return owner_; }
	int enemy() const { return enemy_; }
	uint8_t rescue_mask() const { return rescue_mask_; } // mission slots whose OWNR was Rescue Passive (handled by Mission)
	state& st() { return player_->st(); }
	state_functions& fn() { return player_->funcs(); }
	action_functions& act() { return *act_; }
	game_player& player() { return *player_; }

	int minerals() { return st().current_minerals[owner_]; }
	int gas() { return st().current_gas[owner_]; }
	int supply_used() { return st().supply_used[owner_][(int)st().players[owner_].race].integer_part(); }
	int supply_available() { return st().supply_available[owner_][(int)st().players[owner_].race].integer_part(); }

	// ---- commands of the human player. Return whether OpenBW accepted them (two-player game: whether they were sent) ----
	bool select(unit_t* u) { return select_units(&u, 1, false); }
	bool select_add(unit_t* u) { return select_units(&u, 1, true); }
	bool select(const std::vector<unit_t*>& us, bool add = false) { return !us.empty() && select_units(us.data(), std::min<size_t>(us.size(), 12), add); } // at most 12, as StarCraft
	bool smart_order(xy pos, unit_t* target, bool queue = false) {
		ActionWriter w; w.u8(20).u16(pos.x).u16(pos.y).u16(uid(target)).u16((int)UnitTypes::None).u8(queue); return command(w);
	}
	bool order(Orders o, xy pos, unit_t* target, bool queue = false) {
		ActionWriter w; w.u8(21).u16(pos.x).u16(pos.y).u16(uid(target)).u16((int)UnitTypes::None).u8((int)o).u8(queue); return command(w);
	}
	bool stop() { ActionWriter w; w.u8(26).u8(0); return command(w); }
	bool hold() { ActionWriter w; w.u8(43).u8(0); return command(w); } // Hold Position, the selection
	// Commands as player p (fp_director.h, fp_squads.h, fp_ai.h): the local player's go out as commands (the network,
	// recordings); another player's (an AI: single player only) are applied directly, as that player.
	bool select_as(int p, const std::vector<unit_t*>& us) { if (p == owner_) return select(us); if (net_ || us.empty()) return false; std::vector<unit_t*> v(us.begin(), us.begin() + (long)std::min<size_t>(us.size(), 12)); return act_->action_select(p, v); }
	bool select_as(int p, unit_t* u) { return select_as(p, std::vector<unit_t*>{u}); }
	bool train_as(int p, UnitTypes t) { if (p == owner_) return train(t); return !net_ && act_->action_train(p, fn().get_unit_type(t)); }
	bool build_as(int p, Orders o, UnitTypes t, xy_t<size_t> tile) { if (p == owner_) return build(o, t, tile); return !net_ && act_->action_build(p, fn().get_order_type(o), fn().get_unit_type(t), tile); }
	bool research_as(int p, TechTypes t) { if (p == owner_) return research(t); return !net_ && act_->action_research(p, fn().get_tech_type(t)); }
	bool upgrade_as(int p, UpgradeTypes t) { if (p == owner_) return upgrade(t); return !net_ && act_->action_upgrade(p, fn().get_upgrade_type(t)); }
	bool order_as(int p, Orders o, xy pos, unit_t* target) { if (p == owner_) return order(o, pos, target); return !net_ && act_->action_order(p, fn().get_order_type(o), pos, target, nullptr, false); }
	bool smart_as(int p, xy pos, unit_t* target) { if (p == owner_) return smart_order(pos, target); return !net_ && act_->action_default_order(p, pos, target, nullptr, false); }
	bool hold_as(int p) { if (p == owner_) return hold(); return !net_ && act_->action_hold_position(p, false); }
	bool morph_as(int p, UnitTypes t) { if (p == owner_) return morph(t); return !net_ && act_->action_morph(p, fn().get_unit_type(t)); }
	bool morph_building_as(int p, UnitTypes t) { if (p == owner_) return morph_building(t); return !net_ && act_->action_morph_building(p, fn().get_unit_type(t)); }
	bool train_fighter_as(int p) { if (p == owner_) return train_fighter(); return !net_ && act_->action_train_fighter(p); }
	std::vector<unit_t*> selection_of(int p) { if (p == owner_) return selection(); std::vector<unit_t*> r; for (unit_t* u : act_->selected_units(p)) r.push_back(u); return r; }
	int supply_used(int p) { return st().supply_used[p][(int)st().players[p].race].integer_part(); }
	int supply_available(int p) { return st().supply_available[p][(int)st().players[p].race].integer_part(); }
	bool train(UnitTypes t) { ActionWriter w; w.u8(31).u16((int)t); return command(w); }
	bool build(Orders o, UnitTypes t, xy_t<size_t> tile) { ActionWriter w; w.u8(12).u8((int)o).u16((int)tile.x).u16((int)tile.y).u16((int)t); return command(w); }
	bool research(TechTypes t) { ActionWriter w; w.u8(48).u8((int)t); return command(w); }   // at the selected building
	// Zerg: the selected larvae (or a Hydralisk, a Mutalisk) morph into t; the selected building morphs into t (Lair, Hive,
	// Greater Spire, Sunken or Spore Colony). The selected Carrier or Reaver builds an Interceptor or Scarab.
	bool morph(UnitTypes t) { ActionWriter w; w.u8(35).u16((int)t); return command(w); }
	bool morph_building(UnitTypes t) { ActionWriter w; w.u8(53).u16((int)t); return command(w); }
	bool train_fighter() { ActionWriter w; w.u8(39); return command(w); }
	bool upgrade(UpgradeTypes t) { ActionWriter w; w.u8(50).u8((int)t); return command(w); } // at the selected building

	// The human player's selection. Two-player game: what this player last selected, until that command has been applied.
	std::vector<unit_t*> selection() {
		std::vector<unit_t*> r;
		if (net_ && frame() <= sel_frame_ + net_->latency() + 1) { for (unit_id id : sel_) if (unit_t* u = fn().get_unit(id)) r.push_back(u); return r; }
		for (unit_t* u : act_->selected_units(owner_)) r.push_back(u);
		return r;
	}
	unit_t* selected() { auto s = selection(); return s.empty() ? nullptr : s.front(); }

	// Raw command streams: OpenBW actions and our own custom messages (first byte: channel). Playback takes none.
	bool command(const ActionWriter& w) {
		if (play_) return false;
		ActionWriter c; c.u8(kChanCmd); for (size_t i = 0; i < w.n; ++i) c.u8(w.buf[i]);
		if (w.overflow || c.overflow) return false; // cut short: it would read as another command
		if (net_) { net_->send_custom(c); return true; }
		return apply(owner_, c.buf, c.n);
	}
	void custom(const ActionWriter& w) {
		if (play_ || w.overflow) return;
		if (net_) { net_->send_custom(w); return; }
		apply(owner_, w.buf, w.n);
	}
	// Receiver of kChanFps messages (slot = the player who sent it); runs inside the frame, in both games.
	void set_fps_handler(std::function<void(int slot, data_loading::data_reader_le&)> f) { fps_handler_ = std::move(f); }
	// Called at the start of every step() (two-player game: every attempt), to send input gathered since the last one.
	void set_before_step(std::function<void()> f) { before_step_ = std::move(f); }
	// More simulation state to cover in state_hash() (state kept outside OpenBW, e.g. the heroes' free movement).
	void set_hash_extra(std::function<uint32_t()> f) { hash_extra_ = std::move(f); }
	// The mission's trigger engine (fp_mission.h): runs inside step() right after OpenBW's frame (where OpenBW's own trigger
	// loop runs), and its state goes into the state hash next to the FPS layer's.
	void set_after_frame(std::function<void()> f) { after_frame_ = std::move(f); }
	void set_hash_mission(std::function<uint32_t()> f) { hash_mission_ = std::move(f); }

	// ---- two-player status ----
	bool net() const { return net_ != nullptr; }
	int latency() const { return net_ ? net_->latency() : 0; }
	double rtt_ms() const { return net_ ? net_->rtt_ms() : 0; }             // round trip during the game (0 before the first)
	double lobby_rtt_ms() const { return net_ ? net_->lobby_rtt_ms() : 0; } // what the latency was picked from (0: none measured)
	Net* network() { return net_.get(); }
	bool opponent_left() const { return net_ && net_->peers() < 2; }
	// The other player's game went away without leaving (connection lost, or OpenBW found the games out of sync).
	bool opponent_dropped() { return opponent_left() && st().players[enemy_].victory_state == 1; }
	std::string opponent_name() const { return net_ ? net_->peer_name() : std::string(); }
	int desync_frame() const { return desync_frame_; } // first frame whose state hashes differed, -1 while in sync
	const std::string& failure() const { return failure_; } // why this game stopped (settings differ, out of sync, network)
	// Whether player `me` fights units of `owner`: one of the eight players, not `me`, and not one `me` is allied with
	// (StarCraft's alliance table, which a mission's Set Alliance Status changes). Neutral units (player 12) never.
	bool hostile(int me, int owner) { return me >= 0 && me < 12 && owner >= 0 && owner < 8 && owner != me && st().alliances[me][owner] == 0; }
	bool won() { return fn().player_won(owner_); }
	bool lost() { return fn().player_defeated(owner_); }
	void leave() { stop_recording(); if (net_) net_->leave(); }
	void stop_recording() { if (rec_) { rec_->close(frame()); rec_.reset(); } }
	uint32_t state_hash() {
		uint32_t h = 2166136261u; auto add = [&](uint32_t v) { h ^= v; h *= 16777619u; };
		add(st().current_frame); add(st().lcg_rand_state);
		for (int i = 0; i < 12; ++i) { add(st().current_minerals[i]); add(st().current_gas[i]); }
		for (unit_t* u : ptr(st().visible_units)) {
			add((uint32_t)u->unit_type->id); add(u->owner); add(u->exact_position.x.raw_value); add(u->exact_position.y.raw_value);
			add((u->hp + u->shield_points).raw_value); add((uint32_t)u->order_type->id); add(u->ground_weapon_cooldown);
		}
		if (hash_extra_) add(hash_extra_());
		if (hash_mission_) add(hash_mission_());
		return h;
	}

	// Orders for any owner (used by the enemy AI): select the unit, then issue the order. Single player only.
	bool attack_as(int owner, unit_t* u, unit_t* target) { return act_->action_select(owner, u) && act_->action_default_order(owner, target->sprite->position, target, nullptr, false); }
	bool attack_move_as(int owner, unit_t* u, xy pos) { return act_->action_select(owner, u) && act_->action_order(owner, fn().get_order_type(Orders::AttackMove), pos, nullptr, nullptr, false); }
	// Create, finish, place and complete a unit, as OpenBW does for starting units (plain create_unit leaves a mobile unit
	// hidden at 10% HP). Returns nullptr, with nothing left behind, if the spot cannot hold the unit.
	// Changes the simulation directly: in a two-player game only from code both games run on the same frame.
	unit_t* spawn(UnitTypes t, xy pos, int owner) {
		unit_t* u = fn().create_unit(fn().get_unit_type(t), pos, owner);
		if (!u) return nullptr;
		fn().finish_building_unit(u);
		if (!fn().place_completed_unit(u)) { fn().destroy_unit(u); return nullptr; }
		fn().complete_unit(u);
		return u;
	}
	xy start_location(int owner) { return st().game->start_locations[owner]; }

	// First visible unit matching the predicate, or nullptr.
	template<typename F> unit_t* find(F&& pred) { for (auto u : ptr(st().visible_units)) if (pred(u)) return u; return nullptr; }
	template<typename F> int count(F&& pred) { int n = 0; for (auto u : ptr(st().visible_units)) if (pred(u)) ++n; return n; }
	// Nearest visible unit to (x,y) matching the predicate.
	template<typename F> unit_t* nearest(double x, double y, F&& pred) {
		unit_t* best = nullptr; double bd = 1e30;
		for (auto u : ptr(st().visible_units)) { if (!pred(u)) continue; double d = std::hypot(u->sprite->position.x - x, u->sprite->position.y - y); if (d < bd) { bd = d; best = u; } }
		return best;
	}

private:
	void reset() { leave(); after_frame_ = nullptr; hash_mission_ = nullptr; net_.reset(); own_act_.reset(); act_ = nullptr; action_st_.reset(); player_.reset(); failure_.clear(); desync_frame_ = -1; sel_.clear(); sel_frame_ = -1000; hashes_ = {};
		play_.reset(); play_pos_ = 0; left_noted_ = false; setup_ = {}; rescue_mask_ = 0; }
	int uid(unit_t* u) { return u ? (int)fn().get_unit_id(u).raw_value : 0; }
	bool select_units(unit_t* const* us, size_t n, bool add) {
		ActionWriter w; w.u8(add ? 10 : 9).u8((int)n);
		for (size_t i = 0; i < n; ++i) w.u16(uid(us[i]));
		if (net_) {
			if (!add) sel_.clear();
			for (size_t i = 0; i < n; ++i) { if (!us[i]) continue; unit_id id = fn().get_unit_id(us[i]); if (std::find(sel_.begin(), sel_.end(), id) == sel_.end()) sel_.push_back(id); }
			sel_frame_ = frame();
		}
		return command(w);
	}
	static uint32_t file_crc(const std::string& path) {
		std::ifstream f(path, std::ios::binary); std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)), {});
		return d.empty() ? 0 : data_loading::crc32_t()(d.data(), d.size());
	}
	void send_hash(uint32_t h) {
		hashes_[frame() % kHashRing] = {frame(), h};
		ActionWriter w; w.u8(kChanGame).u8(kHash).u32((uint32_t)frame()).u32(h); custom(w);
	}
	void on_custom(int slot, data_loading::data_reader_le& r) { apply(slot, r.ptr, (size_t)(r.end - r.ptr)); }
	// Every command of either player, as it takes effect (single player: at once; two players: inside the frame's step,
	// in both games; playback: from the recording). Recorded here, except the games' own talk (kChanGame).
	bool apply(int slot, const uint8_t* d, size_t n) {
		if (n == 0) return false;
		note_leave();
		int chan = d[0];
		if (rec_ && chan != kChanGame) rec_->action(frame(), slot, d, n);
		data_loading::data_reader_le r(d + 1, d + n);
		if (chan == kChanCmd) return act_->read_action(slot, r);
		if (chan == kChanFps) { if (fps_handler_) fps_handler_(slot, r); return true; }
		if (chan != kChanGame) { failure_ = "unknown message from the other player (different program versions?)"; return false; }
		int kind = r.get<uint8_t>();
		if (slot == owner_) return true; // our own hello/hash, echoed back
		if (kind == kHello) {
			int proto = r.get<uint8_t>(), lat = r.get<uint8_t>(); uint32_t crc = r.get<uint32_t>(), set = r.get<uint32_t>();
			if (proto != kProtocol) failure_ = "the other player runs a different version of this program";
			else if (lat != latency()) failure_ = format("the games disagree on the latency (%d and %d frames): the host's choice did not arrive", lat, latency()).c_str();
			else if (crc != map_crc_) failure_ = "the other player loaded a different map file";
			else if (set != settings_) failure_ = "the other player uses different game settings (--fire-rate / --range / --speed / --fps-move-shoot)";
		} else if (kind == kHash) {
			int f = (int)r.get<uint32_t>(); uint32_t h = r.get<uint32_t>();
			auto& mine = hashes_[f % kHashRing];
			if (mine.first == f && mine.second != h && desync_frame_ < 0) { desync_frame_ = f; failure_ = format("the games went out of sync at frame %d", f).c_str(); }
		}
		return true;
	}
	// The other game went away (it left, or its connection did): OpenBW applied "player left" (87) for it outside the
	// command stream; recorded as that command at this point of the stream. The reason follows from what it did: a player
	// who had not been defeated yet is now marked left (2) or dropped (1); otherwise the command changes nothing either way.
	void note_leave() {
		if (!net_ || left_noted_ || net_->peers() >= 2) return;
		left_noted_ = true;
		uint8_t d[3] = {kChanCmd, 87, (uint8_t)(st().players[enemy_].victory_state == 1 ? 6 : 0)};
		if (rec_) rec_->action(frame(), enemy_, d, 3);
	}
	// The setup as the lobby (or single player's setup) leaves it, inside the map load's setup callback: all a playback
	// needs to load the same game (open_recording).
	void capture(int mode) { setup_.mode = mode; setup_.players = player_->st().players; setup_.seed = player_->st().lcg_rand_state; }
	void captured(const std::string& map, const std::string& me, const std::string& them) {
		setup_.protocol = kProtocol; setup_.map = map; setup_.map_crc = map_crc_; setup_.owner = owner_; setup_.enemy = enemy_; setup_.names[0] = me; setup_.names[1] = them;
	}
	bool play_step() {
		if (!failure_.empty() || playback_done()) return false;
		const auto& rs = play_->records();
		while (play_pos_ < rs.size() && rs[play_pos_].frame <= frame() && (rs[play_pos_].kind == 'a' || rs[play_pos_].kind == 'h')) { // a hash record of a frame already past is skipped (it would hold up every later command)
			const auto& r = rs[play_pos_++]; if (r.kind == 'a') apply(r.slot, r.data.data(), r.data.size()); }
		static_cast<game_player&>(*player_).next_frame();
		if (after_frame_) after_frame_();
		if (play_pos_ < rs.size() && rs[play_pos_].kind == 'h' && rs[play_pos_].frame == frame()) {
			if (state_hash() != rs[play_pos_].hash) failure_ = format("the playback went its own way at frame %d (its state differs from the recorded game's)", frame()).c_str();
			++play_pos_;
		}
		return true;
	}

	std::unique_ptr<game_player> player_;
	std::unique_ptr<action_state> action_st_;
	std::unique_ptr<action_functions> own_act_; // single player
	std::unique_ptr<Net> net_;                  // two-player game: its sync functions are act_
	action_functions* act_ = nullptr;
	int owner_ = 0, enemy_ = 1; uint8_t rescue_mask_ = 0;
	std::function<void(int, data_loading::data_reader_le&)> fps_handler_;
	std::function<void()> before_step_;
	std::function<uint32_t()> hash_extra_, hash_mission_;
	std::function<void()> after_frame_;
	std::vector<unit_id> sel_; int sel_frame_ = -1000;
	std::array<std::pair<int, uint32_t>, kHashRing> hashes_{};
	uint32_t settings_ = 0, map_crc_ = 0;
	int desync_frame_ = -1;
	std::string failure_;
	RecordingSetup setup_; std::unique_ptr<RecordingWriter> rec_; std::unique_ptr<Recording> play_; size_t play_pos_ = 0; bool left_noted_ = false;
};

} // namespace fp
