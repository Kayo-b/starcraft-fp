// fp_studio_cli: C++ engine bridge for StarCraft FP Studio.
// Reuses fp_chk.h, fp_assets.h, fp_game.h, fp_mission.h, fp_missions.h, fp_models.h so the Studio shares the exact
// MPQ/CHK serialization, OpenBW validation, and tileset decoding as the game.
//
// Subcommands:
//   unit-catalog --data DIR
//   tileset-info --data DIR --tileset N --out-dir DIR
//   new-map      --data DIR --tileset N --size WxH [--name STR] --out FILE.scm
//   inspect-map  --data DIR --map FILE
//   save-map     --data DIR --base FILE --spec JSON_FILE --out FILE.scm
//   probe-place  --data DIR --map FILE --type UNIT_ID --x X --y Y
#include "fp_aiscript.h"
#include "fp_assets.h"
#include "fp_chk.h"
#include "fp_game.h"
#include "fp_mission.h"
#include "fp_missions.h"
#include "fp_models.h"
#include "fp_render.h"
#include "fp_topdown.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace fp;

// ---- Minimal self-contained JSON + Base64 ----
namespace jsn {

static std::string esc(const std::string& s) {
	std::string o = "\"";
	for (unsigned char c : s) {
		if (c == '"') o += "\\\"";
		else if (c == '\\') o += "\\\\";
		else if (c == '\n') o += "\\n";
		else if (c == '\r') o += "\\r";
		else if (c == '\t') o += "\\t";
		else if (c < 0x20) { char buf[8]; std::snprintf(buf, sizeof buf, "\\u%04x", c); o += buf; }
		else o += (char)c;
	}
	return o + "\"";
}

struct Val {
	enum Kind { kNull, kBool, kNum, kStr, kArr, kObj } kind = kNull;
	bool b = false;
	double n = 0;
	std::string s;
	std::vector<Val> a;
	std::map<std::string, Val> o;
	bool has(const std::string& k) const { return kind == kObj && o.count(k) > 0; }
	const Val& at(const std::string& k) const { static const Val nil; if (kind != kObj) return nil; auto it = o.find(k); return it == o.end() ? nil : it->second; }
	int iv(int def = 0) const { return kind == kNum ? (int)std::llround(n) : (kind == kBool ? (b ? 1 : 0) : def); }
	std::string sv(const std::string& def = "") const { return kind == kStr ? s : def; }
	bool bv(bool def = false) const { return kind == kBool ? b : (kind == kNum ? n != 0 : def); }
};

struct Parser {
	const std::string& src;
	size_t i = 0;
	void ws() { while (i < src.size() && std::isspace((unsigned char)src[i])) ++i; }
	char peek() { ws(); return i < src.size() ? src[i] : 0; }
	Val parse() {
		char c = peek();
		if (c == '{') return obj();
		if (c == '[') return arr();
		if (c == '"') return str();
		if (c == 't' && src.compare(i, 4, "true") == 0) { i += 4; Val v; v.kind = Val::kBool; v.b = true; return v; }
		if (c == 'f' && src.compare(i, 5, "false") == 0) { i += 5; Val v; v.kind = Val::kBool; v.b = false; return v; }
		if (c == 'n' && src.compare(i, 4, "null") == 0) { i += 4; return Val{}; }
		return num();
	}
	Val str() {
		Val v; v.kind = Val::kStr; ++i;
		while (i < src.size() && src[i] != '"') {
			if (src[i] == '\\' && i + 1 < src.size()) {
				char e = src[++i];
				if (e == '"' || e == '\\' || e == '/') v.s += e;
				else if (e == 'n') v.s += '\n';
				else if (e == 'r') v.s += '\r';
				else if (e == 't') v.s += '\t';
				else if (e == 'u' && i + 4 < src.size()) {
					unsigned code = (unsigned)std::strtoul(src.substr(i + 1, 4).c_str(), nullptr, 16);
					if (code < 0x80) v.s += (char)code;
					else if (code < 0x800) { v.s += (char)(0xC0 | (code >> 6)); v.s += (char)(0x80 | (code & 0x3F)); }
					else { v.s += (char)(0xE0 | (code >> 12)); v.s += (char)(0x80 | ((code >> 6) & 0x3F)); v.s += (char)(0x80 | (code & 0x3F)); }
					i += 4;
				}
				++i;
			} else v.s += src[i++];
		}
		if (i < src.size()) ++i;
		return v;
	}
	Val num() {
		ws(); size_t st = i;
		if (i < src.size() && (src[i] == '-' || src[i] == '+')) ++i;
		while (i < src.size() && (std::isdigit((unsigned char)src[i]) || src[i] == '.' || src[i] == 'e' || src[i] == 'E' || src[i] == '+' || src[i] == '-')) ++i;
		Val v; v.kind = Val::kNum; v.n = std::strtod(src.substr(st, i - st).c_str(), nullptr); return v;
	}
	Val arr() {
		Val v; v.kind = Val::kArr; ++i;
		if (peek() == ']') { ++i; return v; }
		while (i < src.size()) {
			v.a.push_back(parse());
			if (peek() == ',') { ++i; continue; }
			if (peek() == ']') { ++i; break; }
			throw std::runtime_error("JSON array syntax error");
		}
		return v;
	}
	Val obj() {
		Val v; v.kind = Val::kObj; ++i;
		if (peek() == '}') { ++i; return v; }
		while (i < src.size()) {
			if (peek() != '"') throw std::runtime_error("JSON object key expected");
			std::string k = str().s;
			if (peek() != ':') throw std::runtime_error("JSON ':' expected");
			++i;
			v.o[k] = parse();
			if (peek() == ',') { ++i; continue; }
			if (peek() == '}') { ++i; break; }
			throw std::runtime_error("JSON object syntax error");
		}
		return v;
	}
};

static const char kB64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static std::string b64_enc(const uint8_t* d, size_t n) {
	std::string o; o.reserve((n + 2) / 3 * 4);
	for (size_t i = 0; i < n; i += 3) {
		uint32_t v = (uint32_t)d[i] << 16;
		if (i + 1 < n) v |= (uint32_t)d[i + 1] << 8;
		if (i + 2 < n) v |= (uint32_t)d[i + 2];
		o += kB64[(v >> 18) & 63]; o += kB64[(v >> 12) & 63];
		o += (i + 1 < n) ? kB64[(v >> 6) & 63] : '=';
		o += (i + 2 < n) ? kB64[v & 63] : '=';
	}
	return o;
}
static std::vector<uint8_t> b64_dec(const std::string& s) {
	int dec[256]; std::fill(std::begin(dec), std::end(dec), -1);
	for (int i = 0; i < 64; ++i) dec[(unsigned char)kB64[i]] = i;
	std::vector<uint8_t> out; uint32_t val = 0; int valb = -8;
	for (unsigned char c : s) {
		if (dec[c] == -1) { if (c == '=') break; continue; }
		val = (val << 6) + (uint32_t)dec[c]; valb += 6;
		if (valb >= 0) { out.push_back((uint8_t)((val >> valb) & 0xff)); valb -= 8; }
	}
	return out;
}

} // namespace jsn

