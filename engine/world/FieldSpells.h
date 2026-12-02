#pragma once

// The world map's field spells, ported from Ember (GameApp castCreateFoodAndWater / castWarpOverworld, data.ts
// createFoodAndWaterPower / createFoodAndWaterFormula / WARP / tierUses, OverworldMapScreen's field-spells menu):
//   Criar Comida e Água (a healer's tier 4): the hero's own hunger bar full (120% from level 10) and 0-2D4+2 rations;
//   Warp (a mage's tier 3 from level 7): the party steps to an explored location, spending one use.
// Both draw on the same save.spellUses pool a battle cast uses. Each cast takes the save and returns the new save, or
// nothing when Ember would refuse.

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "world/Campaign.h"
#include "world/Inn.h"
#include "world/Overworld.h"

namespace ember {

struct FoodPower {
  int dice = 0, faces = 0, bonus = 0, fullness = 100;
};

class FieldSpells {
 public:
  static constexpr int kWarpUnlockLevel = 7;  // WARP.unlockLevel
  static constexpr int kWarpTier = 3;
  static constexpr int kFoodTier = 4;
  // Caçada (ours, docs/SKILLS_ARCHER.md): an archer's tier 2 from level 4: game hunted on the world map = rations.
  static constexpr int kHuntUnlockLevel = 4;
  static constexpr int kHuntTier = 2;
  // The Curandeiro's field spells (ours, docs/SKILLS_HEALER.md): Consagrar Acampamento (tier 2 from level 5: the party to full HP,
  // the tier uses untouched) and Prece do Caminho (tier 3 from level 9: for the next hexes no undead ambush and battles half as likely).
  static constexpr int kCampUnlockLevel = 5;
  static constexpr int kCampTier = 2;
  static constexpr int kPrayerUnlockLevel = 9;
  static constexpr int kPrayerTier = 3;
  static constexpr const char* kPrayerKey = "roadPrayer";  // the save's hexes left under the Prece
  // The Conjurador's field spells (ours, docs/SKILLS_CONJURER.md), Ultima Online's Mark and Recall: Marcar Runa (tier 2 from level 5:
  // a rune of the hex the party stands on, an item of the party's bag: `save.runes`) and Retornar (tier 3 from level 7: the party
  // straight to a rune's hex; the rune stays). Neither in a battle.
  static constexpr int kRuneUnlockLevel = 5;
  static constexpr int kRuneTier = 2;
  static constexpr int kRecallUnlockLevel = 7;
  static constexpr int kRecallTier = 3;
  static constexpr const char* kRunesKey = "runes";

  FieldSpells(const InnData& inn, const Overworld& world) : inn_(inn), world_(world) {}

  // data.ts rulesClass: the progression class a promoted or hero-specific class follows.
  static std::string rulesClass(const std::string& classId);
  static FoodPower foodPower(int level, int innFullness = 120);
  static std::string foodFormula(int level, bool english = false);  // "Comida completa (120%) + 1D4+1 Rações"

  // The hero's class id (its promotion, else its own), level, and the uses left of a tier.
  std::string classOf(const Json& save, const std::string& hero) const;
  int levelOf(const Json& save, const std::string& hero) const;
  int usesLeft(const Json& save, const std::string& hero, int tier) const;

  // Who can cast: standing heroes in the party whose rules class is healer / mage (Warp from level 7).
  std::vector<std::string> healers(const Json& save, bool test) const;
  std::vector<std::string> mages(const Json& save, bool test) const;
  // The locations Warp may go to: another hex, explored or with a finished mission.
  std::vector<const MapLocation*> warpCities(const Json& save) const;
  // Whether Criar Comida e Água would do anything (uses left and a hunger bar below the spell's).
  bool canFeed(const Json& save, const std::string& hero) const;

