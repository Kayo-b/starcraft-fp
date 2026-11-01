// Writes the parity maps (src/fp_parity.h), and a small demo mission, as .scm files for StarCraft 1.16.1, built on a stock map's terrain, and loads
// each one back through the map file reader to check it. See docs/PARITY.md for playing them in the real game.
//
//   parity_maps DATA_DIR BASE_MAP.scm [OUT_DIR]     OUT_DIR defaults to the 1.16.1 install's Maps/fp-parity
//
// The files hold Blizzard terrain (the base map's): local use only, never committed.
#include "fp_mission.h"
#include "fp_parity.h"
#include <cstdlib>
#include <filesystem>
#include <iostream>

int main(int argc, char** argv) {
	if (argc < 3) { std::cerr << "usage: parity_maps DATA_DIR BASE_MAP.scm [OUT_DIR]\n"; return 2; }
	std::string data = argv[1], base_map = argv[2], out;
	if (argc > 3) out = argv[3];
	else { const char* home = std::getenv("HOME"); out = std::string(home ? home : ".") + "/.wine/drive_c/GOG Games/Starcraft/Maps/fp-parity"; }
	try {
		int ax, ay, bx, by;
		if (!fp::parity_spots(data, base_map, ax, ay, bx, by)) { std::cerr << "no open spots near player 1's start on " << base_map << "\n"; return 1; }
		std::filesystem::create_directories(out);
		auto maps = fp::parity_maps(fp::chk::Scenario::from_map(base_map), ax, ay, bx, by);
		int bad = 0;
		for (auto& pm : maps) {
			std::string path = out + "/fp-parity " + pm.id + ".scm";
			fp::chk::write_scm(path, pm.sc);
			fp::Game g; g.open_mission(data, path); fp::Mission m(g, fp::chk::Scenario::from_map(path));
			bool ok = g.owner() == 0 && m.location_name(1) == "A";
			std::cout << (ok ? "wrote  " : "BAD    ") << path << "   " << pm.what << "\n"; if (!ok) ++bad;
		}
		{ std::string path = out + "/fp demo mission.scm"; fp::chk::write_scm(path, fp::demo_mission(fp::chk::Scenario::from_map(base_map), ax, ay, bx, by));
		  std::cout << "wrote  " << path << "   a playable demo: fp_play --game \"" << path << "\" --mission\n"; }
		std::cout << maps.size() << " parity maps in " << out << " (StarCraft 1.16.1: Single Player, Play Custom, Use Map Settings; see docs/PARITY.md)\n";
		return bad ? 1 : 0;
	} catch (const std::exception& e) { std::cerr << "error: " << e.what() << "\n"; return 1; }
}
