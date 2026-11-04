// The skirmish's AI opponent (decision G9): a production director and squads for its player, the same ones the player
// commands with, plus a script in its player's race: what to build when (steps at minute marks) and attack waves on the
// player's base. Its hero fights on its own and goes with the waves. It acts only as its own player (Game's *_as
// commands, applied directly: single player only) and leaves the local player's selection alone.
#pragma once
#include "fp_director.h"
#include "fp_fps.h"
#include "fp_squads.h"
#include <initializer_list>
#include <string>

namespace fp {

class Ai {
public:
	struct Level { int first_wave, interval, size; }; // frames, frames, units
	static Level level(const std::string& name) {
		const int m = 60 * 24;
		if (name == "easy") return {8 * m, 4 * m, 6};
		if (name == "hard") return {4 * m, 2 * m, 12};
		return {6 * m, 3 * m, 8};
	}

	Ai(Game& g, Fps& f, int player, Level lv) : g_(g), f_(f), me_(player), lv_(lv), dir_(g, player), sq_(g, &f, player) {
		dir_.on_produced = [this](unit_t* u, int s) { sq_.join(u, s); };
		f_.set_free(me_); // its hero fights like any StarCraft unit
		next_wave_ = lv_.first_wave;
	}
	Director& director() { return dir_; }
	Squads& squads() { return sq_; }
	bool attacking() const { return attacking_; }
	int waves() const { return waves_; }

	// Once per simulation frame.
	void tick() {
		const int now = g_.frame();
		script(now);
		dir_.tick(); sq_.tick();
		if (now % 24) return;
		int alpha = sq_.size(Squads::kAlpha); xy target = g_.start_location(other());
		if (!attacking_ && now >= next_wave_ && alpha >= lv_.size) { attacking_ = true; wave_size_ = alpha; wave_start_ = now; ++waves_; sq_.order(Squads::kAlpha, Squads::kAttack, target); }
		else if (attacking_ && (alpha * 4 <= wave_size_ || now - wave_start_ >= 120 * 24)) { attacking_ = false; next_wave_ = now + lv_.interval; sq_.order(Squads::kAlpha, Squads::kDefend, target); }
		if (unit_t* h = f_.hero(me_)) if (now % 48 == 0 && h->order_type->id != Orders::AttackUnit) { // the hero goes with the wave, else stays home
			xy to = attacking_ ? target : g_.start_location(me_); int64_t dx = h->sprite->position.x - to.x, dy = h->sprite->position.y - to.y;
			if (dx * dx + dy * dy > 256 * 256) { std::vector<unit_t*> sel = g_.selection_of(me_); g_.select_as(me_, h); g_.order_as(me_, Orders::AttackMove, to, nullptr); if (!sel.empty()) g_.select_as(me_, sel); } }
	}

private:
	Game& g_; Fps& f_; int me_; Level lv_;
	Director dir_; Squads sq_;
	int step_ = 0, next_wave_ = 0, wave_start_ = 0, wave_size_ = 0, waves_ = 0; bool attacking_ = false;

	int other() { return me_ == g_.owner() ? g_.enemy() : g_.owner(); }
	// What to build, in steps by its race (the list grows; maintain entries keep the army up): a basic unit from the start,
	// a second unit and an upgrade at 3 minutes, a heavier unit for Bravo at 7, upgrades at 9.
	void script(int now) {
		const int m = 60 * 24, race = dir_.race_kit().race;
		// each step goes to the top of the list (the basic units kept up below it would take all the money otherwise)
		auto front = [&](std::initializer_list<const char*> names) { for (const char* n : names) dir_.add_front(n); };
		if (race == 2) { // Protoss
			if (step_ == 0) { dir_.add("zealot", lv_.size + 4, true, Squads::kAlpha); ++step_; }
			if (step_ == 1 && now >= 3 * m) { dir_.add_front("dragoon", 4, true, Squads::kAlpha); front({"singularity_charge"}); ++step_; }
			if (step_ == 2 && now >= 7 * m) { dir_.add_front("observer", 1, true, Squads::kBravo); dir_.add_front("reaver", 2, true, Squads::kBravo); ++step_; }
			if (step_ == 3 && now >= 9 * m) { front({"leg_enhancements", "protoss_ground_armor", "protoss_ground_weapons"}); ++step_; }
			return; }
		if (race == 0) { // Zerg
			if (step_ == 0) { dir_.add("zergling", lv_.size + 4, true, Squads::kAlpha); ++step_; }
			if (step_ == 1 && now >= 3 * m) { dir_.add_front("hydralisk", 4, true, Squads::kAlpha); front({"metabolic_boost"}); ++step_; }
			if (step_ == 2 && now >= 7 * m) { dir_.add_front("lurker", 2, true, Squads::kBravo); ++step_; }
			if (step_ == 3 && now >= 9 * m) { front({"muscular_augments", "zerg_carapace", "zerg_missile_attacks"}); ++step_; }
			return; }
		if (step_ == 0) { dir_.add("marine", lv_.size + 4, true, Squads::kAlpha); ++step_; }
		if (step_ == 1 && now >= 3 * m) { dir_.add_front("firebat", 2, true, Squads::kAlpha); dir_.add_front("medic", 2, true, Squads::kAlpha); dir_.add_front("stim_packs"); dir_.add_front("academy"); ++step_; }
		if (step_ == 2 && now >= 7 * m) { dir_.add_front("siege_mode"); dir_.add_front("siege_tank", 2, true, Squads::kBravo); ++step_; }
		if (step_ == 3 && now >= 9 * m) { dir_.add_front("u238_shells"); dir_.add_front("infantry_armor"); dir_.add_front("infantry_weapons"); ++step_; }
	}
};

} // namespace fp