  std::optional<Json> castFood(const Json& save, const std::string& hero, const std::function<double()>& rng) const;
  // Caçada: who can hunt (archers from level 4, standing), the rations it brings at a level ("1D4+1 rações"), the cast.
  static FoodPower huntPower(int level);
  static std::string huntFormula(int level, bool english = false);
  std::vector<std::string> hunters(const Json& save, bool test) const;
  bool canHunt(const Json& save, const std::string& hero) const { return usesLeft(save, hero, kHuntTier) > 0; }
  std::optional<Json> castHunt(const Json& save, const std::string& hero, const std::function<double()>& rng, int* rations = nullptr) const;
  std::optional<Json> castWarp(const Json& save, const std::string& hero, const std::string& cityId) const;
  // Consagrar Acampamento: who can (healers from level 5, standing), whether it would heal anyone, the cast (`healed` = how many).
  std::vector<std::string> campers(const Json& save, bool test) const;
  bool canCamp(const Json& save, bool test) const;
  bool canCamp(const Json& save, const std::string& hero, bool test) const { return usesLeft(save, hero, kCampTier) > 0 && canCamp(save, test); }
  std::optional<Json> castCamp(const Json& save, const std::string& hero, bool test, int* healed = nullptr) const;
  // Prece do Caminho: who can (healers from level 9, standing), the hexes it covers at a level, how many are left on the save, the cast.
  static int prayerHexes(int level);
  static int prayerLeft(const Json& save);
  std::vector<std::string> prayers(const Json& save, bool test) const;
  bool canPray(const Json& save, const std::string& hero) const { return usesLeft(save, hero, kPrayerTier) > 0; }
  std::optional<Json> castPrayer(const Json& save, const std::string& hero) const;
  // Marcar Runa / Retornar: who can (conjurers from level 5 / 7, standing); a rune as the save keeps it; the casts.
  struct Rune {
    std::string id, place, region, note;
    int col = 0, row = 0, day = 0;
  };
  static std::vector<Rune> runes(const Json& save);
  static Json runeJson(const Rune& r);
  std::vector<std::string> runeMarkers(const Json& save, bool test) const;
  std::vector<std::string> recallers(const Json& save, bool test) const;
  // The rune the party's hex would make (its nearest place's name, the hex's region, today).
  Rune runeHere(const Json& save) const;
  // Whether a rune of the party's hex exists already.
  static bool runeAt(const Json& save, int col, int row);
  // Marcar Runa needs a use, room in the party's bag and no rune of this hex yet.
  bool canMark(const Json& save, const std::string& hero, bool test) const;
  std::optional<Json> castMarkRune(const Json& save, const std::string& hero, bool test) const;
  bool canRecall(const Json& save, const std::string& hero) const { return usesLeft(save, hero, kRecallTier) > 0 && !runes(save).empty(); }
  std::optional<Json> castRecall(const Json& save, const std::string& hero, const std::string& runeId) const;
  // The player's note on a rune; a rune thrown away.
  static Json setRuneNote(const Json& save, const std::string& runeId, const std::string& note);
  static Json discardRune(const Json& save, const std::string& runeId);
  // Identificar (ours, the Mago Negro's, docs/SKILLS_MAGE.md): a tier-1 use reveals one unknown item of the party's bags
  // (InnRules::unknownItems) for good. Who can: mages from level 1, standing.
  static constexpr int kIdentifyTier = 1;
  std::vector<std::string> identifiers(const Json& save, bool test) const;
  std::vector<InnRules::UnknownItem> unknownItems(const Json& save) const { return InnRules(inn_, world_).unknownItems(save); }
  bool canIdentify(const Json& save, const std::string& hero) const { return usesLeft(save, hero, kIdentifyTier) > 0 && !unknownItems(save).empty(); }
  std::optional<Json> castIdentify(const Json& save, const std::string& hero, const InnRules::UnknownItem& item) const;

