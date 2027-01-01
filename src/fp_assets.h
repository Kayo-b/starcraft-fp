// Asset readers for Remastered HD data extracted from the user's own CASC install. See README for the verified layouts.
#pragma once
#include "bwgame.h"
#include "dir_loader.h"
#include "fp_icons.h"
#include <cstring>
#include <cctype>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace fp {
using bwgame::a_vector;

// DXT1 (BC1) texel at (x,y) of a width-w texture whose block data starts at `blocks`.
static inline void dxt1_texel(const uint8_t* blocks, int w, int x, int y, uint8_t out[3]) {
	const uint8_t* blk = blocks + ((size_t)(y / 4) * (w / 4) + (x / 4)) * 8;
	uint16_t c0 = blk[0] | (blk[1] << 8), c1 = blk[2] | (blk[3] << 8);
	uint32_t bits = blk[4] | (blk[5] << 8) | (blk[6] << 16) | ((uint32_t)blk[7] << 24);
	auto rgb = [](uint16_t c, int& r, int& g, int& b) { r = ((c >> 11) & 31) * 255 / 31; g = ((c >> 5) & 63) * 255 / 63; b = (c & 31) * 255 / 31; };
	int r0, g0, b0, r1, g1, b1; rgb(c0, r0, g0, b0); rgb(c1, r1, g1, b1);
	int idx = (bits >> (2 * ((y & 3) * 4 + (x & 3)))) & 3, r, g, b;
	if (c0 > c1) {
		if (idx == 0) { r = r0; g = g0; b = b0; } else if (idx == 1) { r = r1; g = g1; b = b1; }
		else if (idx == 2) { r = (2 * r0 + r1) / 3; g = (2 * g0 + g1) / 3; b = (2 * b0 + b1) / 3; }
		else { r = (r0 + 2 * r1) / 3; g = (g0 + 2 * g1) / 3; b = (b0 + 2 * b1) / 3; }
	} else {
		if (idx == 0) { r = r0; g = g0; b = b0; } else if (idx == 1) { r = r1; g = g1; b = b1; }
		else if (idx == 2) { r = (r0 + r1) / 2; g = (g0 + g1) / 2; b = (b0 + b1) / 2; }
		else { r = g = b = 0; }
	}
	out[0] = r; out[1] = g; out[2] = b;
}

// ---- HD terrain tiles: <tileset>.dds.vr4 = container of one 128x128 DXT1 DDS per megatile ----
// Layout verified on real files: u16 frame count at offset 4; frames from offset 8, each
// [u16 ?, u16 ?, u16 w, u16 h, u32 size, DDS(size bytes)]; DDS = 128-byte header + DXT1 blocks.
struct HdTiles {
	std::vector<uint8_t> raw;
	std::vector<size_t> dds_off; // offset of each DDS (header start)
	bool ok = false;
	bool load(const std::vector<uint8_t>& data) {
		raw = data;
		if (raw.size() < 8) return false;
		unsigned n = raw[4] | (raw[5] << 8);
		size_t pos = 8;
		for (unsigned i = 0; i < n; ++i) {
			if (pos + 12 > raw.size()) return false;
			unsigned w = raw[pos + 4] | (raw[pos + 5] << 8), h = raw[pos + 6] | (raw[pos + 7] << 8);
			uint32_t size = raw[pos + 8] | (raw[pos + 9] << 8) | (raw[pos + 10] << 16) | ((uint32_t)raw[pos + 11] << 24);
			if (w != 128 || h != 128 || size != 8320 || pos + 12 + size > raw.size()) return false;
			dds_off.push_back(pos + 12);
			pos += 12 + size;
		}
		ok = pos == raw.size();
		return ok;
	}
	static void rgb565(uint16_t c, int& r, int& g, int& b) {
		r = ((c >> 11) & 31) * 255 / 31; g = ((c >> 5) & 63) * 255 / 63; b = (c & 31) * 255 / 31;
	}
	// texel (x,y) in [0,128) of megatile `mt`
	void sample(size_t mt, int x, int y, uint8_t out[3]) const {
		if (mt >= dds_off.size()) { out[0] = out[1] = out[2] = 255; return; }
		dxt1_texel(&raw[dds_off[mt] + 128], 128, x & 127, y & 127, out);
	}
};

