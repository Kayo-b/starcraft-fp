// fp_play: interactive first-person viewer / sandbox over OpenBW (SDL2). Read-only with respect to game files.
//
// Modes
//   --replay FILE        watch a replay from inside the world (no orders)
//   --game MAP           live melee sandbox on a stock map: you are one player, a second base sits idle
//                        (OpenBW has no AI, so the enemy only acts if you control it)
//   --game MAP --fps     FPS wave mode: you are a hero unit, waves of the enemy race hunt you (fp_fps.h)
//   --game MAP --mission a Use Map Settings map played in first person: its players, units and triggers (fp_mission.h);
//                        you are one hero (your unit in a location named "FP Hero", else your first armed ground unit);
//                        HUD: the mission's messages, objectives (O) and timer; R plays it again after it ends
//   --game MAP --host [PORT] / --game MAP --join HOST[:PORT]
//                        1v1 over the network (fp_net.h): each player has a base and a hero; play the hero in first
//                        person or step out (F) to command the base. Both players load the same map file. Port 6112.
//   --map FILE           load a map with neutral units only
//   --watch FILE.fpr     watch a recorded game again (--game MAP if the map file has moved since); 1 / 2 see it through a
//                        player's eyes (their hero, their fog of war), 0 all of it; the replay controls otherwise
//   --game MAP --inspect one unit standing on a bare map (default a Marine; --inspect-unit ID for another units.dat id),
//                        the camera circling it to see every side (W/S/wheel distance, A/D or mouse orbit, Space stops
//                        the circling, Up/Down eye height, L eye-level sprites; no crosshair, marks or orders)
//
// Multiplayer options: --latency N|auto (host: frames between a command and its effect, 1..8; default auto, picked from
//   the round trip measured in the lobby; the joiner takes the host's), --name NAME. Pause, sim speed and restart are off;
//   --fire-rate/--range/--speed/--fps-order-move must match the other player's. In free movement (the default) the camera shows
//   your hero where your input is taking it (no wait for the latency). The game is recorded into replays/ (see --watch);
//   --record FILE names the file, --no-record skips it. --record FILE also records a single-player game.
//
// FPS options: --weapons MOD_DIR (gun art/sounds), --fps-order-move (StarCraft move orders instead of free movement;
//   --fps-move-shoot, free movement, is the default and kept as an alias),
//   --fire-rate N / --range N / --speed N (percent of the StarCraft data, 10..1000)
// Other options: --race R, --enemy R, --res WxH, --window WxH, --fullscreen, --sim-speed X, --start-frame N,
//   --no-capture, --no-vsync, --view-dist PX, --eye PX, --level-h PX, --selftest-input, --autotest [--screenshot F.ppm],
//   --models DIR (SC Evo Complete's SCEvo_Assets.SC2Mod/Base.SC2Assets: buildings and minerals as 3D models, fp_models.h),
//   --model-units (experimental: units with a model too, in its rest pose),
//   --eyelevel DIR (eye-level versions of HD sprites, DIR/main_NNN.anim, used unless the view looks down steeply)
//
// Controls (game mode in brackets, FPS mode in braces)
//   Mouse look; W/A/S/D move (Shift = run); ESC release/capture mouse; Q quit; F12 screenshot (PPM in cwd)
//   P pause, = / - sim speed, R restart, F free camera, TAB next unit, M cycle 3D models (off / buildings / buildings + units),
//   L eye-level sprites on/off
//   [LMB select unit under crosshair (Shift adds), RMB order (move/attack/gather/rally), E possess/release the selected unit,
//    WASD then moves the possessed unit, T train worker, Y train combat unit, B build supply, X stop]
//   {LMB (hold) fire, RMB move to the crosshair; the camera stays on the hero}
//   Multiplayer: the hero view takes the FPS controls; F switches to commanding the base (from above, the game-mode
//   controls in brackets; the hero fights on its own meanwhile) and back.
//   V: top-down view (the classic camera) / first person, in every mode (with a hero: commanding from above). There:
//   WASD / arrows / the mouse at the window's edge scroll, the wheel zooms, MMB drags the map; LMB selects (drag: a box
//   of your units; in a replay a click follows the unit), RMB orders the selection, B builds at the mouse, E goes into
//   the selected unit in first person; --topdown starts there.
#include "fp_render.h"
#include "fp_topdown.h"
#include "fp_game.h"
#include "fp_fps.h"
#include "fp_weapon.h"
#include "fp_feedback.h"
#include "fp_mission.h"
#include "fp_support.h"
#include "fp_behavior.h"
#include "fp_director.h"
#include "fp_squads.h"
#include "fp_menu.h"
#include "fp_aiscript.h"
#include "fp_campaign.h"
#include "fp_ai.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <string>

using namespace fp;
using Clock = std::chrono::steady_clock;
static constexpr double kScopeZoom = 3.0; // the Ghost's sniper scope: the field of view is a third


struct Args {
	std::string data, input, game_map, screenshot, weapons, models, eyelevel; bool replay = true, topdown = false, autotest = false, fullscreen = false, no_capture = false, selftest_input = false, fps = false, mission = false, director = false, no_director = false, skirmish = false, direct = true, order_move = false, no_vsync = false, model_units = false, inspect = false, gallery = false, gallery_core = false; int fire_rate = 200, range_pct = 200, speed_pct = 90, inspect_type = 0;
	int rw = 640, rh = 400, ww = 1280, wh = 800, start_frame = 0; double speed = 1.0, sens = 1.0; // sens: mouse turn/look rate (--sens)
	race_t race = race_t::terran, enemy = race_t::protoss; bool enemy_given = false; // --enemy: the skirmish AI's race only when given (else Terran)
	RenderParams rp;
	bool net = false; NetOptions netopt; // --host / --join
	std::string record, watch; bool no_record = false; // --record FILE / --no-record, --watch FILE
	std::string produce; // --produce LIST: the production director's list (fp_director.h)
	std::string ai_level = "normal"; // --ai easy|normal|hard: the skirmish AI (fp_ai.h)
	std::string campaign, install_dir, progress_file = "out/campaign_progress.txt"; bool list_campaigns = false; // --campaign, --install, --progress, --list-campaigns
};
// A two-player game's recording: replays/<date>_<time>_<you>-vs-<them>.fpr in the working directory.
static std::string recording_name(const std::string& me, const std::string& them) {
	std::time_t t = std::time(nullptr); char ts[32]; std::strftime(ts, sizeof ts, "%Y-%m-%d_%H-%M-%S", std::localtime(&t));
	auto clean = [](std::string n) { for (char& c : n) if (!std::isalnum((unsigned char)c) && c != '-') c = '_'; return n.empty() ? std::string("player") : n; };
	std::error_code ec; std::filesystem::create_directories("replays", ec);
	return std::string("replays/") + ts + "_" + clean(me) + "-vs-" + clean(them) + ".fpr";
}
static void die(const char* m) { std::cerr << m << "\n"; std::exit(2); }
static race_t parse_race(const std::string& s) { if (s == "terran") return race_t::terran; if (s == "protoss") return race_t::protoss; if (s == "zerg") return race_t::zerg; die("race must be terran, protoss or zerg"); return race_t::terran; }

// A replay or a live game, plus its renderer.
struct Session {
	std::unique_ptr<replay_player> player; std::unique_ptr<Game> game; std::unique_ptr<Fps> fps; std::unique_ptr<Renderer> r; bool replay = true;
	std::unique_ptr<Mission> mission; // --mission / --campaign: the map's triggers (fp_mission.h)
	AiScriptBin ai_scripts;           // --mission / --campaign: scripts/aiscript.bin (and bwscript.bin)
	std::unique_ptr<CampaignAi> campaign_ai; // --mission / --campaign: campaign/melee AI scripts (fp_aiscript.h)
	const CampaignMission* campaign_mission = nullptr; // --campaign: active original campaign mission
	CampaignProgress progress; bool campaign_saved = false, campaign_story_hero = false, campaign_no_director = false;
	std::unique_ptr<Support> support; // --mission: fp: directives, support calls, the hero's kit (fp_support.h)
	std::unique_ptr<Behavior> behavior; // --mission: the computer players' soldiers (fp_behavior.h)
	std::unique_ptr<Director> director; // --director: the production director (fp_director.h)
	std::unique_ptr<Squads> squads;     // with the director and a hero: the three squads (fp_squads.h); a mission's "FP Squad" (Alpha)
	bool skirmish = false;              // --skirmish: your hero and base against the other base, single player
	std::unique_ptr<Ai> ai;             // --skirmish: the other side (fp_ai.h)
	std::string note;                   // a line for the HUD's first seconds
	bool watch = false; std::unique_ptr<Fps> watched; // --watch: a recorded game and its FPS layer, which nobody plays
	ModelLibrary* models = nullptr; // 3D models (kept across restarts: loaded models stay cached)
	int model_mode = Renderer::kModelsBuildings; // kept across restarts; M cycles it
	bool inspecting = false; unit_id inspect_id{}; // --inspect: the unit the camera circles
	bool gallery = false; xy gallery_cam{0, 0}; // --gallery: all 3 races lined up for live inspection
	unit_t* inspected() { return inspecting && game ? game->fn().get_unit(inspect_id) : nullptr; }
	bool eyelevel = true;                         // eye-level sprites when loaded (--eyelevel); kept across restarts, L toggles
	void open(Assets& assets, const Args& a) {
		r.reset(); player.reset(); ai.reset(); squads.reset(); director.reset(); behavior.reset(); support.reset(); campaign_ai.reset(); fps.reset(); watched.reset(); mission.reset(); game.reset(); watch = false; skirmish = false; campaign_mission = nullptr; campaign_saved = false; campaign_story_hero = false; campaign_no_director = false;
		// what playback needs to make the same FPS layer: on, versus, fire rate, range, speed, free movement
		auto settings = [&](bool versus) { return std::vector<int32_t>{a.fps ? 1 : 0, versus ? 1 : 0, a.fire_rate, a.range_pct, a.speed_pct, a.direct ? 1 : 0}; };
		if (!a.watch.empty()) {
			replay = false; watch = true; game = std::make_unique<Game>(); game->open_recording(a.data, a.watch, a.game_map);
			const auto& set = game->recording()->setup().settings;
			if (set.size() >= 6 && set[0]) { watched = std::make_unique<Fps>(*game, 7, set[2], set[3], set[4], set[5] != 0, set[1] != 0); if (!watched->start()) error("the recorded map has no room for the heroes"); }
			r = std::make_unique<Renderer>(game->st(), game->fn(), assets, a.rw, a.rh, a.rp);
		} else if (!a.game_map.empty() && a.net) { // blocks in the lobby (status on stdout) until the host starts the game
			replay = false; game = std::make_unique<Game>();
			game->open_net(a.data, a.game_map, a.race, a.netopt, [](const std::string& m) { std::cout << m << std::endl; }, Fps::settings_hash(a.fire_rate, a.range_pct, a.speed_pct, a.direct));
			if (!a.no_record) { std::string path = a.record.empty() ? recording_name(a.netopt.name, game->opponent_name()) : a.record;
				if (game->record(path, settings(true))) std::cout << "Recording the game into " << path << std::endl; else std::cerr << "cannot write the recording " << path << "\n"; }
			fps = std::make_unique<Fps>(*game, 7, a.fire_rate, a.range_pct, a.speed_pct, a.direct, true);
			if (!fps->start()) error("the map has no room for the heroes at the start locations");
			std::cout << "Game started against " << game->opponent_name() << " (you are player " << game->owner() + 1 << "; latency " << game->latency() << " frames"
				<< (game->lobby_rtt_ms() > 0 ? bwgame::format(", round trip %.0f ms", game->lobby_rtt_ms()).c_str() : "") << ")" << std::endl;
			r = std::make_unique<Renderer>(game->st(), game->fn(), assets, a.rw, a.rh, a.rp);
			r->set_viewer(game->owner()); // the other player's units only where yours see them
		} else if (!a.campaign.empty()) { // an original StarCraft / Brood War campaign mission from the local install's MPQs
			replay = false; progress.load(a.progress_file);
			const CampaignMission* cm = CampaignCatalog::resolve(a.campaign, &progress);
			if (!cm) error("unknown campaign or mission: %s (use --list-campaigns)", a.campaign.c_str());
			if (!cm->playable) error("campaign mission %s (%s) is not playable here: %s", cm->id.c_str(), cm->title.c_str(), cm->reason.c_str());
			campaign_mission = cm;
			std::vector<uint8_t> raw = CampaignCatalog::load_chk(a.install_dir, *cm);
			chk::Scenario scen = chk::Scenario::parse(raw.data(), raw.size());
			game = std::make_unique<Game>(); game->open_mission(a.data, cm->id, 1, &raw);
			mission = std::make_unique<Mission>(*game, scen);
			if (ai_scripts.count() == 0) ai_scripts.load_dir(a.data);
			ai_scripts.load_broodat(a.install_dir);
			campaign_ai = std::make_unique<CampaignAi>(*game, ai_scripts, mission.get());
			for (auto& u : mission->unsupported()) std::cout << "campaign: not supported here, skipped: " << u << std::endl;
			int me = game->owner(); bool has_base = false;
			for (unit_t& u : game->st().player_units[me]) if (game->fn().ut_resource_depot(&u) || game->fn().ut_worker(&u)) { has_base = true; break; }
			bool had_story_hero = false;
			for (unit_t& u : game->st().player_units[me]) if (!game->fn().ut_building(&u) && !game->fn().u_flying(&u) && u.unit_type->ground_weapon.operator->() && game->fn().ut_hero(&u)) { had_story_hero = true; break; }
			unit_t* hero = mission_hero(*game, *mission, /*allow_spawn=*/true);
			if (!hero) error("campaign mission %s has no usable hero spot", cm->id.c_str());
			bool story_hero = had_story_hero && game->fn().ut_hero(hero);
			campaign_story_hero = story_hero; campaign_no_director = a.no_director;
			fps = std::make_unique<Fps>(*game, 7, a.fire_rate, a.range_pct, a.speed_pct, a.direct);
			fps->start_mission(hero, /*respawn=*/has_base && !story_hero);
			support = std::make_unique<Support>(*game, *fps, mission.get());
			behavior = std::make_unique<Behavior>(*game, *fps, *mission, support.get());
			behavior->ignore_player = [this](int p) { return campaign_ai && campaign_ai->active(p); };
			if (has_base && !a.no_director) { // Model A base command: production director, three squads and keyed command menu
				director = std::make_unique<Director>(*game);
				squads = std::make_unique<Squads>(*game, fps.get());
				director->on_produced = [this](unit_t* u, int sq) { squads->join(u, sq); };
			} else { // tactical no-base mission: your other combat units follow you in Alpha
				auto sq = std::make_unique<Squads>(*game, fps.get()); sq->set_auto_join(false); sq->order(Squads::kAlpha, Squads::kFollow, {0, 0});
				for (unit_t& u : game->st().player_units[me]) if (&u != hero && sq->is_combat(&u)) sq->join(&u, Squads::kAlpha);
				squads = std::move(sq);
			}
			std::cout << "Campaign: " << cm->episode_name << " — " << cm->title << " (" << cm->id << ")" << (has_base ? " [base command]" : " [tactical]") << std::endl;
			r = std::make_unique<Renderer>(game->st(), game->fn(), assets, a.rw, a.rh, a.rp);
			r->set_viewer(game->owner());
		} else if (!a.game_map.empty() && a.mission) { // a Use Map Settings map's own setup and triggers, played as one hero
			replay = false; game = std::make_unique<Game>(); game->open_mission(a.data, a.game_map);
			mission = std::make_unique<Mission>(*game, chk::Scenario::from_map(a.game_map));
			if (ai_scripts.count() == 0) ai_scripts.load_dir(a.data);
			campaign_ai = std::make_unique<CampaignAi>(*game, ai_scripts, mission.get());
			for (auto& u : mission->unsupported()) std::cout << "mission: not supported here, skipped: " << u << std::endl;
			unit_t* hero = mission_hero(*game, *mission);
			if (!hero) error("the map gives you no unit to play (an armed ground unit, or one in a location named \"FP Hero\")");
			fps = std::make_unique<Fps>(*game, 7, a.fire_rate, a.range_pct, a.speed_pct, a.direct); fps->start_mission(hero);
			support = std::make_unique<Support>(*game, *fps, mission.get());
			behavior = std::make_unique<Behavior>(*game, *fps, *mission, support.get());
			behavior->ignore_player = [this](int p) { return campaign_ai && campaign_ai->active(p); };
			squads = mission_squad(*game, *fps, *mission); // the units in "FP Squad" follow the hero and take its orders (C, Squad)
			if (!a.direct) std::cout << "mission: --fps-order-move plays the hero untuned (its weapon is shared with the map's other units)" << std::endl;
			r = std::make_unique<Renderer>(game->st(), game->fn(), assets, a.rw, a.rh, a.rp);
			r->set_viewer(game->owner()); // the fog of war: other players' units only where yours see them
		} else if (!a.game_map.empty() && a.skirmish) { // a melee base and a hero each, as in multiplayer, single player
			replay = false; skirmish = true; game = std::make_unique<Game>(); game->open(a.data, a.game_map, a.race, a.enemy_given ? a.enemy : race_t::terran, 1, false); // the AI plays --enemy (Terran when not given)
			fps = std::make_unique<Fps>(*game, 7, a.fire_rate, a.range_pct, a.speed_pct, a.direct, true);
			if (!fps->start()) error("the map has no room for the heroes at the start locations");
			ai = std::make_unique<Ai>(*game, *fps, game->enemy(), Ai::level(a.ai_level));
			r = std::make_unique<Renderer>(game->st(), game->fn(), assets, a.rw, a.rh, a.rp);
			r->set_viewer(game->owner());
		} else if (!a.game_map.empty()) {
			replay = false; game = std::make_unique<Game>(); game->open(a.data, a.game_map, a.race, a.enemy, 1, a.fps || a.inspect || a.gallery);
			if (!a.record.empty() && !game->record(a.record, settings(false))) std::cerr << "cannot write the recording " << a.record << "\n";
			if (a.inspect) { // one unit on the owner's start location (bare map: no bases, nobody to fight), facing south
				inspecting = true; unit_t* u = game->spawn((UnitTypes)a.inspect_type, game->start_location(game->owner()), game->owner());
				if (!u) error("--inspect: could not place unit type %d on the start location", a.inspect_type);
				game->fn().set_unit_heading(u, game->fn().direction_from_index(128)); inspect_id = game->fn().get_unit_id(u);
				// a turret keeps its own heading (set_unit_heading turns one unit): turned with its hull, it stays (an idle
				// turret steers to the hull's waypoint, here the unit's own position, which keeps a heading)
				if (u->subunit) game->fn().set_unit_heading(u->subunit, game->fn().direction_from_index(128));
			}
			if (a.gallery) { // live 3-race unit showcase on the map's largest flat walkable clearing
				gallery = true;
				for (int p = 0; p < 8; ++p) for (int q = 0; q < 8; ++q) game->st().alliances[p][q] = 1;
				int tw = (int)game->st().game->map_tile_width, th = (int)game->st().game->map_tile_height;
				int best_area = 0, bx0 = 0, by0 = 0, bx1 = tw, by1 = th;
				std::vector<int> ht(tw, 0);
				for (int lv : {0, 1, 2}) {
					std::fill(ht.begin(), ht.end(), 0);
					for (int y = 1; y < th - 1; ++y) {
						for (int x = 1; x < tw - 1; ++x) {
							bool ok = true;
							for (int dy = 4; dy < 32 && ok; dy += 8) for (int dx = 4; dx < 32 && ok; dx += 8) {
								xy p{x * 32 + dx, y * 32 + dy};
								if (!game->fn().is_walkable(p) || game->fn().get_ground_height_at(p) != lv) ok = false;
							}
							ht[x] = ok ? ht[x] + 1 : 0;
						}
						std::vector<std::pair<int, int>> stk;
						for (int x = 1; x <= tw - 1; ++x) {
							int cur = x < tw - 1 ? ht[x] : 0, sx = x;
							while (!stk.empty() && stk.back().second > cur) {
								auto [px, ph] = stk.back(); stk.pop_back();
								int area = ph * (x - px);
								if (area > best_area) { best_area = area; bx0 = px; by0 = y - ph + 1; bx1 = x; by1 = y + 1; }
								sx = px;
							}
							stk.push_back({sx, cur});
						}
					}
				}
				int rx0 = bx0 * 32 + 48, rx1 = bx1 * 32 - 48, ry0 = by0 * 32 + 48, ry1 = by1 * 32 - 48;
				int cx = (rx0 + rx1) / 2, rw = std::max(320, rx1 - rx0), rh = std::max(320, ry1 - ry0);
				auto spawn_row = [&](const std::vector<int>& types, int y, int owner) {
					int n = (int)types.size(); if (!n) return;
					int step = std::min(76, rw / std::max(1, n));
					int x0 = cx - (n - 1) * step / 2;
					for (int i = 0; i < n; ++i) {
						int x = x0 + i * step;
						unit_t* u = game->spawn((UnitTypes)types[i], xy{x, y}, owner);
						if (!u) u = game->spawn((UnitTypes)types[i], xy{x, y + 16}, owner);
						if (!u) continue;
						game->fn().set_unit_heading(u, game->fn().direction_from_index(128));
						if (u->subunit) game->fn().set_unit_heading(u->subunit, game->fn().direction_from_index(128));
					}
				};
				if (a.gallery_core) { // only the 10 Remastered-art eye-level units (front) + 4 intentionally mod-adapted units (back)
					auto spawn_mixed = [&](const std::vector<std::pair<int, int>>& items, int y) {
						int n = (int)items.size(); if (!n) return;
						int step = std::min(76, rw / std::max(1, n));
						int x0 = cx - (n - 1) * step / 2;
						for (int i = 0; i < n; ++i) {
							unit_t* u = game->spawn((UnitTypes)items[i].first, xy{x0 + i * step, y}, items[i].second);
							if (!u) u = game->spawn((UnitTypes)items[i].first, xy{x0 + i * step, y + 16}, items[i].second);
							if (!u) continue;
							game->fn().set_unit_heading(u, game->fn().direction_from_index(128));
							if (u->subunit) game->fn().set_unit_heading(u->subunit, game->fn().direction_from_index(128));
						}
					};
					int y_orig = ry1 - std::min(150, rh / 4);
					int y_mod  = y_orig - std::min(180, rh / 3);
					// Front row: Original Brood War Remastered art (Terran Red, Protoss Blue, Zerg Teal)
					spawn_mixed({{0,0}, {32,0}, {34,0}, {3,0}, {5,0}, {64,1}, {65,1}, {61,1}, {41,2}, {35,2}, {36,2}, {37,2}, {38,2}, {103,2}}, y_orig);
					// Back row: Intentionally replaced / adapted from SC Evo mod (SCV, Vulture, Dragoon, Overlord)
					spawn_mixed({{7,0}, {2,0}, {66,1}, {42,2}}, y_mod);
					gallery_cam = xy{cx, y_orig + 130};
				} else {
					int y_terran = ry1 - std::min(120, rh / 5);
					int y_protoss = y_terran - std::min(160, rh / 3);
					int y_zerg = y_protoss - std::min(160, rh / 3);
					spawn_row({7, 0, 32, 34, 1, 2, 13, 3, 5, 30}, y_terran, 0);
					spawn_row({8, 11, 58, 9, 12}, y_terran - 56, 0);
					spawn_row({64, 65, 66, 67, 61, 68, 63, 83}, y_protoss, 1);
					spawn_row({69, 84, 70, 60, 72, 71}, y_protoss - 56, 1);
					spawn_row({41, 35, 36, 37, 38, 103, 39, 46, 50, 40}, y_zerg, 2);
					spawn_row({42, 43, 45, 44, 62, 47}, y_zerg - 56, 2);
					gallery_cam = xy{cx, ry1 - 16};
				}
			}
			if (a.fps) { fps = std::make_unique<Fps>(*game, 7, a.fire_rate, a.range_pct, a.speed_pct, a.direct); if (!fps->start()) error("FPS mode: the map has no usable start location"); }
			r = std::make_unique<Renderer>(game->st(), game->fn(), assets, a.rw, a.rh, a.rp);
		} else {
			player = std::make_unique<replay_player>(); player->init(dir_loader(a.data)); replay = a.replay;
			if (replay) player->load_replay_file(a.input); else player->load_map_file(a.input);
			r = std::make_unique<Renderer>(player->st(), player->funcs(), assets, a.rw, a.rh, a.rp);
			for (int i = 0; i < a.start_frame && !done(); ++i) step();
		}
		note = campaign_mission ? (campaign_mission->episode_name + "  —  " + campaign_mission->title) : std::string();
		if (a.director && game && !watch && !campaign_mission) { // the production director acts for this player, in its race (fp_director.h)
			director = std::make_unique<Director>(*game); std::string bad;
			if (!a.produce.empty() && !director->add_list(a.produce, bad)) std::cerr << "--produce: not in your race's tech table: " << bad << "\n";
			if (fps) { squads = std::make_unique<Squads>(*game, fps.get()); director->on_produced = [this](unit_t* u, int sq) { squads->join(u, sq); }; } }
		if (models) { r->set_models(models); r->set_model_mode(model_mode); }
		r->set_eyelevel(eyelevel);
		r->update_units();
	}
	bool live() const { return game != nullptr && !watch; }
	bool net() const { return game && game->net(); }
	bool done() { return (replay && player && player->is_done()) || (watch && game->playback_done()) || (mission && (mission->end() != Mission::End::none || (!fps->alive() && !fps->respawning()))); }
	// One frame. Multiplayer: false while the other player has not caught up (or after the games disagreed).
	bool step() {
		if (game) { if (!game->step()) return false; if (fps) fps->tick(); if (support) support->tick(); if (behavior) behavior->tick(); if (campaign_ai) campaign_ai->tick(); if (director) director->tick(); if (squads) squads->tick(); if (ai) ai->tick(); if (watched) watched->tick(); }
		else if (replay) player->next_frame(); else static_cast<game_player&>(*player).next_frame();
		return true;
	}
	int frame() { return game ? game->frame() : player->st().current_frame; }
	int end_frame() { return (!game && replay) ? player->replay_st.end_frame : watch ? game->recording()->end_frame() : 0; }
	// --watch: a player's name by slot (the recording player's, or the other's)
	std::string name_of(int slot) { const auto& su = game->recording()->setup(); std::string n = slot == su.owner ? su.names[0] : su.names[1]; return n.empty() ? "Player " + std::to_string(slot + 1) : n; }
	state& st() { return game ? game->st() : player->st(); }
	state_functions& fn() { return game ? game->fn() : player->funcs(); }
};

