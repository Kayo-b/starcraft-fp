// Software first-person renderer over OpenBW simulation state (read-only).
// Rendering parameters (wall height, eye height, FOV) are design choices of this prototype, not StarCraft facts.
#pragma once
#include "bwgame.h"
#include "actions.h"
#include "replay.h"
#include "fp_assets.h"
#include "fp_terrain.h"
#include "fp_models.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <thread>
#include <vector>

namespace fp {
using namespace bwgame;

struct Camera {
	double x = 0, y = 0;
	double heading = 0; // degrees; 0 = +x (east), 90 = +y (south)
	double pitch = 0;   // horizon shift in pixels of the render target (+ = the horizon lower: look up; - = look down)
};

struct UnitView {
	double x, y, r, hgt; // position (px), half-width, bounding box height
	int owner, type, image, frame; bool flip;
	int heading; bool directional; int frame_base;
	const unit_t* ptr; // null for what the viewer cannot target: a building remembered in the fog, an undetected cloaked unit
	const unit_t* src = nullptr; // the unit drawn (also an undetected one); null for a remembered building
	double hp_frac = 1, shield_frac = 0; // 0..1 of the unit type's maximum; shield_frac is 0 for units without shields
	const M3Model* model = nullptr; double mscale = 0, myaw = 0; // drawn as this 3D model (px per model unit, yaw) instead of a sprite
	int anim_seq = -1; float anim_ms = 0; // M3.6: animated sequence index and time (ms) driven by OpenBW state
	// Fog of war: brightness where it stands (Renderer::fog_at), and how it is drawn: plain, see-through (a cloaked unit
	// the viewer sees: its own, or detected), or as a shimmer (an enemy's cloaked unit, undetected).
	enum Look { kPlain, kSeeThrough, kShimmer };
	double dim = 1; int look = kPlain;
	int turret_of = -1; double tox = 0, toy = 0; // a turret (Siege Tank, Goliath): index of its hull's entry, offset from the hull (px)
	int itype = -1;                              // images.dat id of the main image (the turret offsets are the hull image's)
	double ta[3] = {0, 0, 0}; bool ta_ok = false; // turret: its point on the hull in 3D (game px: right, forward, up), see turret_point
	double altitude = 0;                          // height above the floor (world px): 0 for ground units, > 0 for flyers
	bool is_building = false, warp = false;       // grounded building (footprint anchored), Protoss building warping in
};

// Non-main sprite images drawn in first person (M4): bullets, explosions, deaths, remnants, doodad sprites, unit overlays.
struct ExtraSprite {
	double x, y, altitude; // world position and height above floor (px)
	int owner, image, frame; bool flip;
	int heading; bool directional; int frame_base;
	double ox = 0, oy = 0; // image offset (game px)
	double dim = 1;
	enum Blend : uint8_t { kNormal = 0, kAdditive = 1, kWarp = 2, kSeeThrough = 3, kShimmer = 4 };
	uint8_t blend = kNormal, alpha = 255;
	double depth_bias = 0; // small nudge toward the camera so overlays draw cleanly in front of their parent sprite
	bool centered = false; // centre vertically on altitude (bullets, explosions, air overlays) instead of grounding bottom
};

// Ground shadow decal projected onto the terrain floor (M4): from sprite images with modifier == 10.
struct ShadowDecal {
	double x, y, hw, hd; // world centre on floor and half-extents (world px)
	const AnimSprite* sp = nullptr;
	int frame = 0; bool flip = false;
	double strength = 0.45;
};

// Ground-level color decals (opc_lowsprul, elevation_level <= 1: blood splatters, corpses, hatched egg shells,
// building rubble) projected flat onto the floor surface rather than standing upright as billboards.
struct GroundDecal {
	double x, y, hw, hd; // world centre on floor and half-extents (world px)
	const AnimSprite* sp = nullptr;
	int frame = 0; bool flip = false;
	int owner = -1; double dim = 1.0;
};

// What to highlight on top of the scene.
struct Overlay {
	std::vector<const unit_t*> selected;
	const unit_t* hover = nullptr;
	uint32_t crosshair = 0xFFFFFFFF; // 0xAARRGGBB; alpha 0: no crosshair
};

// Result of looking along the crosshair.
struct Pick {
	const unit_t* unit = nullptr;       // sprite under the crosshair (nearest, opaque pixel), if any
	bool ground = false; double gx = 0, gy = 0; // floor point under the crosshair, if the crosshair is on visible floor
};

// eye_h: eye above the floor under the camera; view_dist: how far rays go before the fog has closed in; level_h: height of
// one terrain level (all px). StarCraft paints one level's cliff face 64-96 px deep onto the map, and Titan Reactor's
// terrain puts mid ground ~80 px and high ground ~128 px above low ground, so a level is 112 px, not the tile size.
// Look up/down range: the horizon shifts up to 2.5 render heights (about 64 degrees at the 66 degree FOV), enough to aim
// down a cliff at a unit near its foot (a 112 px level over a few cells) or up at one on the edge above.
constexpr double kMaxPitch = 2.5;
struct RenderParams { double fov = 66, eye_h = 12, view_dist = 3000, level_h = 112; };

// Default StarCraft player colours (red, blue, teal, purple, orange, brown, white, yellow); neutral/others grey.
static inline void player_rgb(int owner, double out[3]) {
	static const uint8_t c[8][3] = {{244, 4, 4}, {12, 72, 204}, {44, 180, 148}, {136, 64, 156}, {248, 140, 20}, {112, 48, 20}, {204, 224, 208}, {252, 252, 56}};
	if (owner >= 0 && owner < 8) { out[0] = c[owner][0]; out[1] = c[owner][1]; out[2] = c[owner][2]; } else { out[0] = out[1] = out[2] = 150; }
}

class Renderer {
public:
	static constexpr double kCell = 8.0; // minitile size in pixels

	Renderer(state& st, state_functions& fn, Assets& assets, int w, int h, RenderParams p = {})
		: st_(st), gs_(*st.game), fn_(fn), assets_(assets), W_(w), H_(h), p_(p), tiles_(assets.tiles(gs_.tileset_index)) {
		assets_.set_tileset(gs_.tileset_index);
		sky_ = sky_for(gs_.tileset_index);
		terrain_.level_h = p_.level_h;
		rebuild_terrain();
		{ // the map's average colour, for the ground plane beyond the mirrored strip
			double a[3] = {0, 0, 0}; int n = 0;
			for (int y = 0; y < 64; ++y) for (int x = 0; x < 64; ++x) { uint8_t t[3]; tile_sample((x + 0.5) * gs_.map_width / 64.0, (y + 0.5) * gs_.map_height / 64.0, t); for (int k = 0; k < 3; ++k) a[k] += t[k]; ++n; }
			for (int k = 0; k < 3; ++k) avg_[k] = a[k] / n;
		}
	}
	int width() const { return W_; }
	int height() const { return H_; }
	const RenderParams& params() const { return p_; }
	const std::vector<UnitView>& units() const { return units_; }
	int extra_sprites() const { return (int)extras_.size(); }
	int shadow_decals() const { return (int)shadows_.size(); }
	int ground_decals() const { return (int)decals_.size(); }
	double map_w() const { return (double)gs_.map_width; }
	double map_h() const { return (double)gs_.map_height; }

	// The heightfield (fp_terrain.h), and from it the renderer's grid: 0 = wall (anything not walkable floor), 1..3 = floor
	// level + 1. Computed once per map load; creep-induced walkability changes during play are not tracked.
	void rebuild_terrain() {
		terrain_.build(st_, fn_, assets_.sd());
		mw_ = terrain_.w; mh_ = terrain_.h;
		grid_.assign((size_t)mw_ * mh_, 0);
		for (int y = 0; y < mh_; ++y) for (int x = 0; x < mw_; ++x)
			if (terrain_.walkable(x, y)) grid_[(size_t)y * mw_ + x] = (uint8_t)(terrain_.at(x, y).level + 1);
		build_doodads();
	}
	int standing_doodads() const { return (int)doodad_quads_.size(); }
	const Terrain& terrain() const { return terrain_; }
	int cell_at(int cx, int cy) const { return (cx < 0 || cy < 0 || cx >= mw_ || cy >= mh_) ? 0 : grid_[(size_t)cy * mw_ + cx]; }
	bool can_stand(double x, double y, double r) const {
		for (int dy = -1; dy <= 1; dy += 2) for (int dx = -1; dx <= 1; dx += 2)
			if (cell_at((int)std::floor((x + dx * r) / kCell), (int)std::floor((y + dy * r) / kCell)) == 0) return false;
		return true;
	}

