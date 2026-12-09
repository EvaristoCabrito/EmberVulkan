#pragma once

// The campaign's world map (Ember's RPG overworld), ported from src/campaign/overworld.ts with the rules it reads
// (access.ts, progression.ts, quests.ts, hunger.ts, poison.ts, skills.ts and the loot / bag helpers of ember/data.ts).
// The board, the locations, the missions and every table come from tools/scripts/data/export_overworld.ts
// (content/data/overworld.json); Cooker check-overworld compares this port with Ember's own answers, step for
// step and random number for random number.

#include <cstdint>
#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "world/Campaign.h"

namespace ember {

// The Overworld's painting, the one picture every screen draws it with: the RPG map, Modo teste's classic map and the title's
// preload (the user, 2026-10-28: "mudar em tudo"). v05 = mordavia_mapa_completo_4096_v12 (2026-11-20; same 4096 layout as v04 =
// mordavia_mapa_completo_4096_v10, kept; v03 = its v3, kept); the pins are in percent of it.
inline constexpr const char* kWorldMapPicture = "content/worldmap/world-map-v05.jpg";

// The Overworld's board file. Test (the user, 2026-10-29: the movement grid at half size): overworld-half.json, made from
// overworld.json by tools/scripts/worldmap/make_half_grid.py; "content/data/overworld.json" here = the old grid again.
inline constexpr const char* kOverworldData = "content/data/overworld-half.json";

class Mulberry32;

struct OverworldCell {
  int col = 0, row = 0;
  int hours = 6;                         // travelHoursForHex
  std::string region;                    // travelRegionAt
  std::vector<std::string> encounters;   // travelEncounterIds
  double x = 0, y = 0;                   // hexToWorld: percent of the world-map image
};

struct MapLocation {
  std::string id, name;
  double x = 0, y = 0;  // percent of the world-map image
  double pinDx = 0, pinDy = 0;  // the pin moved by this (percent of the image) to stand beside the place's drawing, not on it
  int col = 0, row = 0;
  std::vector<std::string> missionIds;
  bool openAccess = false, encountersAllowed = false, warpCity = false;
  std::optional<double> deadlineDay;
};

struct MapMission {
  std::string id, title, win;
  int index = 0;
  bool hub = false, crossing = false, gated = false;
  bool keepsSpawns = false;  // mapstore keepsDefeatedSpawns: a dungeon, enterable again once done
};

// A travel event (overworld.ts OverworldEvent): kind "encounter" / "hungry" / "battle" (battle: missionId to launch).
struct OverworldEvent {
  std::string kind, text, missionId;
};

struct OverworldHex {
  int col = 0, row = 0;
  bool operator==(const OverworldHex&) const = default;
};

struct Locais;
struct CampaignData;

class Overworld {
 public:
  bool load(const std::filesystem::path& file);
  // The Map Editor's saved Locais (missions per location, campaign order) and R-Encounter regions (each travel cell's
  // encounters by its region), over the shipped tables; missions only the editor knows come from `campaign`.
  void applyLocais(const Locais& locais, const CampaignData& campaign);

  // --- the board ---------------------------------------------------------------------------------------------------
  const std::vector<OverworldCell>& cells() const { return cells_; }
  const OverworldCell* cell(int col, int row) const;
  bool isCell(int col, int row) const { return cell(col, row) != nullptr; }
  static std::vector<OverworldHex> neighbors(int col, int row);  // pathfinding.ts hexNeighbors (odd-r)
  static void hexToWorld(int col, int row, double& x, double& y);  // on the loaded board's hex size
  static double hexSize();                                         // percent of the image (5, or 2.5 on the half grid)
  // A save written on another grid (its "overworldGrid", 5 when absent): the party, the explored hexes and the runes moved
  // to the nearest cell of this board, and marked with this board's size.
  Json fitSave(Json save) const;
  OverworldHex startHex() const { return start_; }
  std::optional<OverworldHex> wispHex() const { return wisp_; }

  const std::vector<MapLocation>& locations() const { return locations_; }
  const MapLocation* locationAt(int col, int row) const;  // the later of two on one hex
  const MapMission* mission(const std::string& id) const;
  std::vector<const MapMission*> missionsOf(const MapLocation& location) const;  // missionsForLocation