struct View {
	Camera cam; const unit_t* follow = nullptr; double radius = 5.0;
	void move(const Renderer& r, double fwd, double strafe) { // slide along walls
		const double PI = 3.14159265358979323846, h = cam.heading * PI / 180;
		double dx = std::cos(h) * fwd - std::sin(h) * strafe, dy = std::sin(h) * fwd + std::cos(h) * strafe;
		if (r.can_stand(cam.x + dx, cam.y, radius)) cam.x += dx;
		if (r.can_stand(cam.x, cam.y + dy, radius)) cam.y += dy;
	}
	void spawn(const Renderer& r) { // start at the first player-owned unit
		for (auto& u : r.units()) if (u.owner < 8) { cam.x = u.x; cam.y = u.y; return; }
		cam.x = r.map_w() / 2; cam.y = r.map_h() / 2;
	}
	// Next unit after the current one whose owner passes `want` (owner < 0: any player unit).
	void cycle_follow(const Renderer& r, int owner) {
		const auto& us = r.units(); size_t start = 0;
		for (size_t i = 0; i < us.size(); ++i) if (follow && us[i].ptr == follow) start = i + 1;
		for (size_t k = 0; k < us.size(); ++k) { const auto& u = us[(start + k) % us.size()]; if (u.ptr && (owner < 0 ? u.owner < 8 : u.owner == owner)) { follow = u.ptr; return; } }
	}
	void apply_follow(const Renderer& r) {
		if (!follow) return;
		for (auto& u : r.units()) if (u.ptr == follow) { cam.x = u.x; cam.y = u.y; return; }
		follow = nullptr; // the unit is gone: keep the last position, back to free camera
	}
};

static void save_ppm(const std::string& path, const std::vector<uint32_t>& fb, int w, int h) {
	FILE* f = fopen(path.c_str(), "wb"); if (!f) return;
	fprintf(f, "P6\n%d %d\n255\n", w, h);
	for (uint32_t p : fb) { uint8_t c[3] = {(uint8_t)(p >> 16), (uint8_t)(p >> 8), (uint8_t)p}; fwrite(c, 1, 3, f); }
	fclose(f);
}

// ---- HUD text via SDL_ttf (optional: without a usable font only the window title is shown) ----
struct Hud {
	SDL_Renderer* ren = nullptr; TTF_Font* big = nullptr; TTF_Font* small = nullptr; bool ok = false;
	struct Entry { SDL_Texture* tex; int w, h; };
	std::map<std::string, Entry> cache;
	void init(SDL_Renderer* r, int win_h) {
		ren = r; if (TTF_Init() != 0) { std::cerr << "HUD disabled: " << TTF_GetError() << "\n"; return; }
		const char* env = getenv("FP_FONT");
		std::vector<std::string> cands; if (env) cands.push_back(env);
		for (const char* c : {"/usr/share/fonts/liberation/LiberationSans-Regular.ttf", "/usr/share/fonts/TTF/DejaVuSans.ttf", "/usr/share/fonts/noto/NotoSans-Regular.ttf", "/usr/share/fonts/TTF/LiberationSans-Regular.ttf"}) cands.push_back(c);
		for (auto& p : cands) {
			big = TTF_OpenFont(p.c_str(), std::max(16, win_h / 34)); small = TTF_OpenFont(p.c_str(), std::max(12, win_h / 52));
			if (big && small) { ok = true; return; }
			if (big) TTF_CloseFont(big); if (small) TTF_CloseFont(small); big = small = nullptr;
		}
		std::cerr << "HUD disabled: no usable font found (set FP_FONT=/path/to/font.ttf)\n";
	}
	void text(int x, int y, const std::string& s, SDL_Color c, bool sm = false, bool right = false) {
		if (!ok || s.empty()) return;
		char key[64]; snprintf(key, sizeof key, "%d|%02x%02x%02x|", sm, c.r, c.g, c.b);
		std::string k = key + s; auto it = cache.find(k);
		if (it == cache.end()) {
			if (cache.size() > 400) { for (auto& e : cache) SDL_DestroyTexture(e.second.tex); cache.clear(); }
			SDL_Surface* su = TTF_RenderUTF8_Blended(sm ? small : big, s.c_str(), c); if (!su) return;
			Entry e{SDL_CreateTextureFromSurface(ren, su), su->w, su->h}; SDL_FreeSurface(su);
			it = cache.emplace(k, e).first;
		}
		const Entry& e = it->second; if (right) x -= e.w;
		SDL_SetTextureColorMod(e.tex, 0, 0, 0); SDL_Rect sh{x + 1, y + 1, e.w, e.h}; SDL_RenderCopy(ren, e.tex, nullptr, &sh); // drop shadow
		SDL_SetTextureColorMod(e.tex, 255, 255, 255); SDL_Rect d{x, y, e.w, e.h}; SDL_RenderCopy(ren, e.tex, nullptr, &d);
	}
	int line_h(bool sm) const { return TTF_FontHeight(sm ? small : big) + 2; }
	int width(const std::string& s, bool sm) const { int w = 0, h = 0; if (ok) TTF_SizeUTF8(sm ? small : big, s.c_str(), &w, &h); return w; }
	void text_center(int x, int y, const std::string& s, SDL_Color c, bool sm = false) {
		int w = 0, h = 0; if (ok) TTF_SizeUTF8(sm ? small : big, s.c_str(), &w, &h); text(x - w / 2, y, s, c, sm);
	}
};

// ---- in-game commands (live mode) ----
struct Commands {
	Session& s; Assets& assets; std::string msg; double msg_t = 0;
	void say(const std::string& m) { msg = m; msg_t = 3.5; }
	std::string name(const unit_t* u) { return assets.names().unit((int)u->unit_type->id); }
	std::string name(UnitTypes t) { return assets.names().unit((int)t); }
	Game& g() { return *s.game; }

	bool own(const unit_t* u) { return u && u->owner == g().owner(); }
	bool train(UnitTypes t) {
		unit_t* sel = g().selected(); if (!sel) { say("Nothing selected"); return false; }
		auto* ut = g().fn().get_unit_type(t);
		if (g().minerals() < ut->mineral_cost) { say("Not enough minerals"); return false; }
		if (g().gas() < ut->gas_cost) { say("Not enough gas"); return false; }
		if (g().net() && !g().fn().unit_can_build(sel, ut)) { say(name(sel) + " cannot train " + name(t) + " now (tech or queue full?)"); return false; }
		if (!g().train(t)) { say(name(sel) + " cannot train " + name(t) + " now (supply, tech or queue full?)"); return false; }
		say("Training " + name(t)); return true;
	}
	// Worker/combat training for the selected building (Zerg: uses the nearest larva of the selected hatchery).
	void train_worker() {
		unit_t* sel = g().selected(); if (!sel) { say("Nothing selected"); return; }
		switch (sel->unit_type->id) {
			case UnitTypes::Terran_Command_Center: train(UnitTypes::Terran_SCV); break;
			case UnitTypes::Protoss_Nexus: train(UnitTypes::Protoss_Probe); break;
			case UnitTypes::Zerg_Hatchery: case UnitTypes::Zerg_Lair: case UnitTypes::Zerg_Hive: select_larva(sel); train(UnitTypes::Zerg_Drone); break;
			case UnitTypes::Zerg_Larva: train(UnitTypes::Zerg_Drone); break;
			default: say(name(sel) + " does not train workers");
		}
	}
	void train_combat() {
		unit_t* sel = g().selected(); if (!sel) { say("Nothing selected"); return; }
		switch (sel->unit_type->id) {
			case UnitTypes::Terran_Barracks: train(UnitTypes::Terran_Marine); break;
			case UnitTypes::Protoss_Gateway: train(UnitTypes::Protoss_Zealot); break;
			case UnitTypes::Zerg_Hatchery: case UnitTypes::Zerg_Lair: case UnitTypes::Zerg_Hive: select_larva(sel); train(UnitTypes::Zerg_Zergling); break;
			case UnitTypes::Zerg_Larva: train(UnitTypes::Zerg_Zergling); break;
			default: say(name(sel) + " does not train combat units here");
		}
	}
	void select_larva(unit_t* base) {
		unit_t* l = g().nearest(base->sprite->position.x, base->sprite->position.y, [&](unit_t* u) { return u->owner == g().owner() && u->unit_type->id == UnitTypes::Zerg_Larva; });
		if (l) g().select(l);
	}
	// Supply structure at the ground point under the crosshair, built by the selected worker.
	void build_supply(const Pick& pk) {
		unit_t* sel = g().selected(); if (!sel) { say("Select a worker first"); return; }
		if (!pk.ground) { say("Aim at the floor to place a building"); return; }
		UnitTypes t; Orders o;
		switch (sel->unit_type->id) {
			case UnitTypes::Terran_SCV: t = UnitTypes::Terran_Supply_Depot; o = Orders::PlaceBuilding; break;
			case UnitTypes::Protoss_Probe: t = UnitTypes::Protoss_Pylon; o = Orders::PlaceProtossBuilding; break;
			default: say(name(sel) + " cannot build a supply structure here (only SCV and Probe are supported)"); return;
		}
		auto* ut = g().fn().get_unit_type(t);
		if (g().minerals() < ut->mineral_cost) { say("Not enough minerals for " + name(t)); return; }
		xy_t<size_t> tile{(size_t)(pk.gx / 32), (size_t)(pk.gy / 32)};
		xy pos{(int)tile.x * 32 + ut->placement_size.x / 2, (int)tile.y * 32 + ut->placement_size.y / 2};
		if (!g().fn().can_place_building(sel, g().owner(), ut, pos, false, false)) { say("Cannot build " + name(t) + " there"); return; }
		if (g().build(o, t, tile)) say("Building " + name(t)); else say("Cannot build " + name(t) + " there");
	}
};

// Scripted checks driven through the live SDL event loop: --selftest-input.
struct SelfTest {
	struct Step { double t; std::string what; std::function<void()> fn; };
	std::vector<Step> plan; size_t next = 0; double elapsed = 0;
	std::vector<std::pair<std::string, bool>> results;
	void check(const std::string& w, bool ok) { results.push_back({w, ok}); }
	void due(double dt) { elapsed += dt; while (next < plan.size() && elapsed >= plan[next].t) plan[next++].fn(); }
	bool finished() const { return next >= plan.size(); }
};
static void push_key(SDL_EventType t, SDL_Scancode sc, SDL_Keycode sym, uint16_t mod = 0) { SDL_Event ev{}; ev.type = t; ev.key.keysym.scancode = sc; ev.key.keysym.sym = sym; ev.key.keysym.mod = mod; SDL_PushEvent(&ev); }
// A key pressed and released: a digit or a lower-case letter.
static void push_char(char c, uint16_t mod = 0) { SDL_Scancode sc = c >= 'a' && c <= 'z' ? (SDL_Scancode)(SDL_SCANCODE_A + (c - 'a')) : c == '0' ? SDL_SCANCODE_0 : (SDL_Scancode)(SDL_SCANCODE_1 + (c - '1'));
	push_key(SDL_KEYDOWN, sc, (SDL_Keycode)c, mod); push_key(SDL_KEYUP, sc, (SDL_Keycode)c, mod); }
static void push_button(Uint8 b) { SDL_Event ev{}; ev.type = SDL_MOUSEBUTTONDOWN; ev.button.button = b; SDL_PushEvent(&ev); }
static void push_button_up(Uint8 b) { SDL_Event ev{}; ev.type = SDL_MOUSEBUTTONUP; ev.button.button = b; SDL_PushEvent(&ev); }
static void push_motion(int xrel, int yrel = 0) { SDL_Event ev{}; ev.type = SDL_MOUSEMOTION; ev.motion.xrel = xrel; ev.motion.yrel = yrel; SDL_PushEvent(&ev); }
static void push_motion_at(int x, int y) { SDL_Event ev{}; ev.type = SDL_MOUSEMOTION; ev.motion.x = x; ev.motion.y = y; SDL_PushEvent(&ev); }
static void push_button_at(Uint8 b, int x, int y, bool down) { SDL_Event ev{}; ev.type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP; ev.button.button = b; ev.button.x = x; ev.button.y = y; SDL_PushEvent(&ev); }
static void push_wheel(int y) { SDL_Event ev{}; ev.type = SDL_MOUSEWHEEL; ev.wheel.y = y; ev.wheel.preciseY = (float)y; SDL_PushEvent(&ev); }

// Scripted run without a window. Collision is checked against OpenBW's own is_walkable(), independent of the
// renderer's cached grid, so a grid/simulation mismatch or a broken move() is caught.
static bool sim_can_stand(Session& s, double x, double y, double r) {
	for (int dy = -1; dy <= 1; dy += 2) for (int dx = -1; dx <= 1; dx += 2) {
		int px = (int)std::floor(x + dx * r), py = (int)std::floor(y + dy * r);
		if (px < 0 || py < 0 || px >= (int)s.r->map_w() || py >= (int)s.r->map_h() || !s.fn().is_walkable(bwgame::xy{px, py})) return false;
	}
	return true;
}

static int autotest(Session& s, Assets&, const Args& a) {
	int failures = 0; View v; s.r->update_units(); v.spawn(*s.r);
	const double sx = v.cam.x, sy = v.cam.y;
	std::cout << "spawn (" << sx << "," << sy << ") stands per simulation: " << sim_can_stand(s, sx, sy, v.radius) << "\n";
	if (!sim_can_stand(s, sx, sy, v.radius)) { std::cout << "FAIL: spawn is not standable\n"; ++failures; }

	// 1. Walls stop movement where the simulation says terrain becomes unwalkable (4 axis-aligned pushes).
	const char* names[4] = {"east", "south", "west", "north"};
	for (int d = 0; d < 4; ++d) {
		v.cam.x = sx; v.cam.y = sy; v.cam.heading = 90.0 * d;
		const double ux = std::cos(d * 1.5707963267948966), uy = std::sin(d * 1.5707963267948966);
		int tb = -1; for (int t = 0; t < 6000; ++t) if (!sim_can_stand(s, sx + std::round(ux) * t, sy + std::round(uy) * t, v.radius)) { tb = t; break; }
		for (int i = 0; i < 1500; ++i) v.move(*s.r, 6.0, 0.0);
		double travelled = std::fabs(v.cam.x - sx) + std::fabs(v.cam.y - sy);
		double expected = tb < 0 ? -1 : std::floor((tb - 1) / 6.0) * 6.0; // last 6-px step before the first blocked pixel
		bool ok = tb >= 0 && std::fabs(travelled - expected) < 1e-6;
		std::cout << "push " << names[d] << ": travelled " << travelled << " px, expected " << expected << " (first blocked at " << tb << ") " << (ok ? "OK" : "FAIL") << "\n";
		if (!ok) ++failures;
	}

	// 2. Wander with periodic turns and strafing; every position must be standable per the simulation.
	v.cam.x = sx; v.cam.y = sy; v.cam.heading = 0;
	int violations = 0; double path = 0, sum_ms = 0, max_ms = 0; std::vector<uint32_t> fb((size_t)a.rw * a.rh);
	for (int i = 0; i < 240; ++i) {
		v.cam.heading = std::fmod(v.cam.heading + (i % 40 == 39 ? 97 : 2.0), 360.0);
		double ox = v.cam.x, oy = v.cam.y; v.move(*s.r, 5.0, (i % 5 == 0) ? 3.0 : 0.0);
		path += std::hypot(v.cam.x - ox, v.cam.y - oy);
		if (!sim_can_stand(s, v.cam.x, v.cam.y, v.radius)) ++violations;
		if (i % 3 == 0 && !s.done()) s.step();
		s.r->update_units();
		auto t0 = Clock::now(); s.r->render(v.cam, nullptr, fb.data());
		double ms = std::chrono::duration<double, std::milli>(Clock::now() - t0).count(); sum_ms += ms; max_ms = std::max(max_ms, ms);
	}
	std::cout << "wander: path " << path << " px, collision violations " << violations << "\n";
	if (violations) ++failures;
	std::cout << "render ms: avg " << sum_ms / 240 << " max " << max_ms << " at " << a.rw << "x" << a.rh << ", sim frame " << s.frame() << "\n";
	if (!a.screenshot.empty()) { save_ppm(a.screenshot, fb, a.rw, a.rh); std::cout << "wrote " << a.screenshot << "\n"; }
	std::cout << (failures ? "AUTOTEST FAILED" : "AUTOTEST PASSED") << "\n";
	return failures ? 1 : 0;
}