// ---- HD sprites: anim/main_NNN.anim (NNN = image id). Layout verified on real files (see README). ----
// Header: "ANIM", u16 version@4, u16 layers@8, u16 entries@10, 10 x 32-byte layer names @12.
// HD files have one sprite record at 0x14c: u16 frames@0, u16 w@4, u16 h@6, u32 frame_table@8, then per layer
// {u32 dds_offset, u32 dds_size, u16 tex_w, u16 tex_h}. Frame record (16 B): u16 x, u16 y, i16 xoff, i16 yoff, u16 w, u16 h.
// Layer 0 ("diffuse") is DXT5 (128-byte DDS header + blocks).
struct AnimSprite {
	struct Frame { int x, y, xoff, yoff, w, h, bottom; };
	std::vector<uint8_t> raw; std::vector<Frame> frames;
	size_t diffuse = 0, teamcolor_off = 0; int tex_w = 0, tex_h = 0, box_w = 0, box_h = 0; bool ok = false;
	int tilt10 = 0; // eye-level files (tools/sprite3d/eyelevel_anim.py): the original art's camera tilt, 0.1 deg (u16 @ record+2)
	int ground = 0; // where the art meets the floor (box rows): the median frame bottom, so a few outlier frames
	                // (attacks, deaths) dipping lower do not lift every other frame off the floor
	static unsigned u16(const std::vector<uint8_t>& b, size_t o) { return b[o] | (b[o + 1] << 8); }
	static uint32_t u32(const std::vector<uint8_t>& b, size_t o) { return b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | ((uint32_t)b[o + 3] << 24); }
	bool load(std::vector<uint8_t> data) {
		raw = std::move(data);
		const size_t H = 0x14c;
		if (raw.size() < H + 12 + 12 || memcmp(raw.data(), "ANIM", 4) != 0) return false;
		unsigned layers = u16(raw, 8), entries = u16(raw, 10);
		if (entries != 1 || layers < 1 || layers > 10) return false;
		unsigned nf = u16(raw, H); tilt10 = u16(raw, H + 2); box_w = u16(raw, H + 4); box_h = u16(raw, H + 6); uint32_t ft = u32(raw, H + 8);
		if (nf == 0 || (size_t)ft + (size_t)nf * 16 > raw.size()) return false;
		size_t dds = u32(raw, H + 12), dsz = u32(raw, H + 16);
		tex_w = u16(raw, H + 20); tex_h = u16(raw, H + 22);
		if (dds + dsz > raw.size() || dsz != 128 + (size_t)tex_w * tex_h || memcmp(&raw[dds], "DDS ", 4) != 0 || memcmp(&raw[dds + 84], "DXT5", 4) != 0) return false;
		diffuse = dds + 128;
		// Optional "teamcolor" layer: a DXT1 mask over the same atlas; its red channel says how much player colour to apply.
		for (unsigned L = 1; L < layers; ++L) {
			if (strncmp((const char*)&raw[12 + L * 32], "teamcolor", 9) != 0) continue;
			size_t o = H + 12 + (size_t)L * 12; if (o + 12 > raw.size()) break;
			size_t toff = u32(raw, o), tsz = u32(raw, o + 4);
			if (u16(raw, o + 8) == (unsigned)tex_w && u16(raw, o + 10) == (unsigned)tex_h && toff + tsz <= raw.size() && tsz == 128 + (size_t)tex_w * tex_h / 2 && memcmp(&raw[toff], "DDS ", 4) == 0 && memcmp(&raw[toff + 84], "DXT1", 4) == 0)
				teamcolor_off = toff + 128;
		}
		for (unsigned i = 0; i < nf; ++i) { size_t o = ft + i * 16;
			int fx = (int)u16(raw, o), fy = (int)u16(raw, o + 2), xo = (int16_t)u16(raw, o + 4), yo = (int16_t)u16(raw, o + 6), fw = (int)u16(raw, o + 8), fh = (int)u16(raw, o + 10);
			int bot = yo + fh;
			if (fw > 0 && fh > 0) {
				for (int ry = fh - 1; ry >= 0; --ry) {
					bool hit = false;
					for (int rx = 0; rx < fw; ++rx) { if (alpha_at(fx + rx, fy + ry) >= 128) { hit = true; break; } }
					if (hit) { bot = yo + ry + 1; break; }
				}
			}
			frames.push_back({fx, fy, xo, yo, fw, fh, bot});
		}
		std::vector<int> bottoms; for (auto& f : frames) if (f.w > 0 && f.h > 0) bottoms.push_back(f.bottom);
		if (!bottoms.empty()) { std::nth_element(bottoms.begin(), bottoms.begin() + bottoms.size() / 2, bottoms.end()); ground = bottoms[bottoms.size() / 2]; }
		else ground = box_h;
		return ok = true;
	}
	bool has_teamcolor() const { return teamcolor_off != 0; }
	// Alpha channel of texel (x,y) in the diffuse DXT5 atlas (0..255).
	int alpha_at(int x, int y) const {
		if (x < 0 || y < 0 || x >= tex_w || y >= tex_h) return 0;
		const uint8_t* blk = &raw[diffuse + ((size_t)(y / 4) * (tex_w / 4) + (x / 4)) * 16];
		int a0 = blk[0], a1 = blk[1];
		uint64_t ab = 0; for (int i = 0; i < 6; ++i) ab |= (uint64_t)blk[2 + i] << (8 * i);
		int ai = (ab >> (3 * ((y & 3) * 4 + (x & 3)))) & 7;
		if (ai == 0) return a0;
		if (ai == 1) return a1;
		if (a0 > a1) return ((8 - ai) * a0 + (ai - 1) * a1) / 7;
		if (ai == 6) return 0;
		if (ai == 7) return 255;
		return ((6 - ai) * a0 + (ai - 1) * a1) / 5;
	}
	// Player-colour mask strength 0..255 at atlas texel (x,y) (0 when the sprite has no teamcolor layer).
	int team_mask(int x, int y) const {
		if (!teamcolor_off || x < 0 || y < 0 || x >= tex_w || y >= tex_h) return 0;
		uint8_t t[3]; dxt1_texel(&raw[teamcolor_off], tex_w, x, y, t); return t[0];
	}
	// RGBA of texel (x,y) in the diffuse DXT5 atlas
	void texel(int x, int y, uint8_t out[4]) const {
		if (x < 0 || y < 0 || x >= tex_w || y >= tex_h) { out[0] = out[1] = out[2] = out[3] = 0; return; }
		const uint8_t* blk = &raw[diffuse + ((size_t)(y / 4) * (tex_w / 4) + (x / 4)) * 16];
		int a0 = blk[0], a1 = blk[1];
		uint64_t ab = 0; for (int i = 0; i < 6; ++i) ab |= (uint64_t)blk[2 + i] << (8 * i);
		int ai = (ab >> (3 * ((y & 3) * 4 + (x & 3)))) & 7, a;
		if (ai == 0) a = a0; else if (ai == 1) a = a1;
		else if (a0 > a1) a = ((8 - ai) * a0 + (ai - 1) * a1) / 7;
		else if (ai == 6) a = 0; else if (ai == 7) a = 255; else a = ((6 - ai) * a0 + (ai - 1) * a1) / 5;
		uint16_t c0 = blk[8] | (blk[9] << 8), c1 = blk[10] | (blk[11] << 8);
		uint32_t bits = blk[12] | (blk[13] << 8) | (blk[14] << 16) | ((uint32_t)blk[15] << 24);
		int r0, g0, b0, r1, g1, b1; HdTiles::rgb565(c0, r0, g0, b0); HdTiles::rgb565(c1, r1, g1, b1);
		int ci = (bits >> (2 * ((y & 3) * 4 + (x & 3)))) & 3, r, g, b; // DXT5 colour block is always 4-colour mode
		if (ci == 0) { r = r0; g = g0; b = b0; } else if (ci == 1) { r = r1; g = g1; b = b1; }
		else if (ci == 2) { r = (2 * r0 + r1) / 3; g = (2 * g0 + g1) / 3; b = (2 * b0 + b1) / 3; }
		else { r = (r0 + 2 * r1) / 3; g = (g0 + 2 * g1) / 3; b = (b0 + 2 * b1) / 3; }
		out[0] = r; out[1] = g; out[2] = b; out[3] = a;
	}
};

