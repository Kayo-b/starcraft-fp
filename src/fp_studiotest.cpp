// Headless tests for StarCraft FP Studio's C++ scenario & blank-map serialization (fp_chk.h + fp_studio_cli).
//   fp_studiotest DATA_DIR BASE_MAP.scm
#include "fp_chk.h"
#include "fp_game.h"
#include "fp_mission.h"
#include "fp_missions.h"
#include "fp_render.h"
#include "fp_topdown.h"
#include <cstdio>
#include <filesystem>
#include <iostream>

using namespace fp;

static int fails = 0;
static void check(bool ok, const std::string& msg) {
	if (!ok) { std::cerr << "FAIL: " << msg << "\n"; ++fails; }
	else std::cout << "  ok: " << msg << "\n";
}

int main(int argc, char** argv) {
	if (argc < 3) { std::cerr << "usage: fp_studiotest DATA_DIR BASE_MAP.scm\n"; return 2; }
	std::string data = argv[1], base_map = argv[2];
	std::string tmp_dir = "/tmp/fp_studiotest";
	std::filesystem::create_directories(tmp_dir);
	Assets assets(data);

	// 1. Blank map creation on multiple tilesets (Badlands=0, Platform=1, Jungle=4)
	for (int ts : {0, 1, 4}) {
		std::string p = tmp_dir + "/blank_" + std::to_string(ts) + ".scm";
		// Pick a flat walkable tile directly via cv5/vf4
		bwgame::a_vector<uint8_t> cv5, vf4;
		assets.files()(cv5, bwgame::format("TileSet/%s.cv5", tileset_name(ts)));
		assets.files()(vf4, bwgame::format("TileSet/%s.vf4", tileset_name(ts)));
		uint16_t fill = 0x0020;
		for (size_t g = 2; g < cv5.size() / 52 && g < 1024; ++g) {
			uint16_t mt = cv5[g * 52 + 20] | (cv5[g * 52 + 21] << 8);
			if (mt * 32 + 32 > vf4.size()) continue;
			bool walk = true;
			for (int m = 0; m < 16; ++m) if (!(vf4[mt * 32 + m * 2] & 1)) { walk = false; break; }
			if (walk) { fill = (uint16_t)(g << 4); break; }
		}
		chk::Scenario sc = chk::Scenario::make_blank(ts, 64, 64, fill);
		chk::MissionMap mm;
		mm.name = "blank test"; mm.description = "studio blank map";
		mm.players[0] = {chk::kHuman, chk::kTerran, 0}; mm.players[7] = {chk::kComputer, chk::kZerg, 1};
		mm.loc("FP Hero", 992, 992, 1056, 1056);
		mm.units.push_back({0, 1024, 1024, 0}); // Marine hero
		mm.units.push_back({37, 1280, 1024, 7}); // Enemy Zergling
		auto& tr = mm.trigger({0});
		tr.conditions.push_back({chk::kAlways});
		tr.actions.push_back({chk::kComment, 0, mm.str("fp: grant scan")});
		mm.write_into(sc);
		chk::write_scm(p, sc);

		Game g; g.open_mission(data, p);
		Mission mis(g, chk::Scenario::from_map(p));
		unit_t* h = mission_hero(g, mis);
		check(h != nullptr && h->unit_type->id == bwgame::UnitTypes::Terran_Marine,
		      "blank map tileset " + std::string(tileset_name(ts)) + " loads in OpenBW with Marine hero");
		check(g.fn().is_walkable(bwgame::xy{1024, 1024}),
		      "blank map tileset " + std::string(tileset_name(ts)) + " center tile is walkable");
		Renderer r(g.st(), g.fn(), assets, 160, 100);
		r.update_units();
		std::vector<uint32_t> fb(160 * 100);
		r.render(Camera{1024, 1120, 270, 0}, nullptr, fb.data());
		check(fb[50 * 160 + 80] != 0, "blank map tileset " + std::string(tileset_name(ts)) + " renders FP frame");
	}

	// 2. Round-trip an existing stock map + mission modifications (from_scenario -> write_into -> reload)
	{
		chk::Scenario base = chk::Scenario::from_map(base_map);
		chk::Scenario mod = demo_mission(base, 512, 512, 900, 512);
		std::string p1 = tmp_dir + "/rt_orig.scm", p2 = tmp_dir + "/rt_saved.scm";
		chk::write_scm(p1, mod);

		chk::Scenario loaded = chk::Scenario::from_map(p1);
		chk::MissionMap mm = chk::MissionMap::from_scenario(loaded);
		check(mm.name == "fp demo mission", "from_scenario reads SPRP name");
		check(mm.units.size() == 3, "from_scenario reads all 3 units");
		check(mm.locations.size() == 1 && mm.locations[0].name == "FP Hero", "from_scenario reads FP Hero location");
		check(mm.triggers.size() == 3, "from_scenario reads all 3 triggers");
		check(!mm.researched.empty() && mm.researched[0].first == 0 && mm.researched[0].second == 0, "from_scenario reads Stim Packs tech");

		// Modify terrain + add unit, save back
		auto mtxm = loaded.read_mtxm();
		check(mtxm.size() == (size_t)loaded.size_tiles().first * loaded.size_tiles().second, "read_mtxm matches DIM");
		uint16_t sample_tile = mtxm[0];
		mtxm[5 * loaded.size_tiles().first + 5] = sample_tile;
		loaded.set_mtxm(mtxm);
		mm.units.push_back({34, 540, 512, 0}); // add Medic
		mm.write_into(loaded);
		chk::write_scm(p2, loaded);

		chk::Scenario reloaded = chk::Scenario::from_map(p2);
		chk::MissionMap mm2 = chk::MissionMap::from_scenario(reloaded);
		check(mm2.units.size() == 4 && mm2.units[3].type == 34, "round-trip preserves added Medic unit");
		check(reloaded.read_mtxm()[5 * reloaded.size_tiles().first + 5] == sample_tile, "round-trip preserves edited MTXM tile");
		Game g; g.open_mission(data, p2);
		Mission mis(g, reloaded);
		check(mission_hero(g, mis) != nullptr, "round-tripped mission loads cleanly in OpenBW");
	}

	std::cout << (fails ? "FAILED\n" : "ALL PASSED\n");
	return fails ? 1 : 0;
}
