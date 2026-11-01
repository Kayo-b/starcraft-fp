// The command wheel's model (decision G1): a tree of items, held open on C. Items on a ring are spaced evenly around
// the centre from straight up (so a ring of three has them up, lower right and lower left); the mouse's direction more
// than 30 px from the centre picks one. A branch opens its ring; an action is done at the target noted when the wheel
// opened; RMB steps back one ring. Local input only: what an action does goes out as commands elsewhere.
#pragma once
#include <cmath>
#include <string>
#include <vector>

namespace fp {

struct WheelItem {
	std::string label; int action = -1, arg = 0; // a branch has children and action -1
	std::vector<WheelItem> children;
	bool branch() const { return !children.empty(); }
};

class Wheel {
public:
	WheelItem root;
	bool open = false; double x = 0, y = 0; int count = 4;
	void begin() { open = true; stack_.assign(1, &root); x = y = 0; }
	void close() { open = false; stack_.clear(); }
	const WheelItem& ring() const { return *stack_.back(); }
	int depth() const { return (int)stack_.size(); }
	// The ring's item the mouse points at, or -1.
	int choice() const {
		const auto& c = ring().children; if (c.empty() || std::hypot(x, y) < 30) return -1;
		const double PI = 3.14159265358979323846, a = std::atan2(y, x) * 180 / PI; int best = -1; double bd = 1e9;
		for (size_t i = 0; i < c.size(); ++i) { double d = std::fabs(std::remainder(a - angle((int)i, (int)c.size()), 360.0)); if (d < bd) { bd = d; best = (int)i; } }
		return best;
	}
	static double angle(int i, int n) { return -90.0 + 360.0 * i / n; }
	// LMB or releasing C: a branch opens (returns nullptr), an action is returned and the wheel closes; nothing picked: closes.
	const WheelItem* confirm() {
		int c = choice(); if (c < 0) { close(); return nullptr; }
		const WheelItem& it = ring().children[(size_t)c];
		if (it.branch()) { stack_.push_back(&it); x = y = 0; return nullptr; }
		close(); return &it;
	}
	// RMB: one ring back; at the first, closed.
	void back() { if (stack_.size() > 1) { stack_.pop_back(); x = y = 0; } else close(); }
private:
	std::vector<const WheelItem*> stack_;
};

} // namespace fp
