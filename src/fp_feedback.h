// First-person combat feedback and HUD pieces drawn over the scene with SDL: shot tracers, impact puffs, the hit marker,
// the directional damage indicator, the low-HP effect, the compass strip. Everything here comes from what the game shows
// (shots taken, HP seen), never from new simulation events, so nothing here is sent as a command: a two-player game and
// its recordings are unaffected. The counters are for the window self-tests.
#pragma once
#include "fp_game.h"
#include "fp_render.h"
#include <SDL2/SDL.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace fp {

class Feedback {
public:
	static constexpr double kTracerS = 0.1, kPuffS = 0.25, kMarkerS = 0.2, kWatchS = 0.5, kDamageS = 1.0, kLowHp = 0.3;
	// Tests: how many of each were made, and whether the low-HP effect is on (edge(): where the damage indicator is).
	int tracers = 0, puffs = 0, markers = 0, kill_markers = 0; bool low_hp = false;

	// A shot the hero took at `target` (hit: in range, so it may land; a miss stops short of it). The target is then watched
	// for kWatchS: HP or shields falling there is a hit (marker, puff), its death a kill.
	void shot(Game& g, const unit_t* target, bool hit) {
		if (!target || !target->sprite) return;
		xy p = target->sprite->position; double h = chest(target);
		tracers_.push_back({kTracerS, hit, (double)p.x, (double)p.y, h}); ++tracers;
		if (hit) { watched_ = g.fn().get_unit_id(target); watched_hp_ = life(target); watch_t_ = kWatchS; wx_ = p.x; wy_ = p.y; wz_ = h; }
	}
	// Once per rendered frame, after the simulation steps.
	void update(Game& g, double dt, int hp, int max_hp, const unit_t* hero, const std::vector<UnitView>& seen, int me) { // me: the hero's player
		for (auto& t : tracers_) t.t -= dt;
		for (auto& p : puffs_) p.t -= dt;
		tracers_.erase(std::remove_if(tracers_.begin(), tracers_.end(), [](const Tracer& t) { return t.t <= 0; }), tracers_.end());
		puffs_.erase(std::remove_if(puffs_.begin(), puffs_.end(), [](const Puff& p) { return p.t <= 0; }), puffs_.end());
		marker_t_ = std::max(0.0, marker_t_ - dt); damage_t_ = std::max(0.0, damage_t_ - dt); pulse_ += dt;
		if (watch_t_ > 0) {
			watch_t_ -= dt; unit_t* u = g.fn().get_unit(watched_);
			if (!u || g.fn().unit_dying(u)) { mark(true); puff(wx_, wy_, wz_); watch_t_ = 0; }
			else { wx_ = u->sprite->position.x; wy_ = u->sprite->position.y; int l = life(u); if (l < watched_hp_) { mark(false); puff(wx_, wy_, wz_); } watched_hp_ = l; }
		}
		if (last_hp_ >= 0 && hp < last_hp_ && hp > 0 && hero) hit_from(g, hero, seen, me);
		last_hp_ = hp; low_hp = hero && hp > 0 && max_hp > 0 && hp < kLowHp * max_hp;
	}
	void reset() { tracers_.clear(); puffs_.clear(); watch_t_ = marker_t_ = damage_t_ = 0; last_hp_ = -1; low_hp = false; }