// ---- HD creep edges: TileSet/<name>.dds.grp. Layout verified on the 8 files (identical): u32 file size, u16 frame count
// (37), u16 0x1004, frames from offset 8 as [u32 0, u16 w, u16 h, u32 size, DDS (128-byte header + DXT1 blocks)]; the alpha is
// DXT1's punch-through. They are the frames of the SD creep GRP (TileSet/<name>.grp: u16 count, u16 32, u16 32, then per frame
// u8 x, u8 y, u8 w, u8 h, u32 data offset) at 4x: an HD frame lies at 4x the SD offset within the 128-texel tile, moved in so
// it ends at the tile's edge where it would stick out (bottom and right edges: the art is then exactly where the SD frame is).
struct CreepEdges {
	struct Frame { int x, y, w, h; size_t blocks; }; // HD texels within the 128x128 tile; DXT1 block data offset
	std::vector<uint8_t> raw; std::vector<Frame> frames; bool ok = false;
	bool load(std::vector<uint8_t> hd, const std::vector<uint8_t>& sd) {
		raw = std::move(hd); frames.clear(); ok = false;
		auto u16 = [](const std::vector<uint8_t>& b, size_t o) { return (unsigned)(b[o] | (b[o + 1] << 8)); };
		if (raw.size() < 8 || sd.size() < 6 || (raw[0] | raw[1] << 8 | raw[2] << 16 | (size_t)raw[3] << 24) != raw.size()) return false;
		unsigned n = u16(raw, 4); if (u16(sd, 0) != n || sd.size() < 6 + (size_t)n * 8) return false;
		size_t pos = 8;
		for (unsigned i = 0; i < n; ++i) {
			if (pos + 12 + 128 > raw.size()) return false;
			int w = (int)u16(raw, pos + 4), h = (int)u16(raw, pos + 6); size_t size = raw[pos + 8] | raw[pos + 9] << 8 | raw[pos + 10] << 16 | (size_t)raw[pos + 11] << 24;
			if (w < 4 || h < 4 || w > 128 || h > 128 || w % 4 || h % 4 || size != 128 + (size_t)w * h / 2 || pos + 12 + size > raw.size()
				|| memcmp(&raw[pos + 12], "DDS ", 4) != 0 || memcmp(&raw[pos + 12 + 84], "DXT1", 4) != 0) return false;
			int sx = sd[6 + i * 8], sy = sd[6 + i * 8 + 1];
			frames.push_back({std::min(4 * sx, 128 - w), std::min(4 * sy, 128 - h), w, h, pos + 12 + 128});
			pos += 12 + size;
		}
		return ok = pos == raw.size();
	}
	// RGBA of HD texel (x, y) of frame f (texture coordinates); alpha 0 or 255
	void texel(int f, int x, int y, uint8_t out[4]) const {
		const Frame& fr = frames[f]; const uint8_t* blk = &raw[fr.blocks + ((size_t)(y / 4) * (fr.w / 4) + (x / 4)) * 8];
		uint16_t c0 = blk[0] | (blk[1] << 8), c1 = blk[2] | (blk[3] << 8); int idx = (blk[4 + (y & 3)] >> (2 * (x & 3))) & 3;
		out[3] = (c0 <= c1 && idx == 3) ? 0 : 255;
		dxt1_texel(&raw[fr.blocks], fr.w, x, y, out);
	}
};