	// A hull image's turret offset for one of its frames (OpenBW: lo index 2, the first point), false if it has none.
	bool turret_lo(int itype, int frame, double& x, double& y) const {
		const auto& all = st_.global->image_lo_offsets;
		if (itype < 0 || itype >= (int)all.size() || !all[itype][2]) return false;
		const auto& fr = *all[itype][2];
		if (frame < 0 || frame >= (int)fr.size() || fr[frame].empty()) return false;
		x = fr[frame][0].x; y = fr[frame][0].y; return true;
	}
	// The turret point in 3D (game px: a[0] right, a[1] forward, a[2] up, the hull facing north), fitted by least squares
	// to the hull's turret offsets in its 17 drawn directions as the original art's camera (tilted `tilt` degrees) sees
	// them: x = ax cos h + ay sin h, y = ax sin h sin t - ay cos h sin t - az cos t (h the direction). The Siege Tank's
	// sits 13 px behind the hull's centre and 14 up, so its offset swings from (0,-19) facing south to (-1,-1) facing north.
	bool turret_point(int itype, int frame_base, double tilt, double a[3]) const {
		if (tilt < 5 || tilt > 85) return false;
		const double PI = 3.14159265358979323846, st = std::sin(tilt * PI / 180), ct = std::cos(tilt * PI / 180);
		double M[3][3] = {}, b[3] = {}; int n = 0;
		for (int dir = 0; dir <= 16; ++dir) {
			double x, y; if (!turret_lo(itype, frame_base + dir, x, y)) continue; ++n;
			double h = dir * PI / 16, rows[2][3] = {{std::cos(h), std::sin(h), 0}, {std::sin(h) * st, -std::cos(h) * st, -ct}}, val[2] = {x, y};
			for (int r = 0; r < 2; ++r) for (int i = 0; i < 3; ++i) { b[i] += rows[r][i] * val[r]; for (int j = 0; j < 3; ++j) M[i][j] += rows[r][i] * rows[r][j]; }
		}
		if (n < 3) return false;
		double det = M[0][0] * (M[1][1] * M[2][2] - M[1][2] * M[2][1]) - M[0][1] * (M[1][0] * M[2][2] - M[1][2] * M[2][0]) + M[0][2] * (M[1][0] * M[2][1] - M[1][1] * M[2][0]);
		if (std::abs(det) < 1e-9) return false;
		for (int k = 0; k < 3; ++k) { double C[3][3]; for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) C[i][j] = j == k ? b[i] : M[i][j];
			a[k] = (C[0][0] * (C[1][1] * C[2][2] - C[1][2] * C[2][1]) - C[0][1] * (C[1][0] * C[2][2] - C[1][2] * C[2][0]) + C[0][2] * (C[1][0] * C[2][1] - C[1][1] * C[2][0])) / det; }
		return true;
	}
	// The image whose HD sprite file (anim/main_NNN.anim) draws this image, loaded: its own, else that of the first image
	// drawn from the same GRP (Assets::anim_of: the Lurker, image 921, is drawn from main_920).
	int anim_id(int image) { return assets_.file_of(image); }
	// Snapshot visible units and preload their sprites (must run before render(); render() only reads).
	// between (0..1): how far the display is from the previous simulation frame to the current one. The simulation moves
	// units 24 times a second, so drawn where it has them they move in steps on a faster screen; drawn on their way from
	// the previous frame's position they move smoothly, at most one frame (42 ms) behind. 1 (default): exactly where the
	// simulation has them. dt: seconds since the last call, for the fog of war's fade (default: no fade).
	void update_units(double between = 1, double dt = 1e9) {
		units_.clear(); extras_.clear(); shadows_.clear(); decals_.clear(); between = std::max(0.0, std::min(1.0, between));
		update_fog(dt);
		const int bit = viewer_ >= 0 ? 1 << viewer_ : 0; ++memory_tick_;
		auto fly_alt = [](int elev) { return 38.0 + std::max(0, std::min(10, elev - 12)) * 2.5; };
		for (auto u : ptr(st_.visible_units)) {
			auto at = track(u, between); // also for units in the fog: one that comes out of it is drawn on its way
			// fog of war: other players' units only while the viewer's units see them (neutral units always stay)
			bool foe = viewer_ >= 0 && u->owner < 8 && u->owner != viewer_;
			if (foe && !(u->sprite->visibility_flags & bit)) continue;
			int look = UnitView::kPlain;
			if (fn_.u_cloaked(u) || fn_.u_requires_detector(u)) { // StarCraft shows an enemy's undetected cloaked unit as a shimmer, a burrowed one not at all
				if (foe && fn_.unit_is_undetected(u, viewer_)) { if (fn_.u_burrowed(u)) continue; look = UnitView::kShimmer; }
				else look = UnitView::kSeeThrough;
			}
			auto& d = u->unit_type->dimensions; auto* mi = u->sprite->main_image;
			units_.push_back({at.first, at.second, (d.from.x + d.to.x + 1) / 2.0, (double)(d.from.y + d.to.y + 1),
				u->owner, (int)u->unit_type->id, anim_id((int)mi->image_type->id), (int)mi->frame_index, (mi->flags & image_t::flag_horizontally_flipped) != 0,
				(int)fn_.direction_index(u->heading), (mi->flags & image_t::flag_has_directional_frames) != 0, (int)mi->frame_index_base, look == UnitView::kShimmer ? nullptr : u});
			units_.back().itype = (int)mi->image_type->id;
			{ auto& b = units_.back(); double mh = u->unit_type->hitpoints.raw_value ? u->unit_type->hitpoints.raw_value / 256.0 : 0, ms = u->unit_type->shield_points;
			  if (mh > 0) b.hp_frac = std::max(0.0, std::min(1.0, (u->hp.raw_value / 256.0) / mh));
			  if (u->unit_type->has_shield && ms > 0) b.shield_frac = std::max(0.0, std::min(1.0, (u->shield_points.raw_value / 256.0) / ms));
			  b.look = look; b.dim = fog_at(b.x, b.y); b.src = u;
			  b.is_building = fn_.ut_building(u);
			  b.warp = mi->modifier == 12;
			  if (fn_.u_flying(u) || u->sprite->elevation_level >= 12) b.altitude = fly_alt((int)u->sprite->elevation_level);
			}
			// Finished buildings and mineral fields with a model: scaled so its footprint covers the unit's (by area); a
			// cloaked unit stays a sprite (see-through and shimmer are drawn on sprites)
			if (models_ && model_mode_ >= 1 && fn_.u_completed(u) && look == UnitView::kPlain) {
				auto& b = units_.back();
				if (const M3Model* m = models_->for_unit(u->unit_type->id)) {
					double mw = std::max(0.1f, m->hi[0] - m->lo[0]), md = std::max(0.1f, m->hi[1] - m->lo[1]);
					double pw = std::max(16, (int)u->unit_type->placement_size.x), ph = std::max(16, (int)u->unit_type->placement_size.y);
					b.model = m; b.mscale = std::sqrt(pw * ph / (mw * md)); b.myaw = 0;
				} else if (model_mode_ >= 2) if (const M3Model* m = models_->for_mobile(u->unit_type->id)) {
					// headings run clockwise from north (64 = east); a model faces south at yaw 0
					b.model = m; b.mscale = unit_model_scale(u->unit_type->id); b.myaw = fn_.direction_index(u->heading) * (2 * 3.14159265358979323846 / 256) + 3.14159265358979323846;
					if (m->has_skeleton()) {
						int sq = m->seq_stand;
						if ((u->ground_weapon_cooldown > 0 || u->air_weapon_cooldown > 0) && m->seq_attack >= 0) sq = m->seq_attack;
						else if (u->current_speed.raw_value > 0 && m->seq_walk >= 0) sq = m->seq_walk;
						if (sq >= 0) {
							const auto& s = m->seqs[sq];
							float dur = std::max(100.0f, (float)(s.end_ms - s.start_ms));
							float phase = (float)((fn_.get_unit_id(u).index() * 137) % 1000);
							b.anim_seq = sq;
							b.anim_ms = s.start_ms + std::fmod((float)((st_.current_frame + between) * (1000.0 / 24.0)) + phase, dur);
						}
					}
				}
			}
			if (foe && look == UnitView::kPlain && fn_.u_grounded_building(u)) remember(u, units_.back());
			// A turret is a unit of its own (subunit) at the hull's position, its picture offset by the hull's turret
			// point for the hull's current frame (OpenBW: get_image_lo_offset(hull, 2)); it turns on its own.
			if (u->subunit && fn_.ut_turret(u->subunit) && !units_.back().model) {
				const unit_t* t = u->subunit; auto* ti = t->sprite->main_image;
				UnitView tv = units_.back();
				tv.image = anim_id((int)ti->image_type->id); tv.frame = (int)ti->frame_index; tv.flip = (ti->flags & image_t::flag_horizontally_flipped) != 0;
				tv.heading = (int)fn_.direction_index(t->heading); tv.directional = (ti->flags & image_t::flag_has_directional_frames) != 0;
				tv.frame_base = (int)ti->frame_index_base; tv.turret_of = (int)units_.size() - 1; tv.tox = ti->offset.x; tv.toy = ti->offset.y;
				tv.itype = (int)ti->image_type->id;
				const UnitView& hv = units_.back();
				if (const AnimSprite* he = assets_.eyelevel_cached(hv.image)) tv.ta_ok = turret_point(hv.itype, hv.frame_base, he->tilt10 / 10.0, tv.ta);
				units_.push_back(tv);
			}
		}
		recall();
		// M4: collect all other sprites from sprites_on_tile_line (bullets, explosions, deaths, remnants, doodad sprites),
		// every non-main image of visible unit sprites (overlays, muzzle flashes, burning flames, shield hits), and shadows
		// as floor decals. Uses the same visibility rules as TopDown::collect so both views agree.
		by_sprite_.assign(4096, -1); unit_sprite_.assign(4096, 0);
		auto mark_sp = [&](const unit_t* u, int i) {
			for (int k = 0; u && k < 2; ++k, u = u->subunit) {
				size_t s = u->sprite->index;
				if (s < by_sprite_.size()) { unit_sprite_[s] = 1; if (i >= 0) by_sprite_[s] = i; }
			}
		};
		for (auto u : ptr(st_.visible_units)) mark_sp(u, -1);
		for (size_t i = 0; i < units_.size(); ++i) if (units_[i].src && units_[i].turret_of < 0) mark_sp(units_[i].src, (int)i);
		for (size_t ly = 0; ly < st_.sprites_on_tile_line.size(); ++ly) for (auto* sp : ptr(st_.sprites_on_tile_line[ly])) {
			if (fn_.s_hidden(sp)) continue;
			size_t si = sp->index;
			int ui = si < by_sprite_.size() ? by_sprite_[si] : -1;
			if (ui < 0 && si < unit_sprite_.size() && unit_sprite_[si]) continue; // a unit hidden by fog or burrowed
			if (ui < 0 && viewer_ >= 0 && sp->owner < 8 && sp->owner != viewer_ && !(sp->visibility_flags & bit)) continue; // enemy effect in fog
			const UnitView* un = ui >= 0 ? &units_[ui] : nullptr;
			double sx = un ? un->x : (double)sp->position.x, sy = un ? un->y : (double)sp->position.y;
			double dim = un ? un->dim : fog_at(sx, sy);
			int look = un ? un->look : UnitView::kPlain;
			double alt = un ? un->altitude : (sp->elevation_level >= 12 ? fly_alt((int)sp->elevation_level) : sp->elevation_level > 4 ? 14.0 : 0.0);
			bool is_effect_sprite = !un && sp->elevation_level > 4;
			int order = 0;
			for (auto* im : ptr(reverse(sp->images))) {
				if (fn_.i_flag(im, image_t::flag_hidden)) continue;
				int mod = im->modifier;
				if (mod == 10) { // shadow -> floor decal under the unit or flyer
					if (look == UnitView::kShimmer) continue;
					const AnimSprite* a = assets_.sprite((int)im->image_type->id);
					if (a && im->frame_index < a->frames.size()) {
						const auto& fr = a->frames[im->frame_index];
						double hw = std::max(4.0, fr.w * 0.25 * 0.5), hd = std::max(4.0, fr.h * 0.25 * 0.5);
						// In 2D, StarCraft shifts flyer and hovering-unit shadows southward to fake height; in 3D shadows lie directly underneath.
						shadows_.push_back({sx, sy, hw, hd, a, (int)im->frame_index, fn_.i_flag(im, image_t::flag_horizontally_flipped), alt > 1 ? 0.32 : 0.44});
					}
					continue;
				}
				if (un && im == sp->main_image) continue; // unit's main image (or turret main image) is already in units_
				if (un && un->model && mod != 9 && mod != 17) continue; // 3D model replaces structural overlays; keep effect overlays (fire/shields)
				// Ground-level remnants (opc_lowsprul, elevation_level <= 1: blood splatters, corpses, egg shells,
				// building rubble): project flat onto the floor instead of standing upright as floating billboards.
				if (!un && sp->elevation_level <= 1 && mod != 9 && mod != 17) {
					int img_id = anim_id((int)im->image_type->id);
					const AnimSprite* a = assets_.sprite(img_id);
					if (a && im->frame_index < a->frames.size()) {
						const auto& fr = a->frames[im->frame_index];
						if (fr.w > 0 && fr.h > 0) {
							bool flip = fn_.i_flag(im, image_t::flag_horizontally_flipped);
							// StarCraft's 2D art is foreshortened vertically relative to true top-down; a mild N-S stretch
							// keeps blood puddles, corpses and building craters naturally proportioned on the 3D ground plane.
							const double sx_scale = 0.25, sy_scale = 0.32;
							const bool lock_f0 = a->frames.size() <= 16 && a->frames[0].w > 0 && a->frames[0].h > 0;
							double ref_cx = lock_f0 ? (a->frames[0].xoff + a->frames[0].w * 0.5) : (fr.xoff + fr.w * 0.5);
							double ref_cy = lock_f0 ? (a->frames[0].yoff + a->frames[0].h * 0.5) : (fr.yoff + fr.h * 0.5);
							double cx_off = ((fr.xoff + fr.w * 0.5) - ref_cx) * sx_scale;
							if (flip) cx_off = -cx_off;
							double cy_off = ((fr.yoff + fr.h * 0.5) - ref_cy) * sy_scale;
							double hw = std::max(4.0, fr.w * sx_scale * 0.5);
							double hd = std::max(4.0, fr.h * sy_scale * 0.5);
							decals_.push_back({sx + cx_off + im->offset.x, sy + cy_off + im->offset.y, hw, hd, a, (int)im->frame_index, flip, sp->owner, dim});
						}
					}
					continue;
				}
				int img_id = anim_id((int)im->image_type->id);
				const AnimSprite* a = assets_.sprite_cached(img_id);
				if (!a || im->frame_index >= a->frames.size()) continue;
				uint8_t blend = ExtraSprite::kNormal, alpha = 255;
				int owner = sp->owner;
				if (mod == 9 || mod == 17) { blend = ExtraSprite::kAdditive; owner = -1; }
				else if (mod == 12) blend = ExtraSprite::kWarp;
				else if (look == UnitView::kShimmer || mod == 8) blend = ExtraSprite::kShimmer;
				else if (look == UnitView::kSeeThrough || mod == 3) { blend = ExtraSprite::kSeeThrough; alpha = 128; }
				else if (mod == 2 || mod == 4) { blend = ExtraSprite::kSeeThrough; alpha = (uint8_t)(255 - 16 * std::max(0, std::min(8, (int)im->modifier_data1))); }
				bool dir_frames = (im->flags & image_t::flag_has_directional_frames) != 0;
				bool flip = (im->flags & image_t::flag_horizontally_flipped) != 0;
				int hdg = un ? un->heading : 0;
				if (!un && dir_frames) {
					int off = std::max(0, std::min(16, (int)im->frame_index - (int)im->frame_index_base));
					hdg = ((flip ? (32 - off) : off) * 8) & 255;
				}
				ExtraSprite ex{};
				ex.x = sx; ex.y = sy; ex.altitude = alt;
				ex.owner = owner; ex.image = img_id; ex.frame = (int)im->frame_index; ex.flip = flip;
				ex.heading = hdg; ex.directional = dir_frames; ex.frame_base = (int)im->frame_index_base;
				ex.ox = im->offset.x; ex.oy = im->offset.y; ex.dim = dim;
				ex.blend = blend; ex.alpha = alpha;
				ex.depth_bias = (un ? 0.02 : 0.0) + 0.002 * (++order);
				ex.centered = is_effect_sprite || blend == ExtraSprite::kAdditive;
				extras_.push_back(ex);
			}
		}
	}
	// Fog of war (with a viewer): how bright the terrain and what stands on it are drawn at (x,y): kLit where the viewer
	// sees now, kFogged where it has seen before, kUnexplored elsewhere; between tile centres blended. 1 without a viewer.
	float fog_at(double x, double y) const {
		if (fog_.empty()) return 1;
		const int tw = (int)gs_.map_tile_width, th = (int)gs_.map_tile_height;
		if (outside_px(x, y)) { x = mirror_coord(x, gs_.map_width); y = mirror_coord(y, gs_.map_height); }
		double fx = x / 32 - 0.5, fy = y / 32 - 0.5; int x0 = (int)std::floor(fx), y0 = (int)std::floor(fy); float ax = (float)(fx - x0), ay = (float)(fy - y0);
		auto at = [&](int tx, int ty) { return fog_[(size_t)std::max(0, std::min(th - 1, ty)) * tw + std::max(0, std::min(tw - 1, tx))]; };
		float top = at(x0, y0) + (at(x0 + 1, y0) - at(x0, y0)) * ax, bot = at(x0, y0 + 1) + (at(x0 + 1, y0 + 1) - at(x0, y0 + 1)) * ax;
		return top + (bot - top) * ay;
	}
	static constexpr float kLit = 1, kFogged = 0.55f, kUnexplored = 0.3f;
	static constexpr double kFogFade = 0.25; // seconds to fade from lit to fogged (OpenBW clears vision every 100 frames, ~4 s,
	                                         // and units add theirs back: drawn as it is, the fog would close in jumps)
	// Enemy buildings remembered in the fog (with a viewer), as the viewer last saw them.
	int remembered() const { return (int)memory_.size(); }
	// 3D models (fp_models.h); without a library every unit is a sprite.
	void set_models(ModelLibrary* m) { models_ = m; }
	// What is drawn as a model (switchable while playing; sprites stay for everything else):
	// 0 sprites only, 1 buildings and minerals, 2 also units with a model (experimental: rest pose, no animation yet).
	enum ModelMode { kModelsOff = 0, kModelsBuildings = 1, kModelsUnits = 2 };
	void set_model_mode(int mode) { model_mode_ = std::max(0, std::min(2, mode)); }
	// Whose eyes the world is seen through: other players' units in that player's fog are left out (also for picking).
	// -1 (default): everything, as in a replay.
	// Also: the terrain is dimmed where that player does not see (fog_at), and the other players' buildings they have seen
	// stay where they were last seen until that spot is in sight again.
	void set_viewer(int player) { viewer_ = player; fog_.clear(); memory_.clear(); }
	int viewer() const { return viewer_; }
	void set_eye_h(double h) { p_.eye_h = h; } // eye above the floor under the camera (px)
	void set_fov(double f) { p_.fov = f; }     // the field of view across the render width (degrees): the scope zooms it
	// Eye-level sprites (Assets::set_eyelevel_dir) on or off; L toggles it while playing.
	void set_eyelevel(bool on) { eyelevel_ = on; }
	bool eyelevel() const { return eyelevel_ && assets_.eyelevel_count() > 0; }
	static constexpr double kEyeLevelMaxDeg = 18; // steeper views down onto a unit use its original frames
	static constexpr double kEyeLevelMid = 8;     // height on the unit the view angle is measured to (world px)
	static constexpr double kEyeLevelDeg = 5;        // the height eyelevel_anim.py draws the eye-level frames from
	int model_mode() const { return models_ ? model_mode_ : 0; }
	// A model placed in the world independently of the simulation (fp_view's model views): not pickable.
	void add_static_model(const M3Model* m, double x, double y, double px_per_unit, double yaw_deg, int owner) {
		if (m) statics_.push_back({m, x, y, px_per_unit, yaw_deg * 3.14159265358979323846 / 180.0, owner});
	}

	// Beyond the map edge the world continues as the map's mirror image (darkened by the renderer), so the ground does
	// not stop at the border: things standing near it would otherwise stand against the sky.
	static int mirror_index(int c, int n) { int m = ((c % (2 * n)) + 2 * n) % (2 * n); return m < n ? m : 2 * n - 1 - m; }
	static double mirror_coord(double v, double n) { double m = std::fmod(v, 2 * n); if (m < 0) m += 2 * n; return m < n ? m : std::max(0.0, 2 * n - m - 1e-6); }
	bool outside_px(double x, double y) const { return x < 0 || y < 0 || x >= gs_.map_width || y >= gs_.map_height; }
	void world_sample(double fx, double fy, uint8_t out[3]) const {
		if (!outside_px(fx, fy)) tile_sample(fx, fy, out);
		else tile_sample(mirror_coord(fx, gs_.map_width), mirror_coord(fy, gs_.map_height), out);
	}
	void tile_sample(double fx, double fy, uint8_t out[3], bool clamp = false) const {
		int tx = (int)std::floor(fx / 32), ty = (int)std::floor(fy / 32);
		if (clamp) { tx = std::max(0, std::min((int)gs_.map_tile_width - 1, tx)); ty = std::max(0, std::min((int)gs_.map_tile_height - 1, ty)); }
		if (tx < 0 || ty < 0 || tx >= (int)gs_.map_tile_width || ty >= (int)gs_.map_tile_height) { out[0] = out[1] = out[2] = 0; return; }
		size_t mt = st_.tiles_mega_tile_index[(size_t)ty * gs_.map_tile_width + tx];
		tiles_->sample(mt, (int)((fx - tx * 32) * 4), (int)((fy - ty * 32) * 4), out);
	}