  // --- rules -------------------------------------------------------------------------------------------------------
  // Every hero who can be in the party: the six, then EmberEngine's own (content/ember-classes.json heroes).
  // Garam, the Guardião da Lua (docs/SKILLS_MOONWARDEN.md, the user 2026-11-13: "coloca na party para eu escolher")
  // Vespera, the Guerreira with mace and shield (the user, 2026-11-20: "Vespera new Warrior MC", Attachments/Vespera)
  // Isolde V1, the original Isolde beside the main slot's Isolde V2 (the user, 2026-12-01: "save her as V1 and add the V2 to the game as
  // soon as possible in the main Isolde Slot"); never recruited in the campaign, so only Modo teste seats her
  // VossFinal, the new Voss from his final videos, his own unit (the user, 2026-12-02: "you can wire voss final in the party roster for
  // now"); as Isolde V1, only Modo teste seats him. Isolde V3 is another party option for Isolde's current version.
  // Voss EX (the user, 2026-12-05: "Save it as Voss EX", "New unit Voss EX"): the black-background Voss, his own unit beside VossFinal.
  // Neera V1 (the user, 2026-12-08): the original Neera frozen beside the main slot's Neera; as Isolde V1, only Modo teste seats her.
  static constexpr const char* kPartyHeroes[16] = {"Kael",   "Neera",  "Voss",   "Salazar", "Aldric",    "Malrec",
                                                   "Isolde", "Selene", "Garam", "Vespera", "Isolde V1", "VossFinal", "Isolde V3", "Kael V1",
                                                   "Voss EX", "Neera V1"};
  bool heroRecruited(const std::string& hero, const Json& save) const;
  // In the party (active or reserve): recruited, or anyone in Modo teste (`test`). Every screen asks here.
  bool inParty(const std::string& hero, const Json& save, bool test) const;
  // The active party (the user, 2026-10-30: "active party and reserve party ... a max of 6 characters ... the maps must pull this
  // setup"): the save's "partyActive" (the Party screen's choice), the heroes still in the party, at most kActivePartyMax; without a
  // choice, the first four of the party. Everyone else in the party is the reserve. Fights and free-roam maps seat only these.
  // 4 (the user, 2026-12-05: "vamos fazer 4 MCs e um summon por vez", so every hero can be drawn in Alta within a 12 GB video budget:
  // the four biggest MCs' battle poses measure ~9.3 GB in Alta); was 6.
  static constexpr size_t kActivePartyMax = 4;
  std::vector<std::string> activeParty(const Json& save, bool test) const;
  int maxHp(const Json& save, const std::string& hero) const;  // statsFor(class, level).hp, 0 without a class
  int classHp(const std::string& classId, int level) const;    // statsFor(classId, level).hp
  bool wispForestUncleared(const Json& save) const;
  // `test` everywhere below: Ember's Modo teste (GameApp testMode): every hex walkable, every hero counts as in the
  // party, every mission and location open.
  bool canStep(const Json& save, OverworldHex from, OverworldHex to, bool test = false) const;  // canStepOverworld
  // stepOverworld: the save after one hex step and what happened on the way; the save unchanged (and no event, no
  // random number) when the step is not allowed.
  Json step(const Json& save, OverworldHex to, Mulberry32& rng, std::optional<OverworldEvent>& event, bool test = false) const;
  // The Underworld's road text on a step there (2026-10-29): the same 25 % roll, its own 20 texts, the consequences written into
  // `save` (rations, ember, a potion / lockpick from a bag, a disease); nullopt when nothing happens.
  std::optional<OverworldEvent> undergroundText(Json& save, Mulberry32& rng, bool test = false) const;
  // teleportOverworld (Modo teste only): straight to any hex, no adjacency check, no day / ration / HP cost.
  static Json teleport(const Json& save, OverworldHex to);

  // progression.ts / access.ts
  int currentChapter(const Json& save) const;
  std::string missionAccess(const std::string& id, const Json& save, bool test = false) const;  // hidden / revealed / available / completed
  std::string missionStatus(const std::string& id, const Json& save, const std::vector<std::string>& order, bool test = false) const;  // locked / available / done
  std::string locationStatus(const MapLocation& location, const Json& save, bool test = false) const;
  std::vector<const MapMission*> visibleMissionsOf(const MapLocation& location, const Json& save, bool test = false) const;
  bool locationVisible(const MapLocation& location, const Json& save, bool test = false) const;  // mapVisibleLocations

  // Small helpers the map screen shows.
  static std::string travelTimeLabel(int hours);
  static double travelHungerCost(int hours) { return 50.0 * hours / 24.0; }
  static double fullness(const Json& value);  // hunger.ts fullness: 0..120, 100 when unset
  static double hungerPenalty(double streak);  // hunger.ts hungerPenaltyFor: a starving hero's stat loss
  static int campaignHour(const Json& save);
  static std::string timeOfDay(int hour);     // campaignTime.ts campaignTimeOfDay

  const Json& tables() const { return tables_; }
  // data.ts partyBagHasRoom (save, extra, test): test mode counts all six heroes' bags.
  bool bagHasRoom(const Json& save, int extra, bool test = false) const;
  // progression.ts evaluate: a quest's availability, a gate's condition.
  bool conditionHolds(const Json& condition, const Json& save) const { return evaluate(condition, save, false); }

 private:
  std::vector<MapLocation> shippedLocations_;
  std::vector<MapMission> shippedMissions_;
  std::vector<std::vector<std::string>> shippedEncounters_;
  struct LootEntry {
    bool weapon = true;
    std::string id, name;
    double price = 0;
    int power = 1;
    bool starting = false;
  };
  double classResistance(const std::string& classId, const std::string& element) const;
  double gearResistance(const Json& save, const std::string& hero, const std::string& element) const;
  int missionIndex(const std::string& id) const;
  bool evaluate(const Json& condition, const Json& save, bool storedChapter) const;
  int questStage(const std::string& questId, const Json& save) const;
  bool lockedMission(const std::string& id, const Json& save, const std::vector<std::string>& order, bool test) const;
  const MapLocation* previousPopulatedLocation(const MapLocation& location) const;

  std::vector<OverworldCell> cells_;
  std::vector<MapLocation> locations_;
  std::vector<MapMission> missions_;
  OverworldHex start_{}, inn_{}, ashenBlocked_{};
  std::optional<OverworldHex> wisp_;
  int westEdgeCol_ = 0;
  std::vector<std::string> stoneBridgeMissionIds_;
  std::vector<LootEntry> loot_;  // weapons then equipment, in Ember's table order
  Json tables_;
  // The road encounters that field undead (content/data/undead-encounters.json, beside the world data; tools/scripts/data/
  // undead_encounters.py): never rolled while the Prece do Caminho holds (world/FieldSpells, docs/SKILLS_HEALER.md).
  std::set<std::string> undeadEncounters_;
};

// Cooker check-overworld: location / mission status, allowed steps and seeded steps against Ember's answers.
// Returns the number of differences.
int checkOverworld(const Overworld& world, const std::filesystem::path& references);

}  // namespace ember