// ---- Tileset helpers (cv5 / vf4 / dds.vr4) ----
struct TileInfo {
	uint16_t raw_tile = 0;   // MTXM u16 = (group << 4) | sub
	uint16_t group = 0;
	uint8_t sub = 0;
	uint16_t megatile = 0;
	uint16_t terrain_type = 0;
	uint8_t walkable_cnt = 0; // 0..16 minitiles
	uint8_t level = 0;        // 0 low, 1 mid, 2 high
	bool is_doodad = false;
	bool is_liquid = false;
	bool is_void = false;
	bool is_ramp = false;
	std::string category;
};

static std::vector<TileInfo> scan_tileset(Assets& assets, int ts) {
	ts &= 7;
	assets.set_tileset(ts);
	bwgame::a_vector<uint8_t> cv5, vf4;
	assets.files()(cv5, bwgame::format("TileSet/%s.cv5", tileset_name(ts)));
	assets.files()(vf4, bwgame::format("TileSet/%s.vf4", tileset_name(ts)));
	const HdTiles* hd = assets.tiles(ts);
	const SdTiles* sd = assets.sd();
	size_t ngroups = cv5.size() / 52;
	size_t nvf4 = vf4.size() / 32;
	std::vector<TileInfo> out;
	std::set<uint16_t> seen_mt;
	for (size_t g = 0; g < ngroups; ++g) {
		size_t go = g * 52;
		uint16_t ttype = cv5[go] | (cv5[go + 1] << 8);
		uint16_t flags = cv5[go + 2] | (cv5[go + 3] << 8);
		bool is_dood = (g >= 1024) || (ttype == 1);
		for (int sub = 0; sub < 16; ++sub) {
			uint16_t mt = cv5[go + 20 + sub * 2] | (cv5[go + 21 + sub * 2] << 8);
			if (mt == 0 && !(g == 0 && sub == 0)) continue;
			if (hd && mt >= hd->dds_off.size()) continue;
			if (mt >= nvf4) continue;
			if (!seen_mt.insert(mt).second) continue;
			TileInfo ti;
			ti.raw_tile = (uint16_t)((g << 4) | sub);
			ti.group = (uint16_t)g;
			ti.sub = (uint8_t)sub;
			ti.megatile = mt;
			ti.terrain_type = ttype;
			ti.is_doodad = is_dood;
			int walk = 0, hi = 0, mid = 0, lo = 0, anim_px = 0;
			for (int m = 0; m < 16; ++m) {
				uint16_t f = vf4[mt * 32 + m * 2] | (vf4[mt * 32 + m * 2 + 1] << 8);
				if (f & 1) ++walk;
				if (f & 4) ++hi;
				else if (f & 2) ++mid;
				else ++lo;
				if (f & 0x10) ti.is_ramp = true;
			}
			ti.walkable_cnt = (uint8_t)walk;
			ti.level = (hi >= mid && hi >= lo) ? 2 : (mid >= lo ? 1 : 0);
			if (sd && walk < 16) {
				for (int my = 0; my < 4; ++my) for (int mx = 0; mx < 4; ++mx) anim_px += sd->liquid_pixels(mt, mx, my);
			}
			if (ts == 1 && ttype == 2 && walk == 0) ti.is_void = true;
			else if (walk == 0 && (anim_px >= 32 || (ttype == 5 && (ts == 0 || ts == 4)))) ti.is_liquid = true;

			if (ti.is_void) ti.category = "void";
			else if (ti.is_liquid) ti.category = "liquid";
			else if (ti.is_doodad) ti.category = "doodad";
			else if (ti.is_ramp) ti.category = "ramp";
			else if (walk == 16) {
				ti.category = ti.level == 2 ? "ground_high" : (ti.level == 1 ? "ground_mid" : "ground_low");
			} else if (walk == 0 && (flags & 0x10 || ti.level > 0)) ti.category = "cliff";
			else ti.category = "cliff";
			out.push_back(ti);
		}
	}
	return out;
}