	// Render into fb (W*H, 0xFFRRGGBB). `hide` (may be null) is not drawn (the unit the camera sits in).
	void render(const Camera& cam, const unit_t* hide, uint32_t* fb, const Overlay* ov = nullptr, unsigned threads = 0) {
		View v = view(cam);
		zbuf_.assign((size_t)W_ * H_, kFar);
		idbuf_.assign((size_t)W_ * H_, -1);
		std::vector<Vis> vis = visible(cam, hide, v);
		// Partition sprites into opaque (drawn front-to-back into a per-band sprite depth buffer to eliminate overdraw)
		// and translucent / effects (drawn back-to-front over the opaque pass so blending and shimmer compose cleanly).
		std::vector<VisItem> opaque, trans;
		opaque.reserve(vis.size() + extras_.size());
		for (auto& vi : vis) {
			const UnitView& un = units_[vi.idx];
			if (un.model) continue;
			if (un.look == UnitView::kPlain && !un.warp) opaque.push_back({vi.depth, vi.sx, vi.idx, 0});
			else trans.push_back({vi.depth, vi.sx, vi.idx, 0});
		}
		for (size_t i = 0; i < extras_.size(); ++i) {
			const ExtraSprite& ex = extras_[i];
			double rx = ex.x - cam.x, ry = ex.y - cam.y;
			double depth = rx * v.dirx + ry * v.diry - ex.depth_bias;
			if (depth < 4 || depth > p_.view_dist) continue;
			double sx = W_ / 2.0 + (rx * (-v.diry) + ry * v.dirx) / depth * v.proj;
			if (ex.blend == ExtraSprite::kNormal && ex.alpha == 255) opaque.push_back({depth, sx, (int)i, 1});
			else trans.push_back({depth, sx, (int)i, 1});
		}
		for (size_t i = 0; i < doodad_quads_.size(); ++i) {
			const DoodadQuad& dq = doodad_quads_[i];
			double rx = dq.cx - cam.x, ry = dq.cy - cam.y;
			double depth = rx * v.dirx + ry * v.diry;
			if (depth < 4 || depth > p_.view_dist) continue;
			double sx = W_ / 2.0 + (rx * (-v.diry) + ry * v.dirx) / depth * v.proj;
			opaque.push_back({depth, sx, (int)i, 2});
		}
		std::sort(opaque.begin(), opaque.end(), [](const VisItem& a, const VisItem& b) { return a.depth < b.depth; }); // near -> far
		std::sort(trans.begin(), trans.end(), [](const VisItem& a, const VisItem& b) { return a.depth > b.depth; });   // far -> near
		prepare_decals(cam, v);
		prepare_shadows(cam, v);
		prepare_models(cam, hide, v);

		auto band = [&](int xa, int xb) {
			for (int sx = xa; sx < xb; ++sx) column(cam, sx, v, fb);
			draw_decals(cam, v, fb, xa, xb);
			draw_shadows(cam, v, fb, xa, xb);
			raster_models(v, fb, xa, xb);
			// Per-band sprite depth buffer initialized from terrain+models so zbuf_ stays pristine for pick_center().
			const int bw = xb - xa;
			thread_local std::vector<float> szbuf;
			szbuf.resize((size_t)H_ * bw);
			for (int y = 0; y < H_; ++y) std::memcpy(&szbuf[(size_t)y * bw], &zbuf_[(size_t)y * W_ + xa], (size_t)bw * sizeof(float));
			for (const auto& it : opaque) {
				if (it.kind == 0) sprite(cam, units_[it.idx], it.depth, it.sx, v, fb, xa, xb, szbuf.data(), bw, true);
				else if (it.kind == 1) draw_extra(cam, extras_[it.idx], it.depth, it.sx, v, fb, xa, xb, szbuf.data(), bw, true);
				else draw_doodad(doodad_quads_[it.idx], it.depth, it.sx, v, fb, xa, xb, szbuf.data(), bw);
			}
			for (const auto& it : trans) {
				if (it.kind == 0) sprite(cam, units_[it.idx], it.depth, it.sx, v, fb, xa, xb, szbuf.data(), bw, false);
				else draw_extra(cam, extras_[it.idx], it.depth, it.sx, v, fb, xa, xb, szbuf.data(), bw, false);
			}
		};
		unsigned n = threads ? threads : std::max(1u, std::min(12u, std::thread::hardware_concurrency()));
		if (n <= 1) { band(0, W_); }
		else {
			std::vector<std::thread> th;
			for (unsigned t = 0; t < n; ++t) { int xa = (int)((long)W_ * t / n), xb = (int)((long)W_ * (t + 1) / n); th.emplace_back(band, xa, xb); }
			for (auto& t : th) t.join();
		}
		std::sort(vis.begin(), vis.end(), [](const Vis& a, const Vis& b) { return a.depth > b.depth; });
		if (ov) for (auto& vi : vis) {
			const UnitView& un = units_[vi.idx]; if (!un.ptr || un.turret_of >= 0) continue; // remembered, or not detected: no brackets, no health bar; a turret is marked with its hull
			bool sel = std::find(ov->selected.begin(), ov->selected.end(), un.ptr) != ov->selected.end();
			if (sel || un.ptr == ov->hover) mark(cam, un, vi.depth, vi.sx, v, fb, sel);
		}
		const uint32_t xc = ov ? ov->crosshair : 0xFFFFFFFF;
		if (xc >> 24) for (int d = -6; d <= 6; ++d) { if (std::abs(d) < 2) continue; fb[(size_t)(H_ / 2) * W_ + W_ / 2 + d] = xc; fb[(size_t)(H_ / 2 + d) * W_ + W_ / 2] = xc; }
	}

	// Aim assist: the nearest-to-the-crosshair unit passing `want` whose billboard centre is within max_px of the crosshair
	// and not hidden behind a wall (depth buffer of the most recent render()). Returns nullptr if none.
	template<typename F> const unit_t* nearest_to_crosshair(const Camera& cam, const unit_t* hide, double max_px, F&& want) const {
		View v = view(cam); const unit_t* best = nullptr; double bd = max_px;
		for (auto& vi : visible(cam, hide, v)) {
			const UnitView& un = units_[vi.idx]; if (un.turret_of >= 0 || !want(un.ptr)) continue;
			Draw d = geometry(cam, un, vi.depth, vi.sx, v);
			if (vi.depth > depth_at((int)vi.sx, (d.y0 + d.y1) / 2) && id_at((int)vi.sx, (d.y0 + d.y1) / 2) != vi.idx) continue; // its centre is behind something else
			double dx = vi.sx - W_ / 2.0, dy = (d.y0 + d.y1) / 2.0 - H_ / 2.0, dist = std::hypot(dx, dy);
			if (dist < bd) { bd = dist; best = un.ptr; }
		}
		return best;
	}

	// What the crosshair is on. Uses the depth buffer of the most recent render(), so call it right after render().
	Pick pick_center(const Camera& cam, const unit_t* hide) const {
		Pick pk; View v = view(cam); const int cx = W_ / 2, cy = H_ / 2;
		const int model_id = id_at(cx, cy); // a model under the crosshair, unless a sprite stands in front of it (below)
		std::vector<Vis> vis = visible(cam, hide, v);
		std::sort(vis.begin(), vis.end(), [](const Vis& a, const Vis& b) { return a.depth < b.depth; }); // near -> far
		for (auto& vi : vis) {
			if (vi.depth > depth_at(cx, cy)) break; // everything further is behind the terrain at the crosshair
			if (units_[vi.idx].model || !units_[vi.idx].ptr) continue; // models are picked by their pixels (above); the untargetable not at all
			Draw d = geometry(cam, units_[vi.idx], vi.depth, vi.sx, v);
			if (cx < d.x0 || cx >= d.x1 || cy < d.y0 || cy >= d.y1) continue;
			if (d.sp) { // ignore transparent pixels so you cannot select through gaps in a sprite
				const auto& fr = d.sp->frames[d.frame];
				double u = (cx - d.x0 + 0.5) / std::max(1.0, d.wpx); if (d.flip) u = 1.0 - u;
				double vv = (cy - d.y0 + 0.5) / std::max(1.0, d.hpx);
				uint8_t t[4]; d.sp->texel(fr.x + (int)(u * fr.w), fr.y + (int)(vv * fr.h), t);
				if (t[3] < 128) continue;
			}
			pk.unit = units_[vi.idx].ptr; break;
		}
		if (!pk.unit && model_id >= 0) pk.unit = units_[model_id].ptr;
		// the terrain point under the crosshair (the centre column's ray is the view direction); floor only
		double dc = depth_at(cx, cy);
		if (dc < kFar && id_at(cx, cy) == -1) {
			double gx = cam.x + v.dirx * dc, gy = cam.y + v.diry * dc;
			if (terrain_.walkable((int)std::floor(gx / kCell), (int)std::floor(gy / kCell))) { pk.ground = true; pk.gx = gx; pk.gy = gy; }
		}
		return pk;
	}

