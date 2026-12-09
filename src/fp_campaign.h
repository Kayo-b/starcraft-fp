// Campaign mode (roadmap row 9.3): roster of the six original StarCraft and Brood War episodes, direct loading of
// staredit\scenario.chk from the local StarCraft install's StarCraft.mpq / BroodWar.mpq (Blizzard game data stays local
// and is never committed), and plain-text progression persistence.
#pragma once
#include "bwgame.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fp {

struct CampaignMission {
	std::string id;           // short unique id: "tutorial", "terran01", "bw-terran05b", ...
	std::string episode;      // "terran", "zerg", "protoss", "bw-protoss", "bw-terran", "bw-zerg"
	std::string episode_name; // human-readable episode title
	int number = 0;           // 1-based mission number within the episode (0 for tutorial / bonus)
	std::string title;        // mission name
	std::string mpq;          // "StarCraft.mpq" or "BroodWar.mpq"
	std::string map_path;     // internal MPQ folder prefix, e.g. "campaign\\terran\\terran01"
	bool playable = true;     // false for the 4 Installation trap/door maps OpenBW does not run
	std::string reason;       // why playable == false
};

struct CampaignProgress {
	std::set<std::string> completed;
	std::string path;

	bool load(const std::string& p) {
		path = p; completed.clear();
		std::ifstream f(p); if (!f) return false;
		std::string k, v;
		while (f >> k >> v) if (k == "completed") completed.insert(v);
		return true;
	}
	bool save() const {
		if (path.empty()) return false;
		std::filesystem::path fp_path(path);
		if (fp_path.has_parent_path()) std::filesystem::create_directories(fp_path.parent_path());
		std::ofstream f(path); if (!f) return false;
		for (const auto& id : completed) f << "completed " << id << "\n";
		return (bool)f;
	}
	void mark_completed(const std::string& id) { completed.insert(id); if (!path.empty()) save(); }
	bool is_completed(const std::string& id) const { return completed.count(id) != 0; }
};