static uint16_t pick_flat_ground_tile(Assets& assets, int ts) {
	auto tiles = scan_tileset(assets, ts);
	// Prefer a clean 100% walkable level-0 ground tile (non-doodad, non-liquid, non-ramp)
	for (auto& t : tiles) if (t.category == "ground_low" && t.group >= 2 && t.group < 1024) return t.raw_tile;
	for (auto& t : tiles) if (t.category == "ground_mid" && t.group >= 2 && t.group < 1024) return t.raw_tile;
	for (auto& t : tiles) if (t.walkable_cnt == 16 && !t.is_doodad) return t.raw_tile;
	return 0x0020;
}

// ---- Validation helper ----
struct Validation {
	bool ok = false;
	std::string error;
	int hero_type = -1, hero_x = -1, hero_y = -1;
	std::vector<std::string> unsupported;
	std::vector<std::string> warnings;
};

static Validation validate_map(const std::string& data_dir, const std::string& map_path) {
	Validation v;
	try {
		Game g;
		g.open_mission(data_dir, map_path);
		chk::Scenario sc = chk::Scenario::from_map(map_path);
		Mission m(g, sc);
		AiScriptBin ai; ai.load_dir(data_dir);
		CampaignAi cai(g, ai, &m);
		v.unsupported = m.unsupported();
		unit_t* h = mission_hero(g, m, false);
		if (h) {
			v.hero_type = (int)h->unit_type->id;
			v.hero_x = h->sprite->position.x;
			v.hero_y = h->sprite->position.y;
		} else {
			v.warnings.push_back("No armed human ground unit (or unit inside location \"FP Hero\") found for --mission hero.");
		}
		v.ok = true;
	} catch (const std::exception& e) {
		v.ok = false;
		v.error = e.what();
	}
	return v;
}

static void emit_validation(std::ostream& os, const Validation& v) {
	os << "{\"ok\":" << (v.ok ? "true" : "false")
	   << ",\"error\":" << jsn::esc(v.error)
	   << ",\"hero\":{\"type\":" << v.hero_type << ",\"x\":" << v.hero_x << ",\"y\":" << v.hero_y << "}"
	   << ",\"unsupported\":[";
	for (size_t i = 0; i < v.unsupported.size(); ++i) os << (i ? "," : "") << jsn::esc(v.unsupported[i]);
	os << "],\"warnings\":[";
	for (size_t i = 0; i < v.warnings.size(); ++i) os << (i ? "," : "") << jsn::esc(v.warnings[i]);
	os << "]}";
}