	// Where world point (x, y), `above` px over the floor there, appears on the screen (render px), with its depth along
	// the view; false behind (or right at) the camera. The same view math as the sprites: for overlays (tracers, puffs).
	bool project(const Camera& cam, double x, double y, double above, double& sx, double& sy, double& depth) const {
		View v = view(cam); double rx = x - cam.x, ry = y - cam.y;
		depth = rx * v.dirx + ry * v.diry; if (depth < 4) return false;
		sx = W_ / 2.0 + (rx * -v.diry + ry * v.dirx) / depth * v.proj;
		sy = v.horizon + (v.eye_h - terrain_.floor_height(x, y) - above) * v.proj / depth;
		return true;
	}
	// The screen box (render px) of unit u's billboard seen from cam, as render() draws it; false if it is not in front.
	bool billboard(const Camera& cam, const unit_t* u, int& x0, int& y0, int& x1, int& y1) const { return box_of(cam, u, false, x0, y0, x1, y1); }
	// The same for the turret drawn on u (a Siege Tank's, a Goliath's); false if u has none or it is not in front.
	bool turret_billboard(const Camera& cam, const unit_t* u, int& x0, int& y0, int& x1, int& y1) const { return box_of(cam, u, true, x0, y0, x1, y1); }

private:
	bool box_of(const Camera& cam, const unit_t* u, bool turret, int& x0, int& y0, int& x1, int& y1) const {
		View v = view(cam);
		for (const Vis& vi : visible(cam, nullptr, v)) {
			const UnitView& un = units_[vi.idx]; if (un.src != u || (un.turret_of >= 0) != turret) continue;
			Draw d = geometry(cam, un, vi.depth, vi.sx, v); if (d.x1 <= d.x0 || d.y1 <= d.y0) return false;
			x0 = d.x0; y0 = d.y0; x1 = d.x1; y1 = d.y1; return true;
		}
		return false;
	}
	struct View { double dirx, diry, planex, planey, proj, horizon; double eye_h; }; // eye_h: eye height above level-0 ground (px)
	struct Vis { double depth, sx; int idx; };
	struct VisItem { double depth, sx; int idx; uint8_t kind; }; // 0 unit sprite, 1 extra sprite, 2 standing doodad
	struct Draw { const AnimSprite* sp; int frame; bool flip; int x0, x1, y0, y1; double wpx, hpx; };
	struct PShadow { const ShadowDecal* dec; double depth, flh; int x0, x1, y0, y1; };
	struct PDecal { const GroundDecal* dec; double depth, flh; int x0, x1, y0, y1; };
	// M5: rebuilt upright art for a placed map doodad, extracted from its HD megatiles with surrounding ground keyed out.
	struct DoodadQuad {
		double cx, cy, base_h, w_world, h_world;
		int w = 0, h = 0;
		std::vector<uint32_t> px; // 0xAARRGGBB
	};
	void build_doodads() {
		doodad_quads_.clear();
		const int tw = (int)gs_.map_tile_width, th = (int)gs_.map_tile_height;
		for (Terrain::PlacedDoodad& pd : terrain_.doodads) {
			const int W = pd.dw * 64, H = pd.dh * 64, mw = pd.dw * 4, mh = pd.dh * 4;
			// Sample surrounding walkable ground colour distribution (mean and spread) to key out baked floor corners.
			double gr = 0, gg = 0, gb = 0; int gn = 0;
			std::vector<std::array<uint8_t, 3>> gsamples;
			for (int ty = std::max(0, pd.ty - 1); ty <= std::min(th - 1, pd.ty + pd.dh); ++ty)
				for (int tx = std::max(0, pd.tx - 1); tx <= std::min(tw - 1, pd.tx + pd.dw); ++tx) {
					if (tx >= pd.tx && tx < pd.tx + pd.dw && ty >= pd.ty && ty < pd.ty + pd.dh) continue;
					for (int my = 0; my < 4; my += 2) for (int mx = 0; mx < 4; mx += 2) {
						if (!terrain_.walkable(tx * 4 + mx, ty * 4 + my)) continue;
						uint8_t c[3]; tile_sample((tx * 4 + mx + 0.5) * 8.0, (ty * 4 + my + 0.5) * 8.0, c);
						gr += c[0]; gg += c[1]; gb += c[2]; ++gn; gsamples.push_back({c[0], c[1], c[2]});
					}
				}
			if (gn == 0) { gr = avg_[0]; gg = avg_[1]; gb = avg_[2]; } else { gr /= gn; gg /= gn; gb /= gn; }
			double spread = 24.0;
			if (!gsamples.empty()) {
				double s = 0; for (auto& g : gsamples) s += std::fabs(g[0] - gr) + std::fabs(g[1] - gg) + std::fabs(g[2] - gb);
				spread = std::max(18.0, std::min(65.0, s / gsamples.size()));
			}
			// Sample half-HD RGB of all tiles in the doodad's cv5 block.
			std::vector<uint8_t> rgb((size_t)W * H * 3);
			for (int r = 0; r < pd.dh; ++r) for (int c = 0; c < pd.dw; ++c) {
				size_t mt = pd.megatiles[(size_t)r * pd.dw + c];
				for (int y = 0; y < 64; ++y) for (int x = 0; x < 64; ++x) {
					uint8_t t[3]; tiles_->sample(mt, x * 2 + 1, y * 2 + 1, t);
					size_t o = ((size_t)(r * 64 + y) * W + (c * 64 + x)) * 3;
					rgb[o] = t[0]; rgb[o + 1] = t[1]; rgb[o + 2] = t[2];
				}
			}
			// For each minitile column, find the southernmost and northernmost obstacle minitile (oblique tops project north).
			std::vector<int> col_lo(mw, mh), col_hi(mw, -1);
			for (int my = 0; my < mh; ++my) for (int mx = 0; mx < mw; ++mx) if (pd.obs_mask[(size_t)my * mw + mx]) {
				col_lo[mx] = std::min(col_lo[mx], my); col_hi[mx] = std::max(col_hi[mx], my);
			}
			std::vector<uint8_t> fg((size_t)W * H, 0);
			const double thr_in = std::max(28.0, spread * 1.45), thr_out = std::max(46.0, spread * 2.2);
			for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
				int mx = x / 16, my = y / 16;
				bool obs = pd.obs_mask[(size_t)my * mw + mx] != 0;
				bool interior = obs && mx > 0 && my > 0 && mx + 1 < mw && my + 1 < mh
					&& pd.obs_mask[(size_t)my * mw + mx - 1] && pd.obs_mask[(size_t)my * mw + mx + 1]
					&& pd.obs_mask[(size_t)(my - 1) * mw + mx] && pd.obs_mask[(size_t)(my + 1) * mw + mx];
				bool north_of_obs = !obs && col_hi[mx] >= 0 && my < col_hi[mx];
				size_t o = ((size_t)y * W + x) * 3;
				double diff = std::fabs(rgb[o] - gr) + std::fabs(rgb[o + 1] - gg) + std::fabs(rgb[o + 2] - gb);
				if (interior || (obs && diff > thr_in) || (north_of_obs && diff > thr_out)) fg[(size_t)y * W + x] = 1;
			}
			// Keep only 4-connected foreground components anchored in the unwalkable obstacle footprint.
			std::vector<int> comp((size_t)W * H, -1); std::vector<int> stack;
			std::vector<uint8_t> keep((size_t)W * H, 0);
			int cid = 0;
			for (int y0 = 0; y0 < H; ++y0) for (int x0 = 0; x0 < W; ++x0) {
				size_t p0 = (size_t)y0 * W + x0;
				if (!fg[p0] || comp[p0] >= 0) continue;
				int id = cid++; int obs_px = 0; std::vector<size_t> pts;
				stack.push_back((int)p0); comp[p0] = id;
				while (!stack.empty()) {
					int p = stack.back(); stack.pop_back(); pts.push_back((size_t)p);
					int px = p % W, py = p / W;
					if (pd.obs_mask[(size_t)(py / 16) * mw + (px / 16)]) ++obs_px;
					const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
					for (int k = 0; k < 4; ++k) {
						int nx = px + dx[k], ny = py + dy[k];
						if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
						size_t np = (size_t)ny * W + nx;
						if (fg[np] && comp[np] < 0) { comp[np] = id; stack.push_back((int)np); }
					}
				}
				if (obs_px >= 24 && (int)pts.size() >= 64) for (size_t p : pts) keep[p] = 1;
			}
			// Fill 1-px interior pinholes and compute tight bounding box.
			std::vector<uint8_t> closed = keep;
			int bx0 = W, bx1 = 0, by0 = H, by1 = 0, count = 0;
			for (int y = 1; y + 1 < H; ++y) for (int x = 1; x + 1 < W; ++x) {
				size_t p = (size_t)y * W + x;
				if (!keep[p] && (keep[p - 1] + keep[p + 1] + keep[p - W] + keep[p + W]) >= 3) closed[p] = 1;
			}
			for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) if (closed[(size_t)y * W + x]) {
				bx0 = std::min(bx0, x); bx1 = std::max(bx1, x + 1); by0 = std::min(by0, y); by1 = std::max(by1, y + 1); ++count;
			}
			int cw = bx1 - bx0, ch = by1 - by0;
			if (cw < 16 || ch < 16 || count < 128) continue;
			DoodadQuad dq;
			dq.cx = pd.cx; dq.cy = pd.cy; dq.base_h = pd.base_h;
			dq.w = cw; dq.h = ch;
			dq.w_world = cw * 0.5; dq.h_world = ch * 0.5;
			pd.art_w = (float)dq.w_world; pd.art_h = (float)dq.h_world;
			dq.px.assign((size_t)cw * ch, 0);
			for (int y = 0; y < ch; ++y) for (int x = 0; x < cw; ++x) {
				int sx = bx0 + x, sy = by0 + y; size_t p = (size_t)sy * W + sx;
				if (!closed[p]) continue;
				bool edge = sx == 0 || sy == 0 || sx + 1 == W || sy + 1 == H || !closed[p - 1] || !closed[p + 1] || !closed[p - W] || !closed[p + W];
				uint32_t a = edge ? 185u : 255u;
				dq.px[(size_t)y * cw + x] = a << 24 | (uint32_t)rgb[p * 3] << 16 | (uint32_t)rgb[p * 3 + 1] << 8 | rgb[p * 3 + 2];
			}
			doodad_quads_.push_back(std::move(dq));
		}
	}
	void draw_doodad(const DoodadQuad& dq, double depth, double sxc, const View& v, uint32_t* fb, int xa, int xb, float* szbuf, int bw) const {
		double base = v.horizon + (v.eye_h - dq.base_h) * v.proj / depth;
		Draw d{}; d.wpx = dq.w_world * v.proj / depth; d.hpx = dq.h_world * v.proj / depth;
		d.x0 = (int)(sxc - d.wpx * 0.5); d.x1 = (int)(sxc + d.wpx * 0.5);
		d.y0 = (int)(base - d.hpx); d.y1 = (int)base;
		clamp_draw(d, true);
		int x0 = std::max(xa, d.x0), x1 = std::min(xb, d.x1), y0 = std::max(0, d.y0), y1 = std::min(H_, d.y1);
		if (x0 >= x1 || y0 >= y1) return;
		const double maxd = p_.view_dist, inv_maxd = 1.0 / maxd, fog_from = 0.4 * maxd, inv_fog = 1.0 / (0.6 * maxd);
		const double fdim = fog_.empty() ? 1.0 : (double)fog_at(dq.cx, dq.cy);
		const double shade = (1.0 - 0.4 * std::min(1.0, depth * inv_maxd)) * fdim;
		const double fog_f = depth <= fog_from ? 0.0 : std::min(1.0, (depth - fog_from) * inv_fog);
		for (int x = x0; x < x1; ++x) {
			double u = (x - d.x0 + 0.5) / std::max(1.0, d.wpx);
			int tx = std::max(0, std::min(dq.w - 1, (int)(u * dq.w)));
			for (int y = y0; y < y1; ++y) {
				size_t si = (size_t)y * bw + (x - xa);
				if (depth > szbuf[si]) continue;
				double vv = (y - d.y0 + 0.5) / std::max(1.0, d.hpx);
				int ty = std::max(0, std::min(dq.h - 1, (int)(vv * dq.h)));
				uint32_t c = dq.px[(size_t)ty * dq.w + tx];
				int a = (int)(c >> 24); if (a < 128) continue;
				double r = ((c >> 16) & 255) * shade, g = ((c >> 8) & 255) * shade, b = (c & 255) * shade;
				if (fog_f > 0) { double k = 1.0 - fog_f; r = r * k + sky_.fog[0] * fog_f; g = g * k + sky_.fog[1] * fog_f; b = b * k + sky_.fog[2] * fog_f; }
				uint32_t& out = fb[(size_t)y * W_ + x];
				if (a < 240) out = alpha_blend(r, g, b, a, out);
				else { out = pack(r, g, b); szbuf[si] = (float)depth; }
			}
		}
	}
	static uint32_t pack(double r, double g, double b) { return 0xFF000000u | ((uint32_t)std::min(255.0, std::max(0.0, r)) << 16) | ((uint32_t)std::min(255.0, std::max(0.0, g)) << 8) | (uint32_t)std::min(255.0, std::max(0.0, b)); }

	// Project a horizontal floor rectangle [cx-hw..cx+hw] x [cy-hd..cy+hd] at height flh onto screen bounds,
	// clipping against the near plane d >= 2.0 so decals right beneath the camera never clip out.
	bool project_floor_quad(const Camera& cam, const View& v, double cx, double cy, double hw, double hd, double flh,
	                        double h_pad, int& x0, int& x1, int& y0, int& y1) const {
		struct Pt { double u, d; };
		const double ox[4] = {-hw, hw, hw, -hw}, oy[4] = {-hd, -hd, hd, hd};
		Pt in[4], clipped[8];
		for (int i = 0; i < 4; ++i) {
			double px = cx + ox[i] - cam.x, py = cy + oy[i] - cam.y;
			in[i] = {-px * v.diry + py * v.dirx, px * v.dirx + py * v.diry};
		}
		const double near_d = 2.0;
		int n = 0;
		for (int i = 0; i < 4; ++i) {
			const Pt& a = in[i], &b = in[(i + 1) & 3];
			bool ia = a.d >= near_d, ib = b.d >= near_d;
			if (ia) clipped[n++] = a;
			if (ia != ib) {
				double t = (near_d - a.d) / (b.d - a.d);
				clipped[n++] = {a.u + (b.u - a.u) * t, near_d};
			}
		}
		if (n == 0) return false;
		x0 = W_; x1 = 0; y0 = H_; y1 = 0;
		for (int i = 0; i < n; ++i) {
			double sx = W_ / 2.0 + clipped[i].u / clipped[i].d * v.proj;
			double sy_lo = v.horizon + (v.eye_h - (flh + h_pad)) * v.proj / clipped[i].d;
			double sy_hi = v.horizon + (v.eye_h - (flh - h_pad)) * v.proj / clipped[i].d;
			x0 = std::min(x0, (int)std::floor(sx)); x1 = std::max(x1, (int)std::ceil(sx) + 1);
			y0 = std::min(y0, (int)std::floor(std::min(sy_lo, sy_hi)));
			y1 = std::max(y1, (int)std::ceil(std::max(sy_lo, sy_hi)) + 1);
		}
		if (x1 <= 0 || x0 >= W_ || y1 <= 0 || y0 >= H_) return false;
		x0 = std::max(0, x0); x1 = std::min(W_, x1); y0 = std::max(0, y0); y1 = std::min(H_, y1);
		return x0 < x1 && y0 < y1;
	}

	// Project visible ground-level color decals (blood splatters, corpses, rubble) once per frame.
	void prepare_decals(const Camera& cam, const View& v) {
		pdecals_.clear();
		const double max_d = std::min(p_.view_dist, 1800.0);
		for (const GroundDecal& dec : decals_) {
			if (!dec.sp) continue;
			double rx = dec.x - cam.x, ry = dec.y - cam.y, depth = rx * v.dirx + ry * v.diry;
			double rad = std::hypot(dec.hw, dec.hd);
			if (depth < -rad || depth > max_d) continue;
			double flh = terrain_.floor_height(dec.x, dec.y);
			int x0, x1, y0, y1;
			if (!project_floor_quad(cam, v, dec.x, dec.y, dec.hw, dec.hd, flh, 12.0, x0, x1, y0, y1)) continue;
			pdecals_.push_back({&dec, depth, flh, x0, x1, y0, y1});
		}
	}
	void draw_decals(const Camera& cam, const View& v, uint32_t* fb, int xa, int xb) const {
		const double inv_maxd = 1.0 / p_.view_dist, fog_from = 0.4 * p_.view_dist, inv_fog = 1.0 / (0.6 * p_.view_dist);
		for (const PDecal& pd : pdecals_) {
			int x0 = std::max(xa, pd.x0), x1 = std::min(xb, pd.x1);
			if (x0 >= x1) continue;
			const GroundDecal& dec = *pd.dec;
			const auto& fr = dec.sp->frames[dec.frame];
			const double d_tol = std::hypot(dec.hw, dec.hd) + 48.0, inv_2hw = 0.5 / dec.hw, inv_2hd = 0.5 / dec.hd;
			double pc[3]; player_rgb(dec.owner, pc);
			for (int sx = x0; sx < x1; ++sx) {
				double camx = 2.0 * sx / W_ - 1.0, rdx = v.dirx + v.planex * camx, rdy = v.diry + v.planey * camx;
				for (int sy = pd.y0; sy < pd.y1; ++sy) {
					size_t i = (size_t)sy * W_ + sx;
					float d = zbuf_[i];
					if (d >= kFar || std::fabs(d - pd.depth) > d_tol) continue;
					double wx = cam.x + rdx * d, wy = cam.y + rdy * d;
					double dx = wx - dec.x, dy = wy - dec.y;
					if (std::fabs(dx) > dec.hw || std::fabs(dy) > dec.hd) continue;
					if (std::fabs(terrain_.floor_height(wx, wy) - pd.flh) > 24.0) continue;
					double u = dx * inv_2hw + 0.5, vv = dy * inv_2hd + 0.5;
					if (dec.flip) u = 1.0 - u;
					uint8_t t[4]; int m = 0;
					sample_smooth(*dec.sp, fr, u, vv, true, t, m);
					if (t[3] < 12) continue;
					double r = t[0], g = t[1], b = t[2];
					if (dec.owner >= 0 && dec.owner < 8 && m) {
						double km = m / 255.0, lum = (0.3 * r + 0.59 * g + 0.11 * b) / 255.0 * 1.6;
						r = r * (1 - km) + pc[0] * lum * km;
						g = g * (1 - km) + pc[1] * lum * km;
						b = b * (1 - km) + pc[2] * lum * km;
					}
					double shade = (1.0 - 0.4 * std::min(1.0, d * inv_maxd)) * dec.dim;
					if (d <= fog_from) {
						r *= shade; g *= shade; b *= shade;
					} else {
						double f = std::min(1.0, (d - fog_from) * inv_fog), k = shade * (1.0 - f);
						r = r * k + sky_.fog[0] * f; g = g * k + sky_.fog[1] * f; b = b * k + sky_.fog[2] * f;
					}
					fb[i] = alpha_blend(r, g, b, t[3], fb[i]);
				}
			}
		}
	}

	// Project visible floor shadows once per frame; draw_shadows darkens terrain pixels whose world point lands in them.
	void prepare_shadows(const Camera& cam, const View& v) {
		pshadows_.clear();
		const double max_sh = std::min(p_.view_dist, 1200.0);
		for (const ShadowDecal& sh : shadows_) {
			if (!sh.sp) continue;
			double rx = sh.x - cam.x, ry = sh.y - cam.y, depth = rx * v.dirx + ry * v.diry;
			double rad = std::hypot(sh.hw, sh.hd);
			if (depth < -rad || depth > max_sh) continue;
			double flh = terrain_.floor_height(sh.x, sh.y);
			int x0, x1, y0, y1;
			if (!project_floor_quad(cam, v, sh.x, sh.y, sh.hw, sh.hd, flh, 8.0, x0, x1, y0, y1)) continue;
			pshadows_.push_back({&sh, depth, flh, x0, x1, y0, y1});
		}
	}
	void draw_shadows(const Camera& cam, const View& v, uint32_t* fb, int xa, int xb) const {
		for (const PShadow& ps : pshadows_) {
			int x0 = std::max(xa, ps.x0), x1 = std::min(xb, ps.x1);
			if (x0 >= x1) continue;
			const ShadowDecal& sh = *ps.dec;
			const auto& fr = sh.sp->frames[sh.frame];
			const double d_tol = std::hypot(sh.hw, sh.hd) + 32.0, inv_2hw = 0.5 / sh.hw, inv_2hd = 0.5 / sh.hd;
			for (int sx = x0; sx < x1; ++sx) {
				double camx = 2.0 * sx / W_ - 1.0, rdx = v.dirx + v.planex * camx, rdy = v.diry + v.planey * camx;
				for (int sy = ps.y0; sy < ps.y1; ++sy) {
					size_t i = (size_t)sy * W_ + sx;
					float d = zbuf_[i];
					if (d >= kFar || std::fabs(d - ps.depth) > d_tol) continue;
					double wx = cam.x + rdx * d, wy = cam.y + rdy * d;
					double dx = wx - sh.x, dy = wy - sh.y;
					if (std::fabs(dx) > sh.hw || std::fabs(dy) > sh.hd) continue;
					if (std::fabs(terrain_.floor_height(wx, wy) - ps.flh) > 16.0) continue;
					double u = dx * inv_2hw + 0.5, vv = dy * inv_2hd + 0.5;
					if (sh.flip) u = 1.0 - u;
					int tx = fr.x + std::max(0, std::min(fr.w - 1, (int)(u * fr.w)));
					int ty = fr.y + std::max(0, std::min(fr.h - 1, (int)(vv * fr.h)));
					uint8_t t[4]; sh.sp->texel(tx, ty, t);
					if (t[3] < 24) continue;
					double k = 1.0 - sh.strength * (t[3] / 255.0);
					uint32_t c = fb[i];
					fb[i] = pack(((c >> 16) & 255) * k, ((c >> 8) & 255) * k, (c & 255) * k);
				}
			}
		}
	}

	int id_at(int x, int y) const { if (idbuf_.empty()) return -1; x = std::max(0, std::min(W_ - 1, x)); y = std::max(0, std::min(H_ - 1, y)); return idbuf_[(size_t)y * W_ + x]; }

	// Models: transform every drawn triangle to the screen once per frame (back faces culled, clipped at the near plane).
	void prepare_models(const Camera& cam, const unit_t* hide, const View& v) {
		tris_.clear();
		struct Inst { const M3Model* m; double x, y, alt, s, yaw; int id, owner; double dim; int anim_seq; float anim_ms; };
		std::vector<Inst> inst;
		for (size_t i = 0; i < units_.size(); ++i) if (units_[i].model && (!hide || units_[i].ptr != hide))
			inst.push_back({units_[i].model, units_[i].x, units_[i].y, units_[i].altitude, units_[i].mscale, units_[i].myaw, (int)i, units_[i].owner, units_[i].dim, units_[i].anim_seq, units_[i].anim_ms});
		for (auto& sm : statics_) inst.push_back({sm.m, sm.x, sm.y, 0.0, sm.scale, sm.yaw, -2, sm.owner, 1.0, -1, 0.0f});
		// cull whole models behind the camera, beyond the view distance or outside the view
		inst.erase(std::remove_if(inst.begin(), inst.end(), [&](const Inst& in) {
			const M3Model& m = *in.m; double r = in.s * std::max({std::fabs(m.lo[0]), std::fabs(m.hi[0]), std::fabs(m.lo[1]), std::fabs(m.hi[1]), std::fabs(m.hi[2])}) * 1.5;
			double dx = in.x - cam.x, dy = in.y - cam.y, depth = dx * v.dirx + dy * v.diry;
			if (depth < -r || depth > p_.view_dist + r) return true;
			double lat = -dx * v.diry + dy * v.dirx; return std::fabs(lat) > (depth + r) * (W_ / 2.0) / v.proj + r;
		}), inst.end());
		if (inst.empty()) return;
		struct CV { double lat, up, depth, u, v, l; };
		const double near = 2.0, L[3] = {-0.35, 0.55, 0.76}; // light from the south-west, above (map axes: x east, y south, up)
		auto build = [&](const Inst& in, std::vector<CV>& cv, std::vector<STri>& out) {
			const M3Model& m = *in.m; double cs = std::cos(in.yaw), sn = std::sin(in.yaw), ground = terrain_.floor_height(in.x, in.y) + in.alt, s = in.s;
			std::vector<M3Model::Mat4> skin;
			const bool skinned = in.anim_seq >= 0 && m.has_skeleton();
			if (skinned) m.evaluate_skin(in.anim_seq, in.anim_ms, skin);
			cv.resize(m.verts.size());
			for (size_t k = 0; k < m.verts.size(); ++k) { // each vertex once: skin (when animated) and transform to camera space
				const M3Model::Vertex& p = m.verts[k];
				float vx = p.x, vy = p.y, vz = p.z, vnx = p.nx, vny = p.ny, vnz = p.nz;
				if (skinned) {
					vx = vy = vz = vnx = vny = vnz = 0;
					for (int b = 0; b < 4; ++b) {
						float w = p.weight[b]; if (w <= 0) continue;
						const M3Model::Mat4& M = skin[p.bone[b]];
						vx += w * (M.m[0]*p.x + M.m[1]*p.y + M.m[2]*p.z + M.m[3]);
						vy += w * (M.m[4]*p.x + M.m[5]*p.y + M.m[6]*p.z + M.m[7]);
						vz += w * (M.m[8]*p.x + M.m[9]*p.y + M.m[10]*p.z + M.m[11]);
						vnx += w * (M.m[0]*p.nx + M.m[1]*p.ny + M.m[2]*p.nz);
						vny += w * (M.m[4]*p.nx + M.m[5]*p.ny + M.m[6]*p.nz);
						vnz += w * (M.m[8]*p.nx + M.m[9]*p.ny + M.m[10]*p.nz);
					}
				}
				double mx = vx * s, my = -vy * s; // SC2's y points north, the map's south
				double wx = in.x + mx * cs - my * sn, wy = in.y + mx * sn + my * cs, wh = ground + vz * s;
				double nx = vnx * cs + vny * sn, ny = vnx * sn - vny * cs, nz = vnz, nl = std::sqrt(nx * nx + ny * ny + nz * nz);
				double dx = wx - cam.x, dy = wy - cam.y;
				cv[k] = CV{-dx * v.diry + dy * v.dirx, wh - v.eye_h, dx * v.dirx + dy * v.diry, p.u, p.v, (0.55 + 0.6 * std::max(0.0, (nx * L[0] + ny * L[1] + nz * L[2]) / std::max(1e-6, nl))) * in.dim};
			}
			for (const M3Model::Batch& b : m.batches) {
				const M3Texture* tex = b.tex >= 0 ? &m.tex[b.tex] : nullptr; const M3Texture* emis = b.emis >= 0 ? &m.tex[b.emis] : nullptr;
				for (uint32_t i = b.first; i + 2 < b.first + b.count; i += 3) {
					const CV* c[3] = {&cv[m.idx[i]], &cv[m.idx[i + 1]], &cv[m.idx[i + 2]]};
					if (c[0]->depth < near && c[1]->depth < near && c[2]->depth < near) continue;
					CV poly[4]; int n = 0;
					if (c[0]->depth >= near && c[1]->depth >= near && c[2]->depth >= near) { poly[0] = *c[0]; poly[1] = *c[1]; poly[2] = *c[2]; n = 3; }
					else for (int k = 0; k < 3; ++k) { // clip against the near plane (a triangle becomes up to a quad)
						const CV& a = *c[k]; const CV& e = *c[(k + 1) % 3];
						if (a.depth >= near) poly[n++] = a;
						if ((a.depth >= near) != (e.depth >= near) && n < 4) {
							double t = (near - a.depth) / (e.depth - a.depth);
							poly[n++] = CV{a.lat + (e.lat - a.lat) * t, a.up + (e.up - a.up) * t, near, a.u + (e.u - a.u) * t, a.v + (e.v - a.v) * t, a.l + (e.l - a.l) * t};
						}
					}
					for (int k = 1; k + 1 < n; ++k) {
						STri t{}; const CV* q[3] = {&poly[0], &poly[k], &poly[k + 1]};
						for (int j = 0; j < 3; ++j) {
							double iz = 1.0 / q[j]->depth;
							t.x[j] = (float)(W_ / 2.0 + q[j]->lat * iz * v.proj); t.y[j] = (float)(v.horizon - q[j]->up * iz * v.proj);
							t.iz[j] = (float)iz; t.uz[j] = (float)(q[j]->u * iz); t.vz[j] = (float)(q[j]->v * iz); t.l[j] = (float)q[j]->l;
						}
						double area = (t.x[1] - t.x[0]) * (t.y[2] - t.y[0]) - (t.x[2] - t.x[0]) * (t.y[1] - t.y[0]);
						if (area == 0 || (!b.two_sided && area > 0)) continue; // back face (SC2 winds front faces this way after the y flip)
						t.minx = std::min({t.x[0], t.x[1], t.x[2]}); t.maxx = std::max({t.x[0], t.x[1], t.x[2]});
						float miny = std::min({t.y[0], t.y[1], t.y[2]}), maxy = std::max({t.y[0], t.y[1], t.y[2]});
						if (t.maxx < 0 || t.minx >= W_ || maxy < 0 || miny >= H_) continue;
						if ((int)std::floor(t.maxx - 0.5f) < (int)std::ceil(t.minx - 0.5f) && t.maxx - t.minx < 1) { // narrower than a pixel centre column
							if (std::floor(t.minx + 0.5f) == std::floor(t.maxx + 0.5f) && std::floor(t.minx - 0.5f) == std::floor(t.maxx - 0.5f)) continue;
						}
						t.tex = tex; t.emis = emis; t.emis_mult = b.emis_mult; t.alpha_test = b.alpha_test; t.two_sided = b.two_sided; t.id = in.id; t.owner = in.owner;
						t.fb_r = m.fallback_rgb[0]; t.fb_g = m.fallback_rgb[1]; t.fb_b = m.fallback_rgb[2];
						out.push_back(t);
					}
				}
			}
		};
		unsigned n = std::max(1u, std::min<unsigned>((unsigned)inst.size(), std::min(12u, std::thread::hardware_concurrency())));
		std::vector<std::vector<STri>> parts(n); std::vector<std::vector<CV>> cvs(n);
		auto work = [&](unsigned t) { for (size_t i = t; i < inst.size(); i += n) build(inst[i], cvs[t], parts[t]); };
		if (n == 1) work(0);
		else { std::vector<std::thread> th; for (unsigned t = 0; t < n; ++t) th.emplace_back(work, t); for (auto& t : th) t.join(); }
		size_t total = 0; for (auto& p : parts) total += p.size();
		tris_.reserve(total); for (auto& p : parts) tris_.insert(tris_.end(), p.begin(), p.end());
	}
	// Rasterise the prepared triangles into columns xa..xb: perspective-correct texture, depth tested and written.
	void raster_models(const View& v, uint32_t* fb, int xa, int xb) {
		const double maxd = p_.view_dist, inv_maxd = 1.0 / maxd, fog_from = 0.4 * maxd, inv_fog = 1.0 / (0.6 * maxd);
		for (const STri& t : tris_) {
			if (t.maxx < xa || t.minx >= xb) continue;
			float area = (t.x[1] - t.x[0]) * (t.y[2] - t.y[0]) - (t.x[2] - t.x[0]) * (t.y[1] - t.y[0]);
			float ia = 1.0f / area;
			int x0 = std::max(xa, (int)std::floor(t.minx)), x1 = std::min(xb - 1, (int)std::ceil(t.maxx));
			int y0 = std::max(0, (int)std::floor(std::min({t.y[0], t.y[1], t.y[2]}))), y1 = std::min(H_ - 1, (int)std::ceil(std::max({t.y[0], t.y[1], t.y[2]})));
			double pc[3]; player_rgb(t.owner, pc);
			// barycentrics as linear functions of the pixel centre: w0 = a0 x + b0 y + c0 (w1 likewise, w2 = 1 - w0 - w1)
			const float a0 = -(t.y[2] - t.y[1]) * ia, b0 = (t.x[2] - t.x[1]) * ia, c0 = ((t.y[2] - t.y[1]) * t.x[1] - (t.x[2] - t.x[1]) * t.y[1]) * ia;
			const float a1 = -(t.y[0] - t.y[2]) * ia, b1 = (t.x[0] - t.x[2]) * ia, c1 = ((t.y[0] - t.y[2]) * t.x[2] - (t.x[0] - t.x[2]) * t.y[2]) * ia;
			for (int py = y0; py <= y1; ++py) {
				const float fy = py + 0.5f, k0 = b0 * fy + c0, k1 = b1 * fy + c1;
				// the row's inside span: each w >= 0 bounds x from one side
				float xl = -1e30f, xr = 1e30f; bool empty = false;
				auto bound = [&](float a, float k) { if (a > 1e-12f) xl = std::max(xl, -k / a); else if (a < -1e-12f) xr = std::min(xr, -k / a); else if (k < 0) empty = true; };
				bound(a0, k0); bound(a1, k1); bound(-(a0 + a1), 1 - k0 - k1);
				if (empty || xl > xr) continue;
				int sx0 = std::max(x0, (int)std::ceil(xl - 0.5f)), sx1 = std::min(x1, (int)std::floor(xr - 0.5f));
				if (sx0 > sx1) continue;
				float w0 = a0 * (sx0 + 0.5f) + k0, w1 = a1 * (sx0 + 0.5f) + k1;
				for (int px = sx0; px <= sx1; ++px, w0 += a0, w1 += a1) {
					float cw0 = std::max(0.f, w0), cw1 = std::max(0.f, w1), cw2 = std::max(0.f, 1.0f - w0 - w1);
					float iz = cw0 * t.iz[0] + cw1 * t.iz[1] + cw2 * t.iz[2]; if (iz <= 0) continue;
					float d = 1.0f / iz; size_t i = (size_t)py * W_ + px;
					if (d >= zbuf_[i]) continue;
					const float w0_ = cw0, w1_ = cw1, w2_ = cw2;
					double r = t.fb_r, g = t.fb_g, b = t.fb_b;
					if (t.tex) {
						float u = (w0_ * t.uz[0] + w1_ * t.uz[1] + w2_ * t.uz[2]) * d, vv = (w0_ * t.vz[0] + w1_ * t.vz[1] + w2_ * t.vz[2]) * d;
						uint32_t c = t.tex->sample(u, vv); int a = (int)(c >> 24);
						if (t.alpha_test && a < 128) continue;
						r = (c >> 16) & 255; g = (c >> 8) & 255; b = c & 255;
						if (t.tex->has_alpha && !t.alpha_test && t.owner < 8 && a < 255) { // SC2: the diffuse alpha masks the team colour
							double k = 1.0 - a / 255.0, lum = (0.3 * r + 0.59 * g + 0.11 * b) / 255.0 * 1.6;
							r = r * (1 - k) + pc[0] * lum * k; g = g * (1 - k) + pc[1] * lum * k; b = b * (1 - k) + pc[2] * lum * k;
						}
					}
					double l = w0_ * t.l[0] + w1_ * t.l[1] + w2_ * t.l[2], shade = l * (1.0 - 0.4 * std::min(1.0, d * inv_maxd));
					if (t.emis) { // glow: added after lighting, so dark crystals and lights shine
						float u = (w0_ * t.uz[0] + w1_ * t.uz[1] + w2_ * t.uz[2]) * d, vv = (w0_ * t.vz[0] + w1_ * t.vz[1] + w2_ * t.vz[2]) * d;
						uint32_t e = t.emis->sample(u, vv); double k = std::min(2.0, std::max(0.0, (double)t.emis_mult)) / std::max(0.2, shade);
						r += ((e >> 16) & 255) * k; g += ((e >> 8) & 255) * k; b += (e & 255) * k;
					}
					if (d <= fog_from) fb[i] = pack(r * shade, g * shade, b * shade);
					else { double f = std::min(1.0, (d - fog_from) * inv_fog), k = shade * (1 - f); fb[i] = pack(r * k + sky_.fog[0] * f, g * k + sky_.fog[1] * f, b * k + sky_.fog[2] * f); }
					zbuf_[i] = d; idbuf_[i] = t.id;
				}
			}
		}
		(void)v;
	}

	static constexpr float kFar = 1e30f; // depth of sky and fog pixels
	// The nearest of the isometric grid's normals: the axes and the normals of its 2:1 diagonals.
	static void iso_snap(double nx, double ny, double& sx, double& sy) {
		static const double k = 1 / 2.2360679774997896;
		static const double dirs[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {k, 2 * k}, {-k, 2 * k}, {k, -2 * k}, {-k, -2 * k}};
		double best = -2; sx = nx; sy = ny;
		for (auto& d : dirs) { double dot = d[0] * nx + d[1] * ny; if (dot > best) { best = dot; sx = d[0]; sy = d[1]; } }
	}
	float depth_at(int x, int y) const { if (zbuf_.empty()) return kFar; /* before the first render() */ x = std::max(0, std::min(W_ - 1, x)); y = std::max(0, std::min(H_ - 1, y)); return zbuf_[(size_t)y * W_ + x]; }

	// One screen column: march the ray through the heightfield front to back. A cell's top is drawn where it lies below
	// the eye, its front face where it rises above the cell before; `top` is the highest row drawn so far, so nearer
	// terrain hides what is behind it. Rays go on past cliffs up to view_dist: high ground shows its faces at full
	// height from below, and low ground shows from above. Every pixel gets its depth (zbuf_) for sprites and picking.
	void column(const Camera& cam, int sx, const View& v, uint32_t* fb) {
		double camx = 2.0 * sx / W_ - 1.0, rdx = v.dirx + v.planex * camx, rdy = v.diry + v.planey * camx;
		double gx = cam.x / kCell, gy = cam.y / kCell;
		int mx = (int)std::floor(gx), my = (int)std::floor(gy);
		double ddx = rdx == 0 ? 1e30 : std::fabs(1.0 / rdx), ddy = rdy == 0 ? 1e30 : std::fabs(1.0 / rdy);
		int stx = rdx < 0 ? -1 : 1, sty = rdy < 0 ? -1 : 1;
		double sdx = (rdx < 0 ? gx - mx : mx + 1.0 - gx) * ddx, sdy = (rdy < 0 ? gy - my : my + 1.0 - gy) * ddy;
		const double eh = v.eye_h, proj = v.proj, hz = v.horizon, maxd = p_.view_dist;
		auto row_at = [&](double d, double h) { return hz + (eh - h) * proj / std::max(d, 0.5); };
		auto first_row = [](double r) { return (int)std::ceil(r - 0.5); }; // first pixel row whose centre is at or below r
		int top = H_;
		const double inv_maxd = 1.0 / maxd, fog_from = 0.4 * maxd, inv_fog = 1.0 / (0.6 * maxd);
		const bool fog = !fog_.empty(); // fog of war (distance fog is the other one, below)
		auto put = [&](int sy, double d, double r, double g, double b) { // distance shading, then fog toward the horizon colour
			double shade = 1.0 - 0.4 * std::min(1.0, d * inv_maxd);
			size_t i = (size_t)sy * W_ + sx;
			if (d <= fog_from) fb[i] = pack(r * shade, g * shade, b * shade);
			else {
				double f = std::min(1.0, (d - fog_from) * inv_fog), k = shade * (1 - f);
				fb[i] = pack(r * k + sky_.fog[0] * f, g * k + sky_.fog[1] * f, b * k + sky_.fog[2] * f);
			}
			zbuf_[i] = (float)d;
		};
		// A cell's top between ray distances d0..d1, rising linearly h0 -> h1 (floors slope on ramps). Each row's distance
		// is solved exactly on that line; seen from behind (farther points lower on screen) it is not drawn.
		auto surface = [&](double h0, double h1, double d0, double d1) {
			d0 = std::max(d0, 0.5); if (d1 <= d0) return;
			double ra = row_at(d0, h0), rb = row_at(d1, h1);
			if (rb >= ra) return;
			double k = (h1 - h0) / (d1 - d0);
			int r0 = std::max(0, first_row(rb)), r1 = std::min(top, first_row(ra));
			for (int sy = r0; sy < r1; ++sy) {
				double den = sy + 0.5 - hz + k * proj; if (den <= 1e-9) continue;
				double d = std::max(d0, std::min(d1, (eh - h0 + k * d0) * proj / den));
				double px = cam.x + rdx * d, py = cam.y + rdy * d; uint8_t t[3]; world_sample(px, py, t);
				double k = outside_px(px, py) ? kOutside : 1.0; if (fog) k *= fog_at(px, py);
				put(sy, d, t[0] * k, t[1] * k, t[2] * k);
			}
			if (r0 < r1) top = r0;
		};
		// A face rising h0 -> h1 at distance d; (nx, ny) is its outward normal (toward the camera). band_px > 0: a block
		// cliff's wall at the walkable edge, whose face is the band in front of it: StarCraft paints the face from the top
		// edge (at the wall) down to the foot (band_px out).
		auto face = [&](double h0, double h1, double d, double nx, double ny, double band_px) {
			double rt = row_at(d, h1), rb = row_at(d, h0);
			int r0 = std::max(0, first_row(rt)), r1 = std::min(top, first_row(rb));
			if (r0 >= r1) return;
			double hx = cam.x + rdx * d, hy = cam.y + rdy * d, light = (0.8 + 0.2 * ny + 0.05 * nx) * (fog ? fog_at(hx, hy) : 1.0); // the art is lit for south-facing faces
			double snx, sny; iso_snap(nx, ny, snx, sny);
			for (int sy = r0; sy < r1; ++sy) {
				double hp = h0 + (h1 - h0) * (rb - (sy + 0.5)) / std::max(1e-6, rb - rt); // terrain height at this pixel
				// StarCraft paints a face onto the ground beside its foot: the art is read inward (along the face normal
				// snapped to the isometric directions, so every cell along a straight wall reads it the same way), across the
				// whole band for a cliff, one art px per height px for other blocks.
				double f = (hp - h0) / std::max(1e-6, h1 - h0), into = (band_px > 0 ? -(1 - f) * band_px : hp - h0) + 0.5;
				uint8_t t[3]; world_sample(hx - snx * into, hy - sny * into, t);
				double k = (0.62 + 0.38 * f) * light * (outside_px(hx, hy) ? kOutside : 1.0); // darker at the foot
				put(sy, d, t[0] * k, t[1] * k, t[2] * k);
			}
			top = r0;
		};
		// Draw cell (cx,cy) between ray parameters ta..tb (cell units); a split cell is two pieces with its wall between.
		// Returns the drawn height where the ray leaves the cell.
		auto mirrored = [&](int cx, int cy) -> const Terrain::Cell& { return terrain_.at(mirror_index(cx, terrain_.w), mirror_index(cy, terrain_.h)); };
		auto span = [&](int cx, int cy, double ta, double tb) -> double {
			bool out = cx < 0 || cy < 0 || cx >= terrain_.w || cy >= terrain_.h;
			const Terrain::Cell& cell = out ? mirrored(cx, cy) : terrain_.at(cx, cy);
			if (out || (cell.flags & Terrain::flat)) { surface(cell.h, cell.h, ta * kCell, tb * kCell); return cell.h; } // the mirror is drawn flat-topped
			double ua = gx + rdx * ta - cx, va = gy + rdy * ta - cy, ub = gx + rdx * tb - cx, vb = gy + rdy * tb - cy;
			const Terrain::Split* sp = terrain_.split(cx, cy);
			int sa = sp ? (sp->nx * ua + sp->ny * va > sp->c) : -1, sb = sp ? (sp->nx * ub + sp->ny * vb > sp->c) : -1;
			if (!sp) { // unsplit sloped surface: its resolved corners
				double h0 = terrain_.corner_at(cx, cy, ua, va), h1 = terrain_.corner_at(cx, cy, ub, vb);
				surface(h0, h1, ta * kCell, tb * kCell);
				return h1;
			}
			if (sa == sb) {
				double h0 = terrain_.side_value(cx, cy, ua, va, sa).h, h1 = terrain_.side_value(cx, cy, ub, vb, sa).h;
				surface(h0, h1, ta * kCell, tb * kCell);
				return h1;
			}
			double fa = sp->nx * ua + sp->ny * va - sp->c, fb = sp->nx * ub + sp->ny * vb - sp->c;
			double th = ta + (tb - ta) * fa / (fa - fb), uh = gx + rdx * th - cx, vh = gy + rdy * th - cy;
			double a0 = terrain_.side_value(cx, cy, ua, va, sa).h, a1 = terrain_.side_value(cx, cy, uh, vh, sa).h;
			double b0 = terrain_.side_value(cx, cy, uh, vh, sb).h, b1 = terrain_.side_value(cx, cy, ub, vb, sb).h;
			surface(a0, a1, ta * kCell, th * kCell);
			if (b0 > a1) { double s = sa == 1 ? 1 : -1; face(a1, b0, th * kCell, s * sp->nx, s * sp->ny, sp->band * kCell); } // normal toward the side we came from
			surface(b0, b1, th * kCell, tb * kCell);
			return b1;
		};
		double t_in = 0, h_last = 0; int out_steps = 0; bool left = false;
		for (int step = 0; step < 16384 && top > 0; ++step) {
			double t_out = std::min(sdx, sdy);
			double h_exit = span(mx, my, t_in, std::min(t_out, maxd / kCell)); h_last = h_exit;
			if (t_out * kCell >= maxd) break;
			int pmx = mx, pmy = my;
			if (sdx < sdy) { sdx += ddx; mx += stx; } else { sdy += ddy; my += sty; }
			bool out = mx < 0 || my < 0 || mx >= terrain_.w || my >= terrain_.h;
			if (out && ++out_steps > kMirrorCells) { left = true; t_in = t_out; break; } // the plane below takes over
			const Terrain::Cell& nc = out ? mirrored(mx, my) : terrain_.at(mx, my);
			double h_entry = (out || (nc.flags & Terrain::flat)) ? nc.h : terrain_.side_at(mx, my, gx + rdx * t_out - mx, gy + rdy * t_out - my).h;
			if (h_entry > h_exit) face(h_exit, h_entry, t_out * kCell, pmx - mx, pmy - my, out ? 0 : std::max(nc.band, terrain_.at(pmx, pmy).band) * kCell);
			t_in = t_out;
		}
		// Past the mirrored strip: a plain ground plane at the last height, in the map's average colour, fogged.
		if (left) {
			int r0 = std::max(0, first_row(row_at(maxd, h_last))), r1 = std::min(top, first_row(row_at(t_in * kCell, h_last)));
			for (int sy = r0; sy < r1; ++sy) {
				double den = sy + 0.5 - hz; if (den <= 1e-9) continue;
				double k = kOutside * (fog ? kUnexplored : 1.0);
				put(sy, std::max(t_in * kCell, (eh - h_last) * proj / den), avg_[0] * k, avg_[1] * k, avg_[2] * k);
			}
			if (r0 < r1) top = r0;
		}
		// rows nothing covered: per-tileset sky above the horizon (with world-locked stars on Space Platform / Twilight), fog below
		const double az = std::atan2(rdy, rdx);
		const int az_bin = (int)std::floor((az + 3.14159265358979323846) * 260.0);
		for (int sy = 0; sy < top; ++sy) {
			size_t i = (size_t)sy * W_ + sx;
			if (sy < hz) {
				double t = std::max(0.0, std::min(1.0, 1.0 - (hz - sy) / std::max(1.0, (double)H_ * 0.55)));
				double sr = sky_.zenith[0] + (sky_.fog[0] - sky_.zenith[0]) * t;
				double sg = sky_.zenith[1] + (sky_.fog[1] - sky_.zenith[1]) * t;
				double sb = sky_.zenith[2] + (sky_.fog[2] - sky_.zenith[2]) * t;
				if (sky_.stars > 0) {
					double elev = std::atan2(hz - sy, proj);
					int el_bin = (int)std::floor(elev * 260.0);
					uint32_t h = (uint32_t)az_bin * 374761393u ^ (uint32_t)el_bin * 668265263u;
					h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16;
					uint32_t mod = sky_.stars == 2 ? 420u : 900u;
					if (h % mod == 0) {
						double br = (140.0 + (h / mod % 115)) * (1.0 - 0.65 * t);
						double warm = ((h >> 8) & 3) == 0 ? 1.15 : 0.92;
						sr += br * warm; sg += br; sb += br * (2.0 - warm);
					}
				}
				fb[i] = pack(sr, sg, sb);
			} else {
				fb[i] = pack(sky_.fog[0], sky_.fog[1], sky_.fog[2]);
			}
			zbuf_[i] = kFar;
		}
	}
	// M6: per-tileset sky gradient and horizon fog colour (index = OpenBW tileset_index).
	struct Sky { double zenith[3], fog[3]; int stars; }; // stars: 0 none, 1 sparse (Twilight), 2 full starfield (Platform)
	static Sky sky_for(size_t tileset) {
		static const Sky table[8] = {
			{{45, 70, 120},  {145, 160, 185}, 0}, // 0 badlands: dusty blue canyon sky
			{{4, 6, 16},     {16, 22, 42},    2}, // 1 platform: deep space with starfield
			{{14, 16, 22},   {38, 42, 52},    0}, // 2 install: dark metallic interior haze
			{{32, 16, 14},   {118, 58, 36},   0}, // 3 AshWorld: smoky volcanic amber-crimson
			{{38, 72, 92},   {128, 162, 158}, 0}, // 4 Jungle: misty humid tropical sky
			{{52, 84, 132},  {196, 174, 138}, 0}, // 5 Desert: arid warm horizon
			{{72, 98, 136},  {182, 200, 218}, 0}, // 6 Ice: crisp pale arctic sky
			{{14, 12, 38},   {66, 52, 98},    1}, // 7 Twilight: deep Protoss violet dusk
		};
		return table[tileset % 8];
	}
	Sky sky_ = sky_for(0);
	static constexpr double kOutside = 0.55;           // brightness of the mirrored world beyond the map edge
	static constexpr int kMirrorCells = 96;            // how far rays draw the mirror past the edge (cells) before the plain plane


	View view(const Camera& cam) const {
		const double PI = 3.14159265358979323846, fov = p_.fov * PI / 180.0, hd = cam.heading * PI / 180.0;
		View v; v.dirx = std::cos(hd); v.diry = std::sin(hd);
		v.planex = -v.diry * std::tan(fov / 2); v.planey = v.dirx * std::tan(fov / 2);
		v.proj = (W_ / 2.0) / std::tan(fov / 2); v.horizon = H_ / 2.0 + cam.pitch;
		v.eye_h = p_.eye_h + terrain_.floor_height(cam.x, cam.y); // the eye follows the terrain under the camera (ramps too)
		return v;
	}
	std::vector<Vis> visible(const Camera& cam, const unit_t* hide, const View& v) const {
		std::vector<Vis> vis;
		for (size_t i = 0; i < units_.size(); ++i) {
			if (hide && units_[i].ptr == hide) continue;
			double rx = units_[i].x - cam.x, ry = units_[i].y - cam.y;
			// In first-person hero view, hide friendly non-building units standing right on top of the camera so squadmates don't block the viewport.
			if (hide && units_[i].owner == hide->owner && units_[i].src && !fn_.ut_building(units_[i].src) && rx * rx + ry * ry < 20.0 * 20.0) continue;
			double depth = rx * v.dirx + ry * v.diry, lateral = rx * (-v.diry) + ry * v.dirx;
			if (depth < 4) continue;
			if (units_[i].turret_of >= 0) depth -= 1e-3; // a turret draws over its hull
			vis.push_back({depth, W_ / 2.0 + lateral / depth * v.proj, (int)i});
		}
		return vis;
	}
	// Floor height for a grounded building: anchored to its footprint so edges on uneven ground never float.
	double footprint_height(const UnitView& un) const {
		double h = terrain_.floor_height(un.x, un.y);
		if (!un.is_building || un.altitude > 0) return h;
		double r = std::min(un.r, 48.0);
		if (r >= 8.0) {
			h = std::min({h, terrain_.floor_height(un.x - r, un.y - r), terrain_.floor_height(un.x + r, un.y - r),
				terrain_.floor_height(un.x - r, un.y + r), terrain_.floor_height(un.x + r, un.y + r)});
		}
		return h;
	}
	// Close-up size clamp: prevents huge magnified billboards from blowing up fill cost when standing right next to them.
	void clamp_draw(Draw& d, bool grounded) const {
		const double max_w = W_ * 2.0, max_h = H_ * 2.0;
		if (d.wpx <= max_w && d.hpx <= max_h) return;
		double k = std::min(max_w / std::max(1.0, d.wpx), max_h / std::max(1.0, d.hpx));
		double cx = (d.x0 + d.x1) * 0.5, cy = grounded ? (double)d.y1 : (d.y0 + d.y1) * 0.5;
		d.wpx *= k; d.hpx *= k;
		d.x0 = (int)std::floor(cx - d.wpx * 0.5); d.x1 = (int)std::ceil(cx + d.wpx * 0.5);
		if (grounded) { d.y1 = (int)std::lround(cy); d.y0 = (int)std::floor(cy - d.hpx); }
		else { d.y0 = (int)std::floor(cy - d.hpx * 0.5); d.y1 = (int)std::ceil(cy + d.hpx * 0.5); }
	}
	// Alpha-weighted 2x2 bilinear sample when magnified up close (prevents dark transparent neighbours from creating fringes).
	static void sample_smooth(const AnimSprite& sp, const AnimSprite::Frame& fr, double u, double vv, bool smooth, uint8_t out[4], int& tmask) {
		if (!smooth || fr.w <= 1 || fr.h <= 1) {
			int tx = fr.x + std::max(0, std::min(fr.w - 1, (int)(u * fr.w)));
			int ty = fr.y + std::max(0, std::min(fr.h - 1, (int)(vv * fr.h)));
			sp.texel(tx, ty, out); tmask = sp.team_mask(tx, ty); return;
		}
		double fx = u * fr.w - 0.5, fy = vv * fr.h - 0.5;
		int x0 = (int)std::floor(fx), y0 = (int)std::floor(fy);
		double ax = fx - x0, ay = fy - y0;
		auto cx = [&](int x) { return fr.x + std::max(0, std::min(fr.w - 1, x)); };
		auto cy = [&](int y) { return fr.y + std::max(0, std::min(fr.h - 1, y)); };
		int xs[2] = {cx(x0), cx(x0 + 1)}, ys[2] = {cy(y0), cy(y0 + 1)};
		double ws[4] = {(1 - ax) * (1 - ay), ax * (1 - ay), (1 - ax) * ay, ax * ay};
		double r = 0, g = 0, b = 0, a = 0, wsum = 0, tm = 0;
		for (int j = 0; j < 2; ++j) for (int i = 0; i < 2; ++i) {
			uint8_t t[4]; sp.texel(xs[i], ys[j], t);
			double w = ws[j * 2 + i]; a += w * t[3];
			if (t[3] > 0) { double wa = w * t[3]; r += wa * t[0]; g += wa * t[1]; b += wa * t[2]; tm += wa * sp.team_mask(xs[i], ys[j]); wsum += wa; }
		}
		out[3] = (uint8_t)std::min(255.0, std::max(0.0, a));
		if (wsum > 0) { out[0] = (uint8_t)(r / wsum); out[1] = (uint8_t)(g / wsum); out[2] = (uint8_t)(b / wsum); tmask = (int)(tm / wsum); }
		else { out[0] = out[1] = out[2] = 0; tmask = 0; }
	}
	// Screen rectangle and frame of a unit's billboard (shared by drawing, picking and overlays).
	Draw geometry(const Camera& cam, const UnitView& un, double depth, double sxc, const View& v) const {
		const double PI = 3.14159265358979323846;
		const UnitView& hull = un.turret_of >= 0 ? units_[un.turret_of] : un; // a turret goes with its hull
		// Eye-level frames unless the view looks down on the unit steeply (from a cliff), where the original art, drawn
		// from 31 degrees above, is the truer picture. A turret is eye-level only with its hull.
		bool eye = eyelevel_ && assets_.sprite_cached(hull.image) && assets_.eyelevel_cached(hull.image) && (un.turret_of < 0 || assets_.eyelevel_cached(un.image));
		double fh = footprint_height(un);
		if (eye) eye = std::atan2(v.eye_h - (fh + un.altitude) - kEyeLevelMid, depth) < kEyeLevelMaxDeg * PI / 180;
		Draw d{}; d.sp = assets_.sprite_cached(un.image); d.frame = un.frame; d.flip = un.flip;
		if (eye && d.sp) d.sp = assets_.eyelevel_cached(un.image);
		if (d.sp && un.directional) { // OpenBW direction->frame rule, with heading relative to the camera bearing
			double bearing = std::atan2(un.x - cam.x, -(un.y - cam.y)) * 256.0 / (2 * PI);
			int rel = (((un.heading - (int)std::lround(bearing)) % 256) + 256) % 256;
			int off = (rel + 4) / 8; d.flip = false; if (off > 16) { off = 32 - off; d.flip = true; }
			d.frame = un.frame_base + off;
		}
		if (d.sp && (d.frame < 0 || d.frame >= (int)d.sp->frames.size())) d.sp = nullptr;
		const AnimSprite* hs = un.turret_of >= 0 ? (eye ? assets_.eyelevel_cached(hull.image) : assets_.sprite_cached(hull.image)) : nullptr;
		if (un.turret_of >= 0 && !hs) d.sp = nullptr;
		double base = v.horizon + (v.eye_h - (fh + un.altitude)) * v.proj / depth; // the floor (or flyer altitude) the unit stands on
		if (d.sp) {
			// Grounded units anchor each frame's lowest opaque pixel (fr.bottom) onto the floor so differences across
			// directions, animations (idle/walk/burrow/death) or transparent bottom padding never leave units hovering.
			// Flying units keep the sprite-wide median ground line so they do not jitter in mid-air.
			const auto& fr = d.sp->frames[d.frame];
			const double sf = 0.25; // HD pixels are 4x SD
			// horizontal anchor offset (world px); a mirrored frame sits at the mirror of its place in the box, as the original
			// draws it (box_w - xoff - w): a Siege Tank turret's picture is up to 7 px ahead of its pivot (the barrels)
			double cx = (fr.xoff + fr.w / 2.0 - d.sp->box_w / 2.0) * sf; if (d.flip) cx = -cx;
			int gline = un.altitude <= 0 ? fr.bottom : d.sp->ground;
			double top = (fr.yoff - gline) * sf;                         // frame top relative to the ground (negative = above)
			if (hs) { // a turret: its box centre on the hull's box centre plus the turret offset, as the original composes them,
				// for the hull frame drawn here (seen from this camera, not from the original's): OpenBW's offset table, or at
				// eye level the hull's turret point in 3D seen from 5 degrees (turret_point)
				int hoff = 0; bool hflip = hull.flip; int hframe = hull.frame;
				if (hull.directional) {
					double bearing = std::atan2(hull.x - cam.x, -(hull.y - cam.y)) * 256.0 / (2 * PI);
					int rel = (((hull.heading - (int)std::lround(bearing)) % 256) + 256) % 256;
					hoff = (rel + 4) / 8; hflip = false; if (hoff > 16) { hoff = 32 - hoff; hflip = true; }
					hframe = hull.frame_base + hoff;
				}
				double ox = un.tox, oy = un.toy;
				if (eye && un.ta_ok) {
					double h = hoff * PI / 16, se = std::sin(kEyeLevelDeg * PI / 180), ce = std::cos(kEyeLevelDeg * PI / 180);
					ox = un.ta[0] * std::cos(h) + un.ta[1] * std::sin(h);
					oy = un.ta[0] * std::sin(h) * se - un.ta[1] * std::cos(h) * se - un.ta[2] * ce;
					if (hflip) ox = -ox;
				} else if (turret_lo(hull.itype, hframe, ox, oy)) { if (hflip) ox = -ox; }
				cx += ox;
				int hg = (un.altitude <= 0 && hframe >= 0 && hframe < (int)hs->frames.size()) ? hs->frames[hframe].bottom : hs->ground;
				top = (hs->box_h / 2.0 - hg) * sf + oy + (fr.yoff - d.sp->box_h / 2.0) * sf;
			}
			double bot = top + fr.h * sf;                                // frame bottom relative to ground
			d.wpx = fr.w * sf * v.proj / depth; d.hpx = fr.h * sf * v.proj / depth;
			d.x0 = (int)(sxc + cx * v.proj / depth - d.wpx / 2);
			d.x1 = (int)(sxc + cx * v.proj / depth + d.wpx / 2);
			d.y0 = (int)(base + top * v.proj / depth);
			d.y1 = (int)(base + bot * v.proj / depth);
			if (un.turret_of < 0) clamp_draw(d, un.altitude <= 0);
		} else if (un.turret_of >= 0) { d.x0 = d.x1 = d.y0 = d.y1 = 0; // no picture: nothing
		} else { d.wpx = un.r * 2 * v.proj / depth; d.hpx = un.hgt * v.proj / depth;
			d.x0 = (int)(sxc - d.wpx / 2); d.x1 = (int)(sxc + d.wpx / 2); d.y0 = (int)(base - d.hpx); d.y1 = (int)base;
			clamp_draw(d, un.altitude <= 0); }
		return d;
	}

	// Half the colour, half what is behind: a cloaked unit the viewer sees.
	static uint32_t see_through(uint32_t c, uint32_t behind) { return 0xFF000000u | (((c & 0xFEFEFEu) >> 1) + ((behind & 0xFEFEFEu) >> 1)); }
	static uint32_t alpha_blend(double r, double g, double b, int a, uint32_t behind) {
		double k = a / 255.0, ik = 1.0 - k;
		return pack(r * k + ((behind >> 16) & 255) * ik, g * k + ((behind >> 8) & 255) * ik, b * k + (behind & 255) * ik);
	}
	void sprite(const Camera& cam, const UnitView& un, double depth, double sxc, const View& v, uint32_t* fb, int xa, int xb, float* szbuf, int bw, bool write_z) {
		Draw d = geometry(cam, un, depth, sxc, v);
		if (d.sp) {
			const auto& fr = d.sp->frames[d.frame];
			const bool smooth = d.wpx > fr.w * 1.25 || d.hpx > fr.h * 1.25;
			double shade = std::max(0.4, 1.0 - depth / 1400.0) * un.dim, pc[3]; player_rgb(un.owner, pc);
			// Shimmer: inside the unit's outline, what is behind it shows displaced up and down (read from a copy of the
			// column, which only this thread draws), a little brighter, moving with the simulation's frames.
			thread_local std::vector<uint32_t> behind; const double phase = st_.current_frame * 0.45; const int ya = std::max(0, d.y0 - 4), yb = std::min(H_, d.y1 + 4);
			for (int x = std::max(xa, d.x0); x < std::min(xb, d.x1); ++x) {
				double u = (x - d.x0 + 0.5) / std::max(1.0, d.wpx); if (d.flip) u = 1.0 - u;
				if (un.look == UnitView::kShimmer) { behind.resize((size_t)std::max(0, yb - ya)); for (int y = ya; y < yb; ++y) behind[y - ya] = fb[(size_t)y * W_ + x]; }
				for (int y = std::max(0, d.y0); y < std::min(H_, d.y1); ++y) {
					size_t si = (size_t)y * bw + (x - xa);
					if (depth > szbuf[si]) continue; // behind terrain, model or closer opaque sprite
					double vv = (y - d.y0 + 0.5) / std::max(1.0, d.hpx);
					uint8_t t[4]; int m = 0; sample_smooth(*d.sp, fr, u, vv, smooth, t, m);
					if (t[3] < 128) continue;
					uint32_t& out = fb[(size_t)y * W_ + x];
					if (un.look == UnitView::kShimmer) {
						int src = std::max(ya, std::min(yb - 1, y + (int)std::lround(3 * std::sin(x * 0.35 + y * 0.15 + phase))));
						uint32_t c = behind[src - ya]; out = pack(((c >> 16) & 255) + 14, ((c >> 8) & 255) + 14, (c & 255) + 18);
						continue;
					}
					double r = t[0], g = t[1], b = t[2];
					if (un.owner < 8 && m) { // blend toward the player colour, keeping the diffuse shading
						double k = m / 255.0, lum = (0.3 * r + 0.59 * g + 0.11 * b) / 255.0 * 1.6;
						r = r * (1 - k) + pc[0] * lum * k; g = g * (1 - k) + pc[1] * lum * k; b = b * (1 - k) + pc[2] * lum * k;
					}
					if (un.warp) {
						r = (r * 0.5 + 60) * shade; g = (g * 0.6 + 90) * shade; b = (b * 0.6 + 150) * shade;
						out = alpha_blend(r, g, b, (int)(t[3] * 0.75), out);
					} else if (un.look == UnitView::kSeeThrough) {
						out = see_through(pack(r * shade, g * shade, b * shade), out);
					} else if (t[3] < 240) {
						out = alpha_blend(r * shade, g * shade, b * shade, t[3], out);
						if (write_z && t[3] >= 200) szbuf[si] = (float)depth;
					} else {
						out = pack(r * shade, g * shade, b * shade);
						if (write_z) szbuf[si] = (float)depth;
					}
				}
			}
		} else if (un.look != UnitView::kShimmer && un.turret_of < 0) { // flat fallback in the player colour
			double pc[3]; player_rgb(un.owner, pc); uint32_t c = pack(pc[0] * un.dim, pc[1] * un.dim, pc[2] * un.dim);
			for (int x = std::max(xa, d.x0); x <= std::min(xb - 1, d.x1); ++x) for (int y = std::max(0, d.y0); y < std::min(H_, d.y1); ++y) {
				size_t si = (size_t)y * bw + (x - xa);
				if (depth <= szbuf[si]) { uint32_t& out = fb[(size_t)y * W_ + x]; out = un.look == UnitView::kSeeThrough ? see_through(c, out) : c; if (write_z) szbuf[si] = (float)depth; }
			}
		}
	}

	// Draw a non-main sprite image (bullet, explosion, death, remnant, doodad sprite, unit overlay).
	void draw_extra(const Camera& cam, const ExtraSprite& ex, double depth, double sxc, const View& v, uint32_t* fb, int xa, int xb, float* szbuf, int bw, bool write_z) const {
		const double PI = 3.14159265358979323846;
		const AnimSprite* sp = assets_.sprite_cached(ex.image);
		if (!sp) return;
		int frame = ex.frame; bool flip = ex.flip;
		if (ex.directional) {
			double bearing = std::atan2(ex.x - cam.x, -(ex.y - cam.y)) * 256.0 / (2 * PI);
			int rel = (((ex.heading - (int)std::lround(bearing)) % 256) + 256) % 256;
			int off = (rel + 4) / 8; flip = false; if (off > 16) { off = 32 - off; flip = true; }
			frame = ex.frame_base + off;
		}
		if (frame < 0 || frame >= (int)sp->frames.size()) return;
		const auto& fr = sp->frames[frame];
		const double sf = 0.25;
		double base = v.horizon + (v.eye_h - (terrain_.floor_height(ex.x, ex.y) + ex.altitude)) * v.proj / depth;
		double cx = (fr.xoff + fr.w / 2.0 - sp->box_w / 2.0) * sf; if (flip) cx = -cx;
		cx += ex.ox;
		double top = ex.centered ? (fr.yoff - sp->box_h / 2.0) * sf + ex.oy : (fr.yoff - sp->ground) * sf + ex.oy;
		double bot = top + fr.h * sf;
		Draw d{}; d.sp = sp; d.frame = frame; d.flip = flip;
		d.wpx = fr.w * sf * v.proj / depth; d.hpx = fr.h * sf * v.proj / depth;
		d.x0 = (int)(sxc + cx * v.proj / depth - d.wpx / 2); d.x1 = (int)(sxc + cx * v.proj / depth + d.wpx / 2);
		d.y0 = (int)(base + top * v.proj / depth); d.y1 = (int)(base + bot * v.proj / depth);
		clamp_draw(d, !ex.centered && ex.altitude <= 0);
		int x0 = std::max(xa, d.x0), x1 = std::min(xb, d.x1), y0 = std::max(0, d.y0), y1 = std::min(H_, d.y1);
		if (x0 >= x1 || y0 >= y1) return;
		const bool smooth = d.wpx > fr.w * 1.25 || d.hpx > fr.h * 1.25;
		double shade = std::max(0.4, 1.0 - depth / 1400.0) * ex.dim, pc[3]; player_rgb(ex.owner, pc);
		thread_local std::vector<uint32_t> behind; const double phase = st_.current_frame * 0.45; const int ya = std::max(0, d.y0 - 4), yb = std::min(H_, d.y1 + 4);
		for (int x = x0; x < x1; ++x) {
			double u = (x - d.x0 + 0.5) / std::max(1.0, d.wpx); if (flip) u = 1.0 - u;
			if (ex.blend == ExtraSprite::kShimmer) { behind.resize((size_t)std::max(0, yb - ya)); for (int y = ya; y < yb; ++y) behind[y - ya] = fb[(size_t)y * W_ + x]; }
			for (int y = y0; y < y1; ++y) {
				size_t si = (size_t)y * bw + (x - xa);
				if (depth > szbuf[si]) continue;
				double vv = (y - d.y0 + 0.5) / std::max(1.0, d.hpx);
				uint8_t t[4]; int m = 0; sample_smooth(*sp, fr, u, vv, smooth, t, m);
				if (ex.blend == ExtraSprite::kAdditive) {
					if (t[3] < 16) continue;
					double k = (t[3] / 255.0) * ex.dim;
					uint32_t& out = fb[(size_t)y * W_ + x];
					out = pack(((out >> 16) & 255) + t[0] * k, ((out >> 8) & 255) + t[1] * k, (out & 255) + t[2] * k);
					continue;
				}
				if (t[3] < 128) continue;
				uint32_t& out = fb[(size_t)y * W_ + x];
				if (ex.blend == ExtraSprite::kShimmer) {
					int src = std::max(ya, std::min(yb - 1, y + (int)std::lround(3 * std::sin(x * 0.35 + y * 0.15 + phase))));
					uint32_t c = behind[src - ya]; out = pack(((c >> 16) & 255) + 14, ((c >> 8) & 255) + 14, (c & 255) + 18);
					continue;
				}
				double r = t[0], g = t[1], b = t[2];
				if (ex.owner >= 0 && ex.owner < 8 && m) {
					double k = m / 255.0, lum = (0.3 * r + 0.59 * g + 0.11 * b) / 255.0 * 1.6;
					r = r * (1 - k) + pc[0] * lum * k; g = g * (1 - k) + pc[1] * lum * k; b = b * (1 - k) + pc[2] * lum * k;
				}
				if (ex.blend == ExtraSprite::kWarp) {
					out = alpha_blend((r * 0.5 + 60) * shade, (g * 0.6 + 90) * shade, (b * 0.6 + 150) * shade, (int)(t[3] * 0.75), out);
				} else if (ex.blend == ExtraSprite::kSeeThrough) {
					out = alpha_blend(r * shade, g * shade, b * shade, t[3] * ex.alpha / 255, out);
				} else if (t[3] < 240) {
					out = alpha_blend(r * shade, g * shade, b * shade, t[3], out);
					if (write_z && t[3] >= 200) szbuf[si] = (float)depth;
				} else {
					out = pack(r * shade, g * shade, b * shade);
					if (write_z) szbuf[si] = (float)depth;
				}
			}
		}
	}

	// Selection brackets and a health/shield bar above a unit.
	void mark(const Camera& cam, const UnitView& un, double depth, double sxc, const View& v, uint32_t* fb, bool selected) {
		Draw d = geometry(cam, un, depth, sxc, v);
		if (depth > depth_at((int)sxc, (d.y0 + d.y1) / 2) && !un.model) return; // its centre is behind terrain
		auto put = [&](int x, int y, uint32_t c) { if (x >= 0 && y >= 0 && x < W_ && y < H_) fb[(size_t)y * W_ + x] = c; };
		uint32_t col = selected ? 0xFF40FF40 : 0xFFFF4040;
		int L = std::max(4, (d.x1 - d.x0) / 5);
		for (int i = 0; i < L; ++i) for (int t = 0; t < 2; ++t) { // four corner brackets
			put(d.x0 + i, d.y0 + t, col); put(d.x1 - 1 - i, d.y0 + t, col); put(d.x0 + i, d.y1 - 1 - t, col); put(d.x1 - 1 - i, d.y1 - 1 - t, col);
			put(d.x0 + t, d.y0 + i, col); put(d.x1 - 1 - t, d.y0 + i, col); put(d.x0 + t, d.y1 - 1 - i, col); put(d.x1 - 1 - t, d.y1 - 1 - i, col);
		}
		int bw = std::max(12, d.x1 - d.x0), bx = (int)sxc - bw / 2, by = d.y0 - 6;
		auto bar = [&](int y, double frac, uint32_t fg) { for (int x = 0; x < bw; ++x) for (int t = 0; t < 3; ++t) put(bx + x, y + t, (x < frac * bw) ? fg : 0xFF202020); };
		if (un.shield_frac > 0) { bar(by - 4, un.shield_frac, 0xFF4090FF); }
		bar(by, un.hp_frac, un.hp_frac > 0.66 ? 0xFF40D040 : un.hp_frac > 0.33 ? 0xFFE0C020 : 0xFFE03030);
	}

	state& st_; game_state& gs_; state_functions& fn_; Assets& assets_;
	int W_, H_; RenderParams p_; const HdTiles* tiles_;
	Terrain terrain_; int mw_ = 0, mh_ = 0; std::vector<uint8_t> grid_; double avg_[3] = {0, 0, 0};
	std::vector<UnitView> units_; std::vector<ExtraSprite> extras_; std::vector<ShadowDecal> shadows_; std::vector<PShadow> pshadows_;
	std::vector<GroundDecal> decals_; std::vector<PDecal> pdecals_;
	std::vector<DoodadQuad> doodad_quads_;
	std::vector<int> by_sprite_; std::vector<uint8_t> unit_sprite_;
	std::vector<float> zbuf_; // per-pixel depth of the terrain and models (kFar for sky and fog)
	std::vector<int32_t> idbuf_;                             // per pixel: the units_ index of the model drawn there, -2 static model, -1 none
	ModelLibrary* models_ = nullptr; int model_mode_ = kModelsBuildings; int viewer_ = -1; bool eyelevel_ = true;
	struct StaticModel { const M3Model* m; double x, y, scale, yaw; int owner; };
	std::vector<StaticModel> statics_;
	// Per unit slot (unit_id index): the unit in it (raw id), the last frame seen, its position then and one frame before.
	struct Track { uint16_t id = 0; int frame = -1; double x = 0, y = 0, px = 0, py = 0; };
	static constexpr int kTrackGap = 4; static constexpr double kTrackJump = 64;
	std::vector<Track> tracks_ = std::vector<Track>(2048);
	// Fog of war: per map tile, the brightness now drawn (fading toward its target); empty without a viewer.
	std::vector<float> fog_;
	void update_fog(double dt) {
		if (viewer_ < 0) { fog_.clear(); return; }
		const size_t n = (size_t)gs_.map_tile_width * gs_.map_tile_height; const int bit = 1 << viewer_;
		bool snap = fog_.size() != n; if (snap) fog_.assign(n, kUnexplored);
		float step = snap || dt >= kFogFade ? 1.0f : (float)(dt / kFogFade) * (kLit - kFogged);
		for (size_t i = 0; i < n; ++i) {
			float target = (~st_.tiles[i].visible & bit) ? kLit : (~st_.tiles[i].explored & bit) ? kFogged : kUnexplored, &f = fog_[i];
			f = f < target ? std::min(target, f + step) : std::max(target, f - step);
		}
	}
	// Remembered enemy buildings: the last view of each (not targetable) and the tiles it covers, which OpenBW's own
	// visibility test for it reads (update_thingy_visibility): once one of them is in sight and the building is not seen
	// there, it is gone (or changed sides), and so is the memory.
	struct Memory { UnitView view; int tx0, ty0, tx1, ty1; unsigned tick; };
	std::map<uint16_t, Memory> memory_; unsigned memory_tick_ = 0;
	void remember(const unit_t* u, const UnitView& seen) {
		Memory& m = memory_[fn_.get_unit_id(u).raw_value]; m.view = seen; m.view.ptr = nullptr; m.view.src = nullptr; m.tick = memory_tick_;
		xy size = u->unit_type->placement_size, pos = u->sprite->position;
		m.tx0 = std::max(0, (pos.x - size.x / 2) / 32); m.ty0 = std::max(0, (pos.y - size.y / 2) / 32);
		m.tx1 = std::min((int)gs_.map_tile_width, m.tx0 + (size.x + 31) / 32); m.ty1 = std::min((int)gs_.map_tile_height, m.ty0 + (size.y + 31) / 32);
	}
	void recall() {
		const int bit = viewer_ >= 0 ? 1 << viewer_ : 0;
		for (auto it = memory_.begin(); it != memory_.end();) {
			Memory& m = it->second;
			if (m.tick == memory_tick_) { ++it; continue; } // seen now: drawn as itself
			bool in_sight = false;
			for (int ty = m.ty0; ty < m.ty1 && !in_sight; ++ty) for (int tx = m.tx0; tx < m.tx1; ++tx) if (~st_.tiles[(size_t)ty * gs_.map_tile_width + tx].visible & bit) { in_sight = true; break; }
			if (in_sight) { it = memory_.erase(it); continue; }
			units_.push_back(m.view); units_.back().dim = fog_at(m.view.x, m.view.y);
			++it;
		}
	}
	// Where unit u is drawn: `between` of the way from its position on the previous simulation frame to the current one.
	// A unit seen for the first time, after a gap of more than kTrackGap frames (left out of the snapshots, a fast replay)
	// or after a jump (placed, not walked) is drawn where it is.
	std::pair<double, double> track(const unit_t* u, double between) {
		unit_id id = fn_.get_unit_id(u); Track& t = tracks_[id.index()];
		double x = u->sprite->position.x, y = u->sprite->position.y; int f = st_.current_frame;
		if (t.id != id.raw_value || t.frame > f || t.frame < f - kTrackGap) t = {id.raw_value, f, x, y, x, y};
		else if (t.frame != f) { bool jump = std::hypot(x - t.x, y - t.y) > kTrackJump; t.px = jump ? x : t.x; t.py = jump ? y : t.y; t.x = x; t.y = y; t.frame = f; }
		return {t.px + (t.x - t.px) * between, t.py + (t.y - t.py) * between};
	}
	// One screen-space triangle of a model, ready to rasterise: x, y, 1/depth and u/depth, v/depth, light per corner.
	struct STri { float x[3], y[3], iz[3], uz[3], vz[3], l[3]; const M3Texture* tex; const M3Texture* emis; float emis_mult; bool alpha_test, two_sided; int id, owner; float minx, maxx; uint8_t fb_r, fb_g, fb_b; };
	std::vector<STri> tris_;
};

} // namespace fp
