// Which StarCraft units are drawn as 3D models, and the loaded models. The models are SC2 .m3 files from a local copy
// of the SC Evo Complete mod (its SCEvo_Assets.SC2Mod/Base.SC2Assets directory, passed as --models DIR); without it every
// unit stays a sprite. Buildings and mineral fields first: upright billboards of them fit a first-person view worst.
#pragma once
#include "bwgame.h"
#include "fp_m3.h"
#include <map>
#include <memory>
#include <string>

namespace fp {

// Unit type -> model file under the asset root. Buildings the mod has no live model for (Starport, Physics Lab, Armory,
// Lair, Hive, Hydralisk Den, Spire, Greater Spire, Ultralisk Cavern, Nydus Canal) and the Vespene Geyser keep sprites.
inline const char* model_file(bwgame::UnitTypes t) {
	using bwgame::UnitTypes;
	static const std::map<UnitTypes, const char*> files = {
		{UnitTypes::Terran_Command_Center, "Assets/Buildings/Terran/CommandCenterSCBW/CommandCenterSCBW.m3"},
		{UnitTypes::Terran_Comsat_Station, "Assets/Buildings/Terran/ComsatStationSCBW/ComsatStationSCBW.m3"},
		{UnitTypes::Terran_Nuclear_Silo, "Assets/Buildings/Terran/NuclearSiloSCBW/NuclearSiloSCBW.m3"},
		{UnitTypes::Terran_Supply_Depot, "Assets/Buildings/Terran/SupplyDepotSCBW/SupplyDepotSCBW.m3"},
		{UnitTypes::Terran_Refinery, "Assets/Buildings/Terran/RefinerySCBW/RefinerySCBW.m3"},
		{UnitTypes::Terran_Barracks, "Assets/Buildings/Terran/BarracksSCBW/BarracksSCBW.m3"},
		{UnitTypes::Terran_Academy, "Assets/Buildings/Terran/AcademySCBW/AcademySCBW.m3"},
		{UnitTypes::Terran_Factory, "Assets/Buildings/Terran/FactorySCBW/FactorySCBW.m3"},
		{UnitTypes::Terran_Control_Tower, "Assets/Buildings/Terran/ControlTowerSCBW/ControlTowerSCBW.m3"},
		{UnitTypes::Terran_Science_Facility, "Assets/Buildings/Terran/ScienceFacilitySCBW/ScienceFacilitySCBW.m3"},
		{UnitTypes::Terran_Covert_Ops, "Assets/Buildings/Terran/CovertOpsSCBW/CovertOpsSCBW.m3"},
		{UnitTypes::Terran_Machine_Shop, "Assets/Buildings/Terran/MachineShopSCBW/MachineShopSCBWFix.m3"},
		{UnitTypes::Terran_Engineering_Bay, "Assets/Buildings/Terran/EngineeringBaySCBW/EngineeringBaySCBW.m3"},
		{UnitTypes::Terran_Missile_Turret, "Assets/Buildings/Terran/MissileTurretSCBW/MissileTurretSCBW.m3"},
		{UnitTypes::Terran_Bunker, "Assets/Buildings/Terran/BunkerSCBW/BunkerSCBW.m3"},
		{UnitTypes::Zerg_Infested_Command_Center, "Assets/Buildings/Zerg/InfestedCommandCenterSCBW/InfestedCommandCenterSCBW.m3"},
		{UnitTypes::Zerg_Hatchery, "Assets/Buildings/Zerg/HatcherySCBW/HatcherySCBW.m3"},
		{UnitTypes::Zerg_Lair, "Assets/Buildings/Zerg/HatcherySCBW/HatcherySCBW.m3"},
		{UnitTypes::Zerg_Hive, "Assets/Buildings/Zerg/HatcherySCBW/HatcherySCBW.m3"},
		{UnitTypes::Zerg_Defiler_Mound, "Assets/Buildings/Zerg/DefilerMoundSCBW/DefilerMoundSCBW.m3"},
		{UnitTypes::Zerg_Queens_Nest, "Assets/Buildings/Zerg/QueensNestSCBW/QueensNestSCBW.m3"},
		{UnitTypes::Zerg_Evolution_Chamber, "Assets/Buildings/Zerg/EvolutionChamberSCBW/EvolutionChamberSCBW.m3"},
		{UnitTypes::Zerg_Spawning_Pool, "Assets/Buildings/Zerg/SpawningPoolSCBW/SpawningPoolSCBW.m3"},
		{UnitTypes::Zerg_Creep_Colony, "Assets/Buildings/Zerg/CreepColonySCBW/CreepColonySCBW.m3"},
		{UnitTypes::Zerg_Spore_Colony, "Assets/Buildings/Zerg/SporeColonySCBW/SporeColonySCBW.m3"},
		{UnitTypes::Zerg_Sunken_Colony, "Assets/Buildings/Zerg/SunkenColonySCBW/SunkenColonySCBW.m3"},
		{UnitTypes::Zerg_Extractor, "Assets/Buildings/Zerg/ExtractorSCBW/ExtractorSCBW.m3"},
		{UnitTypes::Protoss_Nexus, "Assets/Buildings/Protoss/NexusSCBW/NexusSCBW.m3"},
		{UnitTypes::Protoss_Robotics_Facility, "Assets/Buildings/Protoss/RoboticsFacilitySCBW/RoboticsFacilitySCBW.m3"},
		{UnitTypes::Protoss_Pylon, "Assets/Buildings/Protoss/PylonSCBW/PylonSCBW.m3"},
		{UnitTypes::Protoss_Assimilator, "Assets/Buildings/Protoss/AssimilatorSCBW/AssimilatorSCBW.m3"},
		{UnitTypes::Protoss_Observatory, "Assets/Buildings/Protoss/ObservatorySCBW/ObservatorySCBW.m3"},
		{UnitTypes::Protoss_Gateway, "Assets/Buildings/Protoss/GatewaySCBW/GatewaySCBW.m3"},
		{UnitTypes::Protoss_Photon_Cannon, "Assets/Buildings/Protoss/PhotonCannonSCBW/PhotonCannonSCBW.m3"},
		{UnitTypes::Protoss_Citadel_of_Adun, "Assets/Buildings/Protoss/CitadelOfAdunSCBW/CitadelofAdunSCBW.m3"},
		{UnitTypes::Protoss_Cybernetics_Core, "Assets/Buildings/Protoss/CyberneticsCoreSCBW/CyberneticsCoreSCBW.m3"},
		{UnitTypes::Protoss_Templar_Archives, "Assets/Buildings/Protoss/TemplarArchivesSCBW/TemplarArchivesSCBW.m3"},
		{UnitTypes::Protoss_Forge, "Assets/Buildings/Protoss/ForgeSCBW/ForgeSCBW.m3"},
		{UnitTypes::Protoss_Stargate, "Assets/Buildings/Protoss/StargateSCBW/StargateSCBW.m3"},
		{UnitTypes::Protoss_Fleet_Beacon, "Assets/Buildings/Protoss/FleetBeaconSCBW/FleetBeaconSCBW.m3"},
		{UnitTypes::Protoss_Arbiter_Tribunal, "Assets/Buildings/Protoss/ArbiterTribunalSCBW/ArbiterTribunalSCBW.m3"},
		{UnitTypes::Protoss_Robotics_Support_Bay, "Assets/Buildings/Protoss/RoboticsSupportBaySCBW/RoboticsSupportBaySCBW.m3"},
		{UnitTypes::Protoss_Shield_Battery, "Assets/Buildings/Protoss/ShieldBatterySCBW/ShieldBatterySCBW.m3"},
		{UnitTypes::Resource_Mineral_Field, "Assets/Buildings/Resources/ResourceMineralClassicSCBW/ResourceMineralClassicSCBW_00.m3"},
		{UnitTypes::Resource_Mineral_Field_Type_2, "Assets/Buildings/Resources/ResourceMineralClassicSCBW/ResourceMineralClassicSCBW_01.m3"},
		{UnitTypes::Resource_Mineral_Field_Type_3, "Assets/Buildings/Resources/ResourceMineralClassicSCBW/ResourceMineralClassicSCBW_02.m3"},
	};
	auto it = files.find(t); return it == files.end() ? nullptr : it->second;
}

// Units with a textured model in the mod. Heroes use their unit's model. Animated (M3.6: Stand/Walk/Attack driven by OpenBW).
inline const char* unit_model_file(bwgame::UnitTypes t) {
	using bwgame::UnitTypes;
	static const std::map<UnitTypes, const char*> files = {
		{UnitTypes::Protoss_Zealot, "Assets/Units/Protoss/ZealotSCBW/ZealotSCBW.m3"},
		{UnitTypes::Hero_Fenix_Zealot, "Assets/Units/Protoss/ZealotSCBW/ZealotSCBW.m3"},
		{UnitTypes::Protoss_Dragoon, "Assets/Units/Protoss/DragoonSCBW/DragoonSCBW.m3"},
		{UnitTypes::Hero_Fenix_Dragoon, "Assets/Units/Protoss/DragoonSCBW/DragoonSCBW.m3"},
		{UnitTypes::Protoss_High_Templar, "Assets/Units/Protoss/HighTemplarSCBW/HighTemplarSCBW.m3"},
		{UnitTypes::Hero_Tassadar, "Assets/Units/Protoss/HighTemplarSCBW/HighTemplarSCBW.m3"},
		{UnitTypes::Hero_Aldaris, "Assets/Units/Protoss/HighTemplarSCBW/HighTemplarSCBW.m3"},
		{UnitTypes::Protoss_Archon, "Assets/Units/Protoss/ArchonSCBW/ArchonSCBW.m3"},
		{UnitTypes::Protoss_Dark_Archon, "Assets/Units/Protoss/DarkArchonSCBW/DarkArchonSCBW.m3"},
		{UnitTypes::Protoss_Reaver, "Assets/Units/Protoss/ReaverSCBW/ReaverSCBW.m3"},
		{UnitTypes::Hero_Warbringer, "Assets/Units/Protoss/ReaverSCBW/ReaverSCBW.m3"},
		{UnitTypes::Protoss_Shuttle, "Assets/Units/Protoss/ShuttleSCBW/ShuttleSCBW.m3"},
		{UnitTypes::Protoss_Scout, "Assets/Units/Protoss/ScoutSCBW/ScoutSCBW.m3"},
		{UnitTypes::Protoss_Corsair, "Assets/Units/Protoss/CorsairSCBW/CorsairSCBW.m3"},
		{UnitTypes::Protoss_Carrier, "Assets/Units/Protoss/CarrierSCBW/CarrierSCBW.m3"},
		{UnitTypes::Protoss_Arbiter, "Assets/Units/Protoss/ArbiterSCBW/ArbiterSCBW.m3"},
		{UnitTypes::Terran_Marine, "Assets/Units/Terran/MarineSCBW/MarineSCBW.m3"},
		{UnitTypes::Hero_Jim_Raynor_Marine, "Assets/Units/Terran/MarineSCBW/MarineSCBW.m3"},
		{UnitTypes::Terran_Firebat, "Assets/Units/Terran/FirebatSCBW/FirebatSCBW.m3"},
		{UnitTypes::Hero_Gui_Montag, "Assets/Units/Terran/FirebatSCBW/FirebatSCBW.m3"},
		{UnitTypes::Terran_Ghost, "Assets/Units/Terran/GhostSCBW/GhostSCBW.m3"},
		{UnitTypes::Hero_Sarah_Kerrigan, "Assets/Units/Terran/GhostSCBW/GhostSCBW.m3"},
		{UnitTypes::Hero_Samir_Duran, "Assets/Units/Terran/GhostSCBW/GhostSCBW.m3"},
		{UnitTypes::Hero_Alexei_Stukov, "Assets/Units/Terran/GhostSCBW/GhostSCBW.m3"},
		{UnitTypes::Terran_Vulture, "Assets/Units/Terran/VultureSCBW/VultureSCBW.m3"},
		{UnitTypes::Hero_Jim_Raynor_Vulture, "Assets/Units/Terran/VultureSCBW/VultureSCBW.m3"},
		{UnitTypes::Terran_Vulture_Spider_Mine, "Assets/Units/Terran/SpiderMineSCBW/SpiderMineSCBW.m3"},
		{UnitTypes::Terran_Goliath, "Assets/Units/Terran/GoliathSCBW/GoliathSCBW.m3"},
		{UnitTypes::Hero_Alan_Schezar, "Assets/Units/Terran/GoliathSCBW/GoliathSCBW.m3"},
		{UnitTypes::Terran_Siege_Tank_Tank_Mode, "Assets/Units/Terran/SiegeTankSCBW/SiegeTankSCBW.m3"},
		{UnitTypes::Hero_Edmund_Duke_Tank_Mode, "Assets/Units/Terran/SiegeTankSCBW/SiegeTankSCBW.m3"},
		{UnitTypes::Terran_Siege_Tank_Siege_Mode, "Assets/Units/Terran/SiegeTankSCBW/SiegeTankSCBW@Sieged.m3"},
		{UnitTypes::Hero_Edmund_Duke_Siege_Mode, "Assets/Units/Terran/SiegeTankSCBW/SiegeTankSCBW@Sieged.m3"},
		{UnitTypes::Terran_Wraith, "Assets/Units/Terran/WraithSCBW/WraithSCBW.m3"},
		{UnitTypes::Terran_Dropship, "Assets/Units/Terran/DropshipSCBW/DropshipSCBW.m3"},
		{UnitTypes::Terran_Science_Vessel, "Assets/Units/Terran/ScienceVesselSCBW/ScienceVesselSCBW.m3"},
		{UnitTypes::Terran_Valkyrie, "Assets/Units/Terran/ValkyrieSCBW/ValkyrieSCBW.m3"},
		{UnitTypes::Zerg_Larva, "Assets/Units/Zerg/LarvaSCBW/LarvaSCBW.m3"},
		{UnitTypes::Zerg_Zergling, "Assets/Units/Zerg/ZerglingSCBW/ZerglingSCBW.m3"},
		{UnitTypes::Hero_Devouring_One, "Assets/Units/Zerg/ZerglingSCBW/ZerglingSCBW.m3"},
		{UnitTypes::Zerg_Hydralisk, "Assets/Units/Zerg/HydraliskSCBW_Webby/HydraliskSCBW_Webby.m3"},
		{UnitTypes::Hero_Hunter_Killer, "Assets/Units/Zerg/HydraliskSCBW_Webby/HydraliskSCBW_Webby.m3"},
		{UnitTypes::Zerg_Lurker, "Assets/Units/Zerg/LurkerSCBW/LurkerSCBW.m3"},
		{UnitTypes::Zerg_Ultralisk, "Assets/Units/Zerg/UltraliskSCBW/UltraliskSCBW.m3"},
		{UnitTypes::Hero_Torrasque, "Assets/Units/Zerg/UltraliskSCBW/UltraliskSCBW.m3"},
		{UnitTypes::Zerg_Mutalisk, "Assets/Units/Zerg/MutaliskSCBW/MutaliskSCBW.m3"},
		{UnitTypes::Zerg_Overlord, "Assets/Units/Zerg/OverlordSCBW/OverlordSCBW.m3"},
		{UnitTypes::Zerg_Queen, "Assets/Units/Zerg/QueenSCBW/QueenSCBW.m3"},
		{UnitTypes::Zerg_Defiler, "Assets/Units/Zerg/DefilerSCBW/DefilerSCBW.m3"},
	};
	auto it = files.find(t); return it == files.end() ? nullptr : it->second;
}
constexpr double kUnitModelScale = 22; // default px per model unit
// Per-unit scale (px per model unit) so each 3D unit matches its HD sprite height in first person.
inline double unit_model_scale(bwgame::UnitTypes t) {
	using bwgame::UnitTypes;
	switch (t) {
		case UnitTypes::Terran_Marine: case UnitTypes::Hero_Jim_Raynor_Marine: return 26;
		case UnitTypes::Terran_Firebat: case UnitTypes::Hero_Gui_Montag: return 24;
		case UnitTypes::Terran_Ghost: case UnitTypes::Hero_Sarah_Kerrigan: case UnitTypes::Hero_Samir_Duran: case UnitTypes::Hero_Alexei_Stukov: return 22;
		case UnitTypes::Terran_Goliath: case UnitTypes::Hero_Alan_Schezar: return 14;
		case UnitTypes::Terran_Siege_Tank_Tank_Mode: case UnitTypes::Hero_Edmund_Duke_Tank_Mode:
		case UnitTypes::Terran_Siege_Tank_Siege_Mode: case UnitTypes::Hero_Edmund_Duke_Siege_Mode: return 24;
		case UnitTypes::Zerg_Zergling: case UnitTypes::Hero_Devouring_One: return 18;
		case UnitTypes::Zerg_Hydralisk: case UnitTypes::Hero_Hunter_Killer: return 17;
		case UnitTypes::Zerg_Ultralisk: case UnitTypes::Hero_Torrasque: return 20;
		case UnitTypes::Protoss_Zealot: case UnitTypes::Hero_Fenix_Zealot: return 22;
		case UnitTypes::Protoss_Dragoon: case UnitTypes::Hero_Fenix_Dragoon: return 26;
		case UnitTypes::Protoss_Archon: case UnitTypes::Protoss_Dark_Archon: return 16;
		case UnitTypes::Protoss_Carrier: return 28;
		default: return kUnitModelScale;
	}
}

class ModelLibrary {
public:
	explicit ModelLibrary(const std::string& root) : assets_(root) {}
	bool ok() const { return !assets_.empty(); }
	// Loads once; nullptr when the file is missing or unreadable (reported once on stderr).
	// Optional pose_seq / tex_substr bakes a specific static building pose (e.g. Hatchery/Lair/Hive).
	const M3Model* load(const std::string& rel, const std::string& pose_seq = "", const std::string& tex_substr = "") {
		std::string key = pose_seq.empty() ? rel : (rel + "@" + pose_seq + ":" + tex_substr);
		auto it = cache_.find(key);
		if (it == cache_.end()) {
			auto m = std::make_unique<M3Model>(); const std::filesystem::path* p = assets_.find(rel);
			if (!p || !m->load(*p, assets_)) { std::fprintf(stderr, "models: %s: %s; drawn as a sprite\n", rel.c_str(), p ? m->error.c_str() : "not found"); m.reset(); }
			else if (!pose_seq.empty()) { m->bake_pose(pose_seq, tex_substr); }
			it = cache_.emplace(key, std::move(m)).first;
		}
		return it->second.get();
	}
	const M3Model* for_unit(bwgame::UnitTypes t) {
		const char* f = model_file(t); if (!f) return nullptr;
		if (t == bwgame::UnitTypes::Zerg_Hatchery) return load(f, "Stand", "hatchery");
		if (t == bwgame::UnitTypes::Zerg_Lair) return load(f, "Stand B", "lair");
		if (t == bwgame::UnitTypes::Zerg_Hive) return load(f, "Stand C", "hive");
		return load(f);
	}
	const M3Model* for_mobile(bwgame::UnitTypes t) { const char* f = unit_model_file(t); return f ? load(f) : nullptr; }
private:
	AssetIndex assets_; std::map<std::string, std::unique_ptr<M3Model>> cache_;
};

} // namespace fp
