// Each race's tech tree as a table (decision G11): what builds each unit, building, research and upgrade, and what it
// needs. OpenBW's own rules are hand-written checks (unit_can_build, unit_can_research, unit_can_upgrade), not data, so
// the production director (fp_director.h) plans from these tables, and fp_dirtest checks them against OpenBW: with all
// requirements every entry is possible, and without any one of them the entries that need it are not.
// Names are the ones --produce and the HUD use; they are unique over the three races.
// How an entry is made follows from its producer (`at`, make()): a worker places a building, a larva morphs into a
// unit, a Hydralisk or Mutalisk morphs into another, a Zerg building into another (Lair, Hive, Greater Spire, Sunken
// and Spore Colony), a Terran building adds an add-on, and any other building trains it.
// A requirement is met by its later forms too, as OpenBW reads them (satisfies): a Lair or Hive for a Hatchery, a Hive
// for a Lair, a Greater Spire for a Spire.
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
	std::vector<UnitTypes> needs_l3 = {}; // upgrades only: what level 3 needs besides (Zerg: a Hive)
	TechTypes tech = TechTypes::None;     // a research the player must have (the Lurker: Lurker Aspect)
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
inline bool is_addon_type(UnitTypes t) { return t == UnitTypes::Terran_Comsat_Station || t == UnitTypes::Terran_Nuclear_Silo || t == UnitTypes::Terran_Machine_Shop || t == UnitTypes::Terran_Control_Tower || t == UnitTypes::Terran_Covert_Ops || t == UnitTypes::Terran_Physics_Lab; }
inline const std::vector<Item>& protoss() {
	using U = UnitTypes; using T = TechTypes; using G = UpgradeTypes; const U none = U::None;
	static const std::vector<Item> items = {
		// units (Archons and Dark Archons, two units merging, are not made this way)
		{Kind::unit, (int)U::Protoss_Probe, "probe", U::Protoss_Nexus, none, {}},
		{Kind::unit, (int)U::Protoss_Zealot, "zealot", U::Protoss_Gateway, none, {}},
		{Kind::unit, (int)U::Protoss_Dragoon, "dragoon", U::Protoss_Gateway, none, {U::Protoss_Cybernetics_Core}},
		{Kind::unit, (int)U::Protoss_High_Templar, "high_templar", U::Protoss_Gateway, none, {U::Protoss_Templar_Archives}},
		{Kind::unit, (int)U::Protoss_Dark_Templar, "dark_templar", U::Protoss_Gateway, none, {U::Protoss_Templar_Archives}},
		{Kind::unit, (int)U::Protoss_Shuttle, "shuttle", U::Protoss_Robotics_Facility, none, {}},
		{Kind::unit, (int)U::Protoss_Reaver, "reaver", U::Protoss_Robotics_Facility, none, {U::Protoss_Robotics_Support_Bay}},
		{Kind::unit, (int)U::Protoss_Observer, "observer", U::Protoss_Robotics_Facility, none, {U::Protoss_Observatory}},
		{Kind::unit, (int)U::Protoss_Scout, "scout", U::Protoss_Stargate, none, {}},
		{Kind::unit, (int)U::Protoss_Corsair, "corsair", U::Protoss_Stargate, none, {}},
		{Kind::unit, (int)U::Protoss_Carrier, "carrier", U::Protoss_Stargate, none, {U::Protoss_Fleet_Beacon}},
		{Kind::unit, (int)U::Protoss_Arbiter, "arbiter", U::Protoss_Stargate, none, {U::Protoss_Arbiter_Tribunal}},
		// buildings (warped in by a Probe; all but the Nexus, Pylon and Assimilator in a Pylon's power)
		{Kind::unit, (int)U::Protoss_Nexus, "nexus", U::Protoss_Probe, none, {}},
		{Kind::unit, (int)U::Protoss_Pylon, "pylon", U::Protoss_Probe, none, {}},
		{Kind::unit, (int)U::Protoss_Assimilator, "assimilator", U::Protoss_Probe, none, {}},
		{Kind::unit, (int)U::Protoss_Gateway, "gateway", U::Protoss_Probe, none, {U::Protoss_Nexus}},
		{Kind::unit, (int)U::Protoss_Forge, "forge", U::Protoss_Probe, none, {U::Protoss_Nexus}},
		{Kind::unit, (int)U::Protoss_Photon_Cannon, "photon_cannon", U::Protoss_Probe, none, {U::Protoss_Forge}},
		{Kind::unit, (int)U::Protoss_Shield_Battery, "shield_battery", U::Protoss_Probe, none, {U::Protoss_Gateway}},
		{Kind::unit, (int)U::Protoss_Cybernetics_Core, "cybernetics_core", U::Protoss_Probe, none, {U::Protoss_Gateway}},
		{Kind::unit, (int)U::Protoss_Robotics_Facility, "robotics_facility", U::Protoss_Probe, none, {U::Protoss_Cybernetics_Core}},
		{Kind::unit, (int)U::Protoss_Stargate, "stargate", U::Protoss_Probe, none, {U::Protoss_Cybernetics_Core}},
		{Kind::unit, (int)U::Protoss_Citadel_of_Adun, "citadel_of_adun", U::Protoss_Probe, none, {U::Protoss_Cybernetics_Core}},
		{Kind::unit, (int)U::Protoss_Robotics_Support_Bay, "robotics_support_bay", U::Protoss_Probe, none, {U::Protoss_Robotics_Facility}},
		{Kind::unit, (int)U::Protoss_Observatory, "observatory", U::Protoss_Probe, none, {U::Protoss_Robotics_Facility}},
		{Kind::unit, (int)U::Protoss_Fleet_Beacon, "fleet_beacon", U::Protoss_Probe, none, {U::Protoss_Stargate}},
		{Kind::unit, (int)U::Protoss_Templar_Archives, "templar_archives", U::Protoss_Probe, none, {U::Protoss_Citadel_of_Adun}},
		{Kind::unit, (int)U::Protoss_Arbiter_Tribunal, "arbiter_tribunal", U::Protoss_Probe, none, {U::Protoss_Templar_Archives, U::Protoss_Stargate}},
		// research
		{Kind::research, (int)T::Psionic_Storm, "psionic_storm", U::Protoss_Templar_Archives, none, {}},
		{Kind::research, (int)T::Hallucination, "hallucination", U::Protoss_Templar_Archives, none, {}},
		{Kind::research, (int)T::Mind_Control, "mind_control", U::Protoss_Templar_Archives, none, {}},
		{Kind::research, (int)T::Maelstrom, "maelstrom", U::Protoss_Templar_Archives, none, {}},
		{Kind::research, (int)T::Recall, "recall", U::Protoss_Arbiter_Tribunal, none, {}},
		{Kind::research, (int)T::Stasis_Field, "stasis_field", U::Protoss_Arbiter_Tribunal, none, {}},
		{Kind::research, (int)T::Disruption_Web, "disruption_web", U::Protoss_Fleet_Beacon, none, {}},
		// upgrades (levels 2 and 3: ground ones a Templar Archives, air ones a Fleet Beacon, shields a Cybernetics Core)
		{Kind::upgrade, (int)G::Protoss_Ground_Weapons, "protoss_ground_weapons", U::Protoss_Forge, none, {}, {U::Protoss_Templar_Archives}},
		{Kind::upgrade, (int)G::Protoss_Ground_Armor, "protoss_ground_armor", U::Protoss_Forge, none, {}, {U::Protoss_Templar_Archives}},
		{Kind::upgrade, (int)G::Protoss_Plasma_Shields, "protoss_plasma_shields", U::Protoss_Forge, none, {}, {U::Protoss_Cybernetics_Core}},
		{Kind::upgrade, (int)G::Protoss_Air_Weapons, "protoss_air_weapons", U::Protoss_Cybernetics_Core, none, {}, {U::Protoss_Fleet_Beacon}},
		{Kind::upgrade, (int)G::Protoss_Air_Armor, "protoss_air_armor", U::Protoss_Cybernetics_Core, none, {}, {U::Protoss_Fleet_Beacon}},
		{Kind::upgrade, (int)G::Singularity_Charge, "singularity_charge", U::Protoss_Cybernetics_Core, none, {}},
		{Kind::upgrade, (int)G::Leg_Enhancements, "leg_enhancements", U::Protoss_Citadel_of_Adun, none, {}},
		{Kind::upgrade, (int)G::Scarab_Damage, "scarab_damage", U::Protoss_Robotics_Support_Bay, none, {}},
		{Kind::upgrade, (int)G::Reaver_Capacity, "reaver_capacity", U::Protoss_Robotics_Support_Bay, none, {}},
		{Kind::upgrade, (int)G::Gravitic_Drive, "gravitic_drive", U::Protoss_Robotics_Support_Bay, none, {}},
		{Kind::upgrade, (int)G::Sensor_Array, "sensor_array", U::Protoss_Observatory, none, {}},
		{Kind::upgrade, (int)G::Gravitic_Boosters, "gravitic_boosters", U::Protoss_Observatory, none, {}},
		{Kind::upgrade, (int)G::Khaydarin_Amulet, "khaydarin_amulet", U::Protoss_Templar_Archives, none, {}},
		{Kind::upgrade, (int)G::Argus_Talisman, "argus_talisman", U::Protoss_Templar_Archives, none, {}},
		{Kind::upgrade, (int)G::Apial_Sensors, "apial_sensors", U::Protoss_Fleet_Beacon, none, {}},
		{Kind::upgrade, (int)G::Gravitic_Thrusters, "gravitic_thrusters", U::Protoss_Fleet_Beacon, none, {}},
		{Kind::upgrade, (int)G::Carrier_Capacity, "carrier_capacity", U::Protoss_Fleet_Beacon, none, {}},
		{Kind::upgrade, (int)G::Argus_Jewel, "argus_jewel", U::Protoss_Fleet_Beacon, none, {}},
		{Kind::upgrade, (int)G::Khaydarin_Core, "khaydarin_core", U::Protoss_Arbiter_Tribunal, none, {}},
	};
	return items;
}
inline const std::vector<Item>& zerg() {
	using U = UnitTypes; using T = TechTypes; using G = UpgradeTypes; const U none = U::None;
	static const std::vector<Item> items = {
		// units: from larvae; a Lurker from a Hydralisk, Guardians and Devourers from a Mutalisk
		{Kind::unit, (int)U::Zerg_Drone, "drone", U::Zerg_Larva, none, {}},
		{Kind::unit, (int)U::Zerg_Zergling, "zergling", U::Zerg_Larva, none, {U::Zerg_Spawning_Pool}},
		{Kind::unit, (int)U::Zerg_Overlord, "overlord", U::Zerg_Larva, none, {}},
		{Kind::unit, (int)U::Zerg_Hydralisk, "hydralisk", U::Zerg_Larva, none, {U::Zerg_Hydralisk_Den}},
		{Kind::unit, (int)U::Zerg_Lurker, "lurker", U::Zerg_Hydralisk, none, {}, {}, {}, T::Lurker_Aspect},
		{Kind::unit, (int)U::Zerg_Mutalisk, "mutalisk", U::Zerg_Larva, none, {U::Zerg_Spire}},
		{Kind::unit, (int)U::Zerg_Scourge, "scourge", U::Zerg_Larva, none, {U::Zerg_Spire}},
		{Kind::unit, (int)U::Zerg_Guardian, "guardian", U::Zerg_Mutalisk, none, {U::Zerg_Greater_Spire}},
		{Kind::unit, (int)U::Zerg_Devourer, "devourer", U::Zerg_Mutalisk, none, {U::Zerg_Greater_Spire}},
		{Kind::unit, (int)U::Zerg_Queen, "queen", U::Zerg_Larva, none, {U::Zerg_Queens_Nest}},
		{Kind::unit, (int)U::Zerg_Ultralisk, "ultralisk", U::Zerg_Larva, none, {U::Zerg_Ultralisk_Cavern}},
		{Kind::unit, (int)U::Zerg_Defiler, "defiler", U::Zerg_Larva, none, {U::Zerg_Defiler_Mound}},
		// buildings: a Drone becomes one (on creep, but for the Hatchery and Extractor)
		{Kind::unit, (int)U::Zerg_Hatchery, "hatchery", U::Zerg_Drone, none, {}},
		{Kind::unit, (int)U::Zerg_Extractor, "extractor", U::Zerg_Drone, none, {}},
		{Kind::unit, (int)U::Zerg_Creep_Colony, "creep_colony", U::Zerg_Drone, none, {}},
		{Kind::unit, (int)U::Zerg_Spawning_Pool, "spawning_pool", U::Zerg_Drone, none, {U::Zerg_Hatchery}},
		{Kind::unit, (int)U::Zerg_Evolution_Chamber, "evolution_chamber", U::Zerg_Drone, none, {U::Zerg_Hatchery}},
		{Kind::unit, (int)U::Zerg_Hydralisk_Den, "hydralisk_den", U::Zerg_Drone, none, {U::Zerg_Spawning_Pool}},
		{Kind::unit, (int)U::Zerg_Spire, "spire", U::Zerg_Drone, none, {U::Zerg_Lair}},
		{Kind::unit, (int)U::Zerg_Queens_Nest, "queens_nest", U::Zerg_Drone, none, {U::Zerg_Lair}},
		{Kind::unit, (int)U::Zerg_Nydus_Canal, "nydus_canal", U::Zerg_Drone, none, {U::Zerg_Hive}},
		{Kind::unit, (int)U::Zerg_Ultralisk_Cavern, "ultralisk_cavern", U::Zerg_Drone, none, {U::Zerg_Hive}},
		{Kind::unit, (int)U::Zerg_Defiler_Mound, "defiler_mound", U::Zerg_Drone, none, {U::Zerg_Hive}},
		// buildings morphed from buildings
		{Kind::unit, (int)U::Zerg_Lair, "lair", U::Zerg_Hatchery, none, {U::Zerg_Spawning_Pool}},
		{Kind::unit, (int)U::Zerg_Hive, "hive", U::Zerg_Lair, none, {U::Zerg_Queens_Nest}},
		{Kind::unit, (int)U::Zerg_Greater_Spire, "greater_spire", U::Zerg_Spire, none, {U::Zerg_Hive}},
		{Kind::unit, (int)U::Zerg_Sunken_Colony, "sunken_colony", U::Zerg_Creep_Colony, none, {U::Zerg_Spawning_Pool}},
		{Kind::unit, (int)U::Zerg_Spore_Colony, "spore_colony", U::Zerg_Creep_Colony, none, {U::Zerg_Evolution_Chamber}},
		// research
		{Kind::research, (int)T::Burrowing, "burrowing", U::Zerg_Hatchery, none, {}},
		{Kind::research, (int)T::Spawn_Broodlings, "spawn_broodlings", U::Zerg_Queens_Nest, none, {}},
		{Kind::research, (int)T::Ensnare, "ensnare", U::Zerg_Queens_Nest, none, {}},
		{Kind::research, (int)T::Plague, "plague", U::Zerg_Defiler_Mound, none, {}},
		{Kind::research, (int)T::Consume, "consume", U::Zerg_Defiler_Mound, none, {}},
		{Kind::research, (int)T::Lurker_Aspect, "lurker_aspect", U::Zerg_Hydralisk_Den, none, {U::Zerg_Lair}},
		// upgrades (weapons and carapaces: level 2 a Lair, level 3 a Hive)
		{Kind::upgrade, (int)G::Zerg_Melee_Attacks, "zerg_melee_attacks", U::Zerg_Evolution_Chamber, none, {}, {U::Zerg_Lair}, {U::Zerg_Hive}},
		{Kind::upgrade, (int)G::Zerg_Missile_Attacks, "zerg_missile_attacks", U::Zerg_Evolution_Chamber, none, {}, {U::Zerg_Lair}, {U::Zerg_Hive}},
		{Kind::upgrade, (int)G::Zerg_Carapace, "zerg_carapace", U::Zerg_Evolution_Chamber, none, {}, {U::Zerg_Lair}, {U::Zerg_Hive}},
		{Kind::upgrade, (int)G::Zerg_Flyer_Attacks, "zerg_flyer_attacks", U::Zerg_Spire, none, {}, {U::Zerg_Lair}, {U::Zerg_Hive}},
		{Kind::upgrade, (int)G::Zerg_Flyer_Carapace, "zerg_flyer_carapace", U::Zerg_Spire, none, {}, {U::Zerg_Lair}, {U::Zerg_Hive}},
		{Kind::upgrade, (int)G::Ventral_Sacs, "ventral_sacs", U::Zerg_Lair, none, {}},
		{Kind::upgrade, (int)G::Antennae, "antennae", U::Zerg_Lair, none, {}},
		{Kind::upgrade, (int)G::Pneumatized_Carapace, "pneumatized_carapace", U::Zerg_Lair, none, {}},
		{Kind::upgrade, (int)G::Metabolic_Boost, "metabolic_boost", U::Zerg_Spawning_Pool, none, {}},
		{Kind::upgrade, (int)G::Adrenal_Glands, "adrenal_glands", U::Zerg_Spawning_Pool, none, {U::Zerg_Hive}},
		{Kind::upgrade, (int)G::Muscular_Augments, "muscular_augments", U::Zerg_Hydralisk_Den, none, {}},
		{Kind::upgrade, (int)G::Grooved_Spines, "grooved_spines", U::Zerg_Hydralisk_Den, none, {}},
		{Kind::upgrade, (int)G::Gamete_Meiosis, "gamete_meiosis", U::Zerg_Queens_Nest, none, {}},
		{Kind::upgrade, (int)G::Metasynaptic_Node, "metasynaptic_node", U::Zerg_Defiler_Mound, none, {}},
		{Kind::upgrade, (int)G::Chitinous_Plating, "chitinous_plating", U::Zerg_Ultralisk_Cavern, none, {}},
		{Kind::upgrade, (int)G::Anabolic_Synthesis, "anabolic_synthesis", U::Zerg_Ultralisk_Cavern, none, {}},
	};
	return items;
}
// The table of a race (bwgame race_t: 0 Zerg, 1 Terran, 2 Protoss).
inline const std::vector<Item>& table(int race) { return race == 0 ? zerg() : race == 2 ? protoss() : terran(); }
inline const Item* find(Kind k, int id) { for (int r = 0; r < 3; ++r) for (auto& i : table(r)) if (i.kind == k && i.id == id) return &i; return nullptr; }
inline const Item* find(const std::string& name) { for (int r = 0; r < 3; ++r) for (auto& i : table(r)) if (name == i.name) return &i; return nullptr; }
// The race whose table holds the entry.
inline int race_of(const Item* it) { for (int r = 0; r < 3; ++r) { auto& t = table(r); if (it >= &t.front() && it <= &t.back()) return r; } return -1; }
// Whether having `have` meets a requirement of `need`: itself, or a later form of it (as OpenBW's checks read them).
inline bool satisfies(UnitTypes have, UnitTypes need) {
	using U = UnitTypes;
	return have == need || (need == U::Zerg_Hatchery && (have == U::Zerg_Lair || have == U::Zerg_Hive)) || (need == U::Zerg_Lair && have == U::Zerg_Hive)
		|| (need == U::Zerg_Spire && have == U::Zerg_Greater_Spire);
}
inline bool is_worker(UnitTypes t) { return t == UnitTypes::Terran_SCV || t == UnitTypes::Protoss_Probe || t == UnitTypes::Zerg_Drone; }
// How an entry of kind unit is made.
enum class Make { train, place, larva, morph_unit, morph_building, addon };
inline Make make(const Item& it) {
	using U = UnitTypes;
	if (is_worker(it.at)) return Make::place;
	if (it.at == U::Zerg_Larva) return Make::larva;
	if (it.at == U::Zerg_Hydralisk || it.at == U::Zerg_Mutalisk) return Make::morph_unit;
	if (it.at == U::Zerg_Hatchery || it.at == U::Zerg_Lair || it.at == U::Zerg_Spire || it.at == U::Zerg_Creep_Colony) return Make::morph_building;
	if (is_addon_type((U)it.id)) return Make::addon;
	return Make::train;
}
inline bool is_addon(UnitTypes t) { return is_addon_type(t); }
// Buildings that take an add-on (they need room for it on their right).
inline bool takes_addon(UnitTypes t) { return t == UnitTypes::Terran_Command_Center || t == UnitTypes::Terran_Factory || t == UnitTypes::Terran_Starport || t == UnitTypes::Terran_Science_Facility; }

} // namespace tech
} // namespace fp