// ---- Subcommands ----
static int cmd_unit_catalog(const std::string& data_dir) {
	Assets assets(data_dir);
	chk::Scenario sc = chk::Scenario::make_blank(4, 64, 64, pick_flat_ground_tile(assets, 4));
	chk::MissionMap mm; mm.players[0] = {chk::kHuman, chk::kTerran, 0}; mm.write_into(sc);
	auto raw = sc.bytes();
	Game g; g.open_mission(data_dir, "catalog", 1, &raw);
	auto& fn = g.fn();
	const auto& names = assets.names();
	std::cout << "[";
	for (int i = 0; i < 228; ++i) {
		const bwgame::unit_type_t* ut = fn.get_unit_type((bwgame::UnitTypes)i);
		int img = ut && ut->flingy && ut->flingy->sprite && ut->flingy->sprite->image ? (int)ut->flingy->sprite->image->id : -1;
		int file_img = img >= 0 ? assets.anim_of(img) : -1;
		int sub_id = ut && ut->turret_unit_type ? (int)ut->turret_unit_type->id : -1;
		int race = -1;
		if (ut) {
			auto rc = fn.unit_race(ut);
			if (rc == bwgame::race_t::zerg) race = 0;
			else if (rc == bwgame::race_t::terran) race = 1;
			else if (rc == bwgame::race_t::protoss) race = 2;
		}
		bool is_bld = ut && (ut->flags & bwgame::unit_type_t::flag_building) != 0;
		bool is_fly = ut && (ut->flags & bwgame::unit_type_t::flag_flyer) != 0;
		bool is_hero = ut && (ut->flags & bwgame::unit_type_t::flag_hero) != 0;
		int pw = ut ? ut->placement_size.x / 32 : 1;
		int ph = ut ? ut->placement_size.y / 32 : 1;
		int sx = ut ? (ut->dimensions.from.x + ut->dimensions.to.x) : 32;
		int sy = ut ? (ut->dimensions.from.y + ut->dimensions.to.y) : 32;
		bool has_3d_bld = model_file((bwgame::UnitTypes)i) != nullptr;
		bool has_3d_unit = unit_model_file((bwgame::UnitTypes)i) != nullptr;
		if (i) std::cout << ",";
		std::cout << "{\"id\":" << i
		          << ",\"name\":" << jsn::esc(names.unit(i))
		          << ",\"race\":" << race
		          << ",\"is_building\":" << (is_bld ? "true" : "false")
		          << ",\"is_flyer\":" << (is_fly ? "true" : "false")
		          << ",\"is_hero\":" << (is_hero ? "true" : "false")
		          << ",\"placement_w\":" << pw << ",\"placement_h\":" << ph
		          << ",\"size_w\":" << sx << ",\"size_h\":" << sy
		          << ",\"sprite\":" << jsn::esc(file_img >= 0 ? bwgame::format("main_%03d.anim", file_img) : "")
		          << ",\"image_id\":" << file_img
		          << ",\"subunit_id\":" << sub_id
		          << ",\"has_3d_building\":" << (has_3d_bld ? "true" : "false")
		          << ",\"has_3d_unit\":" << (has_3d_unit ? "true" : "false")
		          << "}";
	}
	std::cout << "]\n";
	return 0;
}

static int cmd_tileset_info(const std::string& data_dir, int ts, const std::string& out_dir) {
	ts &= 7;
	std::filesystem::create_directories(out_dir);
	Assets assets(data_dir);
	auto tiles = scan_tileset(assets, ts);
	const HdTiles* hd = assets.tiles(ts);
	// Write 32x32 thumbnail atlas as PPM (32 cols)
	const int CELL = 32, COLS = 32;
	int rows = (int)((tiles.size() + COLS - 1) / COLS);
	int W = COLS * CELL, H = std::max(1, rows) * CELL;
	std::vector<uint8_t> rgb((size_t)W * H * 3, 20);
	if (hd) {
		for (size_t i = 0; i < tiles.size(); ++i) {
			int r = (int)(i / COLS), c = (int)(i % COLS);
			for (int y = 0; y < CELL; ++y) for (int x = 0; x < CELL; ++x) {
				uint8_t px[3]; hd->sample(tiles[i].megatile, x * 4 + 2, y * 4 + 2, px);
				size_t o = ((size_t)(r * CELL + y) * W + (c * CELL + x)) * 3;
				rgb[o] = px[0]; rgb[o + 1] = px[1]; rgb[o + 2] = px[2];
			}
		}
	}
	std::string ppm_path = out_dir + "/tileset_" + std::to_string(ts) + ".ppm";
	FILE* f = std::fopen(ppm_path.c_str(), "wb");
	if (!f) throw std::runtime_error("cannot write " + ppm_path);
	std::fprintf(f, "P6\n%d %d\n255\n", W, H);
	std::fwrite(rgb.data(), 1, rgb.size(), f);
	std::fclose(f);

	std::string json_path = out_dir + "/tileset_" + std::to_string(ts) + ".json";
	std::ofstream jf(json_path);
	jf << "{\"tileset\":" << ts << ",\"name\":" << jsn::esc(tileset_name(ts))
	   << ",\"cell\":32,\"cols\":32,\"atlas_w\":" << W << ",\"atlas_h\":" << H
	   << ",\"default_ground\":" << pick_flat_ground_tile(assets, ts)
	   << ",\"tiles\":[";
	for (size_t i = 0; i < tiles.size(); ++i) {
		auto& t = tiles[i];
		if (i) jf << ",";
		jf << "{\"idx\":" << i << ",\"raw\":" << t.raw_tile << ",\"group\":" << t.group << ",\"sub\":" << (int)t.sub
		   << ",\"mt\":" << t.megatile << ",\"cat\":" << jsn::esc(t.category)
		   << ",\"walk\":" << (int)t.walkable_cnt << ",\"level\":" << (int)t.level << "}";
	}
	jf << "]}\n";
	std::cout << "{\"ok\":true,\"json\":" << jsn::esc(json_path) << ",\"ppm\":" << jsn::esc(ppm_path) << ",\"count\":" << tiles.size() << "}\n";
	return 0;
}