  // --- The six field spells of 2026-11-27 (ours; the user: "um 6-pack de magias de campo para classes variadas, mage, conjurer e
  // healer"), two a class. Each takes the save and returns the new one, spending one use of its tier, or nothing when it would do nothing.
  // The Mago Negro's: Olho Arcano (tier 2 from level 4: every hex within its radius of the party is explored) and Véu Ilusório (tier 4
  // from level 8: the alert a road encounter left, "chance de emboscada dobrada", ends now).
  static constexpr int kEyeUnlockLevel = 4, kEyeTier = 2;
  static constexpr int kVeilUnlockLevel = 8, kVeilTier = 4;
  // NO FIELD SPELL REPEATS ANOTHER (the user, 2026-11-27: "só estou falando das magias de campo essas que nao podem ter repetidas de
  // forma alguma"): each does something no other field spell does. Four of the twelve were redone for it the same day (the familiar
  // brought rations as the Caçada does; a trail halved battles as the Prece does; a dressing healed as the Acampamento does; shared
  // provisions fed as Criar Comida e Água does).
  // The Conjurador's: Familiar Coletor (tier 1 from level 2: the familiar brings back one potion, a chest's weighted pick) and Elo Vital (tier 4 from
  // level 8: the standing heroes' HP is shared out evenly, every one left at the same share of its own maximum).
  static constexpr int kForageUnlockLevel = 2, kForageTier = 1;
  static constexpr int kLinkUnlockLevel = 8, kLinkTier = 4;
  // The Curandeiro's: Purificar (tier 1 from level 3: every hero of the party rid of its road disease and its poison) and Erguer o
  // Caído (tier 5 from level 13: one fallen hero of the party back on its feet at a quarter of its HP).
  static constexpr int kPurifyUnlockLevel = 3, kPurifyTier = 1;
  static constexpr int kRaiseUnlockLevel = 13, kRaiseTier = 5;
  // Who can cast one: the standing heroes of the party whose rules class is `cls` ("mage" / "conjurer" / "healer") from `level`.
  std::vector<std::string> casters(const Json& save, bool test, const std::string& cls, int level) const;
  static int eyeRadius(int level) { return level >= 20 ? 4 : level >= 12 ? 3 : 2; }
  int eyeHidden(const Json& save, int level) const;  // the hexes it would reveal
  bool canEye(const Json& save, const std::string& hero) const { return usesLeft(save, hero, kEyeTier) > 0 && eyeHidden(save, levelOf(save, hero)) > 0; }
  std::optional<Json> castEye(const Json& save, const std::string& hero, int* revealed = nullptr) const;
  static int alertDays(const Json& save);  // the days of doubled ambushes left on the save
  bool canVeil(const Json& save, const std::string& hero) const { return usesLeft(save, hero, kVeilTier) > 0 && alertDays(save) > 0; }
  std::optional<Json> castVeil(const Json& save, const std::string& hero) const;
  bool potionRoom(const Json& save, bool test) const;  // some hero of the party can still carry some potion
  bool canForage(const Json& save, const std::string& hero, bool test) const { return usesLeft(save, hero, kForageTier) > 0 && potionRoom(save, test); }
  // (`potion`: its name; `receiver`: the hero whose bag it went into)
  std::optional<Json> castForage(const Json& save, const std::string& hero, bool test, const std::function<double()>& rng, std::string* potion = nullptr,
                                 std::string* receiver = nullptr) const;
  bool linkUneven(const Json& save, bool test) const;  // two standing heroes or more, not all at the same share of their HP
  bool canLink(const Json& save, const std::string& hero, bool test) const { return usesLeft(save, hero, kLinkTier) > 0 && linkUneven(save, test); }
  std::optional<Json> castLink(const Json& save, const std::string& hero, bool test, int* percent = nullptr) const;
  int afflicted(const Json& save, bool test) const;  // the heroes of the party diseased or poisoned
  bool canPurify(const Json& save, const std::string& hero, bool test) const { return usesLeft(save, hero, kPurifyTier) > 0 && afflicted(save, test) > 0; }
  std::optional<Json> castPurify(const Json& save, const std::string& hero, bool test, int* cured = nullptr) const;
  std::vector<std::string> fallen(const Json& save, bool test) const;  // the heroes of the party at 0 HP
  bool canRaise(const Json& save, const std::string& hero, bool test) const { return usesLeft(save, hero, kRaiseTier) > 0 && !fallen(save, test).empty(); }
  std::optional<Json> castRaise(const Json& save, const std::string& hero, bool test, std::string* who = nullptr) const;

