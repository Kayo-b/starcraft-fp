// The game's command icons (decision G1, the command menu): unit\cmdicons\cmdicons.grp, 390 frames of 36x34, in the
// colours the game draws them with. Each pixel of the GRP is a shade, 1 light to 15 dark (16 and up: black), looked up in
// one of game\ticon.pcx's 16-entry ramps of palette indices (0 yellow: can be done, 1 grey: cannot, 2 white: chosen); the
// PCX's own palette gives the colour. Frames: a unit's is its id; research and upgrades have theirs in techdata/upgrades
// (OpenBW's tech_type_t::icon, upgrade_type_t::icon); orders: 228 move, 229 stop, 230 attack, 236 cancel, 255 hold.
// Both files come from the user's own install (README); they are read as published formats, nothing else.
#pragma once
#include <cstdint>
#include <vector>

namespace fp {

class Icons {
public:
	enum Ramp : int { kReady = 0, kOff = 1, kChosen = 2 };
	// The GRP and the PCX; false (and nothing kept) when either is malformed.
	bool load(const std::vector<uint8_t>& grp, const std::vector<uint8_t>& pcx) {
		ok_ = false; grp_.clear(); ramps_.clear(); frames_.clear();
		if (!ramps(pcx) || !frames(grp)) { grp_.clear(); ramps_.clear(); frames_.clear(); return false; }
		grp_ = grp; ok_ = true; return true;
	}
	bool ok() const { return ok_; }
	int count() const { return (int)frames_.size(); }
	int width() const { return w_; }
	int height() const { return h_; }
	// Frame f's pixels in a ramp's colours, width() x height() of 0xAARRGGBB, transparent (0) outside the art; empty for a
	// frame or ramp that does not exist.
	std::vector<uint32_t> rgba(int f, int ramp) const {
		std::vector<uint32_t> out; if (!ok_ || f < 0 || f >= count() || ramp < 0 || ramp >= (int)ramps_.size() / 16) return out;
		out.assign((size_t)w_ * h_, 0); const Frame& fr = frames_[(size_t)f];
		for (int r = 0; r < fr.h; ++r) {
			size_t q = fr.off + (size_t)(grp_[fr.off + 2 * r] | grp_[fr.off + 2 * r + 1] << 8); int c = 0;
			auto put = [&](int x, uint8_t v) { out[(size_t)(fr.y + r) * w_ + fr.x + x] = v >= 1 && v < 16 ? 0xff000000u | ramps_[(size_t)ramp * 16 + v] : 0xff000000u; };
			while (c < fr.w) { // checked by frames(): every row decodes inside the file and the frame
				uint8_t b = grp_[q++];
				if (b & 0x80) c += b & 0x7f;
				else if (b & 0x40) { uint8_t v = grp_[q++]; for (int k = 0; k < (b & 0x3f); ++k) put(c + k, v); c += b & 0x3f; }
				else { for (int k = 0; k < b; ++k) put(c + k, grp_[q + k]); q += b; c += b; }
			}
		}
		return out;
	}

private:
	struct Frame { int x, y, w, h; size_t off; };
	std::vector<uint8_t> grp_; std::vector<uint32_t> ramps_; std::vector<Frame> frames_; int w_ = 0, h_ = 0; bool ok_ = false;

	// ticon.pcx: an 8-bit, one-plane PCX whose pixels are the ramps (16 per ramp), then 0x0C and a 256-colour palette.
	bool ramps(const std::vector<uint8_t>& p) {
		if (p.size() < 128 + 769 || p[0] != 10 || p[2] != 1 || p[3] != 8 || p[65] != 1 || p[p.size() - 769] != 12) return false;
		auto u16 = [&](size_t o) { return p[o] | p[o + 1] << 8; };
		int w = u16(8) - u16(4) + 1, h = u16(10) - u16(6) + 1, bpl = u16(66);
		if (w < 16 || h < 1 || bpl < w) return false;
		std::vector<uint8_t> px; size_t i = 128, end = p.size() - 769;
		while (px.size() < (size_t)bpl * h && i < end) { uint8_t b = p[i++]; if (b >= 0xc0) { if (i >= end) return false; px.insert(px.end(), b & 0x3f, p[i++]); } else px.push_back(b); }
		if (px.size() < (size_t)w) return false;
		const uint8_t* pal = &p[p.size() - 768];
		for (int k = 0; k + 16 <= w; k += 16) for (int j = 0; j < 16; ++j) { uint8_t v = px[(size_t)k + j]; ramps_.push_back((uint32_t)pal[v * 3] << 16 | pal[v * 3 + 1] << 8 | pal[v * 3 + 2]); }
		return true;
	}
	// The GRP: u16 frames, u16 width, u16 height, then per frame u8 x, y, w, h and u32 the offset of its row table (u16
	// offsets, from there, to each row's runs: 0x80+n skips n, 0x40+n repeats the next byte n times, n copies n bytes).
	bool frames(const std::vector<uint8_t>& g) {
		if (g.size() < 6) return false;
		auto u16 = [&](size_t o) { return g[o] | g[o + 1] << 8; };
		int n = u16(0); w_ = u16(2); h_ = u16(4);
		if (n < 1 || w_ < 1 || h_ < 1 || 6 + (size_t)n * 8 > g.size()) return false;
		for (int f = 0; f < n; ++f) {
			size_t o = 6 + (size_t)f * 8; Frame fr{g[o], g[o + 1], g[o + 2], g[o + 3], (size_t)(g[o + 4] | g[o + 5] << 8 | g[o + 6] << 16 | (uint32_t)g[o + 7] << 24)};
			if (fr.x + fr.w > w_ || fr.y + fr.h > h_ || fr.off + 2 * (size_t)fr.h > g.size()) return false;
			for (int r = 0; r < fr.h; ++r) { // every row's runs stay inside the file and the frame
				size_t q = fr.off + u16(fr.off + 2 * r); int c = 0;
				while (c < fr.w) {
					if (q >= g.size()) return false; uint8_t b = g[q++];
					if ((b & 0x7f) == 0 || (!(b & 0x80) && (b & 0x40) && (b & 0x3f) == 0)) return false; // a run of nothing
					if (b & 0x80) c += b & 0x7f;
					else if (b & 0x40) { if (q >= g.size()) return false; ++q; c += b & 0x3f; }
					else { if (b == 0 || q + b > g.size()) return false; q += b; c += b; }
					if (c > fr.w) return false;
				}
			}
			frames_.push_back(fr);
		}
		return true;
	}
};

} // namespace fp