static int cmd_new_map(const std::string& data_dir, int ts, int tw, int th, const std::string& name, const std::string& out_path) {
	if (tw < 64 || th < 64 || tw > 256 || th > 256) throw std::runtime_error("map size must be 64..256 tiles");
	Assets assets(data_dir);
	uint16_t fill = pick_flat_ground_tile(assets, ts);
	chk::Scenario sc = chk::Scenario::make_blank(ts, tw, th, fill);
	chk::MissionMap m;
	m.name = name.empty() ? "New FP Scenario" : name;
	m.description = "Created with StarCraft FP Studio.";
	m.players[0] = {chk::kHuman, chk::kTerran, 0};
	m.players[7] = {chk::kComputer, chk::kZerg, 1};
	int cx = (tw * 32) / 2, cy = (th * 32) / 2;
	m.loc("FP Hero", cx - 48, cy - 48, cx + 48, cy + 48);
	m.units.push_back({0, cx, cy, 0}); // Marine hero so it's immediately playable in --mission
	m.units.push_back({214, cx, cy, 0}); // Start Location P1
	m.units.push_back({214, std::min(tw * 32 - 128, cx + 512), std::max(128, cy - 320), 7}); // Start Location P8
	m.write_into(sc);
	std::filesystem::create_directories(std::filesystem::path(out_path).parent_path());
	chk::write_scm(out_path, sc);
	Validation val = validate_map(data_dir, out_path);
	std::cout << "{\"ok\":" << (val.ok ? "true" : "false") << ",\"path\":" << jsn::esc(out_path)
	          << ",\"fill_tile\":" << fill << ",\"validation\":";
	emit_validation(std::cout, val);
	std::cout << "}\n";
	return val.ok ? 0 : 1;
}

static int cmd_inspect_map(const std::string& data_dir, const std::string& map_path) {
	chk::Scenario sc = chk::Scenario::from_map(map_path);
	auto [tw, th] = sc.size_tiles();
	int ts = sc.tileset();
	chk::MissionMap m = chk::MissionMap::from_scenario(sc);
	auto mtxm = sc.read_mtxm();
	std::vector<uint8_t> mtxm_bytes(mtxm.size() * 2);
	for (size_t i = 0; i < mtxm.size(); ++i) { mtxm_bytes[i * 2] = (uint8_t)(mtxm[i] & 0xff); mtxm_bytes[i * 2 + 1] = (uint8_t)(mtxm[i] >> 8); }
	auto get_str = [&](int id) -> std::string { return id >= 1 && id <= (int)m.strings.size() ? m.strings[(size_t)id - 1] : std::string(); };
	Validation val = validate_map(data_dir, map_path);

	std::cout << "{\"meta\":{\"width_tiles\":" << tw << ",\"height_tiles\":" << th
	          << ",\"tileset\":" << ts << ",\"tileset_name\":" << jsn::esc(tileset_name(ts))
	          << ",\"name\":" << jsn::esc(m.name) << ",\"description\":" << jsn::esc(m.description) << "}";
	std::cout << ",\"players\":[";
	for (int i = 0; i < 12; ++i) {
		if (i) std::cout << ",";
		std::cout << "{\"slot\":" << i << ",\"controller\":" << m.players[i].controller
		          << ",\"race\":" << m.players[i].race << ",\"force\":" << m.players[i].force << "}";
	}
	std::cout << "],\"forces\":[";
	for (int f = 0; f < 4; ++f) {
		if (f) std::cout << ",";
		std::cout << "{\"id\":" << f << ",\"name\":" << jsn::esc(m.forces[f].name) << ",\"flags\":" << m.forces[f].flags << "}";
	}
	std::cout << "],\"locations\":[";
	for (size_t i = 0; i < m.locations.size(); ++i) {
		auto& l = m.locations[i];
		if (i) std::cout << ",";
		std::cout << "{\"id\":" << (i + 1) << ",\"name\":" << jsn::esc(l.name)
		          << ",\"x0\":" << l.x0 << ",\"y0\":" << l.y0 << ",\"x1\":" << l.x1 << ",\"y1\":" << l.y1
		          << ",\"elevation\":" << l.elevation << "}";
	}
	std::cout << "],\"units\":[";
	for (size_t i = 0; i < m.units.size(); ++i) {
		auto& u = m.units[i];
		if (i) std::cout << ",";
		std::cout << "{\"type\":" << u.type << ",\"x\":" << u.x << ",\"y\":" << u.y << ",\"owner\":" << u.owner
		          << ",\"hp\":" << u.hp << ",\"shields\":" << u.shields << ",\"energy\":" << u.energy
		          << ",\"resources\":" << u.resources << ",\"flags\":" << u.flags << "}";
	}
	std::cout << "],\"triggers\":[";
	for (size_t t = 0; t < m.triggers.size(); ++t) {
		auto& T = m.triggers[t];
		if (t) std::cout << ",";
		std::cout << "{\"players\":[";
		bool firstp = true;
		for (int p = 0; p < 28; ++p) if (T.players[p]) { std::cout << (firstp ? "" : ",") << p; firstp = false; }
		std::cout << "],\"conditions\":[";
		for (size_t c = 0; c < T.conditions.size(); ++c) {
			auto& C = T.conditions[c];
			if (c) std::cout << ",";
			std::cout << "{\"type\":" << C.type << ",\"location\":" << C.location << ",\"group\":" << C.group
			          << ",\"count\":" << C.count << ",\"unit\":" << C.unit << ",\"cmp\":" << C.cmp
			          << ",\"extra\":" << C.extra << ",\"flags\":" << C.flags << "}";
		}
		std::cout << "],\"actions\":[";
		for (size_t a = 0; a < T.actions.size(); ++a) {
			auto& A = T.actions[a];
			if (a) std::cout << ",";
			std::cout << "{\"type\":" << A.type << ",\"location\":" << A.location
			          << ",\"text\":" << jsn::esc(get_str(A.string))
			          << ",\"wav\":" << A.wav << ",\"time\":" << A.time
			          << ",\"group\":" << A.group << ",\"group2\":" << A.group2
			          << ",\"extra\":" << A.extra << ",\"num\":" << A.num << ",\"flags\":" << A.flags << "}";
		}
		std::cout << "]}";
	}
	std::cout << "],\"researched\":[";
	for (size_t i = 0; i < m.researched.size(); ++i) {
		if (i) std::cout << ",";
		std::cout << "[" << m.researched[i].first << "," << m.researched[i].second << "]";
	}
	std::cout << "],\"mtxm_b64\":" << jsn::esc(jsn::b64_enc(mtxm_bytes.data(), mtxm_bytes.size()));
	std::cout << ",\"validation\":";
	emit_validation(std::cout, val);
	std::cout << "}\n";
	return 0;
}

