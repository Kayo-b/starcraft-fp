// The Terran tech tree as a table (decision G11): what builds each unit, building, research and upgrade, and what it
// needs. OpenBW's own rules are hand-written checks (unit_can_build, unit_can_research, unit_can_upgrade), not data, so
// the production director (fp_director.h) plans from this table, and fp_dirtest checks the table against OpenBW: with all
// requirements every entry is possible, and without any one of them the entries that need it are not.
// Names are the ones --produce and the HUD use.
#pragma once
#include "bwgame.h"
#include <string>
#include <vector>

namespace fp {
namespace tech {
using bwgame::UnitTypes; using bwgame::TechTypes; using bwgame::UpgradeTypes;

enum class Kind { unit, research, upgrade };
struct Item {
	Kind kind; int id; const char* name;
	UnitTypes at;                 // the producer: a building (units, research, upgrades) or the SCV (buildings)
	UnitTypes addon;              // the producer's required add-on (None: none)
	std::vector<UnitTypes> needs; // other buildings the player must have, completed
	std::vector<UnitTypes> needs_l2; // upgrades only: what levels 2 and 3 need besides
};

inline const std::vector<Item>& terran() {
	using U = UnitTypes; using T = TechTypes; using G = UpgradeTypes; const U none = U::None;
	static const std::vector<Item> items = {
		// units
		{Kind::unit, (int)U::Terran_SCV, "scv", U::Terran_Command_Center, none, {}},
		{Kind::unit, (int)U::Terran_Marine, "marine", U::Terran_Barracks, none, {}},
		{Kind::unit, (int)U::Terran_Firebat, "firebat", U::Terran_Barracks, none, {U::Terran_Academy}},
		{Kind::unit, (int)U::Terran_Medic, "medic", U::Terran_Barracks, none, {U::Terran_Academy}},
		{Kind::unit, (int)U::Terran_Ghost, "ghost", U::Terran_Barracks, none, {U::Terran_Academy, U::Terran_Covert_Ops}},
		{Kind::unit, (int)U::Terran_Vulture, "vulture", U::Terran_Factory, none, {}},
		{Kind::unit, (int)U::Terran_Siege_Tank_Tank_Mode, "siege_tank", U::Terran_Factory, U::Terran_Machine_Shop, {}},
		{Kind::unit, (int)U::Terran_Goliath, "goliath", U::Terran_Factory, none, {U::Terran_Armory}},
		{Kind::unit, (int)U::Terran_Wraith, "wraith", U::Terran_Starport, none, {}},
		{Kind::unit, (int)U::Terran_Dropship, "dropship", U::Terran_Starport, U::Terran_Control_Tower, {}},
		{Kind::unit, (int)U::Terran_Science_Vessel, "science_vessel", U::Terran_Starport, U::Terran_Control_Tower, {U::Terran_Science_Facility}},
		{Kind::unit, (int)U::Terran_Battlecruiser, "battlecruiser", U::Terran_Starport, U::Terran_Control_Tower, {U::Terran_Science_Facility, U::Terran_Physics_Lab}},
		{Kind::unit, (int)U::Terran_Valkyrie, "valkyrie", U::Terran_Starport, U::Terran_Control_Tower, {U::Terran_Armory}},
		// buildings (built by an SCV) and add-ons (built by their building)
		{Kind::unit, (int)U::Terran_Command_Center, "command_center", U::Terran_SCV, none, {}},
		{Kind::unit, (int)U::Terran_Supply_Depot, "supply_depot", U::Terran_SCV, none, {}},
		{Kind::unit, (int)U::Terran_Refinery, "refinery", U::Terran_SCV, none, {}},
		{Kind::unit, (int)U::Terran_Barracks, "barracks", U::Terran_SCV, none, {U::Terran_Command_Center}},
		{Kind::unit, (int)U::Terran_Engineering_Bay, "engineering_bay", U::Terran_SCV, none, {U::Terran_Command_Center}},
		{Kind::unit, (int)U::Terran_Bunker, "bunker", U::Terran_SCV, none, {U::Terran_Barracks}},
		{Kind::unit, (int)U::Terran_Academy, "academy", U::Terran_SCV, none, {U::Terran_Barracks}},
		{Kind::unit, (int)U::Terran_Missile_Turret, "missile_turret", U::Terran_SCV, none, {U::Terran_Engineering_Bay}},
		{Kind::unit, (int)U::Terran_Factory, "factory", U::Terran_SCV, none, {U::Terran_Barracks}},
		{Kind::unit, (int)U::Terran_Armory, "armory", U::Terran_SCV, none, {U::Terran_Factory}},
		{Kind::unit, (int)U::Terran_Starport, "starport", U::Terran_SCV, none, {U::Terran_Factory}},
		{Kind::unit, (int)U::Terran_Science_Facility, "science_facility", U::Terran_SCV, none, {U::Terran_Starport}},
		{Kind::unit, (int)U::Terran_Comsat_Station, "comsat_station", U::Terran_Command_Center, none, {U::Terran_Academy}},
		{Kind::unit, (int)U::Terran_Machine_Shop, "machine_shop", U::Terran_Factory, none, {}},
		{Kind::unit, (int)U::Terran_Control_Tower, "control_tower", U::Terran_Starport, none, {}},
		{Kind::unit, (int)U::Terran_Covert_Ops, "covert_ops", U::Terran_Science_Facility, none, {}},
		{Kind::unit, (int)U::Terran_Physics_Lab, "physics_lab", U::Terran_Science_Facility, none, {}},
		// research
		{Kind::research, (int)T::Stim_Packs, "stim_packs", U::Terran_Academy, none, {}},
		{Kind::research, (int)T::Restoration, "restoration", U::Terran_Academy, none, {}},
		{Kind::research, (int)T::Optical_Flare, "optical_flare", U::Terran_Academy, none, {}},
		{Kind::research, (int)T::Tank_Siege_Mode, "siege_mode", U::Terran_Machine_Shop, none, {}},
		{Kind::research, (int)T::Spider_Mines, "spider_mines", U::Terran_Machine_Shop, none, {}},
		{Kind::research, (int)T::Cloaking_Field, "cloaking_field", U::Terran_Control_Tower, none, {}},
		{Kind::research, (int)T::EMP_Shockwave, "emp_shockwave", U::Terran_Science_Facility, none, {}},
		{Kind::research, (int)T::Irradiate, "irradiate", U::Terran_Science_Facility, none, {}},
		{Kind::research, (int)T::Lockdown, "lockdown", U::Terran_Covert_Ops, none, {}},
		{Kind::research, (int)T::Personnel_Cloaking, "personnel_cloaking", U::Terran_Covert_Ops, none, {}},
		{Kind::research, (int)T::Yamato_Gun, "yamato_gun", U::Terran_Physics_Lab, none, {}},
		// upgrades (levels 2 and 3 of the weapons and armour need a Science Facility)
		{Kind::upgrade, (int)G::Terran_Infantry_Weapons, "infantry_weapons", U::Terran_Engineering_Bay, none, {}, {U::Terran_Science_Facility}},
		{Kind::upgrade, (int)G::Terran_Infantry_Armor, "infantry_armor", U::Terran_Engineering_Bay, none, {}, {U::Terran_Science_Facility}},
		{Kind::upgrade, (int)G::Terran_Vehicle_Weapons, "vehicle_weapons", U::Terran_Armory, none, {}, {U::Terran_Science_Facility}},
		{Kind::upgrade, (int)G::Terran_Vehicle_Plating, "vehicle_plating", U::Terran_Armory, none, {}, {U::Terran_Science_Facility}},
		{Kind::upgrade, (int)G::Terran_Ship_Weapons, "ship_weapons", U::Terran_Armory, none, {}, {U::Terran_Science_Facility}},
		{Kind::upgrade, (int)G::Terran_Ship_Plating, "ship_plating", U::Terran_Armory, none, {}, {U::Terran_Science_Facility}},
		{Kind::upgrade, (int)G::U_238_Shells, "u238_shells", U::Terran_Academy, none, {}},
		{Kind::upgrade, (int)G::Caduceus_Reactor, "caduceus_reactor", U::Terran_Academy, none, {}},
		{Kind::upgrade, (int)G::Ion_Thrusters, "ion_thrusters", U::Terran_Machine_Shop, none, {}},
		{Kind::upgrade, (int)G::Charon_Boosters, "charon_boosters", U::Terran_Machine_Shop, none, {U::Terran_Armory}},
		{Kind::upgrade, (int)G::Apollo_Reactor, "apollo_reactor", U::Terran_Control_Tower, none, {}},
		{Kind::upgrade, (int)G::Titan_Reactor, "titan_reactor", U::Terran_Science_Facility, none, {}},
		{Kind::upgrade, (int)G::Ocular_Implants, "ocular_implants", U::Terran_Covert_Ops, none, {}},
		{Kind::upgrade, (int)G::Moebius_Reactor, "moebius_reactor", U::Terran_Covert_Ops, none, {}},
		{Kind::upgrade, (int)G::Colossus_Reactor, "colossus_reactor", U::Terran_Physics_Lab, none, {}},
	};
	return items;
}
inline const Item* find(Kind k, int id) { for (auto& i : terran()) if (i.kind == k && i.id == id) return &i; return nullptr; }
inline const Item* find(const std::string& name) { for (auto& i : terran()) if (name == i.name) return &i; return nullptr; }
inline bool is_addon(UnitTypes t) { return t == UnitTypes::Terran_Comsat_Station || t == UnitTypes::Terran_Nuclear_Silo || t == UnitTypes::Terran_Machine_Shop || t == UnitTypes::Terran_Control_Tower || t == UnitTypes::Terran_Covert_Ops || t == UnitTypes::Terran_Physics_Lab; }
// Buildings that take an add-on (they need room for it on their right).
inline bool takes_addon(UnitTypes t) { return t == UnitTypes::Terran_Command_Center || t == UnitTypes::Terran_Factory || t == UnitTypes::Terran_Starport || t == UnitTypes::Terran_Science_Facility; }

} // namespace tech
} // namespace fp
