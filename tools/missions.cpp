// Writes the bundled missions (src/fp_missions.h) as .scm files and loads each back as a mission to check it.
//
//   missions DATA_DIR BASE_MAP.scm [OUT_DIR]     BASE_MAP: the stock (2)Bottleneck.scm; OUT_DIR defaults to out/missions
//
// Play one with: fp_play --game "OUT_DIR/fp outpost raid.scm" --mission. The files hold Blizzard terrain: local use only.
#include "fp_mission.h"
#include "fp_missions.h"
#include <filesystem>
#include <iostream>

int main(int argc, char** argv) {
	if (argc < 3) { std::cerr << "usage: missions DATA_DIR BASE_MAP.scm [OUT_DIR]\n"; return 2; }
	std::string data = argv[1], base_map = argv[2], out = argc > 3 ? argv[3] : "out/missions";
	try {
		std::filesystem::create_directories(out);
		int bad = 0;
		auto check = [&](const std::string& path) {
			fp::Game g; g.open_mission(data, path); fp::Mission m(g, fp::chk::Scenario::from_map(path));
			bool ok = fp::mission_hero(g, m) != nullptr; std::cout << (ok ? "wrote  " : "BAD    ") << path << "\n"; if (!ok) ++bad; };
		fp::chk::Scenario sc; std::string why;
		if (!fp::outpost_raid(data, base_map, sc, why)) { std::cerr << "Outpost Raid: " << why << "\n"; return 1; }
		fp::chk::write_scm(out + "/fp outpost raid.scm", sc); check(out + "/fp outpost raid.scm");
		for (const fp::SquadMission& sm : {fp::raynors_raiders_spec(), fp::fenix_spec(), fp::hunter_killer_spec()}) {
			if (!fp::squad_mission(sm, data, base_map, sc, why)) { std::cerr << sm.name << ": " << why << "\n"; return 1; }
			fp::chk::write_scm(out + "/" + sm.name + ".scm", sc); check(out + "/" + sm.name + ".scm"); }
		int ax, ay, bx, by;
		if (!fp::parity_spots(data, base_map, ax, ay, bx, by)) { std::cerr << "demo: no open spots\n"; return 1; }
		{ fp::MapProbe probe(data, base_map); int zx = ax + 2 * (bx - ax), zy = ay + 2 * (by - ay); // the Zerglings out of each other's sight at the start
		  if (!probe.snap(zx, zy, 24, bwgame::xy{ax, ay}, [&](int x, int y) { return std::hypot(x - ax, y - ay) > 280; })) { zx = bx; zy = by; }
		  fp::chk::write_scm(out + "/fp demo mission.scm", fp::demo_mission(fp::chk::Scenario::from_map(base_map), ax, ay, zx, zy)); check(out + "/fp demo mission.scm"); }
		std::cout << "play: fp_play --game \"" << out << "/fp outpost raid.scm\" --mission\n";
		return bad ? 1 : 0;
	} catch (const std::exception& e) { std::cerr << "error: " << e.what() << "\n"; return 1; }
}