static int cmd_save_map(const std::string& data_dir, const std::string& base_path, const std::string& spec_path, const std::string& out_path) {
	std::ifstream sf(spec_path);
	if (!sf) throw std::runtime_error("cannot read spec " + spec_path);
	std::string raw((std::istreambuf_iterator<char>(sf)), {});
	jsn::Val root = jsn::Parser{raw}.parse();

	chk::Scenario sc = chk::Scenario::from_map(base_path);
	if (root.has("mtxm_b64")) {
		auto bytes = jsn::b64_dec(root.at("mtxm_b64").sv());
		auto [tw, th] = sc.size_tiles();
		if (bytes.size() == (size_t)tw * th * 2) {
			std::vector<uint16_t> tiles((size_t)tw * th);
			for (size_t i = 0; i < tiles.size(); ++i) tiles[i] = (uint16_t)(bytes[i * 2] | (bytes[i * 2 + 1] << 8));
			sc.set_mtxm(tiles);
		}
	}
	chk::MissionMap m;
	const auto& meta = root.at("meta");
	m.name = meta.at("name").sv("fp mission");
	m.description = meta.at("description").sv("");
	if (root.has("players")) {
		for (const auto& pv : root.at("players").a) {
			int s = pv.at("slot").iv(-1);
			if (s >= 0 && s < 12) {
				m.players[s].controller = pv.at("controller").iv(chk::kInactive);
				m.players[s].race = pv.at("race").iv(chk::kRaceInactive);
				m.players[s].force = pv.at("force").iv(0);
			}
		}
	}
	if (root.has("forces")) {
		for (const auto& fv : root.at("forces").a) {
			int f = fv.at("id").iv(-1);
			if (f >= 0 && f < 4) { m.forces[f].name = fv.at("name").sv("Force " + std::to_string(f + 1)); m.forces[f].flags = fv.at("flags").iv(0); }
		}
	}
	if (root.has("locations")) {
		for (const auto& lv : root.at("locations").a) {
			m.locations.push_back({lv.at("name").sv("Location"), lv.at("x0").iv(), lv.at("y0").iv(), lv.at("x1").iv(), lv.at("y1").iv(), lv.at("elevation").iv(0)});
		}
	}
	if (root.has("units")) {
		for (const auto& uv : root.at("units").a) {
			chk::MissionMap::Unit u{};
			u.type = uv.at("type").iv(); u.x = uv.at("x").iv(); u.y = uv.at("y").iv(); u.owner = uv.at("owner").iv();
			u.hp = uv.at("hp").iv(100); u.shields = uv.at("shields").iv(100); u.energy = uv.at("energy").iv(100);
			u.resources = uv.at("resources").iv(0); u.flags = uv.at("flags").iv(0);
			m.units.push_back(u);
		}
	}
	if (root.has("triggers")) {
		for (const auto& tv : root.at("triggers").a) {
			chk::MissionMap::Trigger T;
			for (const auto& pv : tv.at("players").a) { int p = pv.iv(-1); if (p >= 0 && p < 28) T.players[p] = true; }
			for (const auto& cv : tv.at("conditions").a) {
				T.conditions.push_back({cv.at("type").iv(), cv.at("location").iv(), cv.at("group").iv(), cv.at("count").iv(),
					cv.at("unit").iv(), cv.at("cmp").iv(), cv.at("extra").iv(), cv.at("flags").iv()});
			}
			for (const auto& av : tv.at("actions").a) {
				std::string txt = av.at("text").sv("");
				int sid = txt.empty() ? 0 : m.str(txt);
				T.actions.push_back({av.at("type").iv(), av.at("location").iv(), sid, av.at("wav").iv(), av.at("time").iv(),
					av.at("group").iv(), av.at("group2").iv(), av.at("extra").iv(), av.at("num").iv(), av.at("flags").iv()});
			}
			m.triggers.push_back(std::move(T));
		}
	}
	if (root.has("researched")) {
		// Reset player-specific researched flags cleanly first so unchecked techs stay unresearched
		for (auto [tname, n] : {std::pair<const char*, int>{"PTEC", 24}, {"PTEx", 44}}) {
			if (auto* t = sc.find(tname); t && t->size() >= (size_t)(12 * n * 3 + 2 * n)) {
				std::fill(t->begin() + 12 * n, t->begin() + 24 * n, 0);
				std::fill(t->begin() + 25 * n, t->begin() + 26 * n, 0);
				std::fill(t->begin() + 26 * n, t->begin() + 38 * n, 1);
			}
		}
		for (const auto& rv : root.at("researched").a) {
			if (rv.a.size() >= 2) m.researched.push_back({rv.a[0].iv(), rv.a[1].iv()});
		}
	}

	m.write_into(sc);
	std::filesystem::create_directories(std::filesystem::path(out_path).parent_path());
	chk::write_scm(out_path, sc);
	Validation val = validate_map(data_dir, out_path);
	std::cout << "{\"ok\":" << (val.ok ? "true" : "false") << ",\"path\":" << jsn::esc(out_path) << ",\"validation\":";
	emit_validation(std::cout, val);
	std::cout << "}\n";
	return 0;
}