// Unit names from rez/stat_txt.tbl (verified: 0-based entry == unit type id, e.g. 7 = "Terran SCV").
struct NameTable {
	std::vector<uint8_t> raw; std::vector<uint16_t> offs;
	void load(std::vector<uint8_t> data) {
		raw = std::move(data); offs.clear();
		if (raw.size() < 2) return;
		size_t n = raw[0] | (raw[1] << 8);
		if (2 + n * 2 > raw.size()) return;
		for (size_t i = 0; i < n; ++i) offs.push_back(raw[2 + i * 2] | (raw[3 + i * 2] << 8));
	}
	std::string unit(int id) const {
		if (id < 0 || (size_t)id >= offs.size() || offs[id] >= raw.size()) return "Unit " + std::to_string(id);
		std::string s; for (size_t o = offs[id]; o < raw.size() && raw[o] >= 0x20; ++o) s += (char)raw[o];
		return s.empty() ? "Unit " + std::to_string(id) : s;
	}
};

// Classic SD terrain art: per-minitile 8x8 images (vr4) with the tileset palette (wpe), indexed per megatile by vx4ex.
// This is exactly what the original renderer draws; the wall faces and ramps are painted into these images.
struct SdTiles {
	std::vector<uint8_t> vx4, vr4, wpe;
	bool ok = false;
	void load(std::vector<uint8_t> vx4d, std::vector<uint8_t> vr4d, std::vector<uint8_t> wped) {
		vx4 = std::move(vx4d); vr4 = std::move(vr4d); wpe = std::move(wped);
		ok = vr4.size() >= 64 && wpe.size() >= 1024 && vx4.size() >= 16 * 4;
	}
	// minitile image index for megatile `mt`, minitile (mx,my) within it
	uint32_t image_of(size_t mt, int mx, int my) const { return ((const uint32_t*)vx4.data())[mt * 16 + my * 4 + mx]; }
	// palette colour for an 8-bit art index
	void palette(uint8_t idx, uint8_t out[3]) const { out[0] = wpe[idx * 4]; out[1] = wpe[idx * 4 + 1]; out[2] = wpe[idx * 4 + 2]; }
	// art texel (x,y in 0..7) of minitile (mx,my) of megatile `mt`
	void texel(size_t mt, int mx, int my, int x, int y, uint8_t out[3]) const {
		if (mt >= vx4.size() / 64) { out[0] = out[1] = out[2] = 0; return; }
		uint32_t ii = image_of(mt, mx, my);
		if (ii / 2 >= vr4.size() / 64) { out[0] = out[1] = out[2] = 0; return; }
		if (ii & 1) x = 7 - x; // bit 0: the image is drawn mirrored horizontally (the rest is the vr4 image index)
		palette(vr4[(ii / 2) * 64 + y * 8 + x], out);
	}
	// Number of pixels (0..64) in minitile (mx,my) of megatile `mt` using StarCraft's animated water/lava palette
	// indices (1..13 or 248..254), ignoring unused placeholder blue (35,35,255) on platform/install/ashworld.
	int liquid_pixels(size_t mt, int mx, int my) const {
		if (!ok || mt >= vx4.size() / 64) return 0;
		uint32_t ii = image_of(mt, mx, my);
		if (ii / 2 >= vr4.size() / 64) return 0;
		const uint8_t* p = &vr4[(ii / 2) * 64];
		int n = 0;
		for (int k = 0; k < 64; ++k) {
			uint8_t idx = p[k];
			if ((idx >= 1 && idx <= 13) || (idx >= 248 && idx <= 254)) {
				const uint8_t* rgb = &wpe[idx * 4];
				if (!(rgb[0] == 35 && rgb[1] == 35 && rgb[2] == 255)) ++n;
			}
		}
		return n;
	}
};

