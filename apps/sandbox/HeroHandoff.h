#pragma once

// A campaign fight and the save (Ember GameApp startBattle's roster and finishBattle's merges): what each hero brings
// into the fight (HP, potions, disease, poison, hunger and the starving penalty) and what the fight leaves in the save.
// Used by the game (main.cpp) and by --roster-check, which compares the heroes it builds with Ember's own.

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "MapStage-target-area-terrain-v01.h"
#include "world/Overworld.h"

namespace ember {

// GameApp startBattle: the roster's hp (unitHp), bags, heroDiseases, heroPoisons, heroHunger, and
// hungerPenaltyFor(hungerStreak) for whoever is starving (spawnUnit), for every hero the save names.
inline std::map<std::string, MapStageOptions::HeroState> heroStatesFromSave(const ember::Json& input) {
  ember::Json save = input;
  syncAilmentDeadlines(save);
  std::map<std::string, MapStageOptions::HeroState> out;
  const double penalty = ember::Overworld::hungerPenalty(save.value("hungerStreak", 0.0));
  const ember::Json hp = save.value("unitHp", ember::Json::object()), bags = save.value("bags", ember::Json::object());
  const ember::Json sick = save.value("heroDiseases", ember::Json::object()), poisons = save.value("heroPoisons", ember::Json::object());
  const ember::Json hunger = save.value("heroHunger", ember::Json::object()), levels = save.value("levels", ember::Json::object());
  std::vector<std::string> names;
  for (const ember::Json* table : {&levels, &hp, &bags, &sick, &poisons, &hunger})
    if (table->is_object())
      for (const auto& [name, value] : table->items())
        if (std::find(names.begin(), names.end(), name) == names.end()) names.push_back(name);
  for (const std::string& name : names) {
    MapStageOptions::HeroState& s = out[name];
    if (hp.contains(name) && hp[name].is_number()) s.hp = hp[name].get<int>();
    if (bags.contains(name) && bags[name].is_object()) {
      std::array<int, 7> bag{};
      for (int k = 0; k < 7; ++k) bag[static_cast<size_t>(k)] = bags[name].value(ember::kPotionIds[k], 0);
      s.bag = bag;
      s.lockpick = bags[name].value("lockpick", 0);
    } else if (bags.is_object() && save.contains("bags")) {
      s.starterBag = true;
    }
    s.diseased = sick.contains(name) && sick[name] != false && !sick[name].is_null();
    for (bool poison : {true, false}) {
      const auto& timers = save[poison ? "heroPoisonTimers" : "heroDiseaseTimers"];
      if (!timers.contains(name)) continue;
      const auto& timer = timers[name];
      const int left = static_cast<int>(std::max<std::int64_t>(0, timer.value("expiresAtMinute", campaignMinute(save)) - campaignMinute(save)));
      if (poison) s.poisonMinutesLeft = left;
      else { s.diseaseMinutesLeft = left; s.diseaseTier = timer.value("tier", std::string("lesser")); s.diseaseType = timer.value("type", std::string("disease")); }
    }
    if (poisons.contains(name) && poisons[name].is_string()) s.poison = poisons[name].get<std::string>();
    else if (poisons.contains(name) && !poisons[name].is_null() && poisons[name] != false) s.poison = "lesser";
    if (const ember::Json& pts = save.value("statPointAllocations", ember::Json::object()); pts.is_object() && pts.contains(name) && pts[name].is_object()) {
      static const char* kStats[5] = {"hp", "atk", "mag", "def", "dex"};  // StatPointAttribute
      for (int k = 0; k < 5; ++k)
        if (pts[name].contains(kStats[k]) && pts[name][kStats[k]].is_number()) s.points[static_cast<size_t>(k)] = std::max(0, pts[name][kStats[k]].get<int>());
    }
    s.fullness = ember::Overworld::fullness(hunger.contains(name) ? hunger[name] : ember::Json());  // spawnUnit: always a number
    if (*s.fullness <= 0) s.hungerPenalty = std::min(0.9, std::max(0.0, penalty));
  }
  return out;
}

// finishBattle: each hero's potions left (remainingBags; the bag's lockpicks stay), disease and poison
// (mergeBattleDiseases / mergeBattlePoisons), hunger (battlePlayerHunger), and the rations conjured
// (save.rations + engine.lootRations). Levels, XP and HP are written by the caller.
inline void writeHeroConditions(ember::Json& save, const std::vector<HeroOutcome>& heroes, int lootRations) {
  for (const HeroOutcome& h : heroes) {
    ember::Json& bag = save["bags"][h.name];
    if (!bag.is_object()) bag = ember::Json::object();
    for (int k = 0; k < 7; ++k) bag[ember::kPotionIds[k]] = h.bag[static_cast<size_t>(k)];
    if (h.diseased) save["heroDiseases"][h.name] = h.diseaseTier == "lesser" ? ember::Json(true) : ember::Json(h.diseaseTier);
    else if (save["heroDiseases"].is_object()) save["heroDiseases"].erase(h.name);
    if (!h.poison.empty()) save["heroPoisons"][h.name] = h.poison;
    else if (save["heroPoisons"].is_object()) save["heroPoisons"].erase(h.name);
    for (bool poison : {true, false}) {
      auto& timers = save[poison ? "heroPoisonTimers" : "heroDiseaseTimers"];
      if (!timers.is_object()) timers = ember::Json::object();
      if (poison ? !h.poison.empty() : h.diseased) {
        const auto tier = poison ? h.poison : h.diseaseTier;
        const int left = poison ? h.poisonMinutesLeft : h.diseaseMinutesLeft;
        timers[h.name] = {{"tier", tier}, {"type", poison ? "poison" : h.diseaseType},
                         {"expiresAtMinute", campaignMinute(save) + (left >= 0 ? left : ailmentDays(tier) * kMinutesPerDay)}};
      } else timers.erase(h.name);
    }
    if (h.fullness) save["heroHunger"][h.name] = *h.fullness;
  }
  if (lootRations > 0) save["rations"] = save.value("rations", 0) + lootRations;
}

}  // namespace ember