static int cmd_probe_place(const std::string& data_dir, const std::string& map_path, int type, int x, int y) {
	MapProbe p(data_dir, map_path);
	const bwgame::unit_type_t* ut = p.g.fn().get_unit_type((bwgame::UnitTypes)type);
	bool is_bld = ut && (ut->flags & bwgame::unit_type_t::flag_building) != 0;
	bool is_fly = ut && (ut->flags & bwgame::unit_type_t::flag_flyer) != 0;
	bool ok = true;
	int rx = x, ry = y;
	if (is_bld) ok = p.place(type, rx, ry);
	else if (!is_fly) ok = p.snap(rx, ry, 16, bwgame::xy{-1, -1});
	std::cout << "{\"ok\":" << (ok ? "true" : "false") << ",\"x\":" << rx << ",\"y\":" << ry
	          << ",\"height\":" << p.height(rx, ry) << ",\"is_building\":" << (is_bld ? "true" : "false") << "}\n";
	return 0;
}

static void write_ppm_rgb(const std::string& path, const std::vector<uint32_t>& px, int w, int h) {
	FILE* f = std::fopen(path.c_str(), "wb");
	if (!f) throw std::runtime_error("cannot open output: " + path);
	std::fprintf(f, "P6\n%d %d\n255\n", w, h);
	std::vector<uint8_t> row((size_t)w * 3);
	for (int y = 0; y < h; ++y) {
		for (int x = 0; x < w; ++x) {
			uint32_t p = px[(size_t)y * w + x];
			row[(size_t)x * 3 + 0] = (uint8_t)(p >> 16);
			row[(size_t)x * 3 + 1] = (uint8_t)(p >> 8);
			row[(size_t)x * 3 + 2] = (uint8_t)p;
		}
		std::fwrite(row.data(), 1, row.size(), f);
	}
	std::fclose(f);
}

struct RenderArgs {
	std::string data, map, out, topdown, heightmap, models, eyelevel;
	double cam_x = -1, cam_y = -1, heading = 270, pitch = 0, eye = 16;
	int w = 480, h = 300;
	bool model_units = false;
};