// File-name stem of a tileset's data (TileSet/<stem>.*), by OpenBW's tileset_index.
inline const char* tileset_name(size_t tileset_index) {
	static const char* names[8] = {"badlands", "platform", "install", "AshWorld", "Jungle", "Desert", "Ice", "Twilight"};
	return names[tileset_index % 8];
}

// Lazily loads and caches assets by name from the extracted-data directory.
class Assets {
public:
	explicit Assets(const std::string& data_dir) : files_(data_dir) {}
	const HdTiles* tiles(size_t tileset_index) {
		auto it = tiles_.find(tileset_index);
		if (it == tiles_.end()) {
			auto t = std::make_unique<HdTiles>();
			a_vector<uint8_t> buf; files_(buf, bwgame::format("TileSet/%s.dds.vr4", tileset_name(tileset_index)));
			if (!t->load(std::vector<uint8_t>(buf.begin(), buf.end()))) bwgame::error("HD tile file did not match the verified layout");
			it = tiles_.emplace(tileset_index, std::move(t)).first;
		}
		return it->second.get();
	}
	// nullptr when the file is missing or does not match the verified layout. An image without an anim file of its own
	// draws the one of its GRP (anim_of).
	const AnimSprite* sprite(int image_id) {
		if (auto a = alias_.find(image_id); a != alias_.end()) image_id = a->second;
		auto it = sprites_.find(image_id);
		if (it == sprites_.end()) {
			AnimSprite sp;
			try { a_vector<uint8_t> buf; files_(buf, bwgame::format("anim/main_%03d.anim", image_id)); sp.load(std::vector<uint8_t>(buf.begin(), buf.end())); } catch (const std::exception&) {}
			if (!sp.ok) { int a = anim_of(image_id); if (a != image_id) { alias_[image_id] = a; return sprite(a); } missing_.insert(image_id); }
			it = sprites_.emplace(image_id, std::move(sp)).first;
			if (!eye_dir_.empty()) { // an eye-level version of the same frames, when there is one
				std::ifstream f(eye_dir_ + bwgame::format("/main_%03d.anim", image_id), std::ios::binary);
				AnimSprite e;
				if (f && e.load(std::vector<uint8_t>(std::istreambuf_iterator<char>(f), {})) && e.frames.size() == it->second.frames.size())
					eye_.emplace(image_id, std::move(e));
			}
		}
		return it->second.ok ? &it->second : nullptr;
	}
	// Images sharing a GRP share one anim file: the first image with that GRP, names compared ignoring case as on Windows
	// (arr/images.dat, arr/images.tbl; tools/hd_units.py does the same). The Dark Templar is main_129's art (the hero's),
	// the Command Center main_063's, the Lurker main_920's. The image itself when the tables are missing.
	int anim_of(int image_id) {
		if (!grp_loaded_) {
			grp_loaded_ = true;
			try {
				a_vector<uint8_t> dat, tbl; files_(dat, "arr/images.dat"); files_(tbl, "arr/images.tbl");
				NameTable names; names.load(std::vector<uint8_t>(tbl.begin(), tbl.end()));
				const size_t n = 999; std::map<std::string, int> first;
				if (dat.size() >= n * 4) for (size_t i = 0; i < n; ++i) {
					uint32_t g = dat[i * 4] | dat[i * 4 + 1] << 8 | dat[i * 4 + 2] << 16 | (uint32_t)dat[i * 4 + 3] << 24;
					std::string k = g ? names.unit((int)g - 1) : std::string(); for (char& c : k) c = (char)std::tolower((unsigned char)c);
					grp_first_.push_back(k.empty() ? (int)i : first.emplace(k, (int)i).first->second);
				}
			} catch (const std::exception&) { grp_first_.clear(); }
		}
		return image_id >= 0 && image_id < (int)grp_first_.size() ? grp_first_[image_id] : image_id;
	}
	// The image whose anim file draws this image (itself, or the first image with its GRP: anim_of), its sprite loaded.
	int file_of(int image_id) { sprite(image_id); auto a = alias_.find(image_id); return a != alias_.end() ? a->second : image_id; }
	// Eye-level sprites (--eyelevel DIR): DIR/main_NNN.anim with the same frames as the original, drawn from near eye level
	// (tools/sprite3d/eyelevel_anim.py). Set before the first sprite() call.
	void set_eyelevel_dir(const std::string& dir) { eye_dir_ = dir; }
	const AnimSprite* eyelevel_cached(int image_id) const {
		if (auto a = alias_.find(image_id); a != alias_.end()) image_id = a->second;
		auto it = eye_.find(image_id); return it != eye_.end() ? &it->second : nullptr;
	}
	size_t eyelevel_count() const { return eye_.size(); }
	// The classic SD terrain art for this tileset (loaded once).
	const SdTiles* sd() {
		auto it = sd_.find(tileset_);
		if (it == sd_.end()) {
			auto sp = std::make_unique<SdTiles>();
			a_vector<uint8_t> a, b, c;
			files_(a, bwgame::format("TileSet/%s.vx4ex", tileset_name(tileset_)));
			files_(b, bwgame::format("TileSet/%s.vr4", tileset_name(tileset_)));
			files_(c, bwgame::format("TileSet/%s.wpe", tileset_name(tileset_)));
			sp->load(std::vector<uint8_t>(a.begin(), a.end()), std::vector<uint8_t>(b.begin(), b.end()), std::vector<uint8_t>(c.begin(), c.end()));
			it = sd_.emplace(tileset_, std::move(sp)).first;
		}
		return it->second.get();
	}