	// Draw over the scene: dst is the scene's rectangle in the window, rw x rh the render size, (gx, gy) the gun's muzzle in
	// the window.
	void draw(SDL_Renderer* ren, const SDL_Rect& dst, int rw, int rh, const Renderer& r, const Camera& cam, int gx, int gy) {
		SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
		auto to_win = [&](double sx, double sy, int& x, int& y) { x = dst.x + (int)(sx * dst.w / rw); y = dst.y + (int)(sy * dst.h / rh); };
		for (const Tracer& t : tracers_) {
			double sx, sy, d; if (!r.project(cam, t.x, t.y, t.z, sx, sy, d)) continue;
			int tx, ty; to_win(sx, sy, tx, ty); if (!t.hit) { tx = gx + (tx - gx) * 6 / 10; ty = gy + (ty - gy) * 6 / 10; } // a miss falls short
			SDL_SetRenderDrawColor(ren, 255, 230, 120, (Uint8)(220 * t.t / kTracerS));
			for (int o = -1; o <= 1; ++o) SDL_RenderDrawLine(ren, gx + o, gy, tx + o, ty);
		}
		for (const Puff& p : puffs_) {
			double sx, sy, d; if (!r.project(cam, p.x, p.y, p.z, sx, sy, d)) continue;
			int cx, cy; to_win(sx, sy, cx, cy); double k = 1 - p.t / kPuffS; int rad = (int)((3 + 9 * k) * std::max(0.3, std::min(2.0, 300.0 / d)) * dst.w / rw);
			SDL_SetRenderDrawColor(ren, 230, 200, 160, (Uint8)(200 * p.t / kPuffS));
			for (int a = 0; a < 24; ++a) { double t = a * 3.14159265358979323846 / 12; SDL_Rect q{cx + (int)(std::cos(t) * rad) - 1, cy + (int)(std::sin(t) * rad) - 1, 3, 3}; SDL_RenderFillRect(ren, &q); }
		}
		int cx = dst.x + dst.w / 2, cy = dst.y + dst.h / 2;
		if (marker_t_ > 0) {
			Uint8 al = (Uint8)(255 * marker_t_ / kMarkerS); int a = std::max(6, dst.h / 60), b = a * 2;
			if (marker_kill_) SDL_SetRenderDrawColor(ren, 255, 60, 60, al); else SDL_SetRenderDrawColor(ren, 255, 255, 255, al);
			for (int o = 0; o <= 1; ++o) for (int sx = -1; sx <= 1; sx += 2) for (int sy = -1; sy <= 1; sy += 2) SDL_RenderDrawLine(ren, cx + sx * a + o, cy + sy * a, cx + sx * b + o, cy + sy * b);
		}
		if (damage_t_ > 0) { // a red bar on an ellipse around the centre, toward the attacker
			const double PI = 3.14159265358979323846, rel = (damage_bearing_ - cam.heading) * PI / 180; // 0: ahead
			double ex = std::sin(rel), ey = -std::cos(rel); int rx = dst.w * 42 / 100, ry = dst.h * 40 / 100;
			int px = cx + (int)(ex * rx), py = cy + (int)(ey * ry), len = dst.h / 10, th = std::max(4, dst.h / 90);
			SDL_SetRenderDrawColor(ren, 230, 30, 30, (Uint8)(200 * damage_t_ / kDamageS));
			for (int i = -len / 2; i <= len / 2; ++i) { SDL_Rect q{px + (int)(-ey * i) - th / 2, py + (int)(ex * i) - th / 2, th, th}; SDL_RenderFillRect(ren, &q); }
		}
		if (low_hp) { // the view's edges pulse red
			Uint8 al = (Uint8)(70 + 50 * std::sin(pulse_ * 6)); int e = std::max(8, dst.h / 22);
			SDL_SetRenderDrawColor(ren, 160, 0, 0, al);
			SDL_Rect t{dst.x, dst.y, dst.w, e}, bo{dst.x, dst.y + dst.h - e, dst.w, e}, l{dst.x, dst.y + e, e, dst.h - 2 * e}, ri{dst.x + dst.w - e, dst.y + e, e, dst.h - 2 * e};
			SDL_RenderFillRect(ren, &t); SDL_RenderFillRect(ren, &bo); SDL_RenderFillRect(ren, &l); SDL_RenderFillRect(ren, &ri);
		}
	}
	bool marker_shown() const { return marker_t_ > 0; }
	bool marker_kill() const { return marker_kill_; }

private:
	struct Tracer { double t; bool hit; double x, y, z; };
	struct Puff { double t, x, y, z; };
	std::vector<Tracer> tracers_; std::vector<Puff> puffs_;
	unit_id watched_{}; int watched_hp_ = 0; double watch_t_ = 0, wx_ = 0, wy_ = 0, wz_ = 0;
	double marker_t_ = 0, damage_t_ = 0, damage_bearing_ = 0, pulse_ = 0; bool marker_kill_ = false; int last_hp_ = -1;

	static int life(const unit_t* u) { return (int)u->hp.integer_part() + (int)u->shield_points.integer_part(); }
	static double chest(const unit_t* u) { return std::max(6.0, (u->unit_type->dimensions.from.y + u->unit_type->dimensions.to.y) * 0.6); }
	void mark(bool kill) { marker_t_ = kMarkerS; marker_kill_ = kill; ++markers; if (kill) ++kill_markers; }
	void puff(double x, double y, double z) { puffs_.push_back({kPuffS, x, y, z}); ++puffs; }
	// The hero lost HP: the indicator points at the nearest enemy attacking it, or else the nearest enemy within 300 px.
	void hit_from(Game& g, const unit_t* hero, const std::vector<UnitView>& seen, int me) {
		const UnitView* best = nullptr; double bd = 1e18; bool best_attacking = false;
		for (const UnitView& v : seen) {
			if (!g.hostile(me, v.owner) || !v.src || v.turret_of >= 0) continue;
			double d = std::hypot(v.x - hero->sprite->position.x, v.y - hero->sprite->position.y);
			bool attacking = v.src->order_target.unit == hero;
			if (!attacking && d > 300) continue;
			if ((attacking && !best_attacking) || ((attacking == best_attacking) && d < bd)) { best = &v; bd = d; best_attacking = attacking; }
		}
		if (!best) return;
		const double PI = 3.14159265358979323846;
		damage_bearing_ = std::atan2(best->y - hero->sprite->position.y, best->x - hero->sprite->position.x) * 180 / PI; damage_t_ = kDamageS;
	}
public:
	// The screen edge the indicator is on for a camera heading (0 top: ahead, 1 right, 2 bottom: behind, 3 left).
	int edge(double cam_heading) const {
		if (damage_t_ <= 0) return -1;
		double rel = std::fmod(damage_bearing_ - cam_heading + 720.0 + 45.0, 360.0);
		return (int)(rel / 90.0) % 4;
	}
};

// The compass strip: the camera's heading as a bearing (0 north = the map's top, 90 east), N/E/S/W marks and a tick every
// 15 degrees across `span` degrees. Returns the bearing shown at its centre.
inline int compass_bearing(double heading) { return ((int)std::lround(heading + 90) % 360 + 360) % 360; } // heading 0 = east

} // namespace fp