static int cmd_render_map(const RenderArgs& a) {
	Game g;
	bool loaded = false;
	try { g.open_mission(a.data, a.map, 1); loaded = true; } catch (...) {}
	if (!loaded) { g.open(a.data, a.map, bwgame::race_t::terran, bwgame::race_t::terran, 1, true); }

	Assets assets(a.data);
	if (!a.eyelevel.empty()) assets.set_eyelevel_dir(a.eyelevel);
	RenderParams rp;
	rp.eye_h = a.eye;
	int rw = a.out.empty() ? 64 : a.w;
	int rh = a.out.empty() ? 40 : a.h;
	Renderer r(g.st(), g.fn(), assets, rw, rh, rp);
	std::unique_ptr<ModelLibrary> models;
	if (!a.models.empty()) {
		models = std::make_unique<ModelLibrary>(a.models);
		if (models->ok()) {
			r.set_models(models.get());
			r.set_model_mode(a.model_units ? Renderer::kModelsUnits : Renderer::kModelsBuildings);
		}
	}
	r.update_units();

	if (!a.out.empty()) {
		Camera cam;
		cam.x = a.cam_x >= 0 ? a.cam_x : r.map_w() / 2.0;
		cam.y = a.cam_y >= 0 ? a.cam_y : r.map_h() / 2.0;
		cam.heading = a.heading;
		cam.pitch = a.pitch;
		std::vector<uint32_t> fb((size_t)rw * rh);
		r.render(cam, nullptr, fb.data());
		write_ppm_rgb(a.out, fb, rw, rh);
	}
	if (!a.heightmap.empty()) {
		const Terrain& t = r.terrain();
		std::vector<uint32_t> hm((size_t)t.w * t.h);
		for (int y = 0; y < t.h; ++y) for (int x = 0; x < t.w; ++x) {
			const Terrain::Cell& c = t.at(x, y);
			double v = std::max(0.0, std::min(1.0, c.h / (3 * t.level_h)));
			int R = 0, G = 0, B = 0;
			switch (c.kind) {
				case Terrain::floor: G = (int)(70 + 170 * v); R = (c.flags & Terrain::ramp) ? 200 : 30; B = 30; break;
				case Terrain::cliff: R = (int)(120 + 130 * v); G = 60; B = 30; break;
				case Terrain::obstacle: R = G = B = (int)(70 + 150 * v); if (c.flags & Terrain::doodad) B = 255; break;
				case Terrain::water: R = 30; G = 60; B = 200; break;
				case Terrain::space: break;
				default: R = 255; B = 255;
			}
			hm[(size_t)y * t.w + x] = 0xFF000000u | (R << 16) | (G << 8) | B;
		}
		write_ppm_rgb(a.heightmap, hm, t.w, t.h);
	}
	int td_w = 0, td_h = 0;
	if (!a.topdown.empty()) {
		int mw = r.map_w(), mh = r.map_h();
		double z = std::max(mw, mh) <= 4096 ? 0.5 : 0.25;
		td_w = std::max(32, (int)std::lround(mw * z));
		td_h = std::max(32, (int)std::lround(mh * z));
		TopDown td(g.st(), g.fn(), assets, td_w, td_h);
		TopView tv{mw / 2.0, mh / 2.0, z};
		td.clamp(tv);
		std::vector<uint32_t> px((size_t)td.width() * td.height());
		td.render(r, tv, px.data());
		write_ppm_rgb(a.topdown, px, td.width(), td.height());
	}
	std::cout << "{\"ok\":true,\"map_w\":" << r.map_w() << ",\"map_h\":" << r.map_h()
	          << ",\"td_w\":" << td_w << ",\"td_h\":" << td_h << "}\n";
	return 0;
}

int main(int argc, char** argv) {
	if (argc < 2) {
		std::cerr << "usage: fp_studio_cli <unit-catalog|tileset-info|new-map|inspect-map|save-map|probe-place|render-map> [options]\n";
		return 2;
	}
	std::string cmd = argv[1], data, map, base, spec, out, out_dir, name;
	RenderArgs ra;
	int ts = 4, tw = 64, th = 64, type = 0, x = 0, y = 0;
	for (int i = 2; i < argc; ++i) {
		std::string k = argv[i];
		auto next = [&]() -> std::string { if (i + 1 >= argc) throw std::runtime_error("missing value for " + k); return argv[++i]; };
		if (k == "--data") { data = next(); ra.data = data; }
		else if (k == "--map") { map = next(); ra.map = map; }
		else if (k == "--base") base = next();
		else if (k == "--spec") spec = next();
		else if (k == "--out") { out = next(); ra.out = out; }
		else if (k == "--out-dir") out_dir = next();
		else if (k == "--tileset") ts = std::atoi(next().c_str());
		else if (k == "--size") { std::string s = next(); std::sscanf(s.c_str(), "%dx%d", &tw, &th); ra.w = tw; ra.h = th; }
		else if (k == "--name") name = next();
		else if (k == "--type") type = std::atoi(next().c_str());
		else if (k == "--x") x = std::atoi(next().c_str());
		else if (k == "--y") y = std::atoi(next().c_str());
		else if (k == "--topdown") ra.topdown = next();
		else if (k == "--heightmap") ra.heightmap = next();
		else if (k == "--models") ra.models = next();
		else if (k == "--model-units") ra.model_units = true;
		else if (k == "--eyelevel") ra.eyelevel = next();
		else if (k == "--cam") std::sscanf(next().c_str(), "%lf,%lf", &ra.cam_x, &ra.cam_y);
		else if (k == "--heading") ra.heading = std::atof(next().c_str());
		else if (k == "--pitch") ra.pitch = std::atof(next().c_str());
		else if (k == "--eye") ra.eye = std::atof(next().c_str());
	}
	try {
		if (cmd == "unit-catalog") return cmd_unit_catalog(data);
		if (cmd == "tileset-info") return cmd_tileset_info(data, ts, out_dir);
		if (cmd == "new-map") return cmd_new_map(data, ts, tw, th, name, out);
		if (cmd == "inspect-map") return cmd_inspect_map(data, map);
		if (cmd == "save-map") return cmd_save_map(data, base, spec, out);
		if (cmd == "probe-place") return cmd_probe_place(data, map, type, x, y);
		if (cmd == "render-map") return cmd_render_map(ra);
		std::cerr << "unknown command: " << cmd << "\n";
		return 2;
	} catch (const std::exception& e) {
		std::cout << "{\"ok\":false,\"error\":" << jsn::esc(e.what()) << "}\n";
		return 1;
	}
}