	// HD creep edges for this tileset (loaded once); nullptr when TileSet/<name>.dds.grp is not in the data directory
	// (tools/casc_get.cjs extracts it; README) or does not match the verified layout: creep is then drawn without edges.
	const CreepEdges* creep_edges() {
		auto it = creep_.find(tileset_);
		if (it == creep_.end()) {
			auto c = std::make_unique<CreepEdges>();
			try { a_vector<uint8_t> hd, sd; files_(hd, bwgame::format("TileSet/%s.dds.grp", tileset_name(tileset_))); files_(sd, bwgame::format("TileSet/%s.grp", tileset_name(tileset_)));
				c->load(std::vector<uint8_t>(hd.begin(), hd.end()), std::vector<uint8_t>(sd.begin(), sd.end())); } catch (const std::exception&) {}
			it = creep_.emplace(tileset_, std::move(c)).first;
		}
		return it->second->ok ? it->second.get() : nullptr;
	}

	// The command icons (fp_icons.h), loaded once; nullptr when unit/cmdicons/cmdicons.grp or game/ticon.pcx is not in the
	// data directory (tools/casc_get.cjs extracts them; README) or is malformed: the command menu is then text only.
	const Icons* icons() {
		if (!icons_loaded_) { icons_loaded_ = true;
			try { a_vector<uint8_t> grp, pcx; files_(grp, "unit/cmdicons/cmdicons.grp"); files_(pcx, "game/ticon.pcx");
				icons_.load(std::vector<uint8_t>(grp.begin(), grp.end()), std::vector<uint8_t>(pcx.begin(), pcx.end())); } catch (const std::exception&) {} }
		return icons_.ok() ? &icons_ : nullptr;
	}