int main(int argc, char** argv) {
	Args a; bool latency_given = false;
	for (int i = 1; i < argc; ++i) {
		std::string k = argv[i];
		auto next = [&]() -> const char* { if (i + 1 >= argc) die("missing value"); return argv[++i]; };
		if (k == "--data") a.data = next();
		else if (k == "--replay") { a.input = next(); a.replay = true; }
		else if (k == "--map") { a.input = next(); a.replay = false; }
		else if (k == "--game") a.game_map = next();
		else if (k == "--fps") a.fps = true;
		else if (k == "--mission") { a.mission = true; a.fps = true; }
		else if (k == "--campaign") { a.campaign = next(); a.fps = true; }
		else if (k == "--install") a.install_dir = next();
		else if (k == "--progress") a.progress_file = next();
		else if (k == "--list-campaigns") a.list_campaigns = true;
		else if (k == "--director") a.director = true;
		else if (k == "--no-director") a.no_director = true;
		else if (k == "--ai") a.ai_level = next();
		else if (k == "--skirmish") { a.skirmish = true; a.director = true; }
		else if (k == "--produce") { a.director = true; a.produce = next(); }
		else if (k == "--fire-rate") a.fire_rate = atoi(next());
		else if (k == "--range") a.range_pct = atoi(next());
		else if (k == "--speed") a.speed_pct = atoi(next());
		else if (k == "--fps-move-shoot") a.direct = true; // the default since fp-feel; kept as an alias
		else if (k == "--fps-order-move") { a.direct = false; a.order_move = true; }
		else if (k == "--no-vsync") a.no_vsync = true;
		else if (k == "--weapons") a.weapons = next();
		else if (k == "--race") a.race = parse_race(next());
		else if (k == "--enemy") { a.enemy = parse_race(next()); a.enemy_given = true; }
		else if (k == "--res") sscanf(next(), "%dx%d", &a.rw, &a.rh);
		else if (k == "--window") sscanf(next(), "%dx%d", &a.ww, &a.wh);
		else if (k == "--sim-speed") a.speed = atof(next());
		else if (k == "--start-frame") a.start_frame = atoi(next());
		else if (k == "--fullscreen") a.fullscreen = true;
		else if (k == "--autotest") a.autotest = true;
		else if (k == "--no-capture") a.no_capture = true;
		else if (k == "--selftest-input") { a.selftest_input = true; a.no_capture = true; }
		else if (k == "--screenshot") a.screenshot = next();
		else if (k == "--view-dist") a.rp.view_dist = atof(next());
		else if (k == "--models") a.models = next();
		else if (k == "--model-units") a.model_units = true;
		else if (k == "--eyelevel") a.eyelevel = next();
		else if (k == "--inspect") a.inspect = true;
		else if (k == "--inspect-unit") { a.inspect = true; a.inspect_type = atoi(next()); }
		else if (k == "--gallery") a.gallery = true;
		else if (k == "--gallery-core") { a.gallery = true; a.gallery_core = true; }
		else if (k == "--eye") a.rp.eye_h = atof(next());
		else if (k == "--level-h") a.rp.level_h = atof(next());
		else if (k == "--fov") a.rp.fov = atof(next());
		else if (k == "--sens") a.sens = atof(next());
		else if (k == "--host") { a.net = true; a.netopt.host = true; // optional port
			if (i + 1 < argc && argv[i + 1][0] && std::all_of(argv[i + 1], argv[i + 1] + strlen(argv[i + 1]), [](char c) { return std::isdigit((unsigned char)c) != 0; })) a.netopt.port = atoi(argv[++i]); }
		else if (k == "--join") { a.net = true; a.netopt.host = false; std::string hp = next(); size_t c = hp.rfind(':');
			a.netopt.address = hp.substr(0, c); if (c != std::string::npos) a.netopt.port = atoi(hp.c_str() + c + 1); }
		else if (k == "--latency") { std::string v = next(); int n = atoi(v.c_str()); a.netopt.latency = v == "auto" ? 0 : n >= 1 ? n : -1; latency_given = true; }
		else if (k == "--name") a.netopt.name = next();
		else if (k == "--record") a.record = next();
		else if (k == "--no-record") a.no_record = true;
		else if (k == "--watch") a.watch = next();
		else if (k == "--topdown") a.topdown = true;
		else die("unknown option");
	}
	if (a.list_campaigns) {
		CampaignProgress prog; prog.load(a.progress_file);
		std::cout << "StarCraft First-Person Campaigns" << (CampaignCatalog::has_install(a.install_dir) ? " (install: " + a.install_dir + ")" : " (pass --install DIR to play)") << "\n"
		          << CampaignCatalog::summary(&prog);
		return 0;
	}
	if (!a.watch.empty() && (a.net || a.autotest || a.fps || !a.input.empty())) die("--watch plays a recording: no --host/--join, --fps, --replay/--map or --autotest with it (--game MAP only names where the map is)");
	if (a.fps && a.game_map.empty() && a.campaign.empty()) die("--fps needs --game MAP (or --campaign)");
	if (!a.campaign.empty() && (a.net || a.inspect || !a.watch.empty() || a.skirmish || a.mission)) die("--campaign is single player (no --host/--join, --inspect, --watch, --skirmish or --mission with it)");
	if (a.ai_level != "easy" && a.ai_level != "normal" && a.ai_level != "hard") die("--ai: easy, normal or hard");
	if (a.net && !a.no_director) a.director = true; // multiplayer: each player commands through the director, squads and the command menu
	if (a.no_director) a.director = false;
	if (a.skirmish && (a.game_map.empty() || a.net || a.mission || a.inspect || !a.watch.empty() || a.fps)) die("--skirmish: --game MAP, single player (your hero and base against the other base)");
	if (a.director && (a.game_map.empty() || a.mission || a.inspect || !a.watch.empty() || (a.fps && !a.net))) die("--director / --produce: in the sandbox (--game MAP) or a multiplayer game");
	if (a.mission && (a.net || a.inspect || !a.watch.empty() || !a.record.empty())) die("--mission is single player (no --host/--join, --inspect, --watch or --record with it)");
	if (a.inspect && (a.game_map.empty() || a.fps)) die("--inspect needs --game MAP, and is a mode of its own (not with --fps)");
	if (a.inspect_type < 0 || a.inspect_type >= 228) die("--inspect-unit: a units.dat id 0..227 (0 = Marine)");
	if (a.fire_rate < 10 || a.fire_rate > 1000) die("--fire-rate must be 10..1000 (percent of the StarCraft fire rate)");
	if (a.range_pct < 10 || a.range_pct > 1000) die("--range must be 10..1000 (percent of the StarCraft weapon range)");
	if (a.speed_pct < 10 || a.speed_pct > 1000) die("--speed must be 10..1000 (percent of the StarCraft movement speed)");
	if (a.speed < 0.125 || a.speed > 16) die("--sim-speed must be 0.125..16 (the = / - keys use the same range)");
	if (a.rp.fov < 40 || a.rp.fov > 120) die("--fov must be 40..120 (degrees across the view)");
	if (a.sens < 0.1 || a.sens > 10) die("--sens must be 0.1..10 (1 = the default mouse rate)");
	if (a.rp.view_dist < 200 || a.rp.eye_h < 1 || a.rp.level_h < 8) die("--view-dist must be >= 200, --eye >= 1, --level-h >= 8 (px)");
	if (a.net) {
		if (a.game_map.empty()) die("--host / --join need --game MAP (the same map file on both computers)");
		if (a.autotest) die("--autotest is single player only");
		if (a.inspect) die("--inspect is single player only");
		if (a.netopt.latency < 0 || a.netopt.latency > 8) die("--latency must be 1..8 frames or auto");
		if (!a.netopt.host && latency_given) { std::cout << "note: the host picks the latency; --latency is ignored when joining" << std::endl; a.netopt.latency = 0; }
		if (a.netopt.port < 1 || a.netopt.port > 65535 || a.netopt.address.empty()) die("--host [PORT] / --join HOST[:PORT]: port 1..65535");
		a.fps = true; a.speed = 1.0; a.netopt.wait_seconds = a.netopt.host ? 0 : 60; // the host waits for a player; a joiner retries for a minute
		if (a.netopt.name == "player") if (const char* u = getenv("USER")) if (*u) a.netopt.name = u;
	}
	if (a.data.empty() || (a.input.empty() && a.game_map.empty() && a.watch.empty() && a.campaign.empty())) die("usage: fp_play --data DIR (--replay FILE | --campaign NAME[:N]|MISSION --install DIR [--progress FILE] | --list-campaigns | --game MAP [--race R] [--enemy R] [(--host [PORT] [--latency N|auto] | --join HOST[:PORT]) [--name NAME] [--no-record]] [--record FILE.fpr] [--fps [--weapons MOD_DIR] [--fps-order-move] [--fire-rate N] [--range N] [--speed N]] | --game MAP --mission (a Use Map Settings map: its triggers, you as one hero) | --game MAP --skirmish [--ai easy|normal|hard] (your hero and base against the AI) | --game MAP [--director] [--produce LIST] | --game MAP --inspect [--inspect-unit ID] | --map FILE | --watch FILE.fpr [--game MAP]) [--res WxH] [--window WxH] [--sim-speed X] [--start-frame N] [--fullscreen] [--no-capture] [--no-vsync] [--view-dist PX] [--eye PX] [--level-h PX] [--fov DEG] [--sens X] [--models DIR [--model-units]] [--eyelevel DIR] [--topdown] [--selftest-input] [--autotest [--screenshot F.ppm]]");
	try {
		Assets assets(a.data);
		if (!a.eyelevel.empty()) assets.set_eyelevel_dir(a.eyelevel);
		std::unique_ptr<ModelLibrary> models;
		if (!a.models.empty()) { models = std::make_unique<ModelLibrary>(a.models); if (!models->ok()) die("--models: no files under that directory"); }
		Session s; s.models = models.get(); s.model_mode = a.model_units ? Renderer::kModelsUnits : Renderer::kModelsBuildings; s.open(assets, a);
		if (a.autotest) return autotest(s, assets, a);

		if (SDL_Init(SDL_INIT_VIDEO) != 0) { std::cerr << "SDL_Init: " << SDL_GetError() << "\n"; return 1; }
		SDL_Window* win = SDL_CreateWindow("StarCraft FP", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, a.ww, a.wh, SDL_WINDOW_RESIZABLE | (a.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
		if (!win) { std::cerr << "SDL_CreateWindow: " << SDL_GetError() << "\n"; return 1; }
		SDL_Renderer* ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | (a.no_vsync ? 0 : SDL_RENDERER_PRESENTVSYNC));
		if (!ren) ren = SDL_CreateRenderer(win, -1, 0);
		if (!ren) { std::cerr << "SDL_CreateRenderer: " << SDL_GetError() << "\n"; return 1; }
		SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
		SDL_Texture* tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, a.rw, a.rh);
		if (!a.no_capture) SDL_SetRelativeMouseMode(SDL_TRUE);
		Hud hud; { int ww, wh; SDL_GetRendererOutputSize(ren, &ww, &wh); hud.init(ren, wh); }
		std::map<int, SDL_Texture*> icon_tex; // the command menu's icons, per frame and ramp (frame * 4 + ramp)
		Audio audio; ViewModel vm; bool have_audio = false;
		if (a.fps) {
			have_audio = audio.open(); if (!have_audio) std::cerr << "audio: no output device; continuing silently\n";
			if (a.weapons.empty()) std::cerr << "weapons: no --weapons MOD_DIR given; no gun is drawn\n";
			else if (!vm.load(ren, a.weapons)) std::cerr << "weapons: could not load the Boltgun frames/sounds from " << a.weapons << "; no gun is drawn\n";
		}

		View v; v.spawn(*s.r);
		Commands cmd{s, assets};
		auto owner_workers = [&](const UnitView& u) { return s.live() && u.owner == s.game->owner() && (u.type == (int)UnitTypes::Terran_SCV || u.type == (int)UnitTypes::Protoss_Probe || u.type == (int)UnitTypes::Zerg_Drone); };
		auto begin_game_view = [&]() { // live mode: possess the first worker (FPS: the hero), facing the map centre
			if (!s.live()) return;
			if (s.inspecting) { v.follow = nullptr; v.cam.heading = 270; v.cam.pitch = 0; return; } // inspect: the orbit places the camera
			if (s.gallery) { v.follow = nullptr; v.cam.x = s.gallery_cam.x; v.cam.y = s.gallery_cam.y; v.cam.heading = 270; v.cam.pitch = 0; return; }
			if (s.fps) { unit_t* h = s.fps->player(); if (h) { v.follow = h; s.game->select(h); v.cam.x = h->sprite->position.x; v.cam.y = h->sprite->position.y;
				xy target = s.game->start_location(s.game->enemy());
				if (s.mission) { // mission/campaign: face the nearest hostile unit (or the map centre if none)
					int me = s.game->owner(); double best_d2 = 1e18; bool found = false;
					for (int p = 0; p < 8; ++p) if (s.game->hostile(me, p)) for (unit_t& u : s.game->st().player_units[p]) {
						if (s.game->fn().unit_dying(&u) || s.game->fn().us_hidden(&u)) continue;
						double dx = u.sprite->position.x - v.cam.x, dy = u.sprite->position.y - v.cam.y, d2 = dx * dx + dy * dy;
						if (d2 < best_d2) { best_d2 = d2; target = u.sprite->position; found = true; }
					}
					if (!found) target = {s.r->map_w() / 2, s.r->map_h() / 2};
				}
				v.cam.heading = std::atan2(target.y - v.cam.y, target.x - v.cam.x) * 180.0 / 3.14159265358979323846; } return; }
			for (auto& u : s.r->units()) if (owner_workers(u)) { v.follow = u.ptr; s.game->select(const_cast<unit_t*>(u.ptr)); v.cam.x = u.x; v.cam.y = u.y;
				v.cam.heading = std::atan2(s.r->map_h() / 2 - u.y, s.r->map_w() / 2 - u.x) * 180.0 / 3.14159265358979323846; break; }
		};
		begin_game_view();

		std::vector<uint32_t> fb((size_t)a.rw * a.rh);
		bool run = true, paused = false, captured = !a.no_capture; bool keys[SDL_NUM_SCANCODES] = {};
		double speed = a.speed, acc = 0, fps = 0, render_ms = 0, title_t = 0;
		const double sim_dt = 1.0 / 23.81; // frames per second at "fastest" game speed
		auto last = Clock::now(); int shots = 0;
		Pick pick; Overlay ov; bool moving = false; int last_move_order = -100;
		double orb_dist = 56; bool orb_auto = true; const double kOrbitDegPerSec = 24; // --inspect: camera distance, circling on/off
		bool firing = false, fire_ready = false, enemy_aimed = false; int last_shots = 0, last_hp = -1, pain_plays = 0, death_plays = 0; double flash = 0, pain_cd = 0; bool dead_seen = false;
		// C: the command menu (fp_menu.h): its pages, built for the game; Build: the building being placed at the crosshair
		// (None: no placing); the squad new production joins.
		Menu menu; UnitTypes placing = UnitTypes::None; int join_squad = Squads::kBravo;
		enum : int { kMSupport = 1, kMSquad, kMJoin, kMProduce, kMRemoveLast, kMResearch, kMBuild, kMExpand };
		auto leaf = [](const std::string& l, int act, int arg, int icon) { MenuItem m; m.label = l; m.action = act; m.arg = arg; m.icon = icon; return m; };
		auto nice_name = [](std::string n) { for (auto& c : n) if (c == '_') c = ' '; if (!n.empty()) n[0] = (char)std::toupper((unsigned char)n[0]); return n; };
		// The player's race (bwgame race_t: 0 Zerg, 1 Terran, 2 Protoss) and its tech table (fp_techtree.h).
		auto my_race = [&]() { return s.game ? (int)s.game->st().players[s.game->owner()].race : 1; };
		auto my_table = [&]() -> const std::vector<tech::Item>& { return tech::table(my_race()); };
		// The game's own name of a tech table entry (stat_txt), without its race ("Terran "); the table's name without stat_txt.
		auto game_name = [&](const tech::Item& it) {
			int label = 0; if (s.game) { state_functions& fn = s.game->fn();
				label = it.kind == tech::Kind::unit ? it.id + 1 : it.kind == tech::Kind::research ? fn.get_tech_type((TechTypes)it.id)->label : fn.get_upgrade_type((UpgradeTypes)it.id)->label; }
			std::string n = label > 0 ? assets.names().unit(label - 1) : std::string();
			if (n.empty() || n.rfind("Unit ", 0) == 0) return nice_name(it.name);
			for (const char* r : {"Terran ", "Protoss ", "Zerg "}) if (n.rfind(r, 0) == 0) return n.substr(std::strlen(r));
			return n; };
		// Its command icon: a unit's id, a research's or upgrade's from OpenBW's types.
		auto item_icon = [&](const tech::Item& it) { if (it.kind == tech::Kind::unit) return it.id; if (!s.game) return -1;
			return it.kind == tech::Kind::research ? s.game->fn().get_tech_type((TechTypes)it.id)->icon : s.game->fn().get_upgrade_type((UpgradeTypes)it.id)->icon; };
		auto build_menu = [&]() {
			menu.root = MenuItem{}; menu.close(); placing = UnitTypes::None; join_squad = Squads::kBravo;
			const auto& T = my_table(); auto entry = [&](const tech::Item& it, int act) { return leaf(game_name(it), act, (int)(&it - &T[0]), item_icon(it)); };
			auto page = [](const std::string& l, int icon, std::vector<MenuItem> c) { MenuItem m; m.label = l; m.icon = icon; m.children = std::move(c); return m; };
			// the support calls by the player's race (their units' icons; the Comsat scan's own)
			const int race = s.game ? (int)s.game->st().players[s.game->owner()].race : 1; const Support::RaceKit& rk = Support::kit(race);
			std::vector<MenuItem> support = {leaf(Support::title(Support::kScan, race), kMSupport, Support::kScan, rk.eye == UnitTypes::Spell_Scanner_Sweep ? (s.game ? s.game->fn().get_tech_type(TechTypes::Scanner_Sweep)->icon : -1) : (int)rk.eye),
				leaf(Support::title(Support::kDrop, race), kMSupport, Support::kDrop, (int)rk.carrier), leaf(Support::title(Support::kAirstrike, race), kMSupport, Support::kAirstrike, (int)rk.striker)};
			const int basic = race == 0 ? (int)UnitTypes::Zerg_Zergling : race == 2 ? (int)UnitTypes::Protoss_Zealot : (int)UnitTypes::Terran_Marine; // the squad page's icon
			auto order = [&](int q, const char* l, int o, int icon) { return leaf(l, kMSquad, q * 8 + o, icon); };
			if (!s.director) {
				const int me = s.game ? s.game->owner() : 0;
				const bool has_support = !s.campaign_mission || (s.support && s.support->any(me));
				std::vector<MenuItem> sq_orders = {order(Squads::kAlpha, "Follow me", Squads::kFollow, 233), order(Squads::kAlpha, "Attack here", Squads::kAttack, 230),
					order(Squads::kAlpha, "Move here", Squads::kMove, 228), order(Squads::kAlpha, "Hold", Squads::kHold, 255)};
				if (has_support) { menu.root.children = support; if (s.squads) menu.root.children.push_back(page("Squad", basic, sq_orders)); }
				else if (s.squads) menu.root.children = sq_orders;
				return; }
			// the race's pages and their icons: Produce lists its combat units in table order (no workers, buildings, Overlords)
			using U = UnitTypes; const bool zerg = race == 0, protoss = race == 2; const Director::Kit kit = Director::kit(race);
			MenuItem produce = page("Produce", (int)(zerg ? U::Zerg_Hatchery : protoss ? U::Protoss_Gateway : U::Terran_Barracks), {});
			for (const auto& it : T) { if (it.kind != tech::Kind::unit || tech::is_worker((U)it.id) || it.id == (int)U::Zerg_Overlord) continue;
				tech::Make how = tech::make(it); if (how == tech::Make::place || how == tech::Make::morph_building || how == tech::Make::addon) continue;
				produce.children.push_back(entry(it, kMProduce)); produce.children.back().counted = true; }
			produce.children.push_back(leaf("Remove the last entry", kMRemoveLast, 0, 236));
			MenuItem research = page("Research", (int)(zerg ? U::Zerg_Queens_Nest : protoss ? U::Protoss_Templar_Archives : U::Terran_Academy), {}),
				upgrades = page("Upgrades", (int)(zerg ? U::Zerg_Evolution_Chamber : protoss ? U::Protoss_Forge : U::Terran_Engineering_Bay), {});
			for (const auto& it : T) if (it.kind == tech::Kind::research) research.children.push_back(entry(it, kMResearch)); else if (it.kind == tech::Kind::upgrade) upgrades.children.push_back(entry(it, kMResearch));
			MenuItem squads = page("Squads", basic, {});
			const int hero_icon = (int)fps_player_unit((race_t)race), join_icon = (int)(zerg ? U::Zerg_Hatchery : protoss ? U::Protoss_Gateway : U::Terran_Barracks);
			const U d1 = zerg ? U::Zerg_Sunken_Colony : protoss ? U::Protoss_Photon_Cannon : U::Terran_Bunker, d2 = zerg ? U::Zerg_Spore_Colony : protoss ? U::Protoss_Shield_Battery : U::Terran_Missile_Turret; // the race's defences
			for (int q = 0; q < Squads::kSquads; ++q) {
				MenuItem b = page(Squads::name(q), q == Squads::kEscort ? hero_icon : basic, {}), join = leaf(std::string("New units join ") + Squads::name(q), kMJoin, q, join_icon);
				if (q == Squads::kEscort) b.children = {order(q, "Follow me", Squads::kFollow, 233), join};
				else b.children = {order(q, "Attack here", Squads::kAttack, 230), order(q, "Move here", Squads::kMove, 228), order(q, "Hold", Squads::kHold, 255), order(q, "Follow me", Squads::kFollow, 233), order(q, "Defend the base", Squads::kDefend, (int)d1), join};
				squads.children.push_back(b); }
			MenuItem build = page("Build", 234, {leaf(game_name(*tech::find(tech::Kind::unit, (int)d1)), kMBuild, (int)d1, (int)d1), leaf(game_name(*tech::find(tech::Kind::unit, (int)d2)), kMBuild, (int)d2, (int)d2)});
			menu.root.children = {produce, research, upgrades, squads, build, leaf("Expand", kMExpand, 0, (int)kit.hall)};
			if (s.support) menu.root.children.push_back(page("Support", zerg || protoss ? (int)rk.eye : (int)U::Terran_Comsat_Station, support));
		};
		build_menu();
		auto support_key = [&](int c) { std::string why = s.support->call(c, pick.gx, pick.gy, pick.ground); cmd.say(why.empty() ? std::string(s.support->title_of(c)) + " called" : why); };
		// Research and upgrades: the level the next entry would be (1 for a research), 0 when there is nothing left to add
		// (researched or listed; an upgrade's last level reached or listed).
		auto next_level = [&](const tech::Item& item) -> int {
			if (!s.game || !s.director) return 0; Game& G = *s.game; int me = G.owner(), listed = 0;
			for (const auto& e : s.director->entries()) if (e.item == &item) listed = std::max(listed, item.kind == tech::Kind::upgrade ? e.count : 1);
			if (item.kind == tech::Kind::research) { TechTypes t = (TechTypes)item.id; return listed || G.fn().player_has_researched(me, t) || G.fn().player_is_researching(me, t) || !G.fn().player_tech_available(me, t) ? 0 : 1; }
			UpgradeTypes u = (UpgradeTypes)item.id; int lvl = std::max(listed, G.st().upgrade_levels[me][u] + (G.st().upgrade_upgrading[me][u] ? 1 : 0)) + 1;
			return lvl <= G.fn().player_max_upgrade_level(me, u) ? lvl : 0; };
		// What a menu action does, aimed at the crosshair now; false when it is refused for the aim (the menu stays open).
		auto menu_do = [&](const MenuItem& it, int count, bool keep) -> bool {
			const auto& T = my_table(); xy at{(int)pick.gx, (int)pick.gy};
			switch (it.action) {
				case kMSupport: if (s.support) { int me = s.game->owner(); bool ready = s.support->charges(me, it.arg) > 0 && s.support->seconds_left(me, it.arg) == 0;
					if (ready && !pick.ground) { cmd.say("Aim at the floor to call support"); return false; } support_key(it.arg); } break;
				case kMSquad: if (s.squads) { int q = it.arg / 8, o = it.arg % 8; if ((o == Squads::kAttack || o == Squads::kMove) && !pick.ground) { cmd.say("Aim at the floor to give that order"); return false; }
					s.squads->order(q, (Squads::Order)o, at); cmd.say(std::string(Squads::name(q)) + ": " + Squads::order_name(o)); } break;
				case kMJoin: join_squad = it.arg; cmd.say(std::string("New units join ") + Squads::name(it.arg)); break;
				case kMProduce: if (s.director) { const auto& item = T[(size_t)it.arg]; s.director->add(item.name, count, keep, join_squad);
					cmd.say(game_name(item) + " x" + std::to_string(count) + (keep ? " (maintain)" : "") + " for " + Squads::name(join_squad)); } break;
				case kMRemoveLast: if (s.director && !s.director->entries().empty()) { s.director->remove(s.director->entries().size() - 1); cmd.say("Last production entry removed"); } break;
				case kMResearch: if (s.director) { const auto& item = T[(size_t)it.arg]; int lvl = next_level(item);
					if (!lvl) { cmd.say(game_name(item) + (item.kind == tech::Kind::upgrade ? ": no level left to add" : ": researched or listed already")); break; }
					s.director->add(item.name, lvl); cmd.say(game_name(item) + (item.kind == tech::Kind::upgrade ? " level " + std::to_string(lvl) : std::string())); } break;
				case kMBuild: placing = (UnitTypes)it.arg; cmd.say("Place it with LMB at the crosshair, RMB cancels"); break;
				case kMExpand: if (s.director) { s.director->expand(); cmd.say("Expanding to the nearest free base"); } break;
			}
			return true; };
		// A key while the menu is open (SDL key code and modifiers): pick, back or close.
		auto menu_key = [&](SDL_Keycode k, uint16_t mod) {
			if (k == SDLK_ESCAPE || (k == SDLK_c && menu.numbered() && !menu.counting())) { menu.close(); return; }
			if (k == SDLK_BACKSPACE) { menu.back(); if (!menu.open) cmd.say("Cancelled"); return; }
			char c = k >= SDLK_KP_1 && k <= SDLK_KP_9 ? char('1' + (k - SDLK_KP_1)) : k == SDLK_KP_0 ? '0' : (k >= SDLK_0 && k <= SDLK_9) || (k >= SDLK_a && k <= SDLK_z) ? (char)k : 0;
			if (!c) return;
			Menu::Pick p = menu.press(c, mod & KMOD_SHIFT);
			if (p.item && menu_do(*p.item, p.count, p.keep)) menu.close(); };
		// Build: where the footprint goes (top-left tile under the crosshair) and whether the player can build there.
		auto placement = [&](xy_t<size_t>& tile) -> bool { if (placing == UnitTypes::None || !pick.ground || !s.game) return false; Game& G = *s.game;
			const unit_type_t* ut = G.fn().get_unit_type(placing); tile = {(size_t)std::max(0, (int)(pick.gx - ut->placement_size.x / 2 + 16) / 32), (size_t)std::max(0, (int)(pick.gy - ut->placement_size.y / 2 + 16) / 32)};
			xy c{(int)tile.x * 32 + ut->placement_size.x / 2, (int)tile.y * 32 + ut->placement_size.y / 2}; unit_t* scv = nullptr; const UnitTypes w = Director::kit(my_race()).worker;
			for (unit_t& u : G.st().player_units[G.owner()]) if (u.unit_type->id == w && !G.fn().unit_dying(&u) && (!scv || std::hypot(u.sprite->position.x - c.x, u.sprite->position.y - c.y) < std::hypot(scv->sprite->position.x - c.x, scv->sprite->position.y - c.y))) scv = &u;
			const tech::Item* it = tech::find(tech::Kind::unit, (int)placing); // Sunken, Spore: a Creep Colony goes there; Cannon, Battery: a Pylon comes beside it if unpowered
			const unit_type_t* as = it && it->at == UnitTypes::Zerg_Creep_Colony ? G.fn().get_unit_type(UnitTypes::Zerg_Creep_Colony) : G.fn().ut_requires_psionic_matrix(ut) ? G.fn().get_unit_type(UnitTypes::Protoss_Pylon) : ut;
			return scv && G.fn().can_place_building(scv, G.owner(), as, c, false, false); };
		bool help = false, show_objectives = true; int objectives_seen = -1; std::string compass_mark; // H: the controls overlay; O: the mission's objectives panel; the cardinal mark at the compass's centre (tests)
		Feedback fx; const unit_t* last_tgt = nullptr; // tracers, impact puffs, hit marker, damage direction, low HP (fp_feedback.h); the last target aimed at
		// Multiplayer: commanding the base (free camera, game-mode controls) instead of playing the hero; when to say that
		// this game waits for the other player's; the hero last followed (a respawned hero is a new unit).
		bool commander = false; WaitIndicator wait; int last_hero_id = -1;
		// --watch: whose eyes the game is seen through (a player slot: their hero, their fog of war), -1 all of it
		int watch_slot = -1;
		auto watch_as = [&](int k) { // 0: all, 1 / 2: the player in the lower / higher slot
			if (!s.watch) return;
			int lo = std::min(s.game->owner(), s.game->enemy()), hi = std::max(s.game->owner(), s.game->enemy());
			watch_slot = k == 1 ? lo : k == 2 ? hi : -1; s.r->set_viewer(watch_slot);
			v.follow = watch_slot >= 0 && s.watched ? s.watched->hero(watch_slot) : nullptr;
			cmd.say(watch_slot < 0 ? std::string("Seeing all of it (free camera)") : "Through " + s.name_of(watch_slot) + "'s eyes" + (v.follow ? "" : " (their hero is down)"));
			s.r->update_units(acc / sim_dt, 0);
		};
		// Top-down view (V): the classic camera over the same snapshot as the first-person view, at twice its resolution (the
		// HD art has 4 texels per map px). Commanding in a game with a hero (F) is from above unless V switched that to the
		// first-person free camera. The mouse: its place on the top-down frame (td px; -1 outside), a box being dragged.
		std::unique_ptr<TopDown> td; std::vector<uint32_t> td_fb((size_t)a.rw * 2 * a.rh * 2);
		SDL_Texture* td_tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, a.rw * 2, a.rh * 2);
		auto make_td = [&] { td = std::make_unique<TopDown>(s.st(), s.fn(), assets, a.rw * 2, a.rh * 2); };
		make_td();
		bool topdown = false, td_commanding = true, td_drag = false, td_pan = false, td_mm = false; TopView tv; double mouse_x = -1, mouse_y = -1, drag_x = 0, drag_y = 0;
		auto scene = [&]() { int ow, oh; SDL_GetRendererOutputSize(ren, &ow, &oh); double sc = std::min((double)ow / a.rw, (double)oh / a.rh); // the scene letterboxed, aspect kept
			return SDL_Rect{(int)((ow - a.rw * sc) / 2), (int)((oh - a.rh * sc) / 2), (int)(a.rw * sc), (int)(a.rh * sc)}; };
		auto win_to_td = [&](double wx, double wy, double& x, double& y) { // window coordinates (mouse events) to the top-down frame's px
			int ww, wh, ow, oh; SDL_GetWindowSize(win, &ww, &wh); SDL_GetRendererOutputSize(ren, &ow, &oh); SDL_Rect d = scene();
			x = (wx * ow / std::max(1, ww) - d.x) * td->width() / std::max(1, d.w); y = (wy * oh / std::max(1, wh) - d.y) * td->height() / std::max(1, d.h); };
		auto td_to_win = [&](double x, double y, int& wx, int& wy) {
			int ww, wh, ow, oh; SDL_GetWindowSize(win, &ww, &wh); SDL_GetRendererOutputSize(ren, &ow, &oh); SDL_Rect d = scene();
			wx = (int)std::lround((d.x + x * d.w / td->width()) * ww / std::max(1, ow)); wy = (int)std::lround((d.y + y * d.h / td->height()) * wh / std::max(1, oh)); };
		auto set_topdown = [&](bool on) {
			if (on == topdown) return;
			topdown = on; td_drag = td_pan = td_mm = false; mouse_x = mouse_y = -1;
			if (on) { tv.x = v.cam.x; tv.y = v.cam.y; td->clamp(tv); SDL_SetRelativeMouseMode(SDL_FALSE); }
			else { if (!v.follow && s.r->can_stand(tv.x, tv.y, v.radius)) { v.cam.x = tv.x; v.cam.y = tv.y; } // the first-person camera where the view was
				SDL_SetRelativeMouseMode(captured ? SDL_TRUE : SDL_FALSE); }
		};
		auto set_commander = [&](bool on) {
			if (!s.fps || on == commander) return;
			commander = on; firing = false; moving = false;
			if (on) { v.follow = nullptr; if (s.fps->direct()) s.fps->halt(); s.fps->set_trigger_mode(Fps::kTriggerFree);
				if (unit_t* h = s.fps->player()) { v.cam.x = h->sprite->position.x; v.cam.y = h->sprite->position.y; } set_topdown(td_commanding);
				cmd.say(s.net() ? "Commanding your base: F back to your hero (it fights on its own meanwhile)" : "Your hero fights on its own: F back into it"); }
			else { set_topdown(false); s.fps->set_trigger_mode(Fps::kTriggerUp); if (unit_t* h = s.fps->player()) { v.follow = h; s.game->select(h); } cmd.say("Back in your hero"); }
		};
		// The mouse in the top-down view: LMB click selects (Shift adds) or, in a replay, follows the unit; LMB drag selects
		// your units in the box (units before buildings, 12 at most); RMB orders the selection; the wheel zooms about the
		// mouse; MMB drags the map.
		auto td_mouse = [&](const SDL_Event& e) {
			if (e.type == SDL_MOUSEWHEEL) {
				int k = 0; while (k < 4 && TopDown::kZooms[k] < tv.zoom - 1e-9) ++k;
				float wy = e.wheel.y ? (float)e.wheel.y : e.wheel.preciseY; if (e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) wy = -wy;
				int nk = std::max(0, std::min(4, k + (wy > 0 ? 1 : wy < 0 ? -1 : 0)));
				double fx = mouse_x >= 0 ? mouse_x : td->width() / 2.0, fy = mouse_y >= 0 ? mouse_y : td->height() / 2.0, mx, my; td->to_map(tv, fx, fy, mx, my);
				tv.zoom = TopDown::kZooms[nk]; tv.x = mx - (fx - td->width() / 2.0) / tv.zoom; tv.y = my - (fy - td->height() / 2.0) / tv.zoom; td->clamp(tv); return;
			}
			double x, y; if (e.type == SDL_MOUSEMOTION) win_to_td(e.motion.x, e.motion.y, x, y); else win_to_td(e.button.x, e.button.y, x, y);
			if (td_pan && e.type == SDL_MOUSEMOTION && mouse_x >= 0) { tv.x -= (x - mouse_x) / tv.zoom; tv.y -= (y - mouse_y) / tv.zoom; td->clamp(tv); v.follow = nullptr; }
			mouse_x = x; mouse_y = y;
			double mmx, mmy; const bool on_mm = td->on_minimap(x, y, mmx, mmy);
			if (e.type == SDL_MOUSEMOTION) { if (td_mm && on_mm) { tv.x = mmx; tv.y = mmy; td->clamp(tv); } return; }
			bool shift = SDL_GetModState() & KMOD_SHIFT, down = e.type == SDL_MOUSEBUTTONDOWN;
			if (e.button.button == SDL_BUTTON_LEFT && !down && td_mm) { td_mm = false; return; }
			if (on_mm && down && e.button.button == SDL_BUTTON_LEFT) { td_mm = true; v.follow = nullptr; tv.x = mmx; tv.y = mmy; td->clamp(tv); return; }
			if (on_mm && down && e.button.button == SDL_BUTTON_RIGHT) { if (!s.live()) return; if (!s.game->selected()) cmd.say("Select a unit first (left-click, or drag a box)"); else s.game->smart_order(xy{(int)mmx, (int)mmy}, nullptr, shift); return; }
			if (e.button.button == SDL_BUTTON_MIDDLE) { td_pan = down; return; }
			if (e.button.button == SDL_BUTTON_LEFT && down) { td_drag = true; drag_x = x; drag_y = y; return; }
			if (e.button.button == SDL_BUTTON_LEFT && td_drag) {
				td_drag = false;
				if (std::hypot(x - drag_x, y - drag_y) < 5) { // a click
					unit_t* u = const_cast<unit_t*>(td->unit_at(x, y));
					if (!s.live()) { v.follow = u; if (u) cmd.say("Following " + cmd.name(u) + " (scroll or F to let go)"); }
					else if (u) { if (shift && cmd.own(u)) s.game->select_add(u); else s.game->select(u); }
					return;
				}
				if (!s.live()) return;
				std::vector<unit_t*> units, buildings;
				for (const unit_t* c : td->units_in(drag_x, drag_y, x, y)) if (cmd.own(c)) (s.fn().ut_building(c) ? buildings : units).push_back(const_cast<unit_t*>(c));
				if (units.empty()) units = buildings;
				if (!units.empty()) { s.game->select(units, shift); cmd.say(bwgame::format("Selected %d unit%s", (int)std::min<size_t>(12, units.size()), units.size() == 1 ? "" : "s")); }
				return;
			}
			if (e.button.button == SDL_BUTTON_RIGHT && down && s.live()) {
				Game& G = *s.game; double mx, my; td->to_map(tv, x, y, mx, my);
				const unit_t* u = td->unit_at(x, y);
				if (!G.selected()) cmd.say("Select a unit first (left-click, or drag a box)");
				else if (u) G.smart_order(u->sprite->position, const_cast<unit_t*>(u), shift);
				else if (mx >= 0 && my >= 0 && mx < s.r->map_w() && my < s.r->map_h()) G.smart_order(xy{(int)mx, (int)my}, nullptr, shift);
			}
		};

		if (a.topdown) { if (s.fps) set_commander(true); else set_topdown(true); }
		SelfTest st; bool campaign_test = a.selftest_input && s.campaign_mission != nullptr, director_test = a.selftest_input && s.director && !s.net() && !s.skirmish && !s.mission, live_test = a.selftest_input && s.live() && !s.fps && !s.inspecting && !s.director, fps_test = a.selftest_input && s.fps && !s.net() && !s.mission && !s.skirmish, skirmish_test = a.selftest_input && s.skirmish, mission_test = a.selftest_input && s.mission != nullptr && !s.campaign_mission, net_test = a.selftest_input && s.net(), watch_test = a.selftest_input && s.watch;
		bool inspect_test = a.selftest_input && s.inspecting;

		// ---- scripted selftest plans ----
		// --screenshot: frames of the view shown at named steps
		std::string window_shot; // --screenshot: the next frame's window, HUD and all, is saved there (shot_window)
		auto shot_window = [&](const char* tag) { if (a.screenshot.empty()) return; std::string f = a.screenshot; size_t dot = f.rfind('.'); f.insert(dot == std::string::npos ? f.size() : dot, tag); window_shot = f; };
		auto shot = [&](const char* tag) { if (a.screenshot.empty()) return; std::string f = a.screenshot; size_t dot = f.rfind('.'); f.insert(dot == std::string::npos ? f.size() : dot, tag);
			if (topdown) save_ppm(f, td_fb, td->width(), td->height()); else save_ppm(f, fb, a.rw, a.rh); };
		// top-down: the mouse to a point of the frame (td px), a click there, a map point's place on the frame
		auto td_move = [&](double x, double y) { int wx, wy; td_to_win(x, y, wx, wy); push_motion_at(wx, wy); };
		auto td_click = [&](Uint8 b, double x, double y) { int wx, wy; td_to_win(x, y, wx, wy); push_motion_at(wx, wy); push_button_at(b, wx, wy, true); push_button_at(b, wx, wy, false); };
		auto td_at = [&](double mx, double my, double& x, double& y) { td->to_screen(tv, mx, my, x, y); return x > 30 && y > 30 && x < td->width() - 30 && y < td->height() - 30; };
		double st_x0 = v.cam.x, st_y0 = v.cam.y, st_h0 = v.cam.heading; int st_pause_f = 0, st_before_restart = 0; bool st_paused_at_check = false;
		if (a.selftest_input && !s.live() && !s.watch) {
			auto K = [&](double t, const char* w, std::function<void()> f) { st.plan.push_back({t, w, f}); };
			K(0.1, "note start", [&] { st_x0 = v.cam.x; st_y0 = v.cam.y; });
			K(0.6, "walk", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_W, SDLK_w); });
			K(1.5, "check walk", [&] { double d = std::hypot(v.cam.x - st_x0, v.cam.y - st_y0); st.check("W moves the free camera (" + std::to_string((int)d) + " px)", d > 20); });
			K(1.6, "look", [&] { st_h0 = v.cam.heading; push_motion(200); });
			K(1.9, "check look", [&] { double dh = std::fmod(v.cam.heading - st_h0 + 360.0, 360.0); st.check("mouse motion turns the camera by 30 degrees (got " + std::to_string(dh) + ")", std::fabs(dh - 30.0) < 1.0); });
			K(2.2, "stop", [&] { push_key(SDL_KEYUP, SDL_SCANCODE_W, SDLK_w); });
			K(2.4, "follow", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_TAB, SDLK_TAB); });
			K(2.7, "check follow", [&] { st.check("TAB follows a unit", v.follow != nullptr); });
			K(2.8, "shot", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_F12, SDLK_F12); });
			K(3.0, "pause", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_P, SDLK_p); });
			K(3.2, "note pause frame", [&] { st_pause_f = s.frame(); st_paused_at_check = paused; });
			K(3.7, "check pause", [&] { st.check("P pauses the simulation", st_paused_at_check && s.frame() == st_pause_f); push_key(SDL_KEYDOWN, SDL_SCANCODE_P, SDLK_p); });
			K(3.8, "restart", [&] { st_before_restart = s.frame(); push_key(SDL_KEYDOWN, SDL_SCANCODE_R, SDLK_r); });
			K(4.1, "check restart", [&] { st.check("R restarts the replay", s.frame() < st_before_restart && s.frame() >= a.start_frame && s.frame() < a.start_frame + 40);
				FILE* f = fopen("fp_shot_000.ppm", "rb"); st.check("F12 wrote a screenshot", f != nullptr); if (f) fclose(f); });
			static double td_x0 = 0; static bool east = true;
			K(4.3, "V", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_V, SDLK_v); });
			K(4.5, "check top-down", [&] { st.check("V switches to the top-down view (" + std::to_string(td->drawn()) + " images drawn)", topdown && td->drawn() > 0);
				td_x0 = tv.x; east = tv.x < s.r->map_w() / 2; push_key(SDL_KEYDOWN, east ? SDL_SCANCODE_D : SDL_SCANCODE_A, east ? SDLK_d : SDLK_a); });
			K(4.9, "release", [&] { push_key(SDL_KEYUP, east ? SDL_SCANCODE_D : SDL_SCANCODE_A, east ? SDLK_d : SDLK_a); });
			K(5.0, "check scroll", [&] { st.check("D / A scroll it (" + std::to_string((int)std::fabs(tv.x - td_x0)) + " px)", std::fabs(tv.x - td_x0) > 50); td_move(td->width() / 2.0, td->height() / 2.0); push_wheel(1); });
			K(5.2, "check zoom", [&] { st.check(bwgame::format("the wheel zooms in (x%.1f)", tv.zoom).c_str(), tv.zoom > 2); });
			K(5.3, "click a unit", [&] { for (auto& u : s.r->units()) { double x, y; if (u.ptr && u.owner < 8 && td_at(u.x, u.y, x, y)) { td_click(SDL_BUTTON_LEFT, x, y); return; } }
				st.check("a unit in view to click", false); });
			K(5.6, "check follow", [&] { st.check("in a replay a click on a unit follows it" + (v.follow ? " (" + cmd.name(v.follow) + ")" : std::string()), v.follow != nullptr); shot("_topdown");
				int x0 = 8, y0 = td->height() - 8 - td->height() / 4, n = td->height() / 4; td_click(SDL_BUTTON_LEFT, x0 + n * 0.5, y0 + n * 0.5); }); // the minimap's centre
			K(5.7, "check minimap", [&] { st.check(bwgame::format("a click on the minimap's middle moves the view to the map's middle (%.0f,%.0f)", tv.x, tv.y).c_str(),
				std::fabs(tv.x - s.r->map_w() / 2) < 40 && std::fabs(tv.y - s.r->map_h() / 2) < 40 && !v.follow); });
			K(5.8, "V", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_V, SDLK_v); });
			K(6.0, "check first person", [&] { st.check("V again: back in first person", !topdown); });
			K(6.1, "quit", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_Q, SDLK_q); });
		}
		// Helpers for the live-game plan live in this scope, not inside the if-block: the plan's lambdas run later in the main loop.
		auto G = [&]() -> Game& { return *s.game; };
		auto F_ = [&]() -> Fps& { return *s.fps; };
		auto aim_at = [&](const unit_t* u, double dist) { // teleport the free camera to a clear spot `dist` px from u, looking at it
			v.follow = nullptr; double ux = u->sprite->position.x, uy = u->sprite->position.y;
			for (int k = 0; k < 16; ++k) { double ang = k * 3.14159265358979 / 8, cx = ux + std::cos(ang) * dist, cy = uy + std::sin(ang) * dist;
				if (!s.r->can_stand(cx, cy, 6)) continue;
				v.cam.x = cx; v.cam.y = cy; v.cam.heading = std::atan2(uy - cy, ux - cx) * 180.0 / 3.14159265358979; v.cam.pitch = 0; return true; }
			return false; };
		auto aim_ground = [&](double dist) { v.cam.pitch = -(s.r->params().eye_h * (a.rw / 2.0 / std::tan(s.r->params().fov * 3.14159265358979 / 360.0))) / dist; };
		auto own_of = [&](UnitTypes t) { return G().find([&](unit_t* u) { return u->owner == G().owner() && u->unit_type->id == t; }); };
		// Camera spot + floor target for the live tests: terrain clear between them, no unit near the target or the line,
		// and (for building) a placement OpenBW itself accepts. Sets the camera and returns the target in gx/gy.
		auto aim_open = [&](const unit_t* actor, double dist, const unit_type_t* build_type, double& gx, double& gy) {
			v.follow = nullptr; double ux = actor->sprite->position.x, uy = actor->sprite->position.y;
			for (int ring = 0; ring < 3; ++ring) for (int k = 0; k < 24; ++k) {
				double ang = k * 3.14159265358979 / 12, cd = 30 + ring * 40, cx = ux + std::cos(ang) * cd, cy = uy + std::sin(ang) * cd;
				double tx = cx + std::cos(ang) * dist, ty = cy + std::sin(ang) * dist;
				if (!s.r->can_stand(cx, cy, 6) || !s.r->can_stand(tx, ty, 6)) continue;
				bool clear = true; for (double t = 0; t <= dist && clear; t += 8) clear = s.r->can_stand(cx + std::cos(ang) * t, cy + std::sin(ang) * t, 6);
				for (auto& un : s.r->units()) { if (un.ptr == actor) continue; // keep units away from the line of sight, the target and the camera
					double dx = un.x - tx, dy = un.y - ty; if (std::hypot(dx, dy) < 90 + un.r) clear = false;
					for (double t = 0; t <= dist && clear; t += 16) if (std::hypot(un.x - (cx + std::cos(ang) * t), un.y - (cy + std::sin(ang) * t)) < 40 + un.r) clear = false;
					if (std::hypot(un.x - cx, un.y - cy) < 40 + un.r) clear = false; }
				if (!clear) continue;
				if (build_type) { xy pos{(int)(tx / 32) * 32 + build_type->placement_size.x / 2, (int)(ty / 32) * 32 + build_type->placement_size.y / 2};
					if (!s.fn().can_place_building(actor, actor->owner, build_type, pos, false, false)) continue; }
				v.cam.x = cx; v.cam.y = cy; v.cam.heading = ang * 180.0 / 3.14159265358979; aim_ground(dist); gx = tx; gy = ty; return true; }
			return false; };
		if (live_test) { // live-game plan: aim, select, order, train, possess, build, all through real input events
			speed = 4.0;
			auto K = [&](double t, const char* w, std::function<void()> f) { st.plan.push_back({t, w, f}); };
			static unit_t* cc = nullptr; static unit_t* w = nullptr; static double gx = 0, gy = 0; static int minerals0 = 0, depots0 = 0;
			K(0.5, "aim at the Command Center", [&] { cc = own_of(UnitTypes::Terran_Command_Center); st.check("camera placed in front of the Command Center", cc && aim_at(cc, 200)); });
			K(1.0, "LMB", [&] { push_button(SDL_BUTTON_LEFT); });
			K(1.4, "check select CC", [&] { st.check("left-click selects the unit under the crosshair (Command Center)", G().selected() == cc && cc != nullptr); });
			K(1.5, "train", [&] { minerals0 = G().minerals(); push_key(SDL_KEYDOWN, SDL_SCANCODE_T, SDLK_t); });
			K(1.9, "check train", [&] { st.check("T trains an SCV (minerals " + std::to_string(minerals0) + " -> " + std::to_string(G().minerals()) + ")", G().minerals() == minerals0 - 50); });
			K(2.0, "aim at an SCV", [&] { w = own_of(UnitTypes::Terran_SCV); st.check("camera placed in front of an SCV", w && aim_at(w, 150)); });
			K(2.4, "LMB", [&] { push_button(SDL_BUTTON_LEFT); });
			K(2.8, "check select SCV", [&] { st.check("left-click selects an SCV", G().selected() != nullptr && G().selected()->unit_type->id == UnitTypes::Terran_SCV); w = G().selected(); });
			K(2.9, "aim at floor", [&] { st.check("found a clear, reachable floor point to aim at", aim_open(w, 130, nullptr, gx, gy)); });
			K(3.3, "RMB", [&] { std::cout << "  [diag] at RMB: pick.unit=" << (pick.unit ? cmd.name(pick.unit) : std::string("none")) << " pick.ground=" << pick.ground << " (" << (int)pick.gx << "," << (int)pick.gy << ") aimed (" << (int)gx << "," << (int)gy << ") SCV at (" << w->sprite->position.x << "," << w->sprite->position.y << ")\n"; push_button(SDL_BUTTON_RIGHT); });
			K(5.5, "check move", [&] { double d = std::hypot(w->sprite->position.x - gx, w->sprite->position.y - gy); st.check("right-click on the floor moves the SCV there (ended " + std::to_string((int)d) + " px from the aimed point)", d < 40); });
			K(5.6, "possess", [&] { G().select(w); push_key(SDL_KEYDOWN, SDL_SCANCODE_E, SDLK_e); });
			K(5.9, "check possess", [&] { st.check("E possesses the selected unit", v.follow == w); st_x0 = w->sprite->position.x; st_y0 = w->sprite->position.y; });
			K(6.0, "W down", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_W, SDLK_w); });
			K(7.2, "W up", [&] { push_key(SDL_KEYUP, SDL_SCANCODE_W, SDLK_w); });
			K(7.6, "check drive", [&] { double d = std::hypot(w->sprite->position.x - st_x0, w->sprite->position.y - st_y0); st.check("W drives the possessed SCV (moved " + std::to_string((int)d) + " px)", d > 40); });
			K(8.2, "check stopped", [&] { static double px = w->sprite->position.x, py = w->sprite->position.y; (void)px; (void)py; st.check(s.fps && s.fps->direct() ? "releasing W stops it (velocity " + std::to_string((int)F_().speed()) + ")" : "releasing W stops it (order id " + std::to_string((int)w->order_type->id) + ")",
					s.fps && s.fps->direct() ? F_().speed() < 2.0 : (w->order_type->id == Orders::Stop || w->order_type->id == Orders::Nothing || w->order_type->id == Orders::PlayerGuard)); });
			K(8.3, "build", [&] { G().st().current_minerals[G().owner()] = 500; depots0 = G().count([&](unit_t* u) { return u->owner == G().owner() && u->unit_type->id == UnitTypes::Terran_Supply_Depot; });
				G().select(w); st.check("found a valid Supply Depot site to aim at", aim_open(w, 110, G().fn().get_unit_type(UnitTypes::Terran_Supply_Depot), gx, gy)); });
			K(8.5, "B", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_B, SDLK_b); });
			K(8.9, "diag build", [&] { std::cout << "  [diag] after B: msg=\"" << cmd.msg << "\" minerals " << G().minerals() << " SCV order " << (int)w->order_type->id << " at (" << w->sprite->position.x << "," << w->sprite->position.y << ")\n"; });
			K(14.0, "check build", [&] { int n = G().count([&](unit_t* u) { return u->owner == G().owner() && u->unit_type->id == UnitTypes::Terran_Supply_Depot; }); st.check("B places a Supply Depot (" + std::to_string(depots0) + " -> " + std::to_string(n) + ")", n == depots0 + 1); });
			static std::vector<unit_t*> boxed; static int scvs_on_screen = 0;
			K(14.1, "V", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_V, SDLK_v); });
			K(14.3, "check top-down", [&] { st.check("V: the top-down view", topdown); v.follow = nullptr; tv.x = cc->sprite->position.x; tv.y = cc->sprite->position.y; tv.zoom = 2; td->clamp(tv); });
			K(14.5, "click the CC", [&] { double x, y; td_at(cc->sprite->position.x, cc->sprite->position.y, x, y); td_click(SDL_BUTTON_LEFT, x, y); });
			K(14.7, "check click", [&] { st.check("a click on the Command Center selects it", G().selected() == cc); });
			K(14.8, "drag a box", [&] { double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9; scvs_on_screen = 0;
				for (auto& u : s.r->units()) { double x, y; if (u.ptr && u.owner == G().owner() && u.type == (int)UnitTypes::Terran_SCV && td_at(u.x, u.y, x, y) && scvs_on_screen < 12) {
					++scvs_on_screen; x0 = std::min(x0, x); y0 = std::min(y0, y); x1 = std::max(x1, x); y1 = std::max(y1, y); } }
				int a0, b0, a1, b1; td_to_win(x0 - 3, y0 - 3, a0, b0); td_to_win(x1 + 3, y1 + 3, a1, b1);
				push_motion_at(a0, b0); push_button_at(SDL_BUTTON_LEFT, a0, b0, true); push_motion_at(a1, b1); push_button_at(SDL_BUTTON_LEFT, a1, b1, false); });
			K(15.1, "check box", [&] { boxed = G().selection(); int n = 0; for (unit_t* u : boxed) n += u->unit_type->id == UnitTypes::Terran_SCV;
				st.check("dragging a box selects your units in it, without the buildings (" + std::to_string(n) + " SCVs of " + std::to_string(boxed.size()) + " selected; " + std::to_string(scvs_on_screen) + " in the box)", n >= 2 && n == (int)boxed.size() && n >= scvs_on_screen - 1); });
			K(15.2, "RMB", [&] { // open floor in view, away from units
				for (int k = 0; k < 400; ++k) { double x = 60 + (k * 131) % (td->width() - 120), y = 60 + (k * 71) % (td->height() - 120), mx, my; td->to_map(tv, x, y, mx, my);
					bool clear = s.r->can_stand(mx, my, 16); for (auto& u : s.r->units()) if (std::hypot(u.x - mx, u.y - my) < u.r + 48) clear = false;
					if (clear) { gx = mx; gy = my; td_click(SDL_BUTTON_RIGHT, x, y); return; } }
				st.check("open floor in view to order the SCVs to", false); });
			K(17.6, "check order", [&] { int n = 0; for (unit_t* u : boxed) n += std::hypot(u->sprite->position.x - gx, u->sprite->position.y - gy) < 80;
				st.check("right-click on the floor sends them there (" + std::to_string(n) + " of " + std::to_string(boxed.size()) + " arrived)", n >= 1); shot("_topdown"); });
			K(17.8, "V", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_V, SDLK_v); });
			K(18.0, "check first person", [&] { st.check("V again: back in first person", !topdown); });
			K(18.2, "H", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_H, SDLK_h); });
			K(18.3, "check help", [&] { st.check("H shows the controls", help); push_key(SDL_KEYDOWN, SDL_SCANCODE_H, SDLK_h); });
			K(18.4, "check help closed", [&] { st.check("H again hides them", !help); });
			K(18.5, "quit", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_Q, SDLK_q); });
		}

		if (inspect_test) { // inspect plan: the camera circles a unit that stands still; Space, W, L through real input events
			auto K = [&](double t, const char* w, std::function<void()> f) { st.plan.push_back({t, w, f}); };
			static double h0, ux0, uy0, d0, eye0;
			auto dist = [&] { // (copied into the steps: this block ends before they run)
				 unit_t* u = s.inspected(); return u ? std::hypot(v.cam.x - u->sprite->position.x, v.cam.y - u->sprite->position.y) : -1.0; };
			K(0.3, "note start", [&, dist] { unit_t* u = s.inspected(); st.check("the unit to inspect is there", u != nullptr); if (!u) return;
				h0 = v.cam.heading; ux0 = u->sprite->position.x; uy0 = u->sprite->position.y;
				st.check("the camera is at the orbit distance (" + std::to_string((int)dist()) + " px)", std::abs(dist() - orb_dist) < 2); });
			K(0.4, "screenshot", [&] { shot("_inspect_a"); });
			K(1.5, "check circling", [&] { shot("_inspect_b"); unit_t* u = s.inspected(); double turned = std::fmod(v.cam.heading - h0 + 360, 360);
				st.check("the camera circles the unit (" + std::to_string((int)turned) + " deg in 1.2 s)", turned > 10 && turned < 60);
				st.check("the unit stands still", u && u->sprite->position.x == ux0 && u->sprite->position.y == uy0); });
			K(1.6, "Space", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_SPACE, SDLK_SPACE); });
			K(1.8, "note heading", [&] { h0 = v.cam.heading; });
			K(2.6, "check stopped", [&, dist] { st.check("Space stops the circling", std::abs(v.cam.heading - h0) < 0.5); d0 = dist(); });
			K(2.7, "W down", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_W, SDLK_w); });
			K(3.2, "W up", [&] { push_key(SDL_KEYUP, SDL_SCANCODE_W, SDLK_w); });
			K(3.3, "check closer", [&, dist] { st.check("W moves the camera closer (" + std::to_string((int)d0) + " -> " + std::to_string((int)dist()) + " px)", dist() < d0 - 3); eye0 = a.rp.eye_h; });
			K(3.4, "Up down", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_UP, SDLK_UP); });
			K(3.9, "Up up", [&] { push_key(SDL_KEYUP, SDL_SCANCODE_UP, SDLK_UP); });
			K(4.0, "check eye", [&] { st.check("Up raises the eye (" + std::to_string((int)eye0) + " -> " + std::to_string((int)a.rp.eye_h) + " px)", a.rp.eye_h > eye0 + 5 && s.r->params().eye_h == a.rp.eye_h); });
			static bool eye_before;
			K(4.1, "L", [&] { eye_before = s.r->eyelevel(); push_key(SDL_KEYDOWN, SDL_SCANCODE_L, SDLK_l); });
			K(4.3, "check L", [&] { if (assets.eyelevel_count()) st.check("L toggles the eye-level sprites", s.r->eyelevel() != eye_before);
			                         else st.check("L without eye-level sprites says so", cmd.msg.find("No eye-level") != std::string::npos);
				unit_t* u = s.inspected(); // a turret stays turned with its hull (a Siege Tank, --inspect-unit 5)
				if (u && u->subunit) { int hh = (int)G().fn().direction_index(u->heading), th = (int)G().fn().direction_index(u->subunit->heading);
					st.check(bwgame::format("its turret still faces the way its hull does (%d, %d of 256)", th, hh), th == hh); } });
			K(4.5, "quit", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_Q, SDLK_q); });
		}
		if (director_test) { // the production director in the sandbox: --produce marine:2 gives two Marines, at 16x speed
			auto K = [&](double t, const char* w, std::function<void()> f) { st.plan.push_back({t, w, f}); };
			K(0.3, "fast", [&] { speed = 16; st.check(bwgame::format("the production panel lists the entry (%d)", (int)s.director->entries().size()).c_str(), !s.director->entries().empty()); });
			K(22.0, "check", [&] { int n = 0; for (unit_t& u : G().st().player_units[G().owner()]) if (u.unit_type->id == UnitTypes::Terran_Marine) ++n;
				st.check(bwgame::format("the director built a Barracks and trained two Marines (%d) by %d:%02d", n, s.frame() / 24 / 60, s.frame() / 24 % 60).c_str(), n >= 2 && s.director->entries().empty()); });
			K(22.1, "quit", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_Q, SDLK_q); });
		}
		if (skirmish_test) { // skirmish: hero and base; the command menu's pages (Squads, Produce, Research, Upgrades, Build, Expand), a placement, a squad order
			auto K = [&](double t, const char* w, std::function<void()> f) { st.plan.push_back({t, w, f}); };
			// copied into the steps that use it: they run after this block
			auto listed = [&s](const char* name) { int n = 0; for (const auto& e : s.director->entries()) n += std::string(e.item->name) == name; return n; };
			// the race's own entries, as its menu lists them: the first and third unit, the first research and upgrade, the first defence
			static std::string unit1, unit3, research1, upgrade1; static UnitTypes defence1 = UnitTypes::None; static int unit1_arg = -1, produce_n = 0;
			{ const auto& T = my_table(); const auto& R = menu.root.children; unit1_arg = R[0].children[0].arg; unit1 = T[(size_t)unit1_arg].name; unit3 = T[(size_t)R[0].children[2].arg].name;
			  research1 = T[(size_t)R[1].children[0].arg].name; upgrade1 = T[(size_t)R[2].children[0].arg].name; defence1 = (UnitTypes)R[4].children[0].arg; produce_n = (int)R[0].children.size(); }
			static const Director::Kit kit = Director::kit(my_race());
			K(0.5, "check start", [&] { int cc = 0, scv = 0; for (unit_t& u : G().st().player_units[G().owner()]) { cc += tech::satisfies(u.unit_type->id, kit.hall); scv += u.unit_type->id == kit.worker; }
				st.check(bwgame::format("skirmish: your hero (camera on it), a town hall (%d), workers (%d), the director and squads running", cc, scv).c_str(), F_().alive() && v.follow == F_().player() && cc == 1 && scv >= 4 && s.director && s.squads);
				if (unit_t* h = F_().player()) { G().fn().u_set_status_flag(h, unit_t::status_flag_invincible, true); // out onto open ground, away from the base's buildings
					xy c = G().start_location(G().owner()); const double PI = 3.14159265358979323846;
					const int out = kit.race == 0 ? 280 : 360; // a Zerg defence goes on creep: nearer the Hatchery
					for (int k = 0; k < 16; ++k) { xy p{c.x + (int)(std::cos(k * PI / 8) * out), c.y + (int)(std::sin(k * PI / 8) * out)};
						if (p.x > 64 && p.y > 64 && p.x < (int)G().st().game->map_width - 64 && p.y < (int)G().st().game->map_height - 64 && G().fn().is_walkable(p) && G().fn().is_reachable(c, p)) { F_().place(p.x, p.y); break; } } }
				v.cam.pitch = -a.rh * 0.3; });
			// C opens it; the mouse still turns the camera; 4 Squads, B Alpha, F "new units join Alpha"
			static double heading_open = 0;
			K(0.7, "C", [&] { push_char('c'); });
			K(0.75, "turn", [&] { st.check("C opens the command menu at its numbered first page", menu.open && menu.numbered() && menu.page().children.size() == 6); heading_open = v.cam.heading; push_motion(80, 0); });
			K(0.8, "4", [&] { st.check(bwgame::format("the mouse still turns the camera while it is open (%.1f -> %.1f deg)", heading_open, v.cam.heading).c_str(), menu.open && std::fabs(std::remainder(v.cam.heading - heading_open, 360.0)) > 5); push_char('4'); });
			K(0.85, "b", [&] { st.check("4 opens Squads, lettered", menu.open && menu.page().label == "Squads" && !menu.numbered()); push_char('b'); });
			K(0.9, "f", [&] { st.check("B opens Alpha", menu.open && menu.depth() == 3 && menu.page().label == "Alpha"); push_char('f'); });
			K(0.95, "check join", [&] { st.check("F: \"new units join Alpha\", and the menu closes", !menu.open && join_squad == Squads::kAlpha); });
			// 1 Produce, A Marine, 6
			K(1.0, "C", [&] { push_char('c'); }); K(1.04, "1", [&] { push_char('1'); });
			K(1.08, "screenshot", [&] { st.check(bwgame::format("1 opens Produce: every unit of your race (%d), then \"remove the last entry\"", produce_n - 1).c_str(), menu.open && menu.page().label == "Produce" && (int)menu.page().children.size() == produce_n && produce_n >= 11 && (kit.race != 1 || produce_n == 13)); shot_window("_menu"); });
			K(1.12, "a", [&] { push_char('a'); });
			K(1.16, "6", [&] { st.check(("A (" + unit1 + ") asks how many").c_str(), menu.open && menu.counting() && menu.counting()->arg == unit1_arg); push_char('6'); });
			K(1.2, "check entry", [&] { bool ok = s.director && !s.director->entries().empty(); const auto* e = ok ? &s.director->entries().back() : nullptr;
				st.check(("6: the list ends with " + unit1 + " x6 for Alpha, and the menu closes").c_str(), !menu.open && e && e->item->name == unit1 && e->count == 6 && !e->maintain && e->squad == Squads::kAlpha);
				st.check(bwgame::format("the menu drew the original icons (%d drawn)", (int)icon_tex.size()).c_str(), !assets.icons() || icon_tex.count(tech::find(unit1)->id * 4 + Icons::kReady)); });
			// 1 Produce, C (the third unit: Medic, High Templar, Lurker), Shift+4: keep four
			K(1.25, "C", [&] { push_char('c'); }); K(1.3, "1", [&] { push_char('1'); }); K(1.35, "c", [&] { push_char('c'); }); K(1.4, "Shift+4", [&] { push_char('4', KMOD_LSHIFT); });
			K(1.45, "check keep", [&] { const auto* e = s.director->entries().empty() ? nullptr : &s.director->entries().back();
				st.check(("C (" + unit3 + "), Shift+4: a maintain entry of 4").c_str(), e && e->item->name == unit3 && e->count == 4 && e->maintain); });
			// 2 Research, A (Stim Packs, Psionic Storm, Burrowing), twice: the second is refused
			K(1.5, "C", [&] { push_char('c'); }); K(1.55, "2", [&] { push_char('2'); }); K(1.6, "a", [&] { push_char('a'); });
			K(1.65, "check stim", [&, listed] { st.check(("2 Research, A: " + research1 + " is listed").c_str(), !menu.open && listed(research1.c_str()) == 1); push_char('c'); });
			K(1.7, "2", [&] { push_char('2'); }); K(1.75, "a", [&] { push_char('a'); });
			K(1.8, "check stim again", [&, listed] { st.check((research1 + " again is refused (\"" + cmd.msg + "\")").c_str(), !menu.open && listed(research1.c_str()) == 1 && cmd.msg.find("already") != std::string::npos); });
			// 3 Upgrades, A (Infantry Weapons, Ground Weapons, Melee Attacks), twice: levels 1 and 2
			K(1.85, "C", [&] { push_char('c'); }); K(1.9, "3", [&] { push_char('3'); }); K(1.95, "a", [&] { push_char('a'); });
			K(2.0, "C", [&] { push_char('c'); }); K(2.05, "3", [&] { push_char('3'); }); K(2.1, "a", [&] { push_char('a'); });
			K(2.15, "check upgrades", [&] { int l1 = 0, l2 = 0; for (const auto& e : s.director->entries()) if (e.item->name == upgrade1) { l1 += e.count == 1; l2 += e.count == 2; }
				st.check(("3 Upgrades, A twice: " + upgrade1 + " level 1, then level 2").c_str(), l1 == 1 && l2 == 1); });
			// 4 Squads, B Alpha, then turn, A "attack here": aimed where the crosshair is at the pick
			static double ox = 0, oy = 0, px = 0, py = 0;
			K(2.2, "C", [&] { ox = pick.gx; oy = pick.gy; push_char('c'); }); K(2.25, "4", [&] { push_char('4'); }); K(2.3, "b", [&] { push_char('b'); });
			K(2.35, "turn", [&] { push_motion(400, 0); });
			K(2.4, "a", [&] { px = pick.gx; py = pick.gy; st.check(bwgame::format("the crosshair is on the floor (%.0f,%.0f), elsewhere than at the opening (%.0f,%.0f)", px, py, ox, oy).c_str(), pick.ground && std::hypot(px - ox, py - oy) > 32); push_char('a'); });
			K(2.45, "check attack", [&] { xy t = s.squads->target_of(Squads::kAlpha);
				st.check(bwgame::format("Alpha attacks at the crosshair at the pick (%d,%d; aimed at %.0f,%.0f)", t.x, t.y, px, py).c_str(), !menu.open && s.squads->order_of(Squads::kAlpha) == Squads::kAttack && std::abs(t.x - (int)px) <= 1 && std::abs(t.y - (int)py) <= 1); });
			// Esc closes it (the mouse stays captured)
			static bool cap = false;
			K(2.5, "C", [&] { push_char('c'); }); K(2.55, "Esc", [&] { cap = captured; st.check("open again", menu.open); push_key(SDL_KEYDOWN, SDL_SCANCODE_ESCAPE, SDLK_ESCAPE); });
			K(2.6, "check Esc", [&] { st.check("Esc closes the menu, and only the menu", !menu.open && captured == cap); });
			// 5 Build, A Bunker: the footprint, a valid spot (turning until there is one), LMB
			K(2.65, "C", [&] { push_char('c'); }); K(2.7, "5", [&] { push_char('5'); }); K(2.75, "a", [&] { push_char('a'); });
			K(2.8, "check placing", [&] { st.check(bwgame::format("5 Build, A: placing the race's first defence (%d) at the crosshair", (int)defence1).c_str(), !menu.open && placing == defence1 && placing != UnitTypes::None); });
			static bool spot = false;
			for (int i = 0; i < 18; ++i) K(2.85 + i * 0.05, "aim", [&] { xy_t<size_t> t; bool okp = placement(t); if (!spot && okp) spot = true; if (!spot) v.cam.heading = std::fmod(v.cam.heading + 20, 360.0); });
			K(3.8, "LMB", [&] { st.check("the footprint turns green on a buildable spot", spot); push_button(SDL_BUTTON_LEFT); });
			K(3.9, "check placed", [&] { st.check(bwgame::format("LMB places it: the director has the placement (%d)", s.director->placements()).c_str(), placing == UnitTypes::None && s.director->placements() == 1); });
			// 6 Expand
			K(4.0, "C", [&] { push_char('c'); }); K(4.05, "6", [&] { push_char('6'); });
			K(4.15, "check expand", [&] { st.check("6: the director is expanding", !menu.open && s.director->expanding());
				int me = G().enemy(), queued = 0; const Director::Kit ak = Director::kit((int)G().st().players[me].race); int scv = G().st().unit_counts[me][ak.worker];
				for (unit_t& u : G().st().player_units[me]) if (tech::satisfies(u.unit_type->id, ak.hall) || (u.unit_type->id == UnitTypes::Zerg_Egg && !u.build_queue.empty() && u.build_queue.front()->id == ak.worker)) queued += (int)u.build_queue.size(); // a Drone's egg
				const std::string first = s.ai && !s.ai->director().entries().empty() ? s.ai->director().entries().back().item->name : "";
				st.check(bwgame::format("the AI plays the other side (race %d): its list (%d entries, the basic unit %s), workers in training (%d) or trained (%d)", ak.race, (int)s.ai->director().entries().size(), first.c_str(), queued, scv).c_str(),
					s.ai && !s.ai->director().entries().empty() && tech::race_of(tech::find(first)) == ak.race && (queued > 0 || scv > 4)); });
			K(4.3, "quit", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_Q, SDLK_q); });
		}
		if (campaign_test) { // original campaign mission plan: hero, command menu, director/squads, walk, quit
			auto K = [&](double t, const char* w, std::function<void()> f) { st.plan.push_back({t, w, f}); };
			K(0.6, "check campaign", [&] { unit_t* h = F_().player();
				st.check("campaign mission loaded (" + s.campaign_mission->id + ": " + s.campaign_mission->title + "), hero in view", h && v.follow == h && s.mission != nullptr);
				st.check("Model A director or tactical squad active", s.director != nullptr || s.squads != nullptr);
				shot_window("_hud"); });
			K(0.8, "C", [&] { push_char('c'); });
			K(1.0, "check menu", [&] { st.check("C opens the command menu", menu.open); shot_window("_menu"); push_key(SDL_KEYDOWN, SDL_SCANCODE_ESCAPE, SDLK_ESCAPE); });
			K(1.2, "V", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_V, SDLK_v); });
			K(1.4, "check topdown", [&] { st.check("V switches to top-down view", topdown && td->drawn() > 0); push_key(SDL_KEYDOWN, SDL_SCANCODE_V, SDLK_v); });
			K(1.7, "quit", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_Q, SDLK_q); });
		}
		if (mission_test && s.fps->ghost()) { // the Ghost's spec-ops mission (Outpost Raid): cloak, the scope, a sniper shot, decloak
			auto K = [&](double t, const char* w, std::function<void()> f) { st.plan.push_back({t, w, f}); };
			static int target_hp0 = 0; static unit_id target_id{};
			K(0.6, "check ghost", [&] { unit_t* h = F_().player(); Mission& M = *s.mission;
				st.check("the mission's hero is a Ghost with Personnel Cloaking, the camera on it", h && v.follow == h && h->unit_type->id == UnitTypes::Terran_Ghost && F_().can_cloak());
				st.check("the briefing tells the keys (cloak (G), scope (Z))", !M.messages().empty() && M.messages()[0].text.find("cloak (G)") != std::string::npos && M.messages()[0].text.find("scope (Z)") != std::string::npos);
				if (h) { G().fn().u_set_status_flag(h, unit_t::status_flag_invincible, true); h->energy = fp8::integer(200); } });
			K(0.7, "G", [&] { push_char('g'); });
			K(0.9, "check cloak", [&] { st.check(bwgame::format("G cloaks the hero (energy %d of %d)", F_().energy(), F_().max_energy()).c_str(), F_().cloaked() && F_().energy() < 200); });
			K(1.0, "a target", [&] { // an enemy Marine 200 px off on the hero's level, in the open; the camera turned to it, level
				unit_t* h = F_().player(); if (!h) return; xy hp = h->sprite->position; int hh = G().fn().get_ground_height_at(hp);
				for (int k = 0; k < 16; ++k) { double r = k * 3.14159265358979323846 / 8; xy p{hp.x + (int)(std::cos(r) * 200), hp.y + (int)(std::sin(r) * 200)}; bool ok = true;
					for (int d = 20; d <= 200 && ok; d += 10) { xy q{hp.x + (int)(std::cos(r) * d), hp.y + (int)(std::sin(r) * d)}; ok = q.x > 32 && q.y > 32 && G().fn().is_walkable(q) && G().fn().get_ground_height_at(q) == hh; }
					if (ok) for (unit_t* n : G().fn().find_units(rect{p - xy(40, 40), p + xy(40, 40)})) { (void)n; ok = false; break; }
					if (!ok) continue;
					unit_t* m = G().spawn(UnitTypes::Terran_Marine, p, 7); if (!m) continue;
					G().fn().issue_order(m, false, G().fn().get_order_type(Orders::HoldPosition), {}); target_id = G().fn().get_unit_id(m); target_hp0 = (int)m->hp.integer_part();
					v.cam.heading = r * 180 / 3.14159265358979323846; v.cam.pitch = 0; break; }
				st.check("an enemy Marine stands 200 px off in the open", target_hp0 > 0); });
			K(1.2, "Z", [&] { push_char('z'); });
			K(1.4, "check scope", [&] { st.check(bwgame::format("Z: the scope is up and the view zooms in (%.0f of %.0f degrees)", s.r->params().fov, a.rp.fov).c_str(), F_().scoped(G().owner()) && s.r->params().fov < a.rp.fov / 2);
				unit_t* m = G().fn().get_unit(target_id); st.check("the Marine is the target in the scope", m && enemy_aimed); shot_window("_scope"); });
			K(1.5, "fire", [&] { push_button(SDL_BUTTON_LEFT); });
			K(1.65, "release", [&] { push_button_up(SDL_BUTTON_LEFT); });
			K(1.9, "check shot", [&] { unit_t* m = G().fn().get_unit(target_id); int hp = m && !G().fn().unit_dying(m) ? (int)m->hp.integer_part() : 0;
				st.check(bwgame::format("one scoped shot takes three times the rifle's damage (Marine HP %d -> %d)", target_hp0, hp).c_str(), hp <= target_hp0 - 25); });
			K(2.0, "Z", [&] { push_char('z'); });
			K(2.2, "check scope down", [&] { st.check("Z again: the scope is down and the view is back", !F_().scoped(G().owner()) && std::fabs(s.r->params().fov - a.rp.fov) < 1e-9); });
			K(2.3, "G", [&] { push_char('g'); });
			K(2.6, "check decloak", [&] { st.check("G again decloaks", !F_().cloaked()); });
			K(2.7, "quit", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_Q, SDLK_q); });
		}
		else if (mission_test && s.squads) { // a squad mission (Raynor's Raiders, Fenix's Vanguard, Hunter Killer): the hero, its squad and its orders through the menu, the race's calls and ability, the end
			auto K = [&](double t, const char* w, std::function<void()> f) { st.plan.push_back({t, w, f}); };
			static double move_x = 0, move_y = 0; static int race = 1;
			K(0.6, "check hero", [&] { unit_t* h = F_().player(); Mission& M = *s.mission; race = (int)G().st().players[G().owner()].race; int n = s.squads->size(Squads::kAlpha);
				st.check(bwgame::format("the hero is the map's (%s, %d HP), the camera on it", h ? cmd.name(h).c_str() : "none", h ? (int)h->hp.integer_part() : 0).c_str(), h && v.follow == h);
				if (h && h->unit_type->id == UnitTypes::Hero_Jim_Raynor_Marine) st.check("Jim Raynor is stronger than a Marine (40 HP)", h->hp.integer_part() > 40);
				st.check(bwgame::format("its squad of %d follows it", n).c_str(), n >= 5 && s.squads->order_of(Squads::kAlpha) == Squads::kFollow);
				st.check("the briefing is on the HUD", !M.messages().empty() && M.messages()[0].text.size() > 20);
				if (h) G().fn().u_set_status_flag(h, unit_t::status_flag_invincible, true); });
			K(0.7, "C", [&] { push_char('c'); });
			K(0.8, "4", [&] { st.check(bwgame::format("C: the race's calls (%s, %s, %s) and the squad as the fourth entry", Support::title(0, race), Support::title(1, race), Support::title(2, race)).c_str(),
					menu.open && menu.page().children.size() == 4 && menu.page().children[0].label == Support::title(0, race) && menu.page().children[2].label == Support::title(2, race) && menu.page().children[3].label == "Squad");
				shot_window("_calls"); push_char('4'); });
			K(0.9, "look down", [&] { st.check("4 opens the Squad page: follow, attack, move, hold, lettered", menu.open && menu.depth() == 2 && menu.page().children.size() == 4 && menu.key(0) == 'A'); shot_window("_squad"); v.cam.pitch = -a.rh * 0.8; });
			K(1.0, "c", [&] { move_x = pick.gx; move_y = pick.gy; st.check(bwgame::format("the crosshair is on the floor (%.0f,%.0f)", pick.gx, pick.gy).c_str(), pick.ground); push_char('c'); });
			K(1.2, "check move", [&] { xy t = s.squads->target_of(Squads::kAlpha);
				st.check(bwgame::format("C: Move here: the squad's order, aimed where the crosshair was (%d,%d; %.0f,%.0f)", t.x, t.y, move_x, move_y).c_str(), !menu.open && s.squads->order_of(Squads::kAlpha) == Squads::kMove && std::hypot(t.x - move_x, t.y - move_y) < 32); });
			K(1.3, "C 4 a", [&] { push_char('c'); push_char('4'); push_char('a'); });
			K(1.5, "check follow", [&] { st.check("C 4 A: Follow me again", !menu.open && s.squads->order_of(Squads::kAlpha) == Squads::kFollow); });
			K(1.6, "G", [&] { push_char('g'); });
			K(1.75, "check ability", [&] { // the race's: Stim Packs (Raynor, no research needed), burrowing (the Hunter Killer), none for Fenix (shields instead)
				if (race == 1) st.check("G: Stim Packs (Raynor needs no research)", F_().stimmed());
				else if (race == 0) st.check("G: the Hunter Killer burrows (BURROWED)", F_().burrowed());
				else st.check(bwgame::format("Protoss: the hero has shields on the HUD (%d of %d), and G no ability", F_().player_shields(), F_().player_max_shields()).c_str(), F_().player_max_shields() > 0 && !F_().stimmed() && !F_().burrowed());
				shot("_ability"); if (race == 0) push_char('g'); });
			K(3.9, "check up", [&] { if (race == 0) st.check("G again (pressed while it was still digging in): it comes up", !F_().burrowed()); });
			K(4.0, "the base falls", [&] { for (unit_t& u : G().st().player_units[7]) if (G().fn().ut_resource_depot(&u)) G().fn().kill_unit(&u); });
			K(5.6, "check victory", [&] { st.check("its main building's death fires the victory trigger: MISSION COMPLETE", s.mission->end() == Mission::End::victory && s.done()); });
			K(5.7, "quit", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_Q, SDLK_q); });
		}
		else if (mission_test) { // mission plan (the demo mission of tools/parity_maps): hero, message, objectives, timer, the end, restart
			auto K = [&](double t, const char* w, std::function<void()> f) { st.plan.push_back({t, w, f}); };
			auto zerglings = [&] { int n = 0; for (unit_t& u : G().st().player_units[7]) if (u.unit_type->id == UnitTypes::Zerg_Zergling && !G().fn().unit_dying(&u)) ++n; return n; };
			K(0.6, "check mission", [&] { Mission& M = *s.mission; unit_t* h = F_().player();
				st.check("the mission's hero is the Marine in \"FP Hero\" and the camera is on it", h && v.follow == h && h->unit_type->id == UnitTypes::Terran_Marine);
				st.check("the mission's opening message is on the HUD (\"" + (M.messages().empty() ? std::string() : M.messages()[0].text) + "\")", !M.messages().empty() && M.messages()[0].text.find("Kill the two Zerglings") == 0);
				st.check("the objectives panel shows the objectives (\"" + M.objectives() + "\")", show_objectives && M.objectives() == "Kill the two Zerglings");
				st.check(bwgame::format("the countdown timer runs (%d s left)", M.countdown()).c_str(), M.countdown() > 100 && M.countdown() <= 120);
				int me = G().owner(); st.check(bwgame::format("the mission's fp: directive granted support (scan %d, drop %d, airstrike %d)", s.support->charges(me, 0), s.support->charges(me, 1), s.support->charges(me, 2)).c_str(),
					s.support->charges(me, 0) == 1 && s.support->charges(me, 1) == 1 && s.support->charges(me, 2) == 1);
				if (h) G().fn().u_set_status_flag(h, unit_t::status_flag_invincible, true); // the Zerglings may not end the test early
				st.check("the hero starts unseen: UNDETECTED", s.behavior && !s.behavior->detected()); });
			K(0.62, "show yourself", [&] { unit_t* z = nullptr; for (unit_t& u : G().st().player_units[7]) if (u.unit_type->id == UnitTypes::Zerg_Zergling) z = &u;
				if (z) F_().place(z->sprite->position.x - 90, z->sprite->position.y); });
			K(0.7, "O", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_O, SDLK_o); });
			K(0.8, "check O", [&] { st.check("O hides the objectives", !show_objectives); push_key(SDL_KEYDOWN, SDL_SCANCODE_O, SDLK_o); });
			K(0.9, "check O again", [&] { st.check("O shows them again", show_objectives); });
			K(0.93, "check detected", [&] { st.check("walking up to the Zerglings: DETECTED", s.behavior && s.behavior->detected()); });
			K(0.95, "G", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_G, SDLK_g); });
			K(1.05, "check stim", [&] { st.check("G: Stim Packs (researched in the demo mission)", F_().stimmed()); });
			K(1.1, "look down", [&] { v.cam.pitch = -a.rh * 0.8; }); // negative: down
			K(1.2, "1", [&] { st.check(bwgame::format("the crosshair is on the floor (%.0f,%.0f)", pick.gx, pick.gy).c_str(), pick.ground); push_key(SDL_KEYDOWN, SDL_SCANCODE_1, SDLK_1); });
			K(1.35, "check scan", [&] { st.check(bwgame::format("1 calls a scan there: a Scanner Sweep of yours (%d), no scans left", G().st().unit_counts[G().owner()][UnitTypes::Spell_Scanner_Sweep]).c_str(),
				G().st().unit_counts[G().owner()][UnitTypes::Spell_Scanner_Sweep] == 1 && s.support->charges(G().owner(), Support::kScan) == 0); });
			K(1.4, "C", [&] { push_char('c'); });
			static double heading_open = 0;
			K(1.5, "check menu", [&] { heading_open = v.cam.heading; st.check("C opens the command menu: the support calls, numbered as their keys", menu.open && menu.numbered() && menu.page().children.size() == 3); push_motion(-60, 0); });
			K(1.6, "3", [&] { st.check(bwgame::format("the mouse still turns the camera while it is open (%.1f -> %.1f deg)", heading_open, v.cam.heading).c_str(), menu.open && std::fabs(std::remainder(v.cam.heading - heading_open, 360.0)) > 5);
				st.check(bwgame::format("the crosshair is still on the floor (%.0f,%.0f)", pick.gx, pick.gy).c_str(), pick.ground); push_char('3'); });
			K(1.75, "check airstrike", [&] { st.check(bwgame::format("3 calls the airstrike there (%d calls in progress, %d airstrikes left), and the menu closes", s.support->in_progress(), s.support->charges(G().owner(), Support::kAirstrike)).c_str(),
				!menu.open && s.support->charges(G().owner(), Support::kAirstrike) == 0 && s.support->in_progress() >= 1); });
			K(1.8, "C again", [&] { push_char('c'); });
			K(1.85, "screenshot", [&] { shot_window("_menu"); });
			K(1.9, "Backspace", [&] { st.check("the spent airstrike is drawn grey (its icon in the grey ramp)", menu.open && (!assets.icons() || icon_tex.count((int)UnitTypes::Terran_Wraith * 4 + Icons::kOff)));
				push_key(SDL_KEYDOWN, SDL_SCANCODE_BACKSPACE, SDLK_BACKSPACE); push_key(SDL_KEYUP, SDL_SCANCODE_BACKSPACE, SDLK_BACKSPACE); });
			K(2.0, "check cancel", [&] { st.check("Backspace on the first page closes the menu without a call (the drop is still there)", !menu.open && s.support->charges(G().owner(), Support::kDrop) == 1); });
			K(2.2, "the Zerglings fall", [&] { for (unit_t& u : G().st().player_units[7]) if (u.unit_type->id == UnitTypes::Zerg_Zergling) G().fn().kill_unit(&u); });
			K(3.8, "check victory", [&] { st.check(bwgame::format("their deaths fire the victory trigger: MISSION COMPLETE, the game stops (frame %d)", s.frame()).c_str(), s.mission->end() == Mission::End::victory && s.done()); shot("_mission"); });
			K(3.9, "R", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_R, SDLK_r); });
			K(4.4, "check restart", [&, zerglings] { st.check(bwgame::format("R plays the mission again (%d Zerglings, hero alive)", zerglings()).c_str(), s.mission && s.mission->end() == Mission::End::none && F_().alive() && zerglings() == 2 && !s.done()); });
			K(4.5, "quit", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_Q, SDLK_q); });
		}
		if (fps_test) { // FPS plan: aim, hold fire, feedback (animation, sound, pain), death and restart, all through real input events
			speed = 4.0;
			auto K = [&](double t, const char* w, std::function<void()> f) { st.plan.push_back({t, w, f}); };
			static unit_id zid{}; static int hp_before = 0; static bool vm_ok = false; (void)hp_before;
			K(0.5, "spawn an enemy in front", [&] { unit_t* h = F_().player(); const double PI = 3.14159265358979323846, r = v.cam.heading * PI / 180; unit_t* z = nullptr;
				for (double d : {100.0, 90.0, 110.0, 80.0}) { if (z) break; z = G().spawn(UnitTypes::Zerg_Zergling, xy{(int)(h->sprite->position.x + std::cos(r) * d), (int)(h->sprite->position.y + std::sin(r) * d)}, G().enemy()); }
				if (z) zid = G().fn().get_unit_id(z); vm_ok = vm.loaded(); st.check("spawned a Zergling in front of the hero", z != nullptr);
				if (!a.order_move) st.check("free movement is the FPS default (no movement option given)", F_().direct()); });
			K(1.2, "check crosshair", [&] { unit_t* z = G().fn().get_unit(zid); shot("_crosshair");
				st.check("crosshair is green on an enemy in weapon range", ov.crosshair == 0xFF40FF40);
				{ int x0, y0, x1, y1; double sx, sy, d; bool in = z && s.r->billboard(v.cam, z, x0, y0, x1, y1) && s.r->project(v.cam, z->sprite->position.x, z->sprite->position.y, 6, sx, sy, d) && sx >= x0 && sx < x1 && sy >= y0 && sy < y1;
				  st.check("the projection of the Zergling's chest lies on its drawn billboard", in); }
				{ auto ap = td->cone_apex(); double mx = -1, my = -1; unit_t* h = F_().player(); bool on = h && td->on_minimap(ap.first, ap.second, mx, my);
				  st.check(bwgame::format("the first-person minimap marks the hero with its view cone (%.0f,%.0f on the map for the hero at %d,%d)", mx, my, h ? h->sprite->position.x : -1, h ? h->sprite->position.y : -1).c_str(),
				           on && std::hypot(mx - h->sprite->position.x, my - h->sprite->position.y) < 80 && fb[(size_t)ap.second * a.rw + ap.first] == 0xFFFFFFFFu); }
				st.check(bwgame::format("the field of view is --fov's (%.0f degrees)", s.r->params().fov).c_str(), s.r->params().fov == a.rp.fov);
				st.check("trigger up: the idle hero does not auto-fire", z && F_().shots == 0 && (int)z->hp.integer_part() == (int)z->unit_type->hitpoints.integer_part()); });
			K(1.3, "LMB down", [&] { push_button(SDL_BUTTON_LEFT); });
			K(3.0, "check kill", [&] { st.check("holding the left button kills the enemy under the crosshair (" + std::to_string(F_().shots) + " shots)", G().fn().get_unit(zid) == nullptr && F_().shots >= 1);
				if (vm_ok) st.check("every shot started the gun animation (" + std::to_string(vm.shots) + " of " + std::to_string(F_().shots) + ")", vm.shots == F_().shots);
				if (vm_ok && have_audio) st.check("every shot played the fire sound and the extra layer (" + std::to_string(audio.started()) + " voices)", audio.started() >= 2 * F_().shots);
				st.check(bwgame::format("a tracer for every shot (%d tracers, %d shots), a puff where shots landed (%d), a red hit marker for the kill (%d)", fx.tracers, F_().shots, fx.puffs, fx.kill_markers).c_str(),
				         fx.tracers >= F_().shots && fx.puffs >= 1 && fx.kill_markers >= 1); });
			K(3.1, "LMB up", [&] { push_button_up(SDL_BUTTON_LEFT); });
			static int markers0 = 0; static unit_id behind_id{};
			K(3.15, "an enemy behind", [&] { unit_t* h = F_().player(); if (!h) { st.check(std::string("hero alive for the damage-direction check"), false); return; }
				for (const UnitView& u : s.r->units()) if (u.owner == G().enemy() && u.src && !G().fn().unit_dying(u.src)) G().fn().kill_unit(const_cast<unit_t*>(u.src)); // waves too: one attacker only
				h->hp = h->unit_type->hitpoints;
				const double PI = 3.14159265358979323846, r = (v.cam.heading + 180) * PI / 180; unit_t* z = nullptr;
				for (double d : {30.0, 40.0, 24.0, 50.0}) { if (z) break; z = G().spawn(UnitTypes::Zerg_Zergling, xy{(int)(h->sprite->position.x + std::cos(r) * d), (int)(h->sprite->position.y + std::sin(r) * d)}, G().enemy()); }
				if (z) { behind_id = G().fn().get_unit_id(z); G().attack_as(G().enemy(), z, h); } });
			K(3.5, "check damage direction", [&] { st.check(bwgame::format("hit from behind, the damage indicator is at the bottom edge (edge %d, HP %d of %d)", fx.edge(v.cam.heading), F_().player_hp(), F_().player_max_hp()).c_str(), fx.edge(v.cam.heading) == 2);
				if (unit_t* h = F_().player()) h->hp = fp8::integer(std::max(1, F_().player_max_hp() / 5)); });
			K(3.6, "check low HP", [&] { st.check(bwgame::format("under 30%% HP the view's edges pulse red (HP %d of %d)", F_().player_hp(), F_().player_max_hp()).c_str(), F_().alive() && fx.low_hp);
				if (unit_t* z = G().fn().get_unit(behind_id)) G().fn().kill_unit(z);
				if (unit_t* h = F_().player()) h->hp = h->unit_type->hitpoints; });
			static unit_id farid{}; static int far_hp0 = 0;
			K(3.7, "spawn a far enemy", [&] { unit_t* h = F_().player(); if (!h) { st.check(std::string("hero alive to spawn the far enemy"), false); return; }
				const double PI = 3.14159265358979323846, r = v.cam.heading * PI / 180; unit_t* z = nullptr;
				for (double d : {450.0, 430.0, 470.0}) { if (z) break; z = G().spawn(UnitTypes::Zerg_Zergling, xy{(int)(h->sprite->position.x + std::cos(r) * d), (int)(h->sprite->position.y + std::sin(r) * d)}, G().enemy()); }
				if (z) { farid = G().fn().get_unit_id(z); far_hp0 = (int)z->hp.integer_part(); G().fn().issue_order(z, false, G().fn().get_order_type(Orders::HoldPosition), {}); } // held: at x4 speed it could close into range while the trigger is down (a real hit and marker)
				st.check("spawned a Zergling beyond weapon range", z != nullptr);
				if (vm_ok && have_audio) st.check("being hit played a pain voice (" + std::to_string(pain_plays) + ")", pain_plays >= 1); });
			K(4.0, "check red crosshair", [&] { st.check("crosshair is red on an enemy out of range", ov.crosshair == 0xFFFF3030); });
			K(4.1, "LMB down (miss)", [&] { markers0 = fx.markers; push_button(SDL_BUTTON_LEFT); });
			K(5.7, "check miss", [&] { unit_t* z = G().fn().get_unit(farid);
				st.check("firing out of range takes miss shots (" + std::to_string(F_().misses) + ")", F_().misses >= 1);
				st.check("the far enemy is unhurt (HP " + std::to_string(far_hp0) + " -> " + std::to_string(z ? (int)z->hp.integer_part() : 0) + ")", z && (int)z->hp.integer_part() == far_hp0);
				st.check(bwgame::format("misses show no hit marker (%d before, %d after)", markers0, fx.markers).c_str(), fx.markers == markers0); });
			K(5.8, "LMB up (miss)", [&] { push_button_up(SDL_BUTTON_LEFT); });
			K(5.85, "screenshot", [&] { shot("_fight"); });
			K(6.4, "overwhelm", [&] { unit_t* h = F_().player(); if (!h) return; for (int i = 0; i < 40; ++i) { unit_t* z = G().spawn(UnitTypes::Zerg_Zergling, xy{h->sprite->position.x + 20 + (i % 8) * 6, h->sprite->position.y + 22 + (i / 8) * 6}, G().enemy()); if (z) G().attack_as(G().enemy(), z, h); } });
			K(8.0, "check death", [&] { st.check("the hero dies and the game notices", !F_().alive() && dead_seen);
				if (vm_ok && have_audio) st.check("death played a voice line (" + std::to_string(death_plays) + ")", death_plays == 1); });
			K(8.1, "restart", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_R, SDLK_r); });
			K(8.6, "check restart", [&] { st.check("R restarts: a fresh hero at full HP (" + std::to_string(F_().player_hp()) + "/" + std::to_string(F_().player_max_hp()) + ")", F_().alive() && F_().player_hp() == F_().player_max_hp() && !dead_seen && v.follow != nullptr); });
			static int mode0 = -1;
			K(9.3, "M", [&] { mode0 = s.r->model_mode(); push_key(SDL_KEYDOWN, SDL_SCANCODE_M, SDLK_m); });
			K(9.5, "check M", [&] { if (s.models) st.check("M cycles the 3D models (" + std::to_string(mode0) + " -> " + std::to_string(s.r->model_mode()) + ")", s.r->model_mode() == (mode0 + 1) % 3);
			                         else st.check("M without models says so", cmd.msg.find("No models") != std::string::npos); });
			K(9.7, "V", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_V, SDLK_v); });
			K(9.9, "check from above", [&] { st.check("V steps out of the hero to watch from above; it fights on its own", topdown && commander && F_().trigger_mode() == Fps::kTriggerFree && td->drawn() > 0); shot("_topdown"); });
			K(10.0, "F", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_F, SDLK_f); });
			K(10.2, "check hero", [&] { st.check("F: back in the hero, in first person", !topdown && !commander && v.follow == F_().player()); });
			K(10.3, "face east", [&] { v.cam.heading = 0; });
			K(10.45, "check compass", [&] { if (hud.ok) st.check("facing east (the map's right), the compass shows E at its centre (" + compass_mark + ")", compass_mark == "E"); });
			K(10.5, "H", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_H, SDLK_h); });
			K(10.6, "check help", [&] { st.check("H shows the controls", help); push_key(SDL_KEYDOWN, SDL_SCANCODE_H, SDLK_h); });
			K(10.7, "check help closed", [&] { st.check("H again hides them", !help); });
			K(10.8, "quit", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_Q, SDLK_q); });
		}

		if (net_test) { // multiplayer plan, run by both players' games (start both with --selftest-input)
			auto K = [&](double t, const char* w, std::function<void()> f) { st.plan.push_back({t, w, f}); };
			K(2.5, "check lockstep", [&] { st.check("the game runs in lockstep with the other player's (frame " + std::to_string(s.frame()) + ", " + (s.game->failure().empty() ? std::string("no failure") : s.game->failure()) + ")", s.frame() > 30 && s.game->failure().empty() && !s.game->opponent_left()); });
			K(2.55, "check latency", [&] { Net& n = *s.game->network();
				st.check(bwgame::format("the latency is the host's pick from the round trip (%d frames; round trip %.2f ms over %d pings%s)", s.game->latency(), n.lobby_rtt_ms(), n.lobby_samples(), a.netopt.host ? "" : ", received from the host").c_str(),
					a.netopt.host ? (a.netopt.latency > 0 ? s.game->latency() == a.netopt.latency : n.lobby_samples() >= Net::kPingSamples && s.game->latency() == pick_latency(n.lobby_rtt_ms())) : n.latency_from_host());
				st.check(bwgame::format("the round trip is measured during the game (%.1f ms, shown on the HUD)", s.game->rtt_ms()).c_str(), s.game->rtt_ms() > 0); });
			K(2.6, "check hero", [&] { st.check("your hero is in the game and the camera is on it", s.fps->alive() && v.follow == s.fps->player());
				if (!a.no_director) st.check("you command through the production director and squads (on by default in a multiplayer game)", s.director && s.squads); });
			K(2.7, "check fog", [&] { int seen = 0; for (auto& u : s.r->units()) if (u.owner == s.game->enemy()) ++seen;
				st.check("the other player's base, far away in the fog, is not drawn (" + std::to_string(seen) + " of their units drawn)", seen == 0); });
			K(2.75, "check terrain fog", [&] { xy mine = s.game->start_location(s.game->owner()), theirs = s.game->start_location(s.game->enemy());
				float a = s.r->fog_at(mine.x, mine.y), b = s.r->fog_at(theirs.x, theirs.y);
				st.check(bwgame::format("the terrain is lit around your base (%.2f) and dimmed at the other one, never seen (%.2f)", a, b).c_str(), a == Renderer::kLit && b == Renderer::kUnexplored); });
			K(2.8, "F", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_F, SDLK_f); });
			K(3.1, "check commander", [&] { st.check("F steps out of the hero to command the base, from above", commander && v.follow == nullptr && topdown);
				xy t = s.game->start_location(s.game->enemy()); tv.x = t.x; tv.y = t.y; td->clamp(tv); });
			K(3.15, "check fog from above", [&] { st.check("seen from above, the other base in the fog shows none of its units (" + std::to_string(td->drawn_of(s.game->enemy())) + " of their images drawn)", td->drawn_of(s.game->enemy()) == 0 && td->drawn() > 0); });
			K(3.2, "F", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_F, SDLK_f); });
			K(3.5, "check hero view", [&] { st.check("F again: back in the hero, in first person", !commander && !topdown && v.follow == s.fps->player() && s.fps->player() != nullptr); });
			K(3.6, "P", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_P, SDLK_p); });
			K(3.9, "check no pause", [&] { st.check("P does not pause a multiplayer game", !paused && cmd.msg.find("No pause") != std::string::npos); });
			if (s.fps->direct()) { // free movement: the hero walks on W, the camera with it (ahead of the simulation by the latency)
				static double x0 = 0, y0 = 0;
				K(4.0, "W down", [&] { auto at = s.fps->mover_position(s.game->owner()); x0 = at.first; y0 = at.second; push_key(SDL_KEYDOWN, SDL_SCANCODE_W, SDLK_w); });
				K(4.6, "check walk", [&] { auto at = s.fps->mover_position(s.game->owner()); double d = std::hypot(at.first - x0, at.second - y0), lead = std::hypot(v.cam.x - at.first, v.cam.y - at.second);
					st.check("W walks the hero (free movement: " + std::to_string((int)d) + " px)", d > 30);
					st.check("the camera is on the hero, at most a few frames ahead (" + std::to_string((int)lead) + " px)", lead <= 4 * s.fps->top_speed() / 256.0); });
				K(4.7, "W up", [&] { push_key(SDL_KEYUP, SDL_SCANCODE_W, SDLK_w); });
				K(5.7, "check rest", [&] { /* friction stops it in about 0.6 s, plus the latency */ double sp = s.fps->speed(), lead = 0; auto at = s.fps->mover_position(s.game->owner()); lead = std::hypot(v.cam.x - at.first, v.cam.y - at.second);
					st.check("releasing W stops the hero and the camera on it (" + std::to_string((int)sp) + " px/s, camera " + std::to_string((int)lead) + " px off)", sp < 2 && lead < 1); });
			}
			K(5.9, "check sync", [&] { st.check("still in sync with the other game at frame " + std::to_string(s.frame()) + " (state hashes compared every frame)", s.game->failure().empty() && s.game->desync_frame() < 0); });
			K(6.1, "quit", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_Q, SDLK_q); });
		}

		if (watch_test) { // a recorded game: it plays, the views switch, it plays to its end without going its own way
			auto K = [&](double t, const char* w, std::function<void()> f) { st.plan.push_back({t, w, f}); };
			int lo = std::min(s.game->owner(), s.game->enemy()), hi = std::max(s.game->owner(), s.game->enemy());
			K(0.6, "check playing", [&] { st.check("the recording plays (frame " + std::to_string(s.frame()) + (s.game->failure().empty() ? "" : ", " + s.game->failure()) + ")", s.frame() > 5 && s.game->failure().empty()); });
			K(0.7, "1", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_1, SDLK_1); });
			K(0.9, "check 1", [&, lo] { st.check("1: through the first player's eyes (their hero, their fog of war)", s.r->viewer() == lo && v.follow && v.follow == s.watched->hero(lo)); });
			K(1.0, "2", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_2, SDLK_2); });
			K(1.2, "check 2", [&, hi] { st.check("2: through the second player's", s.r->viewer() == hi && v.follow && v.follow == s.watched->hero(hi)); });
			K(1.3, "0", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_0, SDLK_0); });
			K(1.5, "check 0", [&] { st.check("0: all of it, free camera", s.r->viewer() == -1 && !v.follow); });
			K(1.6, "V", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_V, SDLK_v); });
			K(1.8, "check top-down", [&] { st.check("V: the recording from above (" + std::to_string(td->drawn()) + " images)", topdown && td->drawn() > 0); });
			K(1.9, "V", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_V, SDLK_v); });
			K(2.0, "check first person", [&] { st.check("V again: first person", !topdown); });
			K(2.1, "fast", [&] { speed = 16; });
			double end_t = 2.1 + s.end_frame() / 23.81 / 16 + 1.5;
			K(end_t, "check end", [&] { st.check("it plays to its end (frame " + std::to_string(s.frame()) + " of " + std::to_string(s.end_frame()) + "), every frame's state as recorded" + (s.game->failure().empty() ? "" : ": " + s.game->failure()),
				s.done() && s.frame() >= s.end_frame() && s.game->failure().empty()); });
			K(end_t + 0.1, "quit", [&] { push_key(SDL_KEYDOWN, SDL_SCANCODE_Q, SDLK_q); });
		}

		while (run) {
			auto now = Clock::now(); double dt = std::min(0.1, std::chrono::duration<double>(now - last).count()); last = now;
			if (a.selftest_input) st.due(dt);
			SDL_Event e;
			while (SDL_PollEvent(&e)) {
				// selftest: only the scripted (windowID 0) input counts; real keyboard/mouse activity is ignored
				if (a.selftest_input && ((e.type == SDL_MOUSEMOTION && e.motion.windowID != 0) || ((e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) && e.button.windowID != 0) || (e.type == SDL_MOUSEWHEEL && e.wheel.windowID != 0) || ((e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) && e.key.windowID != 0))) continue;
				const bool input_ok = captured || a.selftest_input;
				if (e.type == SDL_QUIT) run = false;
				else if (menu.open && e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_RIGHT) { menu.back(); if (!menu.open) cmd.say("Cancelled"); } // RMB: back (LMB still fires, the mouse still aims)
				else if (menu.open && e.type == SDL_KEYDOWN) { if (!e.key.repeat) menu_key(e.key.keysym.sym, e.key.keysym.mod); } // keys go to the menu; key-ups still reach the held-key table
				else if (placing != UnitTypes::None && e.type == SDL_MOUSEBUTTONDOWN && (e.button.button == SDL_BUTTON_LEFT || e.button.button == SDL_BUTTON_RIGHT)) {
					if (e.button.button == SDL_BUTTON_RIGHT) { placing = UnitTypes::None; cmd.say("Cancelled"); }
					else { xy_t<size_t> tile; if (placement(tile) && s.director) { s.director->place(placing, tile); cmd.say("Placed: a worker will build it (after what it needs)"); placing = UnitTypes::None; } else cmd.say("Cannot build there"); } }
				else if (topdown && (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP || e.type == SDL_MOUSEWHEEL)) td_mouse(e);
				else if (e.type == SDL_MOUSEMOTION && input_ok) { const double z = s.r->params().fov / a.rp.fov; // zoomed in: a finer turn
					v.cam.heading = std::fmod(v.cam.heading + e.motion.xrel * 0.15 * a.sens * z + 360.0, 360.0); v.cam.pitch = std::max(-kMaxPitch * a.rh, std::min(kMaxPitch * a.rh, v.cam.pitch - e.motion.yrel * 0.8 * a.sens)); }
				else if (e.type == SDL_MOUSEWHEEL && s.inspecting) { orb_dist = std::max(20.0, std::min(600.0, orb_dist * std::pow(0.88, e.wheel.y))); }
				else if (e.type == SDL_MOUSEBUTTONUP && s.fps && e.button.button == SDL_BUTTON_LEFT) { firing = false; }
				else if (e.type == SDL_MOUSEBUTTONDOWN && input_ok && s.fps && !commander && e.button.button == SDL_BUTTON_LEFT) { firing = true; }
				else if (e.type == SDL_MOUSEBUTTONDOWN && input_ok && s.fps && s.fps->direct() && !commander && e.button.button == SDL_BUTTON_RIGHT) {
					if (pick.ground) s.fps->go_to(pick.gx, pick.gy); else cmd.say("Aim at the floor");
				}
				else if (e.type == SDL_MOUSEBUTTONDOWN && input_ok && s.live() && !s.inspecting) {
					Game& G = *s.game; bool shift = SDL_GetModState() & KMOD_SHIFT;
					if (e.button.button == SDL_BUTTON_LEFT) {
						if (pick.unit) { unit_t* u = const_cast<unit_t*>(pick.unit); if (shift && cmd.own(u)) G.select_add(u); else G.select(u); }
					} else if (e.button.button == SDL_BUTTON_RIGHT) {
						if (!G.selected()) cmd.say("Select a unit first (left-click)");
						else if (pick.unit) G.smart_order(pick.unit->sprite->position, const_cast<unit_t*>(pick.unit), shift);
						else if (pick.ground) G.smart_order(xy{(int)pick.gx, (int)pick.gy}, nullptr, shift);
						else cmd.say("Aim at a unit or the floor");
					}
				}
				else if (e.type == SDL_KEYUP) { keys[e.key.keysym.scancode & (SDL_NUM_SCANCODES - 1)] = false; }
				else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
					keys[e.key.keysym.scancode & (SDL_NUM_SCANCODES - 1)] = true;
					switch (e.key.keysym.sym) {
						case SDLK_q: run = false; break;
						case SDLK_ESCAPE: captured = !captured; if (!topdown) SDL_SetRelativeMouseMode(captured ? SDL_TRUE : SDL_FALSE); break;
						case SDLK_v: // top-down / first person; a hero is played in first person, so with one V steps out to command from above
							if (s.fps && !commander) { td_commanding = true; set_commander(true); break; }
							set_topdown(!topdown); if (s.fps) td_commanding = topdown;
							cmd.say(topdown ? "Top-down view (V: first person)" : "First-person view (V: top-down)"); break;
						case SDLK_p: if (s.net()) cmd.say("No pause in a multiplayer game"); else paused = !paused; break;
						case SDLK_EQUALS: case SDLK_PLUS: if (s.net()) cmd.say("The game speed is fixed in a multiplayer game"); else speed = std::min(16.0, speed * 2); break;
						case SDLK_MINUS: if (s.net()) cmd.say("The game speed is fixed in a multiplayer game"); else speed = std::max(0.125, speed / 2); break;
						case SDLK_TAB: if (s.net()) set_commander(true); v.cycle_follow(*s.r, s.live() ? s.game->owner() : -1); if (s.live() && v.follow) s.game->select(const_cast<unit_t*>(v.follow)); break;
						case SDLK_f: if (s.fps) set_commander(!commander); else { v.follow = nullptr; watch_slot = -1; } break;
						case SDLK_0: watch_as(0); break;
						case SDLK_1: if (s.support && !commander) support_key(Support::kScan); else watch_as(1); break;
						case SDLK_2: if (s.support && !commander) support_key(Support::kDrop); else watch_as(2); break;
						case SDLK_3: if (s.support && !commander) support_key(Support::kAirstrike); break;
						case SDLK_c: if ((s.support || s.director) && s.fps && !commander && !topdown && s.fps->alive()) { menu.begin(); placing = UnitTypes::None; } break;
						case SDLK_g: if (s.fps && !commander && s.fps->alive()) { Fps& F = *s.fps; // the hero's ability, in every mode with a hero: burrowing (a Zerg hero), Personnel Cloaking (a Ghost), Stim Packs (a Marine)
								if (F.can_burrow()) { bool b = F.burrowed(); F.burrow(!b); cmd.say(b ? "Unburrowing" : "Burrowed: only detectors see you; you cannot move or shoot (G to come up)"); }
								else if (F.ghost()) {
									if (!F.can_cloak()) cmd.say("Personnel Cloaking is not researched");
									else if (F.cloaked()) { F.cloak(false); cmd.say("Decloaked"); }
									else if (F.energy() < F.cloak_cost()) cmd.say(bwgame::format("Not enough energy to cloak (%d of %d)", F.energy(), F.cloak_cost()));
									else { F.cloak(true); cmd.say("Cloaked: only detectors see you; it drains energy"); } }
								else if ((int)s.game->st().players[s.game->owner()].race != 1) cmd.say("Your hero has no ability on G");
								else if (!F.stim_researched()) cmd.say("Stim Packs are not researched");
								else if (!F.can_stim()) cmd.say("Stim Packs: not enough HP (it costs 10)");
								else { F.stim(); cmd.say("Stim Packs"); } } break;
						case SDLK_z: if (s.fps && !commander && s.fps->alive()) { // the Ghost's sniper scope
								if (!s.fps->ghost()) { cmd.say("Only a Ghost has a sniper scope"); break; }
								bool on = !s.fps->scope_wanted(); s.fps->scope(on); cmd.say(on ? "Scope up: three times the damage, half the rate, a slow walk" : "Scope down"); } break;
						case SDLK_r: if (s.net()) { cmd.say("No restart in a multiplayer game"); break; } s.open(assets, a); make_td(); if (s.fps && commander) { commander = false; set_topdown(false); } pick = Pick{}; v.follow = nullptr; watch_slot = -1; /* the old game's units are gone: drop pointers into it */ v.spawn(*s.r); begin_game_view(); acc = 0; moving = false; firing = false; last_shots = 0; last_hp = -1; dead_seen = false; flash = 0; fx.reset(); last_tgt = nullptr; objectives_seen = -1; show_objectives = true; build_menu(); break;
						case SDLK_n: if (s.campaign_mission && s.mission && s.mission->end() == Mission::End::victory) {
							const CampaignMission* nxt = CampaignCatalog::next_after(*s.campaign_mission, s.mission->next_scenario());
							if (!nxt) { cmd.say("Campaign complete!"); break; }
							a.campaign = nxt->id; s.open(assets, a); make_td(); if (s.fps && commander) { commander = false; set_topdown(false); } pick = Pick{}; v.follow = nullptr; watch_slot = -1; v.spawn(*s.r); begin_game_view(); acc = 0; moving = false; firing = false; last_shots = 0; last_hp = -1; dead_seen = false; flash = 0; fx.reset(); last_tgt = nullptr; objectives_seen = -1; show_objectives = true; build_menu(); } break;
						case SDLK_F12: if (topdown) save_ppm(bwgame::format("fp_shot_%03d.ppm", shots++), td_fb, td->width(), td->height()); else save_ppm(bwgame::format("fp_shot_%03d.ppm", shots++), fb, a.rw, a.rh); break;
						case SDLK_m: if (s.models) { // cycle sprites only -> 3D buildings -> 3D buildings and units
							static const char* names[3] = {"Models: off (sprites only)", "Models: buildings and minerals", "Models: buildings and units (experimental, not animated)"};
							s.model_mode = (s.model_mode + 1) % 3; s.r->set_model_mode(s.model_mode); s.r->update_units(acc / sim_dt, 0); cmd.say(names[s.model_mode]);
						} else cmd.say("No models loaded (run with --models DIR)"); break;
						case SDLK_SPACE: if (s.inspecting) { orb_auto = !orb_auto; cmd.say(orb_auto ? "Circling" : "Circling stopped (A/D or the mouse turn around it)"); } break;
						case SDLK_h: help = !help; break;
						case SDLK_o: if (s.mission) show_objectives = !show_objectives; break;
						case SDLK_l: if (assets.eyelevel_count()) { s.eyelevel = !s.eyelevel; s.r->set_eyelevel(s.eyelevel);
							cmd.say(s.eyelevel ? "Eye-level sprites: on" : "Eye-level sprites: off (original art)"); }
							else cmd.say("No eye-level sprites loaded (run with --eyelevel DIR)"); break;
						case SDLK_e: if (s.live() && topdown) { // into the selected unit, in first person
								unit_t* sel = s.game->selected();
								if (sel && cmd.own(sel)) { if (s.fps && commander) td_commanding = false; set_topdown(false); v.follow = sel; cmd.say("Possessing " + cmd.name(sel)); }
								else cmd.say(sel ? "You can only possess your own units" : "Select one of your units first"); break; }
							if (s.live()) { // possess the selected unit / release
							if (s.net() && !commander) { cmd.say("Press F to command your base"); break; }
							if (s.net() && !v.follow && s.fps->player() && s.game->selected() == s.fps->player()) { set_commander(false); break; } // your hero: back into it
							if (v.follow) { v.follow = nullptr; cmd.say("Free camera"); }
							else if (unit_t* sel = s.game->selected()) { if (cmd.own(sel)) { v.follow = sel; cmd.say("Possessing " + cmd.name(sel)); } else cmd.say("You can only possess your own units"); }
							else cmd.say("Select one of your units first"); } break;
						case SDLK_t: if (s.live()) cmd.train_worker(); break;
						case SDLK_y: if (s.live()) cmd.train_combat(); break;
						case SDLK_x: if (s.live()) { s.game->stop(); moving = false; } break;
						case SDLK_b: if (s.live()) cmd.build_supply(pick); break;
					}
				}
			}
			if (menu.open && (!s.fps || commander || topdown || !s.fps->alive())) menu.close(); // the menu is the hero's, in first person
			if (s.fps && s.fps->scope_wanted() && (commander || !s.fps->alive())) s.fps->scope(false); // the scope is the hero's too
			{ double want = s.fps && s.fps->scope_wanted() ? a.rp.fov / kScopeZoom : a.rp.fov; if (s.r->params().fov != want) s.r->set_fov(want); } // the scope zooms the view
			if (s.fps && !commander) s.fps->set_trigger(firing && fire_ready); // the weapon fires only while the trigger is held on a target in range
			// simulation
			// Multiplayer: while the other player's game has not caught up (lockstep) the time goes, rather than piling up to be
			// caught up with: a game that kept it would stay early on its clock and wait before nearly every step, stepping
			// in pairs after (stutter). Dropped, it settles a little later, where neither game waits for the other.
			bool waiting = false;
			if (!paused && !s.done()) { acc += dt * speed; int n = 0; while (acc >= sim_dt && n < 16 && !s.done()) { if (!s.step()) { waiting = true; acc = sim_dt; break; } acc -= sim_dt; ++n; } if (n == 16) acc = 0; }
			wait.update(waiting, dt);
			s.r->update_units(acc / sim_dt, dt); // drawn between the last two simulation frames; the fog of war fades
			// Campaign dynamic progression: save victory progress regardless of HUD, upgrade tactical missions to Model A
			// base command when a base/worker is rescued or given after frame 0, and adopt rescued/created reinforcements into Alpha.
			if (s.campaign_mission && s.mission) {
				if (s.mission->end() == Mission::End::victory && !s.campaign_saved) { s.progress.mark_completed(s.campaign_mission->id); s.campaign_saved = true; }
				if (!s.director && s.game && s.frame() % 24 == 0) {
					int me = s.game->owner(); bool got_base = false;
					if (!s.campaign_no_director) for (unit_t& u : s.game->st().player_units[me])
						if (!s.game->fn().unit_dying(&u) && (s.game->fn().ut_resource_depot(&u) || s.game->fn().ut_worker(&u))) { got_base = true; break; }
					if (got_base) {
						s.director = std::make_unique<Director>(*s.game);
						if (!s.squads) s.squads = std::make_unique<Squads>(*s.game, s.fps.get());
						s.squads->set_auto_join(true);
						s.director->on_produced = [&s](unit_t* u, int sq) { s.squads->join(u, sq); };
						if (s.fps && !s.campaign_story_hero) s.fps->set_respawn(true);
						build_menu(); cmd.say("Base established: command menu (C) upgraded to base command");
					} else if (s.squads) {
						unit_t* h = s.fps ? s.fps->player() : nullptr;
						for (unit_t& u : s.game->st().player_units[me])
							if (&u != h && s.squads->is_combat(&u) && s.squads->squad_of(&u) < 0) s.squads->join(&u, Squads::kAlpha);
					}
				}
			}
			// FPS: firing, feedback events
			if (s.fps) {
				Fps& F = *s.fps; unit_t* hero = F.player();
				int hero_id = hero ? (int)s.game->fn().get_unit_id(hero).raw_value : 0;
				if (F.respawning() && hero_id != last_hero_id) { // a new hero (respawned): reset death flag and select it
					last_hero_id = hero_id; if (hero) { dead_seen = false; if (!commander) s.game->select(hero); } }
				if (hero && !commander) v.follow = hero;
				const unit_t* tgt = nullptr; enemy_aimed = false; fire_ready = false;
				if (hero && !commander) {
					auto is_enemy = [&](const unit_t* u) { return F.is_enemy(u); };
					tgt = is_enemy(pick.unit) ? pick.unit : s.r->nearest_to_crosshair(v.cam, v.follow, 0.045 * a.rw, is_enemy); // crosshair target, with a little aim assist
					enemy_aimed = tgt != nullptr; fire_ready = tgt && F.in_range(tgt);
					if (firing && tgt) {
					if (F.fire(const_cast<unit_t*>(tgt)) == Fps::ShotResult::miss) { vm.shoot(have_audio ? &audio : nullptr); vm.miss(have_audio ? &audio : nullptr); fx.shot(*s.game, tgt, false); }
				}
				}
				ov.crosshair = fire_ready ? 0xFF40FF40 : enemy_aimed ? 0xFFFF3030 : 0xFFFFFFFF; // green: in weapon range, red: out of range
				if (F.shots > last_shots) { for (int i = last_shots; i < F.shots; ++i) { vm.shoot(have_audio ? &audio : nullptr); fx.shot(*s.game, tgt ? tgt : last_tgt, true); } last_shots = F.shots; }
				if (tgt) last_tgt = tgt;
				if (last_tgt && !F.targetable(last_tgt)) last_tgt = nullptr;
				fx.update(*s.game, dt, F.player_hp(), F.player_max_hp(), commander ? nullptr : hero, s.r->units(), s.game->owner());
				int hp = F.player_hp();
				if (last_hp >= 0 && hp < last_hp && hp > 0) { flash = 0.35; if (pain_cd <= 0) { vm.pain(have_audio ? &audio : nullptr); ++pain_plays; pain_cd = 0.6; } }
				if (!F.alive() && !dead_seen) { dead_seen = true; vm.death(have_audio ? &audio : nullptr); ++death_plays; }
				last_hp = hp; flash = std::max(0.0, flash - dt); pain_cd = std::max(0.0, pain_cd - dt);
			}
			// movement: free camera flies; a possessed unit in game mode is driven with move orders
			double run_mul = (keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT]) ? 3.0 : 1.0, sp = 110.0 * run_mul * dt;
			double fwd = (keys[SDL_SCANCODE_W] ? sp : 0) - (keys[SDL_SCANCODE_S] ? sp : 0), str = (keys[SDL_SCANCODE_D] ? sp : 0) - (keys[SDL_SCANCODE_A] ? sp : 0);
			if (topdown) { // scroll: WASD, the arrows, the mouse at the window's edge (Shift: faster); scrolling lets go of a followed unit
				double step = 1000.0 / tv.zoom * dt * run_mul, ex = 0, ey = 0;
				ex += (keys[SDL_SCANCODE_D] || keys[SDL_SCANCODE_RIGHT]) - (keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_LEFT]); ey += (keys[SDL_SCANCODE_S] || keys[SDL_SCANCODE_DOWN]) - (keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP]);
				if (!a.selftest_input && SDL_GetMouseFocus() == win) { int mx, my, ww, wh; SDL_GetMouseState(&mx, &my); SDL_GetWindowSize(win, &ww, &wh); ex += (mx >= ww - 3) - (mx <= 2); ey += (my >= wh - 3) - (my <= 2); }
				if (ex || ey) { v.follow = nullptr; tv.x += std::max(-1.0, std::min(1.0, ex)) * step; tv.y += std::max(-1.0, std::min(1.0, ey)) * step; }
				moving = false;
			} else if (s.inspecting) { // the camera circles the unit, looking at it: the mouse or A/D turn around it, W/S closer/farther
				const double PI = 3.14159265358979323846;
				double turn = (orb_auto ? kOrbitDegPerSec : 0) + ((keys[SDL_SCANCODE_A] ? 1 : 0) - (keys[SDL_SCANCODE_D] ? 1 : 0)) * 70.0 * run_mul;
				v.cam.heading = std::fmod(v.cam.heading + turn * dt + 360.0, 360.0);
				orb_dist = std::max(20.0, std::min(600.0, orb_dist * std::pow(1.8, ((keys[SDL_SCANCODE_S] ? 1 : 0) - (keys[SDL_SCANCODE_W] ? 1 : 0)) * dt * run_mul)));
				double de = ((keys[SDL_SCANCODE_UP] ? 1 : 0) - (keys[SDL_SCANCODE_DOWN] ? 1 : 0)) * 40.0 * dt * run_mul;
				if (de) { a.rp.eye_h = std::max(2.0, std::min(400.0, a.rp.eye_h + de)); s.r->set_eye_h(a.rp.eye_h); }
				if (unit_t* iu = s.inspected()) { double h = v.cam.heading * PI / 180;
					v.cam.x = iu->sprite->position.x - std::cos(h) * orb_dist; v.cam.y = iu->sprite->position.y - std::sin(h) * orb_dist; }
				v.follow = nullptr; moving = false;
			} else if (s.fps && s.fps->direct() && !commander && !v.follow) s.fps->drive(0, 0); // no hero: no input left over for the next one
			else if (s.fps && s.fps->direct() && !commander && v.follow) { // direct mode: walking input (sent before the next step), walk and shoot at once, no orders
				const double PI = 3.14159265358979323846, h = v.cam.heading * PI / 180;
				double f = fwd > 0 ? 1 : fwd < 0 ? -1 : 0, sd = str > 0 ? 1 : str < 0 ? -1 : 0;
				s.fps->drive(std::cos(h) * f - std::sin(h) * sd, std::sin(h) * f + std::cos(h) * sd);
				moving = false;
			} else if (s.live() && v.follow) {
				if ((fwd || str) && !(s.fps && firing && fire_ready) && (!s.fps || commander || s.fps->alive())) {
					if (!moving || s.frame() - last_move_order >= 6) {
						const double PI = 3.14159265358979323846, h = v.cam.heading * PI / 180; double f = fwd > 0 ? 1 : fwd < 0 ? -1 : 0, sd = str > 0 ? 1 : str < 0 ? -1 : 0;
						double dx = std::cos(h) * f - std::sin(h) * sd, dy = std::sin(h) * f + std::cos(h) * sd, len = std::hypot(dx, dy); dx /= len; dy /= len;
						double ux = v.follow->sprite->position.x, uy = v.follow->sprite->position.y, reach = 140;
						while (reach > 20 && !s.r->can_stand(ux + dx * reach, uy + dy * reach, 8)) reach -= 20; // shorten the leg until it ends on floor
						if (reach > 20) { unit_t* u = const_cast<unit_t*>(v.follow); if (s.game->selected() != u) s.game->select(u); s.game->smart_order(xy{(int)(ux + dx * reach), (int)(uy + dy * reach)}, nullptr); moving = true; last_move_order = s.frame(); }
					}
				} else if (moving && !(s.fps && firing && fire_ready)) { s.game->stop(); moving = false; }
			} else { if (moving) { moving = false; } if (fwd || str) { if (v.follow) v.follow = nullptr; v.move(*s.r, fwd, str); } }
			if (!topdown && s.watch && watch_slot >= 0 && s.watched) if (unit_t* h = s.watched->hero(watch_slot)) if (v.follow != h) v.follow = h; // back in a respawned hero
			v.apply_follow(*s.r);
			if (topdown) { if (v.follow) { tv.x = v.cam.x; tv.y = v.cam.y; } td->clamp(tv); }
			if (s.fps && s.fps->direct() && !commander && v.follow && v.follow == s.fps->player()) { // ahead of the simulation by the input on its way, smooth between frames
				double x, y; if (s.fps->view_position(acc / sim_dt, x, y)) { v.cam.x = x; v.cam.y = y; } }
			// overlay: selection and hover
			ov.selected.clear(); ov.hover = pick.unit;
			if (s.live()) for (unit_t* u : s.game->selection()) ov.selected.push_back(u);
			if (s.inspecting) { ov.selected.clear(); ov.hover = nullptr; ov.crosshair = 0; } // nothing drawn over the unit
			// render
			auto t0 = Clock::now();
			if (topdown) { // what the mouse is on stands in for the crosshair's pick
				TopOverlay tov; tov.selected = ov.selected; tov.hover = pick.unit; tov.me = s.live() ? s.game->owner() : watch_slot;
				if (td_drag && std::hypot(mouse_x - drag_x, mouse_y - drag_y) >= 5) { tov.box = true; tov.bx0 = (int)drag_x; tov.by0 = (int)drag_y; tov.bx1 = (int)mouse_x; tov.by1 = (int)mouse_y; }
				td->render(*s.r, tv, td_fb.data(), &tov);
				td->minimap(*s.r, td_fb.data(), 8, td->height() - 8 - td->height() / 4, td->height() / 4);
				pick = Pick{}; double mx, my; td->to_map(tv, mouse_x, mouse_y, mx, my);
				if (mouse_x >= 0 && mouse_y >= 0 && mouse_x < td->width() && mouse_y < td->height()) { pick.unit = td->unit_at(mouse_x, mouse_y); pick.ground = mx >= 0 && my >= 0 && mx < s.r->map_w() && my < s.r->map_h(); pick.gx = mx; pick.gy = my; }
			} else { s.r->render(v.cam, v.follow, fb.data(), &ov); pick = s.r->pick_center(v.cam, v.follow);
				if (s.fps && !commander && v.follow) td->minimap_fp(*s.r, fb.data(), a.rw, a.rh, 8, a.rh / 9, a.rh / 4, v.cam, s.r->params().fov); } // the first-person minimap, view cone and all
			render_ms = render_ms * 0.9 + 0.1 * std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
			if (topdown) SDL_UpdateTexture(td_tex, nullptr, td_fb.data(), td->width() * 4); else SDL_UpdateTexture(tex, nullptr, fb.data(), a.rw * 4);
			SDL_SetRenderDrawColor(ren, 0, 0, 0, 255); SDL_RenderClear(ren); // black letterbox (the HUD leaves other draw colours set)
			SDL_Rect dst = scene(); SDL_RenderCopy(ren, topdown ? td_tex : tex, nullptr, &dst);
			if (s.fps && !commander) {
				vm.update(dt, (keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_S] || keys[SDL_SCANCODE_D]) && s.fps->alive());
				if (s.fps->alive()) vm.draw(ren, dst);
				fx.draw(ren, dst, a.rw, a.rh, *s.r, v.cam, dst.x + dst.w * 60 / 100, dst.y + dst.h * 80 / 100); // from the gun's muzzle
				if (flash > 0) { SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(ren, 200, 0, 0, (Uint8)(flash / 0.35 * 110)); SDL_RenderFillRect(ren, &dst); }
				if (!s.fps->alive()) { SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(ren, 90, 0, 0, 150); SDL_RenderFillRect(ren, &dst); }
				if (s.fps->scope_wanted() && s.fps->alive()) { // the scope: black outside a circle, thin cross hairs
					const int cx = dst.x + dst.w / 2, cy = dst.y + dst.h / 2, rad = std::min(dst.w, dst.h) * 46 / 100;
					SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_NONE); SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
					for (int y = dst.y; y < dst.y + dst.h; ++y) { int dy = y - cy, half = std::abs(dy) >= rad ? -1 : (int)std::sqrt((double)rad * rad - (double)dy * dy);
						SDL_Rect l{dst.x, y, half < 0 ? dst.w : cx - half - dst.x, 1}, r{cx + half, y, dst.x + dst.w - cx - half, 1}; SDL_RenderFillRect(ren, &l); if (half >= 0) SDL_RenderFillRect(ren, &r); }
					SDL_SetRenderDrawColor(ren, 10, 10, 10, 255); SDL_RenderDrawLine(ren, cx - rad, cy, cx - 12, cy); SDL_RenderDrawLine(ren, cx + 12, cy, cx + rad, cy); SDL_RenderDrawLine(ren, cx, cy - rad, cx, cy - 12); SDL_RenderDrawLine(ren, cx, cy + 12, cx, cy + rad); }
			}
			// HUD
			cmd.msg_t = std::max(0.0, cmd.msg_t - dt);
			if (hud.ok) {
				SDL_Color white{255, 255, 255, 255}, yellow{255, 230, 90, 255}, cyan{120, 220, 255, 255}, grey{200, 200, 200, 255}; int pad = 10, lh = hud.line_h(false), sl = hud.line_h(true), right_y = dst.y + pad + sl * 2 + 4;
				if (s.fps && !commander) {
					Fps& F = *s.fps; int hp = F.player_hp(), mx = std::max(1, F.player_max_hp());
					if (s.net() || s.skirmish) { // hero score (kills : deaths) and the base's economy
						hud.text_center(dst.x + dst.w / 2, dst.y + pad, bwgame::format("You %d : %d %s", F.kills, F.deaths, s.game->opponent_name().c_str()), yellow);
						hud.text(dst.x + pad, dst.y + pad, bwgame::format("Minerals %d  Gas %d  Supply %d/%d", s.game->minerals(), s.game->gas(), s.game->supply_used(), s.game->supply_available()), white, true);
					} else if (s.mission) { // the mission: its timer, messages, objectives, what it could not run
						Mission& M = *s.mission;
						if (s.campaign_mission && s.director) hud.text(dst.x + pad, dst.y + pad, bwgame::format("Minerals %d  Gas %d  Supply %d/%d", s.game->minerals(), s.game->gas(), s.game->supply_used(), s.game->supply_available()), white, true);
						if (M.countdown() >= 0) hud.text_center(dst.x + dst.w / 2, dst.y + pad, bwgame::format("%02d:%02d%s", M.countdown() / 60, M.countdown() % 60, M.countdown_paused() ? "  (paused)" : ""), yellow);
						// the messages of the last 8 s, word-wrapped to 70% of the width, the newest six lines, above the HP block
						std::vector<std::string> lines; const int wrap = dst.w * 7 / 10;
						auto add_line = [&](const std::string& t) { std::string cur; size_t i = 0;
							while (i < t.size()) { size_t j = t.find(' ', i); if (j == std::string::npos) j = t.size(); std::string w = t.substr(i, j - i); i = j + 1;
								if (!cur.empty() && hud.width(cur + " " + w, false) > wrap) { lines.push_back(cur); cur = w; } else cur += (cur.empty() ? "" : " ") + w; }
							if (!cur.empty()) lines.push_back(cur); };
						for (auto& m : M.messages()) if (s.frame() - m.frame < 8 * 24) { size_t a0 = 0; for (size_t b = 0; b <= m.text.size(); ++b) if (b == m.text.size() || m.text[b] == '\n') { if (b > a0) add_line(m.text.substr(a0, b - a0)); a0 = b + 1; } }
						if (lines.size() > 6) lines.erase(lines.begin(), lines.end() - 6);
						const int msg_bottom = dst.y + dst.h - pad - std::max(10, dst.h / 36) - lh * 3 - 6; // the HP bar, its line and DETECTED below
						for (size_t i = 0; i < lines.size(); ++i) hud.text(dst.x + pad, msg_bottom - (int)(lines.size() - i) * lh, lines[i], white);
						if (M.objectives_frame() != objectives_seen) { objectives_seen = M.objectives_frame(); show_objectives = true; }
						if (show_objectives && !M.objectives().empty()) { int oy = dst.y + pad + sl + 6; hud.text(dst.x + dst.w - pad, oy, "Objectives (O)", yellow, true, true);
							size_t a0 = 0; const std::string& o = M.objectives(); for (size_t b = 0; b <= o.size(); ++b) if (b == o.size() || o[b] == '\n') { if (b > a0) { oy += sl; hud.text(dst.x + dst.w - pad, oy, o.substr(a0, b - a0), white, true, true); } a0 = b + 1; }
							right_y = oy + sl + 10; }
						if (s.support && s.support->any(s.game->owner())) { // the support calls: key, charges, cooldown
							Support& S = *s.support; int me = s.game->owner(), sy = dst.y + dst.h - pad - sl * 2 - 3 * sl;
							hud.text(dst.x + dst.w - pad, sy - sl, "Support (C: menu)", yellow, true, true);
							for (int c = 0; c < Support::kCalls; ++c) { int n = S.charges(me, c), left = S.seconds_left(me, c);
								hud.text(dst.x + dst.w - pad, sy + c * sl, bwgame::format("%d  %s  x%d%s", c + 1, S.title_of(c), n, left > 0 && n > 0 ? bwgame::format("  (%d s)", left).c_str() : ""), n > 0 && left == 0 ? white : grey, true, true); } }
						if (!M.unsupported().empty() && s.frame() < 10 * 24) hud.text(dst.x + pad, dst.y + dst.h - pad - lh * 4 - 8 * lh, bwgame::format("This map uses %d trigger kind(s) not supported here; they are skipped (see the console)", (int)M.unsupported().size()), grey, true);
						Mission::End e = M.end();
						bool hero_fatal = !F.alive() && !F.respawning();
						std::string big = e == Mission::End::victory ? "MISSION COMPLETE" : e == Mission::End::defeat ? "MISSION FAILED" : e == Mission::End::draw ? "DRAW" : hero_fatal ? "MISSION FAILED" : "";
						if (!big.empty()) {
							std::string sub = std::string(e == Mission::End::none ? "Your hero died.  " : "") + "Press R to play the mission again";
							if (s.campaign_mission && e == Mission::End::victory) {
								const CampaignMission* nxt = CampaignCatalog::next_after(*s.campaign_mission, M.next_scenario());
								sub = nxt ? ("Press N for next mission (" + nxt->title + ")   |   R to replay") : "Episode complete!  Press R to replay";
							}
							hud.text_center(dst.x + dst.w / 2, dst.y + dst.h / 3, big, e == Mission::End::victory ? SDL_Color{120, 255, 120, 255} : SDL_Color{255, 90, 90, 255});
							hud.text_center(dst.x + dst.w / 2, dst.y + dst.h / 3 + lh + 4, sub, white, true);
						} else if (!F.alive() && F.respawning()) {
							hud.text_center(dst.x + dst.w / 2, dst.y + dst.h / 2 - lh, "YOU DIED", SDL_Color{255, 90, 90, 255});
							hud.text_center(dst.x + dst.w / 2, dst.y + dst.h / 2 + 4, bwgame::format("Back in %d s", (F.respawn_in() + 23) / 24), white, true);
						}
					} else hud.text(dst.x + dst.w / 2 - 170, dst.y + pad, bwgame::format("Wave %d     Kills %d     Enemies %d", F.wave, F.kills, F.enemies_alive()), yellow);
					int bw = dst.w / 4, bh = std::max(10, dst.h / 36), bx = dst.x + pad, by = dst.y + dst.h - pad - bh - lh;
					SDL_SetRenderDrawColor(ren, 20, 20, 20, 255); SDL_Rect bg{bx - 2, by - 2, bw + 4, bh + 4}; SDL_RenderFillRect(ren, &bg);
					double f = std::max(0.0, std::min(1.0, (double)hp / mx)); SDL_SetRenderDrawColor(ren, f > 0.5 ? 60 : 220, f > 0.5 ? 200 : f > 0.25 ? 170 : 40, 40, 255); SDL_Rect fg{bx, by, (int)(bw * f), bh}; SDL_RenderFillRect(ren, &fg);
					const int shields = F.player_shields(), max_shields = F.player_max_shields(); // a Protoss hero's shields: a blue band over the top of the bar
					if (max_shields > 0 && F.alive()) { SDL_SetRenderDrawColor(ren, 70, 140, 255, 255); SDL_Rect sb{bx, by, (int)(bw * std::max(0.0, std::min(1.0, (double)shields / max_shields))), std::max(3, bh / 3)}; SDL_RenderFillRect(ren, &sb); }
					hud.text(bx, by - lh, bwgame::format("HP %d / %d", hp, mx) + (max_shields > 0 ? bwgame::format("   Shields %d / %d", shields, max_shields) : std::string()) + (F.burrowed() ? "   BURROWED" : ""), F.burrowed() ? cyan : white);
					if (F.alive() && F.max_energy() > 0) { // a caster hero (the Ghost): its energy, and whether it is cloaked or scoped
						int ex = bx + bw + 14; double ef = std::max(0.0, std::min(1.0, (double)F.energy() / F.max_energy()));
						SDL_SetRenderDrawColor(ren, 20, 20, 20, 255); SDL_Rect ebg{ex - 2, by - 2, bw / 2 + 4, bh + 4}; SDL_RenderFillRect(ren, &ebg);
						SDL_SetRenderDrawColor(ren, 150, 90, 230, 255); SDL_Rect efg{ex, by, (int)(bw / 2 * ef), bh}; SDL_RenderFillRect(ren, &efg);
						hud.text(ex, by - lh, bwgame::format("Energy %d / %d%s%s", F.energy(), F.max_energy(), F.cloaked() ? "   CLOAKED" : "", F.scope_wanted() ? "   SCOPE" : ""), F.cloaked() ? cyan : white); }
					if (s.mission && s.squads && !s.director && F.alive()) { // the hero's squad (tactical missions): how many are left, and its order
						int sx = bx + bw + 14 + (F.max_energy() > 0 ? bw / 2 + 24 : 0); int n = s.squads->size(Squads::kAlpha);
						hud.text(sx, by - 2, bwgame::format("Squad %d   %s", n, n ? Squads::order_name(s.squads->order_of(Squads::kAlpha)) : "all down"), n ? cyan : grey, true); }
					if (s.behavior && !s.campaign_mission && F.alive()) { bool d = s.behavior->detected(); hud.text(bx, by - lh * 2, d ? "DETECTED" : "UNDETECTED", d ? SDL_Color{255, 80, 70, 255} : grey); }
					if (!F.alive() && !s.mission) { hud.text(dst.x + dst.w / 2 - 110, dst.y + dst.h / 2 - lh, "YOU DIED", SDL_Color{255, 90, 90, 255}); hud.text(dst.x + dst.w / 2 - 130, dst.y + dst.h / 2 + 4, s.net() ? std::string(bwgame::format("Back in %d s", (F.respawn_in() + 23) / 24)) : std::string("Press R to restart"), white, true); }
				} else if (s.inspecting) {
					unit_t* iu = s.inspected(); std::string line = "Inspect: unit gone (R puts it back)";
					if (iu) {
						const Terrain& T = s.r->terrain();
						double rise = a.rp.eye_h + T.floor_height(v.cam.x, v.cam.y) - T.floor_height(iu->sprite->position.x, iu->sprite->position.y) - Renderer::kEyeLevelMid;
						double down = std::atan2(rise, orb_dist) * 180 / 3.14159265358979323846;
						bool eye = s.r->eyelevel() && assets.eyelevel_cached((int)iu->sprite->main_image->image_type->id) && down < Renderer::kEyeLevelMaxDeg;
						line = bwgame::format("Inspect: %s   distance %.0f px   eye %.0f px   looking %.0f deg down: %s%s", cmd.name(iu).c_str(), orb_dist, a.rp.eye_h, down,
						                      eye ? "eye-level frames" : "original art", orb_auto ? "" : "   (circling stopped)");
					}
					hud.text(dst.x + pad, dst.y + pad, line, yellow);
				} else if (s.live()) {
					Game& G = *s.game;
					hud.text(dst.x + pad, dst.y + pad, bwgame::format("Minerals %d    Gas %d    Supply %d/%d", G.minerals(), G.gas(), G.supply_used(), G.supply_available()), yellow);
					int y = dst.y + dst.h - pad - lh * 2; const int lx = dst.x + pad + (topdown ? (td->height() / 4 + 16) * dst.w / td->width() : 0); // right of the minimap
					int nsel = 0; unit_t* first = nullptr; for (unit_t* u : G.selection()) { if (!first) first = u; ++nsel; }
					if (first) hud.text(lx, y, nsel > 1 ? bwgame::format("%s +%d more", cmd.name(first).c_str(), nsel - 1) + "" : bwgame::format("%s   HP %d/%d", cmd.name(first).c_str(), first->hp.integer_part(), first->unit_type->hitpoints.integer_part()), white);
					else hud.text(lx, y, "Nothing selected", grey);
					if (v.follow && (!s.fps || commander)) hud.text(lx, y - sl, topdown ? "Following: " + cmd.name(v.follow) + "  (scroll or F to let go)" : "Possessing: " + cmd.name(v.follow) + "  (E to release, WASD to drive)", cyan, true);
					if (commander) hud.text(lx, y - sl * 2, bwgame::format("Commanding your base (F: back to your hero)   You %d : %d %s", s.fps->kills, s.fps->deaths, G.opponent_name().c_str()), cyan, true);
				} else if (s.watch) {
					int lo = std::min(s.game->owner(), s.game->enemy()), hi = std::max(s.game->owner(), s.game->enemy());
					hud.text(dst.x + pad, dst.y + pad, bwgame::format("Recording  %s vs %s  frame %d / %d", s.name_of(lo).c_str(), s.name_of(hi).c_str(), s.frame(), s.end_frame()), yellow);
					hud.text(dst.x + pad, dst.y + pad + lh, watch_slot < 0 ? std::string("Seeing all of it") : "Through " + s.name_of(watch_slot) + "'s eyes", cyan, true);
					if (!s.game->failure().empty()) hud.text_center(dst.x + dst.w / 2, dst.y + dst.h / 3, s.game->failure(), SDL_Color{255, 90, 90, 255}, true);
				} else hud.text(dst.x + pad, dst.y + pad, bwgame::format("Replay  frame %d / %d", s.frame(), s.end_frame()), yellow);
				if (s.net() || s.skirmish) { // the match: its end, the other player's connection, a failure
					Game& G = *s.game; std::string opp = G.opponent_name(), big, line;
					if (!G.failure().empty()) { big = "GAME STOPPED"; line = G.failure(); }
					else if (G.won()) big = "VICTORY";
					else if (G.lost()) big = "DEFEAT";
					if (G.failure().empty() && G.opponent_left()) line = G.opponent_dropped() ? "Lost the connection to " + opp : opp + " left the game";
					else if (G.failure().empty() && wait.shown()) line = "Waiting for " + opp + (wait.stalled >= 2 ? bwgame::format("... %d s", (int)wait.stalled).c_str() : "...");
					if (!big.empty()) hud.text_center(dst.x + dst.w / 2, dst.y + dst.h / 3, big, SDL_Color{255, 220, 80, 255});
					if (!line.empty()) hud.text_center(dst.x + dst.w / 2, dst.y + dst.h / 3 + lh + 4, line, white);
				}
				if (pick.unit && !s.inspecting) { // what the crosshair (top-down: the mouse) is on
					const unit_t* u = pick.unit; const char* rel = s.live() ? (u->owner == s.game->owner() ? "yours" : s.game->hostile(s.game->owner(), u->owner) ? "enemy" : u->owner < 8 ? "allied" : "neutral") : "";
					int tx = dst.x + dst.w / 2, ty = dst.y + dst.h / 2 + 16;
					if (topdown) { tx = dst.x + (int)(mouse_x * dst.w / td->width()) + 18; ty = dst.y + (int)(mouse_y * dst.h / td->height()) + 18; }
					hud.text(tx, ty, bwgame::format("%s %s  %d/%d", cmd.name(u).c_str(), rel, u->hp.integer_part(), u->unit_type->hitpoints.integer_part()), white, true, false);
				}
				if (!topdown && !s.inspecting) { // the compass: the camera's bearing (0 north = the map's top), ticks every 15 degrees over 90
					const int B = compass_bearing(v.cam.heading), cw = dst.w / 3, ccx = dst.x + dst.w / 2, cy = dst.y + pad + lh + 4, tick = std::max(4, sl / 3);
					SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(ren, 0, 0, 0, 90); SDL_Rect bg{ccx - cw / 2, cy, cw, tick * 2 + sl}; SDL_RenderFillRect(ren, &bg);
					compass_mark.clear();
					for (int t = (B - 45) / 15 * 15 - 15; t <= B + 45; t += 15) { int d = t - B; if (d < -45 || d > 45) continue;
						int x = ccx + d * cw / 90, tb = ((t % 360) + 360) % 360; bool card = tb % 90 == 0;
						SDL_SetRenderDrawColor(ren, 230, 230, 230, 220); SDL_RenderDrawLine(ren, x, cy, x, cy + (card ? tick * 2 : tick));
						if (card) { const char* nm = tb == 0 ? "N" : tb == 90 ? "E" : tb == 180 ? "S" : "W"; hud.text_center(x, cy + tick * 2, nm, tb == 0 ? SDL_Color{255, 120, 100, 255} : white, true); if (std::abs(d) <= 7) compass_mark = nm; } }
					SDL_SetRenderDrawColor(ren, 255, 220, 80, 255); SDL_RenderDrawLine(ren, ccx, cy, ccx, cy + tick * 2 + sl);
				}
				if (menu.open) { // the command menu: left, below the minimap; per entry its key, icon, name and cost or state
					const auto& T = my_table(); const auto& es = menu.page().children; const int n = (int)es.size(), me = s.game ? s.game->owner() : 0;
					const Icons* ic = assets.icons(); const double k = std::max(0.75, std::min(2.0, dst.h / 800.0));
					const int iw = ic ? (int)std::lround(ic->width() * k) : 0, ih = ic ? (int)std::lround(ic->height() * k) : 0, rowh = std::max(ih, sl) + 4;
					struct Row { std::string key, label, detail; int icon, ramp; bool ready; }; std::vector<Row> rows;
					auto cost = [](int m, int g) { return g > 0 ? bwgame::format("%d min  %d gas", m, g) : bwgame::format("%d min", m); };
					for (int i = 0; i < n; ++i) { const MenuItem& it = es[(size_t)i]; Row r{std::string(1, menu.key(i)), it.label, "", it.icon, Icons::kReady, true};
						if (it.page()) r.detail = ">";
						if (it.page() && s.squads && menu.depth() == 2 && menu.page().label == "Squads") r.detail = bwgame::format("%d units, %s  >", s.squads->size(i), Squads::order_name(s.squads->order_of(i)));
						if (it.page() && s.squads && s.mission && it.label == "Squad") r.detail = bwgame::format("%d units, %s  >", s.squads->size(Squads::kAlpha), Squads::order_name(s.squads->order_of(Squads::kAlpha)));
						if (it.action == kMSupport && s.support) { int left = s.support->seconds_left(me, it.arg), c = s.support->charges(me, it.arg); r.ready = c > 0 && left == 0; r.detail = bwgame::format("x%d%s", c, left > 0 && c > 0 ? bwgame::format("  ready in %d s", left).c_str() : ""); }
						else if ((it.action == kMProduce || it.action == kMBuild || it.action == kMExpand) && s.game) { const unit_type_t* ut = s.game->fn().get_unit_type(it.action == kMProduce ? (UnitTypes)T[(size_t)it.arg].id : it.action == kMBuild ? (UnitTypes)it.arg : Director::kit(my_race()).hall); r.detail = cost(ut->mineral_cost, ut->gas_cost); }
						else if (it.action == kMResearch && s.game) { const tech::Item& item = T[(size_t)it.arg]; int lvl = next_level(item); r.ready = lvl > 0;
							if (item.kind == tech::Kind::research) { const tech_type_t* tt = s.game->fn().get_tech_type((TechTypes)item.id); r.detail = lvl ? cost(tt->mineral_cost, tt->gas_cost) : "researched or listed"; }
							else { const upgrade_type_t* ut = s.game->fn().get_upgrade_type((UpgradeTypes)item.id); r.detail = lvl ? bwgame::format("level %d  ", lvl) + cost(ut->mineral_cost_base + ut->mineral_cost_factor * (lvl - 1), ut->gas_cost_base + ut->gas_cost_factor * (lvl - 1)) : "last level reached or listed"; } }
						else if (it.action == kMRemoveLast && s.director) { r.ready = !s.director->entries().empty(); if (r.ready) r.detail = game_name(*s.director->entries().back().item); }
						else if (it.action == kMJoin && join_squad == it.arg) r.detail = "(now)";
						if (menu.counting() == &it) r.ramp = Icons::kChosen; else if (!r.ready) r.ramp = Icons::kOff;
						rows.push_back(r); }
					// title, then the entries in as many columns as the height below the minimap needs, then what the keys do
					std::string title = menu.depth() == 1 ? std::string("Command menu") : menu.page().label;
					if (menu.depth() == 3) title = "Squads > " + title;
					if (menu.page().label == "Produce") title += std::string(" (new units join ") + Squads::name(join_squad) + ")";
					std::string hint = menu.counting() ? menu.counting()->label + ": how many? 1-9, 0 = 10, Shift+number keeps that many   Backspace back"
						: menu.numbered() ? bwgame::format("1-%d pick   C or Esc close", std::min(9, n)) : bwgame::format("A-%c pick   Backspace or RMB back   Esc close", menu.key(std::min(n, 26) - 1));
					const int x0 = dst.x + pad, y0 = dst.y + (int)((a.rh / 9 + a.rh / 4) * (double)dst.h / a.rh) + pad, bottom = dst.y + dst.h - pad - lh * 4 - sl;
					const int per = std::max(1, (bottom - y0 - sl * 2 - 8) / rowh), cols = (n + per - 1) / per, inrow = std::min(n, per);
					int textw = 0; for (auto& r : rows) textw = std::max(textw, hud.width(r.key + "  " + r.label + "   " + r.detail, true));
					const int colw = (iw ? iw + 6 : 0) + textw + pad * 2, w = std::max({colw * std::max(1, cols), hud.width(title, true) + pad * 2, hud.width(hint, true) + pad * 2}), h = sl * 2 + 8 + inrow * rowh + 4;
					SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(ren, 10, 12, 24, 205); SDL_Rect bg{x0, y0, w, h}; SDL_RenderFillRect(ren, &bg);
					hud.text(x0 + pad, y0 + 3, title, yellow, true);
					for (int i = 0; i < n; ++i) { const Row& r = rows[(size_t)i]; int x = x0 + pad + (i / per) * colw, y = y0 + sl + 6 + (i % per) * rowh;
						SDL_Color kc = r.ramp == Icons::kChosen ? white : r.ready ? yellow : grey, tc = r.ready ? white : grey;
						if (ic && r.icon >= 0 && r.icon < ic->count()) {
							SDL_Texture*& t = icon_tex[r.icon * 4 + r.ramp];
							if (!t) { std::vector<uint32_t> px = ic->rgba(r.icon, r.ramp); t = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, ic->width(), ic->height());
								if (t) { SDL_UpdateTexture(t, nullptr, px.data(), ic->width() * 4); SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND); } }
							if (t) { SDL_Rect d{x, y + (rowh - ih) / 2, iw, ih}; SDL_RenderCopy(ren, t, nullptr, &d); } }
						int tx = x + (iw ? iw + 6 : 0), ty = y + (rowh - sl) / 2;
						hud.text(tx, ty, r.key, kc, true); int lx = tx + hud.width("W  ", true);
						hud.text(lx, ty, r.label, tc, true);
						if (!r.detail.empty()) hud.text(lx + hud.width(r.label + "   ", true), ty, r.detail, r.ready ? yellow : grey, true); }
					hud.text(x0 + pad, y0 + h - sl - 2, hint, grey, true);
				}
				if (placing != UnitTypes::None && s.game && !topdown) { // the footprint at the crosshair: green where it can go, red where not
					xy_t<size_t> tile; bool ok = placement(tile); const unit_type_t* ut = s.game->fn().get_unit_type(placing);
					if (pick.ground) { double x0 = tile.x * 32.0, y0 = tile.y * 32.0, x1 = x0 + ut->placement_size.x, y1 = y0 + ut->placement_size.y; double cs[4][2] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}; int px[4], py[4]; bool all = true;
						for (int c = 0; c < 4; ++c) { double sx, sy, dd; if (!s.r->project(v.cam, cs[c][0], cs[c][1], 1, sx, sy, dd)) { all = false; break; } px[c] = dst.x + (int)(sx * dst.w / a.rw); py[c] = dst.y + (int)(sy * dst.h / a.rh); }
						if (all) { SDL_SetRenderDrawColor(ren, ok ? 60 : 230, ok ? 230 : 50, 60, 255); for (int c = 0; c < 4; ++c) for (int o = -1; o <= 1; ++o) SDL_RenderDrawLine(ren, px[c] + o, py[c], px[(c + 1) % 4] + o, py[(c + 1) % 4]); } }
					const tech::Item* pit = tech::find(tech::Kind::unit, (int)placing);
					hud.text_center(dst.x + dst.w / 2, dst.y + dst.h / 2 + lh * 2, std::string("Placing ") + (pit ? game_name(*pit) : assets.names().unit((int)placing)) + ": LMB place, RMB cancel" + (pick.ground ? "" : "  (aim at the floor)"), white, true);
				}
				if (help) { // the controls of this mode, one per line
					std::vector<std::string> L;
					if (topdown && s.live()) L = {"LMB select (drag: a box of your units)   RMB order the selection", "T worker   Y combat unit   B supply at the mouse   X stop   E into the selected unit", "WASD / arrows / the window edge scroll   wheel zoom   MMB drag   minimap: click to move, RMB to order", std::string("V first person") + (s.fps ? "   F your hero" : "")};
					else if (topdown) L = {"LMB follow a unit   WASD / arrows / edge scroll   wheel zoom   MMB drag   minimap click", s.watch ? "1 / 2 a player's eyes   0 all of it   P pause   = / - speed" : "TAB next unit   F free   P pause   = / - speed   R restart", "V first person"};
					else if (s.fps && !commander) {
						L = {s.fps->direct() ? "WASD walk (free movement: walk and shoot at once)" : "WASD move (StarCraft move orders; the hero stands still to shoot)", "Mouse aim   LMB (hold) fire   RMB walk to the crosshair   G the hero's ability (stim, cloak, burrow)", s.net() ? "F command your base from above (your hero fights on its own)" : "V / F command from above (the hero fights on its own)   F back into it", s.net() ? "Q leave the game (the other player wins)" : "R restart   P pause   = / - speed"};
						if (s.mission) {
							if (!s.campaign_mission && s.support) L.push_back(bwgame::format("1 / 2 / 3 %s / %s / %s at the crosshair   C the command menu", s.support->title_of(0), s.support->title_of(1), s.support->title_of(2)));
							if (!s.director && s.squads) L.push_back(s.campaign_mission ? "C your squad: 1 follow me, 2 attack here, 3 move here, 4 hold (at the crosshair)" : "C 4 your squad: A follow me, B attack here, C move here, D hold (at the crosshair)");
							if (s.fps->can_burrow()) L.push_back("G burrow / unburrow (hidden from all but detectors; no moving or shooting underground)");
							else if (s.fps->ghost()) L.push_back("G cloak / decloak (Personnel Cloaking: energy; detectors still see you)   Z sniper scope (x3 damage, half the rate, a slow walk)");
							else if (s.fps->stim_researched()) L.push_back("G Stim Packs");
							L.push_back("O the mission's objectives");
						}
						if (s.director) L.push_back("C the command menu: 1-9 a page, A-Z an entry, a number how many (Shift keeps that many), Backspace / RMB back, Esc close");
					}
					else if (s.inspecting) L = {"Mouse / A / D turn around the unit   W / S / wheel distance", "Space stop the circling   Up / Down eye height   R reset"};
					else if (s.live()) L = {"LMB select under the crosshair (Shift adds)   RMB order (move, attack, gather, rally)", "E possess / release the selected unit (WASD drives it)   TAB next unit   F free camera", "T worker   Y combat unit   B supply at the crosshair   X stop", s.net() ? "F back to your hero   V from above" : "P pause   = / - speed   R restart   V top-down"};
					else L = {"WASD fly (Shift faster)   TAB follow the next unit   F free camera", s.watch ? "1 / 2 a player's eyes   0 all of it" : "R restart", "P pause   = / - speed   V top-down"};
					L.push_back(std::string(s.models ? "M 3D models   " : "") + (assets.eyelevel_count() ? "L eye-level sprites   " : "") + "H this help   ESC release the mouse   F12 screenshot   Q quit");
					int bw = dst.w * 3 / 4, bh = (int)L.size() * sl + lh + pad * 2, bx = dst.x + (dst.w - bw) / 2, by = dst.y + dst.h / 4;
					SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(ren, 10, 10, 20, 200); SDL_Rect bg{bx, by, bw, bh}; SDL_RenderFillRect(ren, &bg);
					hud.text(bx + pad, by + pad, "Controls (H to close)", yellow);
					for (size_t i = 0; i < L.size(); ++i) hud.text(bx + pad, by + pad + lh + (int)i * sl, L[i], white, true);
				}
				if (s.director && s.live()) { // the production list: entry, count, mode, what it is doing
					Director& D = *s.director; int py = right_y; hud.text(dst.x + dst.w - pad, py, D.entries().empty() ? "Production: nothing listed" : "Production", yellow, true, true);
					for (size_t i = 0; i < D.entries().size() && i < 8; ++i) { const auto& e = D.entries()[i]; std::string n = e.item->name; for (auto& c : n) if (c == '_') c = ' ';
						std::string line = bwgame::format("%d. %s x%d%s", (int)i + 1, n.c_str(), e.count, e.maintain ? " (maintain)" : e.item->kind == tech::Kind::unit ? bwgame::format(" (%d/%d)", std::min(e.produced, e.count), e.count).c_str() : "");
						hud.text(dst.x + dst.w - pad, py + sl * (int)(i + 1), line + (e.status.empty() ? "" : "   " + e.status), white, true, true); }
					if (D.main_minerals_left() < 0.25 && !D.expanding()) hud.text_center(dst.x + dst.w / 2, dst.y + dst.h / 4, "Main base minerals running low: time to expand", yellow, true); }
				if (!s.note.empty() && s.frame() < 15 * 24) hud.text_center(dst.x + dst.w / 2, dst.y + dst.h / 4 + lh, s.note, yellow, true);
				if (cmd.msg_t > 0) hud.text_center(dst.x + dst.w / 2, dst.y + dst.h * 68 / 100, cmd.msg, cyan); // below the crosshair, clear of the mission's messages
				hud.text(dst.x + dst.w - pad, dst.y + pad, s.net() ? std::string(bwgame::format("%.0f fps  latency %d", fps, s.game->latency())) + (s.game->rtt_ms() > 0 ? bwgame::format("  ping %.0f ms", s.game->rtt_ms()).c_str() : "") : std::string(bwgame::format("%.0f fps  x%.3g%s%s", fps, speed, paused ? "  PAUSED" : "", s.done() ? "  END" : "")), grey, true, true);
				if (topdown) hud.text(dst.x + dst.w - pad, dst.y + dst.h - pad - sl, std::string(s.live() ? "LMB select (drag: box)  RMB order  T worker  Y combat  B supply at the mouse  X stop  E into the unit" : s.watch ? "LMB follow a unit  1 / 2 a player's eyes  0 all  P pause  =/- speed" : "LMB follow a unit  TAB next  F free  P pause  =/- speed  R restart")
					+ "  WASD/edge scroll  wheel zoom  V first person" + (s.fps ? "  F your hero" : ""), grey, true, true);
				else hud.text(dst.x + dst.w - pad, dst.y + dst.h - pad - sl, (std::string(s.net() ? (commander ? "LMB select  RMB order  E possess  T worker  Y combat  B supply  X stop  F back to your hero" : "WASD move  Mouse aim  LMB (hold) fire  RMB move here  F command your base") : s.fps ? "WASD move  Mouse aim  LMB (hold) fire  RMB move here  R restart  P pause  V from above" : s.inspecting ? "Mouse/A/D turn around  W/S/wheel distance  Space circling  Up/Down eye  R reset" : s.live() ? "LMB select  RMB order  E possess  T worker  Y combat  B supply  X stop  F free  P pause" : s.watch ? "1 / 2 a player's eyes  0 all  TAB follow  F free  P pause  =/- speed  R restart" : "TAB follow  F free  P pause  =/- speed  R restart") + (s.models ? "  M models" : "") + (assets.eyelevel_count() ? "  L eye-level" : "") + (s.fps ? "" : "  V top-down") + "  H help"), grey, true, true);
			}
			if (!window_shot.empty()) { // the window as shown, HUD and all (self-tests: the command menu)
				int ow, oh; SDL_GetRendererOutputSize(ren, &ow, &oh); std::vector<uint32_t> px((size_t)ow * oh);
				if (SDL_RenderReadPixels(ren, nullptr, SDL_PIXELFORMAT_ARGB8888, px.data(), ow * 4) == 0) save_ppm(window_shot, px, ow, oh);
				window_shot.clear(); }
			SDL_RenderPresent(ren);
			if (a.no_vsync) { // soft cap around 240 fps so the uncapped path does not burn the CPU
				double target = 1.0 / 240.0, elapsed = std::chrono::duration<double>(Clock::now() - now).count();
				if (elapsed < target) SDL_Delay((Uint32)((target - elapsed) * 1000.0));
			}
			fps = fps * 0.9 + 0.1 / std::max(1e-4, dt);
			if ((title_t += dt) > 0.4) { title_t = 0;
				std::string t = bwgame::format("StarCraft FP | %.0f fps (render %.1f ms) | frame %d/%d | x%.3g%s%s | %s", fps, render_ms, s.frame(), s.end_frame(), speed, paused ? " PAUSED" : "", s.done() ? " END" : "", v.follow ? "following unit" : "free camera");
				if (s.net()) t += " | 1v1 vs " + s.game->opponent_name();
				SDL_SetWindowTitle(win, t.c_str()); }
		}
		if (s.game && !s.game->recording_path().empty()) std::cout << "Recorded the game into " << s.game->recording_path() << " (fp_play --watch FILE to watch it)" << std::endl;
		if (s.net()) s.game->leave(); // the other game sees this player leave rather than a dropped connection
		int rc = 0;
		if (a.selftest_input) {
			for (auto& r : st.results) std::cout << (r.second ? "  ok   " : "  FAIL ") << r.first << "\n";
			int bad = 0; for (auto& r : st.results) bad += !r.second; rc = (bad || !st.finished()) ? 1 : 0;
			if (!st.finished()) std::cout << "  FAIL scripted plan did not finish (" << st.next << "/" << st.plan.size() << " steps)\n";
			std::cout << (rc ? "SELFTEST-INPUT FAILED" : "SELFTEST-INPUT PASSED") << "\n";
		}
		if (!assets.missing_images().empty()) { std::cerr << "missing HD sprites (drawn as flat boxes): anim/main_NNN.anim for image ids:"; for (int id : assets.missing_images()) std::cerr << " " << id; std::cerr << "\n"; }
		for (auto& t : icon_tex) if (t.second) SDL_DestroyTexture(t.second);
		SDL_DestroyTexture(td_tex); SDL_DestroyTexture(tex); SDL_DestroyRenderer(ren); SDL_DestroyWindow(win); SDL_Quit();
		return rc;
	} catch (const std::exception& e) { std::cout << "ERROR: " << e.what() << "\n"; return 1; }
}