  // --- The weapon classes' six field skills of 2026-11-27 (ours; the user: "agora um 6 pack de habilidades de campo para as outras
  // classes"), two a class, on their own tier uses as the Caçada is. `casters` takes "vanguard" / "archer" / "lancer" for them.
  // The Vanguarda's: Marcha Forçada (tier 2 from level 4: the next hexes take half their hours; Overworld::step spends one a hex) and
  // Treino de Campo (tier 3 from level 7: every standing hero with a travel training chosen gains three of its steps at once).
  static constexpr int kMarchUnlockLevel = 4, kMarchTier = 2;
  static constexpr const char* kMarchKey = "forcedMarch";  // the save's hexes left under the Marcha
  static constexpr int kDrillUnlockLevel = 7, kDrillTier = 3;
  // The Arqueiro's: Curtir Peles (tier 1 from level 2: hides sold on the road, Gold) and Trilha Oculta (tier 4 from level 10: on the
  // next hexes a road encounter takes nothing from the party, no rations, Gold, potion or lockpick, and leaves no ambush alert;
  // Overworld::step spends one a hex).
  static constexpr int kHidesUnlockLevel = 2, kHidesTier = 1;
  static constexpr int kTrailUnlockLevel = 10, kTrailTier = 4;
  static constexpr const char* kTrailKey = "hiddenTrail";  // the save's hexes left on the Trilha
  // The Lanceiro's: Curativos de Campo (tier 1 from level 2: wounds cleaned and covered, nobody catches a road disease on the next
  // hexes; Overworld::step spends one a hex) and Partilhar Provisões (tier 3 from level 7: a shared hot meal, every other standing
  // hero gets back one spent tier-1 use, a tier-2 one too from level 15).
  static constexpr int kDressUnlockLevel = 2, kDressTier = 1;
  static constexpr const char* kDressKey = "fieldDressing";  // the save's hexes left under the Curativos
  static constexpr int kShareUnlockLevel = 7, kShareTier = 3;
  // The class a field skill reads: rulesClass, with Aldric's own class as the Lanceiro's.
  static std::string fieldClass(const std::string& classId);
  static int marchHexes(int level) { return level >= 20 ? 10 : level >= 12 ? 8 : 6; }
  static int marchLeft(const Json& save);
  bool canMarch(const Json& save, const std::string& hero) const { return usesLeft(save, hero, kMarchTier) > 0; }
  std::optional<Json> castMarch(const Json& save, const std::string& hero) const;
  int trainees(const Json& save, bool test) const;  // the standing heroes with a travel training chosen, under the skill cap
  bool canDrill(const Json& save, const std::string& hero, bool test) const { return usesLeft(save, hero, kDrillTier) > 0 && trainees(save, test) > 0; }
  std::optional<Json> castDrill(const Json& save, const std::string& hero, bool test, int* trained = nullptr) const;
  static FoodPower hidesPower(int level);  // dice / faces of Gold
  bool canHides(const Json& save, const std::string& hero) const { return usesLeft(save, hero, kHidesTier) > 0; }
  std::optional<Json> castHides(const Json& save, const std::string& hero, const std::function<double()>& rng, int* gold = nullptr) const;
  static int trailHexes(int level) { return level >= 26 ? 8 : level >= 18 ? 6 : 4; }
  static int trailLeft(const Json& save);
  bool canTrail(const Json& save, const std::string& hero) const { return usesLeft(save, hero, kTrailTier) > 0; }
  std::optional<Json> castTrail(const Json& save, const std::string& hero) const;
  static int dressHexes(int level) { return level >= 22 ? 16 : level >= 12 ? 12 : 8; }
  static int dressLeft(const Json& save);
  bool canDress(const Json& save, const std::string& hero) const { return usesLeft(save, hero, kDressTier) > 0; }
  std::optional<Json> castDress(const Json& save, const std::string& hero) const;
  // The tiers a Partilhar gives a use back of (1, and 2 from level 15); the other standing heroes with a spent use of one of them.
  static int shareTiers(int level) { return level >= 15 ? 2 : 1; }
  int weary(const Json& save, const std::string& hero, bool test) const;
  bool canShare(const Json& save, const std::string& hero, bool test) const { return usesLeft(save, hero, kShareTier) > 0 && weary(save, hero, test) > 0; }
  std::optional<Json> castShare(const Json& save, const std::string& hero, bool test, int* rested = nullptr) const;

 private:
  const InnData& inn_;
  const Overworld& world_;
};

}  // namespace ember