class CampaignCatalog {
public:
	static const std::vector<CampaignMission>& all() {
		static const std::vector<CampaignMission> list = {
			// Episode I: Terran — Rebel Yell (StarCraft.mpq)
			{"tutorial",  "terran", "Episode I: Rebel Yell (Terran)", 0, "Boot Camp (Tutorial)",      "StarCraft.mpq", "campaign\\terran\\tutorial", true, ""},
			{"terran01",  "terran", "Episode I: Rebel Yell (Terran)", 1, "Wasteland",                 "StarCraft.mpq", "campaign\\terran\\terran01", true, ""},
			{"terran02",  "terran", "Episode I: Rebel Yell (Terran)", 2, "Backwater Station",         "StarCraft.mpq", "campaign\\terran\\terran02", true, ""},
			{"terran03",  "terran", "Episode I: Rebel Yell (Terran)", 3, "Desperate Alliance",        "StarCraft.mpq", "campaign\\terran\\terran03", true, ""},
			{"terran04",  "terran", "Episode I: Rebel Yell (Terran)", 4, "The Jacobs Installation",   "StarCraft.mpq", "campaign\\terran\\terran04", false, "OpenBW runs no traps or doors"},
			{"terran05",  "terran", "Episode I: Rebel Yell (Terran)", 5, "Revolution",                "StarCraft.mpq", "campaign\\terran\\terran05", true, ""},
			{"terran06",  "terran", "Episode I: Rebel Yell (Terran)", 6, "Norad II",                  "StarCraft.mpq", "campaign\\terran\\terran06", true, ""},
			{"terran08",  "terran", "Episode I: Rebel Yell (Terran)", 7, "The Trump Card",            "StarCraft.mpq", "campaign\\terran\\terran08", true, ""},
			{"terran09",  "terran", "Episode I: Rebel Yell (Terran)", 8, "The Big Push",              "StarCraft.mpq", "campaign\\terran\\terran09", true, ""},
			{"terran11",  "terran", "Episode I: Rebel Yell (Terran)", 9, "New Gettysburg",            "StarCraft.mpq", "campaign\\terran\\terran11", true, ""},
			{"terran12",  "terran", "Episode I: Rebel Yell (Terran)", 10, "The Hammer Falls",         "StarCraft.mpq", "campaign\\terran\\terran12", true, ""},
			// Episode II: Zerg — Overmind (StarCraft.mpq)
			{"zerg01",    "zerg",   "Episode II: Overmind (Zerg)",    1, "Among the Ruins",           "StarCraft.mpq", "campaign\\zerg\\zerg01", true, ""},
			{"zerg02",    "zerg",   "Episode II: Overmind (Zerg)",    2, "Egression",                 "StarCraft.mpq", "campaign\\zerg\\zerg02", true, ""},
			{"zerg03",    "zerg",   "Episode II: Overmind (Zerg)",    3, "The New Dominion",          "StarCraft.mpq", "campaign\\zerg\\zerg03", true, ""},
			{"zerg04",    "zerg",   "Episode II: Overmind (Zerg)",    4, "Agent of the Swarm",        "StarCraft.mpq", "campaign\\zerg\\zerg04", true, ""},
			{"zerg05",    "zerg",   "Episode II: Overmind (Zerg)",    5, "The Amerigo",               "StarCraft.mpq", "campaign\\zerg\\zerg05", false, "OpenBW runs no traps or doors"},
			{"zerg06",    "zerg",   "Episode II: Overmind (Zerg)",    6, "The Dark Templar",          "StarCraft.mpq", "campaign\\zerg\\zerg06", true, ""},
			{"zerg07",    "zerg",   "Episode II: Overmind (Zerg)",    7, "The Culling",               "StarCraft.mpq", "campaign\\zerg\\zerg07", true, ""},
			{"zerg08",    "zerg",   "Episode II: Overmind (Zerg)",    8, "Eye for an Eye",            "StarCraft.mpq", "campaign\\zerg\\zerg08", true, ""},
			{"zerg09",    "zerg",   "Episode II: Overmind (Zerg)",    9, "The Invasion of Aiur",      "StarCraft.mpq", "campaign\\zerg\\zerg09", true, ""},
			{"zerg10",    "zerg",   "Episode II: Overmind (Zerg)",   10, "Full Circle",               "StarCraft.mpq", "campaign\\zerg\\zerg10", true, ""},
			// Episode III: Protoss — The Fall (StarCraft.mpq)
			{"protoss01", "protoss", "Episode III: The Fall (Protoss)", 1, "First Strike",            "StarCraft.mpq", "campaign\\protoss\\protoss01", true, ""},
			{"protoss02", "protoss", "Episode III: The Fall (Protoss)", 2, "Into the Flames",         "StarCraft.mpq", "campaign\\protoss\\protoss02", true, ""},
			{"protoss03", "protoss", "Episode III: The Fall (Protoss)", 3, "Higher Ground",           "StarCraft.mpq", "campaign\\protoss\\protoss03", true, ""},
			{"protoss04", "protoss", "Episode III: The Fall (Protoss)", 4, "The Hunt for Tassadar",   "StarCraft.mpq", "campaign\\protoss\\protoss04", true, ""},
			{"protoss05", "protoss", "Episode III: The Fall (Protoss)", 5, "Choosing Sides",          "StarCraft.mpq", "campaign\\protoss\\protoss05", true, ""},
			{"protoss06", "protoss", "Episode III: The Fall (Protoss)", 6, "Into the Darkness",       "StarCraft.mpq", "campaign\\protoss\\protoss06", false, "OpenBW runs no traps or doors"},
			{"protoss07", "protoss", "Episode III: The Fall (Protoss)", 7, "Homeland",                "StarCraft.mpq", "campaign\\protoss\\protoss07", true, ""},
			{"protoss08", "protoss", "Episode III: The Fall (Protoss)", 8, "The Trial of Tassadar",   "StarCraft.mpq", "campaign\\protoss\\protoss08", true, ""},
			{"protoss09", "protoss", "Episode III: The Fall (Protoss)", 9, "Shadow Hunters",          "StarCraft.mpq", "campaign\\protoss\\protoss09", true, ""},
			{"protoss10", "protoss", "Episode III: The Fall (Protoss)", 10, "Eye of the Storm",       "StarCraft.mpq", "campaign\\protoss\\protoss10", true, ""},
			// Episode IV: Brood War Protoss — The Stand (BroodWar.mpq)
			{"bw-protoss01", "bw-protoss", "Episode IV: The Stand (BW Protoss)", 1, "Escape From Aiur",       "BroodWar.mpq", "campaign\\expprotoss\\protoss01", true, ""},
			{"bw-protoss02", "bw-protoss", "Episode IV: The Stand (BW Protoss)", 2, "Dunes of Shakuras",      "BroodWar.mpq", "campaign\\expprotoss\\protoss02", true, ""},
			{"bw-protoss03", "bw-protoss", "Episode IV: The Stand (BW Protoss)", 3, "Legacy of the Xel'Naga", "BroodWar.mpq", "campaign\\expprotoss\\protoss03", true, ""},
			{"bw-protoss04", "bw-protoss", "Episode IV: The Stand (BW Protoss)", 4, "The Quest for Uraj",     "BroodWar.mpq", "campaign\\expprotoss\\protoss04", true, ""},
			{"bw-protoss05", "bw-protoss", "Episode IV: The Stand (BW Protoss)", 5, "The Battle of Braxis",   "BroodWar.mpq", "campaign\\expprotoss\\protoss05", true, ""},
			{"bw-protoss06", "bw-protoss", "Episode IV: The Stand (BW Protoss)", 6, "Return to Char",         "BroodWar.mpq", "campaign\\expprotoss\\protoss06", true, ""},
			{"bw-protoss07", "bw-protoss", "Episode IV: The Stand (BW Protoss)", 7, "The Insurgent",          "BroodWar.mpq", "campaign\\expprotoss\\protoss07", true, ""},
			{"bw-protoss08", "bw-protoss", "Episode IV: The Stand (BW Protoss)", 8, "Countdown",              "BroodWar.mpq", "campaign\\expprotoss\\protoss08", true, ""},
			// Episode V: Brood War Terran — The Iron Fist (BroodWar.mpq)
			{"bw-terran01",  "bw-terran", "Episode V: The Iron Fist (BW Terran)", 1, "First Strike",                 "BroodWar.mpq", "campaign\\expterran\\terran01", true, ""},
			{"bw-terran02",  "bw-terran", "Episode V: The Iron Fist (BW Terran)", 2, "The Dylarian Shipyards",       "BroodWar.mpq", "campaign\\expterran\\terran02", true, ""},
			{"bw-terran03",  "bw-terran", "Episode V: The Iron Fist (BW Terran)", 3, "Ruins of Tarsonis",            "BroodWar.mpq", "campaign\\expterran\\terran03", true, ""},
			{"bw-terran04",  "bw-terran", "Episode V: The Iron Fist (BW Terran)", 4, "Assault on Korhal",            "BroodWar.mpq", "campaign\\expterran\\terran04", true, ""},
			{"bw-terran05a", "bw-terran", "Episode V: The Iron Fist (BW Terran)", 5, "Emperor's Fall (Ground Zero)", "BroodWar.mpq", "campaign\\expterran\\terran05a", true, ""},
			{"bw-terran05b", "bw-terran", "Episode V: The Iron Fist (BW Terran)", 5, "Emperor's Fall (Birds of War)","BroodWar.mpq", "campaign\\expterran\\terran05b", true, ""},
			{"bw-terran06",  "bw-terran", "Episode V: The Iron Fist (BW Terran)", 6, "Emperor's Flight",             "BroodWar.mpq", "campaign\\expterran\\terran06", true, ""},
			{"bw-terran07",  "bw-terran", "Episode V: The Iron Fist (BW Terran)", 7, "Patriot's Blood",              "BroodWar.mpq", "campaign\\expterran\\terran07", false, "OpenBW runs no traps or doors"},
			{"bw-terran08",  "bw-terran", "Episode V: The Iron Fist (BW Terran)", 8, "To Chain the Beast",           "BroodWar.mpq", "campaign\\expterran\\terran08", true, ""},
			// Episode VI: Brood War Zerg — Queen of Blades (BroodWar.mpq)
			{"bw-zerg01",  "bw-zerg", "Episode VI: Queen of Blades (BW Zerg)", 1, "Vile Stream",              "BroodWar.mpq", "campaign\\expzerg\\zerg01", true, ""},
			{"bw-zerg02",  "bw-zerg", "Episode VI: Queen of Blades (BW Zerg)", 2, "Reign of Fire",            "BroodWar.mpq", "campaign\\expzerg\\zerg02", true, ""},
			{"bw-zerg03",  "bw-zerg", "Episode VI: Queen of Blades (BW Zerg)", 3, "The Kel-Morian Combine",   "BroodWar.mpq", "campaign\\expzerg\\zerg03", true, ""},
			{"bw-zerg04a", "bw-zerg", "Episode VI: Queen of Blades (BW Zerg)", 4, "Liberation of Korhal (A)", "BroodWar.mpq", "campaign\\expzerg\\zerg04a", true, ""},
			{"bw-zerg04b", "bw-zerg", "Episode VI: Queen of Blades (BW Zerg)", 4, "Liberation of Korhal (B)", "BroodWar.mpq", "campaign\\expzerg\\zerg04b", true, ""},
			{"bw-zerg04c", "bw-zerg", "Episode VI: Queen of Blades (BW Zerg)", 4, "Liberation of Korhal (C)", "BroodWar.mpq", "campaign\\expzerg\\zerg04c", true, ""},
			{"bw-zerg04d", "bw-zerg", "Episode VI: Queen of Blades (BW Zerg)", 4, "Liberation of Korhal (D)", "BroodWar.mpq", "campaign\\expzerg\\zerg04d", true, ""},
			{"bw-zerg04e", "bw-zerg", "Episode VI: Queen of Blades (BW Zerg)", 4, "Liberation of Korhal (E)", "BroodWar.mpq", "campaign\\expzerg\\zerg04e", true, ""},
			{"bw-zerg04f", "bw-zerg", "Episode VI: Queen of Blades (BW Zerg)", 4, "Liberation of Korhal (F)", "BroodWar.mpq", "campaign\\expzerg\\zerg04f", true, ""},
			{"bw-zerg05",  "bw-zerg", "Episode VI: Queen of Blades (BW Zerg)", 5, "True Colors",              "BroodWar.mpq", "campaign\\expzerg\\zerg05", true, ""},
			{"bw-zerg06",  "bw-zerg", "Episode VI: Queen of Blades (BW Zerg)", 6, "Fury of the Swarm",        "BroodWar.mpq", "campaign\\expzerg\\zerg06", true, ""},
			{"bw-zerg07",  "bw-zerg", "Episode VI: Queen of Blades (BW Zerg)", 7, "The Drawing of the Web",   "BroodWar.mpq", "campaign\\expzerg\\zerg07", true, ""},
			{"bw-zerg08",  "bw-zerg", "Episode VI: Queen of Blades (BW Zerg)", 8, "To Slay the Beast",        "BroodWar.mpq", "campaign\\expzerg\\zerg08", true, ""},
			{"bw-zerg09",  "bw-zerg", "Episode VI: Queen of Blades (BW Zerg)", 9, "The Reckoning",            "BroodWar.mpq", "campaign\\expzerg\\zerg09", true, ""},
			{"bw-bonus",   "bw-zerg", "Episode VI: Queen of Blades (BW Zerg)", 0, "Dark Origin (Bonus)",      "BroodWar.mpq", "campaign\\expzerg\\bonus", true, ""},
			{"bw-zerg10",  "bw-zerg", "Episode VI: Queen of Blades (BW Zerg)", 10, "Omega",                   "BroodWar.mpq", "campaign\\expzerg\\zerg10", true, ""},
		};
		return list;
	}
	static std::string lower(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
	static std::string strip_ext(std::string s) {
		size_t slash = s.find_last_of("/\\"); if (slash != std::string::npos) s = s.substr(slash + 1);
		size_t dot = s.rfind('.'); if (dot != std::string::npos) s = s.substr(0, dot);
		return lower(s);
	}
	static const CampaignMission* by_id(const std::string& id) {
		std::string k = lower(id);
		for (const auto& m : all()) if (lower(m.id) == k) return &m;
		return nullptr;
	}
	// Resolve an episode ("terran", "bw-zerg"), episode:N ("terran:3"), or mission id ("terran01", "tutorial", "bw-terran05b").
	static const CampaignMission* resolve(const std::string& spec, const CampaignProgress* prog = nullptr) {
		std::string k = lower(spec);
		if (const auto* m = by_id(k)) return m;
		size_t colon = k.find(':');
		if (colon != std::string::npos) {
			std::string ep = k.substr(0, colon); int num = std::atoi(k.substr(colon + 1).c_str());
			for (const auto& m : all()) if (m.episode == ep && m.number == num) return &m;
			return nullptr;
		}
		// Episode name: first unfinished playable mission (starting at number >= 1), else first playable mission.
		const CampaignMission* first = nullptr;
		for (const auto& m : all()) {
			if (m.episode != k || !m.playable || m.number == 0) continue;
			if (!first) first = &m;
			if (!prog || !prog->is_completed(m.id)) return &m;
		}
		return first;
	}
	// Next playable mission after `cur`: uses Set Next Scenario (`next_scen`) when it matches a mission in the episode,
	// otherwise advances in episode order (skipping variants of the same mission number and unplayable Installation maps).
	static const CampaignMission* next_after(const CampaignMission& cur, const std::string& next_scen = "") {
		if (!next_scen.empty()) {
			std::string want = strip_ext(next_scen);
			for (const auto& m : all()) {
				if (m.episode != cur.episode) continue;
				if (lower(m.id) == want || strip_ext(m.map_path) == want) return m.playable ? &m : next_after(m);
			}
			for (const auto& m : all()) if (lower(m.id) == want || strip_ext(m.map_path) == want) return m.playable ? &m : next_after(m);
		}
		bool seen = false;
		for (const auto& m : all()) {
			if (&m == &cur) { seen = true; continue; }
			if (!seen || m.episode != cur.episode) continue;
			if (m.number == 0) continue; // bonus is entered via Set Next Scenario or directly
			if (cur.number > 0 && m.number == cur.number) continue; // skip sibling branch variants (e.g. 05a -> skip 05b)
			if (m.playable) return &m;
		}
		return nullptr;
	}
	// Load staredit\scenario.chk directly out of StarCraft.mpq or BroodWar.mpq in `install_dir`.
	static std::vector<uint8_t> load_chk(const std::string& install_dir, const CampaignMission& m) {
		if (install_dir.empty()) throw std::runtime_error("campaign mode needs --install DIR (folder containing StarCraft.mpq / BroodWar.mpq)");
		std::string mpq_path = install_dir + "/" + m.mpq;
		if (!std::filesystem::exists(mpq_path)) throw std::runtime_error("campaign MPQ not found: " + mpq_path);
		bwgame::data_loading::mpq_file<> mpq(mpq_path);
		bwgame::a_vector<uint8_t> d;
		mpq(d, m.map_path + "\\staredit\\scenario.chk");
		return std::vector<uint8_t>(d.begin(), d.end());
	}
	static bool has_install(const std::string& install_dir) {
		return !install_dir.empty() && std::filesystem::exists(install_dir + "/StarCraft.mpq");
	}
	static std::string summary(const CampaignProgress* prog = nullptr) {
		std::ostringstream os; std::string cur_ep;
		for (const auto& m : all()) {
			if (m.episode != cur_ep) { cur_ep = m.episode; os << "\n" << m.episode_name << "  (--campaign " << m.episode << ")\n"; }
			const char* mark = !m.playable ? "[skip]" : (prog && prog->is_completed(m.id)) ? "[done]" : "[    ]";
			os << "  " << mark << " " << m.id;
			for (size_t pad = m.id.size(); pad < 14; ++pad) os << ' ';
			os << m.title;
			if (!m.playable) os << " (" << m.reason << ")";
			os << "\n";
		}
		return os.str();
	}
};

} // namespace fp