	// Lookup only (never loads), so it is safe to call from render threads after update_units() preloaded the sprites.
	const AnimSprite* sprite_cached(int image_id) const {
		if (auto a = alias_.find(image_id); a != alias_.end()) image_id = a->second;
		auto it = sprites_.find(image_id);
		return (it != sprites_.end() && it->second.ok) ? &it->second : nullptr;
	}
	// Unit names; falls back to "Unit N" when rez/stat_txt.tbl is not in the data directory.
	const NameTable& names() {
		if (!names_loaded_) { names_loaded_ = true; try { a_vector<uint8_t> buf; files_(buf, "rez/stat_txt.tbl"); names_.load(std::vector<uint8_t>(buf.begin(), buf.end())); } catch (const std::exception&) {} }
		return names_;
	}
	dir_loader& files() { return files_; }
	void set_tileset(int t) { tileset_ = t; }
private:
	dir_loader files_; int tileset_ = 0;
	std::map<size_t, std::unique_ptr<HdTiles>> tiles_;
	std::map<int, AnimSprite> sprites_, eye_; std::string eye_dir_;
	std::map<int, std::unique_ptr<SdTiles>> sd_;
	std::map<int, std::unique_ptr<CreepEdges>> creep_;
	NameTable names_; bool names_loaded_ = false; std::set<int> missing_;
	Icons icons_; bool icons_loaded_ = false;
	std::map<int, int> alias_; std::vector<int> grp_first_; bool grp_loaded_ = false; // anim_of
public:
	// Image ids whose anim/main_NNN.anim was missing or unreadable (those units draw as flat player-coloured boxes).
	const std::set<int>& missing_images() const { return missing_; }
};

} // namespace fp
