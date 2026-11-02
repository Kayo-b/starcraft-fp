// The command menu's model (decision G1, as changed after the first play check): pages of entries picked by key, opened
// with C. The first page's entries are numbered (1-9), every page below it lettered (A-Z). An entry is a page of its own
// or an action; an action that asks how many (production) then waits for a digit: 1-9, 0 for 10, Shift to keep that
// many. Backspace (or RMB) goes back out of the count or one page, closing at the first page. Local input only: what an
// action does goes out as commands elsewhere (fp_play.cpp), which closes the menu once it is done.
#pragma once
#include <string>
#include <vector>

namespace fp {

struct MenuItem {
	std::string label; int action = -1, arg = 0, icon = -1; // icon: a frame of the command icons (fp_icons.h); -1: none
	bool counted = false;           // asks how many before it is done
	std::vector<MenuItem> children; // a page: its entries
	bool page() const { return !children.empty(); }
};

class Menu {
public:
	MenuItem root; bool open = false;
	struct Pick { const MenuItem* item = nullptr; int count = 1; bool keep = false; };
	void begin() { open = true; stack_.assign(1, &root); counting_ = nullptr; }
	void close() { open = false; stack_.clear(); counting_ = nullptr; }
	const MenuItem& page() const { return *stack_.back(); }
	int depth() const { return (int)stack_.size(); }
	bool numbered() const { return depth() == 1; }
	const MenuItem* counting() const { return counting_; } // the entry waiting for its count, if any
	// The key of entry i on the open page: '1'.. on the first page, 'A'.. below; 0 past 9 or 26 entries.
	char key(int i) const { return numbered() ? (i >= 0 && i < 9 ? char('1' + i) : 0) : (i >= 0 && i < 26 ? char('A' + i) : 0); }
	// A key press, a digit or a letter in either case. Returns the action to do, with its count; no item when a page
	// opened, a count is asked for, or the key picks nothing. The menu stays open: the caller closes it once it is done
	// (an action it refuses, such as one aimed off the floor, can be tried again).
	Pick press(char k, bool shift) {
		Pick r; if (!open) return r;
		if (k >= 'a' && k <= 'z') k = char(k - 'a' + 'A');
		if (counting_) { if (k >= '0' && k <= '9') { r.item = counting_; r.count = k == '0' ? 10 : k - '0'; r.keep = shift; } return r; }
		const auto& c = page().children; int i = -1;
		if (numbered() && k >= '1' && k <= '9') i = k - '1';
		else if (!numbered() && k >= 'A' && k <= 'Z') i = k - 'A';
		if (i < 0 || i >= (int)c.size()) return r;
		const MenuItem& it = c[(size_t)i];
		if (it.page()) stack_.push_back(&it);
		else if (it.counted) counting_ = &it;
		else r.item = &it;
		return r;
	}
	// Backspace or RMB: out of the count, else one page back; on the first page, closed.
	void back() { if (counting_) counting_ = nullptr; else if (stack_.size() > 1) stack_.pop_back(); else close(); }
private:
	std::vector<const MenuItem*> stack_; const MenuItem* counting_ = nullptr;
};

} // namespace fp
