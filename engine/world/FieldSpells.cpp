#include "world/FieldSpells.h"

#include <algorithm>
#include <cmath>
#include <format>

#include "world/Battle.h"
#include "world/Noise.h"

namespace ember {

namespace {

const Json& child(const Json& obj, const std::string& key) {
  static const Json kNull;
  if (!obj.is_object()) return kNull;
  const auto it = obj.find(key);
  return it == obj.end() ? kNull : *it;
}
std::optional<double> num(const Json& obj, const std::string& key) {
  if (!obj.is_object()) return std::nullopt;
  const auto it = obj.find(key);
  if (it == obj.end() || !it->is_number()) return std::nullopt;
  return it->get<double>();
}
Json number(double v) {
  if (std::isfinite(v) && v == std::floor(v) && std::abs(v) < 9.0e15) return Json(static_cast<long long>(v));
  return Json(v);
}
bool has(const Json& array, const std::string& value) {
  if (!array.is_array()) return false;
  for (const Json& v : array)
    if (v.is_string() && v.get<std::string>() == value) return true;
  return false;
}
constexpr const char* kHeroes[] = {"Kael", "Neera", "Voss", "Salazar", "Aldric", "Malrec"};

}  // namespace

std::string FieldSpells::rulesClass(const std::string& classId) {
  static const std::pair<const char*, const char*> kBase[] = {
      {"elementalist", "mage"}, {"warlock", "mage"},   {"sorcerer", "conjurer"},   {"necromancer", "conjurer"},
      {"bishop", "healer"},     {"cleric", "healer"},  {"paladin", "swordsman"},   {"heavyKnight", "swordsman"},
      {"ranger", "archer"},     {"assassin", "archer"}, {"sentinel", "lancer"},    {"templar", "lancer"},    {"lancerZero", "lancer"},
      {"swordmaster", "vanguard"}, {"warbringer", "vanguard"}};
  std::string base = classId;
  for (const auto& [from, to] : kBase)
    if (classId == from) base = to;
  if (base == "voss") return "mage";
  if (base == "salazar") return "healer";
  if (base == "neera") return "archer";
  if (base == "kaelFinal" || base == "kaelEarly") return "vanguard";
  return base;
}

FoodPower FieldSpells::foodPower(int level, int innFullness) {
  const int fullness = level >= 10 ? innFullness : 100;
  if (level >= 15) return {2, 4, 2, fullness};
  if (level >= 13) return {1, 6, 2, fullness};
  if (level >= 11) return {1, 6, 1, fullness};
  if (level >= 9) return {1, 4, 1, fullness};
  if (level >= 7) return {1, 4, 0, fullness};
  if (level >= 5) return {1, 3, 0, fullness};
  if (level >= 3) return {1, 2, 0, fullness};
  return {0, 0, 0, fullness};
}

std::string FieldSpells::foodFormula(int level, bool english) {
  const FoodPower p = foodPower(level);
  std::string food = english ? "Full meal" : "Comida completa";
  if (p.fullness > 100) food += std::format(" ({}%)", p.fullness);
  if (p.dice <= 0) return food;
  const std::string dice = p.bonus ? std::format("{}D{}+{}", p.dice, p.faces, p.bonus) : std::format("{}D{}", p.dice, p.faces);
  return std::format("{} + {} {}", food, dice, english ? "Rations" : "Rações");
}

std::string FieldSpells::classOf(const Json& save, const std::string& hero) const {
  const Json& promo = child(child(save, "promotions"), hero);
  if (promo.is_string()) return promo.get<std::string>();
  const Json& base = child(world_.tables()["baseClass"], hero);
  return base.is_string() ? base.get<std::string>() : std::string();
}

int FieldSpells::levelOf(const Json& save, const std::string& hero) const { return static_cast<int>(num(child(save, "levels"), hero).value_or(1)); }

int FieldSpells::usesLeft(const Json& save, const std::string& hero, int tier) const {
  const std::string cls = classOf(save, hero);
  if (cls.empty() || cls == "swampBlueCalf") return 0;
  auto table = inn_.tierUses.find(cls);
  if (table == inn_.tierUses.end()) table = inn_.tierUses.find(rulesClass(cls));
  if (table == inn_.tierUses.end()) return 0;
  const size_t row = static_cast<size_t>(std::clamp(levelOf(save, hero), 1, 30) - 1);
  if (row >= table->second.size() || tier < 1 || static_cast<size_t>(tier) > table->second[row].size()) return 0;
  const Json& used = child(child(save, "spellUses"), hero);
  const double done = num(used, "tier" + std::to_string(tier)).value_or(0);
  return std::max(0, table->second[row][static_cast<size_t>(tier - 1)] - static_cast<int>(done));
}

std::vector<std::string> FieldSpells::healers(const Json& save, bool test) const {
  std::vector<std::string> out;
  for (const char* h : kHeroes) {
    if (!world_.inParty(h, save, test)) continue;
    if (num(child(save, "unitHp"), h).value_or(1) <= 0) continue;
    if (rulesClass(classOf(save, h)) == "healer") out.push_back(h);
  }
  return out;
}

std::vector<std::string> FieldSpells::mages(const Json& save, bool test) const {
  std::vector<std::string> out;
  for (const char* h : kHeroes) {
    if (!world_.inParty(h, save, test) || num(child(save, "unitHp"), h).value_or(1) <= 0) continue;
    if (rulesClass(classOf(save, h)) == "mage" && levelOf(save, h) >= kWarpUnlockLevel) out.push_back(h);
  }
  return out;
}

std::vector<const MapLocation*> FieldSpells::warpCities(const Json& save) const {
  std::vector<const MapLocation*> out;
  const Json& pos = child(save, "overworldPos");
  const int col = static_cast<int>(num(pos, "col").value_or(0)), row = static_cast<int>(num(pos, "row").value_or(0));
  const Json& explored = child(save, "exploredHexes");
  for (const MapLocation& l : world_.locations()) {
    if (l.col == col && l.row == row) continue;
    bool visited = has(explored, std::format("{},{}", l.col, l.row));
    for (const std::string& id : l.missionIds) visited = visited || has(child(save, "completed"), id);
    if (visited) out.push_back(&l);
  }
  return out;
}

bool FieldSpells::canFeed(const Json& save, const std::string& hero) const {
  if (usesLeft(save, hero, kFoodTier) <= 0) return false;
  const FoodPower power = foodPower(levelOf(save, hero), inn_.innFullness);
  return Overworld::fullness(child(child(save, "heroHunger"), hero)) < power.fullness;
}

std::optional<Json> FieldSpells::castFood(const Json& save, const std::string& hero, const std::function<double()>& rng) const {
  if (rulesClass(classOf(save, hero)) != "healer" || !canFeed(save, hero)) return std::nullopt;
  const FoodPower power = foodPower(levelOf(save, hero), inn_.innFullness);
  int gained = 0;
  if (power.dice > 0) {
    gained = power.bonus;
    for (int i = 0; i < power.dice; ++i) gained += 1 + static_cast<int>(std::floor(rng() * power.faces));  // rollDice
  }
  Json next = save;
  if (!next["heroHunger"].is_object()) next["heroHunger"] = Json::object();
  next["heroHunger"][hero] = power.fullness;
  next["rations"] = number(num(save, "rations").value_or(0) + gained);
  if (!next["spellUses"].is_object()) next["spellUses"] = Json::object();
  if (!next["spellUses"][hero].is_object()) next["spellUses"][hero] = Json::object();
  const std::string key = "tier" + std::to_string(kFoodTier);
  next["spellUses"][hero][key] = number(num(next["spellUses"][hero], key).value_or(0) + 1);
  return next;
}

// --- Caçada (ours): the archer hunts game on the world map: rations for the party, one tier-2 use ---------------------------

FoodPower FieldSpells::huntPower(int level) {
  if (level >= 26) return {3, 6, 3, 0};
  if (level >= 18) return {2, 6, 2, 0};
  if (level >= 10) return {2, 4, 1, 0};
  return {1, 4, 1, 0};
}

std::string FieldSpells::huntFormula(int level, bool english) {
  const FoodPower p = huntPower(level);
  return std::format("{}D{}+{} {}", p.dice, p.faces, p.bonus, english ? "rations" : "rações");
}

std::vector<std::string> FieldSpells::hunters(const Json& save, bool test) const {
  std::vector<std::string> out;
  for (const char* h : kHeroes) {
    if (!world_.inParty(h, save, test) || num(child(save, "unitHp"), h).value_or(1) <= 0) continue;
    if (rulesClass(classOf(save, h)) == "archer" && levelOf(save, h) >= kHuntUnlockLevel) out.push_back(h);
  }
  return out;
}

std::optional<Json> FieldSpells::castHunt(const Json& save, const std::string& hero, const std::function<double()>& rng, int* rations) const {
  if (rulesClass(classOf(save, hero)) != "archer" || levelOf(save, hero) < kHuntUnlockLevel || !canHunt(save, hero)) return std::nullopt;
  const FoodPower power = huntPower(levelOf(save, hero));
  int gained = power.bonus;
  for (int i = 0; i < power.dice; ++i) gained += 1 + static_cast<int>(std::floor(rng() * power.faces));  // rollDice
  Json next = save;
  next["rations"] = number(num(save, "rations").value_or(0) + gained);
  if (!next["spellUses"].is_object()) next["spellUses"] = Json::object();
  if (!next["spellUses"][hero].is_object()) next["spellUses"][hero] = Json::object();
  const std::string key = "tier" + std::to_string(kHuntTier);
  next["spellUses"][hero][key] = number(num(next["spellUses"][hero], key).value_or(0) + 1);
  if (rations) *rations = gained;
  return next;
}

// --- The Curandeiro's (ours, docs/SKILLS_HEALER.md) ---------------------------------------------------------------------------

std::vector<std::string> FieldSpells::campers(const Json& save, bool test) const {
  std::vector<std::string> out;
  for (const char* h : kHeroes) {
    if (!world_.inParty(h, save, test) || num(child(save, "unitHp"), h).value_or(1) <= 0) continue;
    if (rulesClass(classOf(save, h)) == "healer" && levelOf(save, h) >= kCampUnlockLevel) out.push_back(h);
  }
  return out;
}

// Consagrar Acampamento heals every standing hero of the party to its whole (GameApp mapStatusUnit's max: class + gear, less hunger);
// nothing to do when nobody is hurt.
bool FieldSpells::canCamp(const Json& save, bool test) const {
  const InnRules rules(inn_, world_);
  for (const char* h : kHeroes) {
    if (!world_.inParty(h, save, test) || num(child(save, "unitHp"), h).value_or(1) <= 0) continue;
    if (rules.statusHp(save, h) < rules.statusMaxHp(save, h)) return true;
  }
  return false;
}

std::optional<Json> FieldSpells::castCamp(const Json& save, const std::string& hero, bool test, int* healed) const {
  if (rulesClass(classOf(save, hero)) != "healer" || levelOf(save, hero) < kCampUnlockLevel || !canCamp(save, hero, test)) return std::nullopt;
  const InnRules rules(inn_, world_);
  Json next = save;
  if (!next["unitHp"].is_object()) next["unitHp"] = Json::object();
  int count = 0;
  for (const char* h : kHeroes) {
    if (!world_.inParty(h, save, test) || num(child(save, "unitHp"), h).value_or(1) <= 0) continue;
    const int max = rules.statusMaxHp(save, h);
    if (rules.statusHp(save, h) >= max) continue;
    next["unitHp"][h] = max;
    ++count;
  }
  if (!next["spellUses"].is_object()) next["spellUses"] = Json::object();
  if (!next["spellUses"][hero].is_object()) next["spellUses"][hero] = Json::object();
  const std::string key = "tier" + std::to_string(kCampTier);
  next["spellUses"][hero][key] = number(num(next["spellUses"][hero], key).value_or(0) + 1);
  if (healed) *healed = count;
  return next;
}

int FieldSpells::prayerHexes(int level) { return level >= 30 ? 16 : level >= 23 ? 14 : level >= 16 ? 12 : 10; }

int FieldSpells::prayerLeft(const Json& save) { return std::max(0, static_cast<int>(num(save, kPrayerKey).value_or(0))); }

std::vector<std::string> FieldSpells::prayers(const Json& save, bool test) const {
  std::vector<std::string> out;
  for (const char* h : kHeroes) {
    if (!world_.inParty(h, save, test) || num(child(save, "unitHp"), h).value_or(1) <= 0) continue;
    if (rulesClass(classOf(save, h)) == "healer" && levelOf(save, h) >= kPrayerUnlockLevel) out.push_back(h);
  }
  return out;
}

// Prece do Caminho: the save counts the hexes it still covers (Overworld::step spends one per hex and reads it: no undead encounter,
// battles half as likely). A new prayer starts the count over at the caster's own reach (it never adds up).
std::optional<Json> FieldSpells::castPrayer(const Json& save, const std::string& hero) const {
  if (rulesClass(classOf(save, hero)) != "healer" || levelOf(save, hero) < kPrayerUnlockLevel || !canPray(save, hero)) return std::nullopt;
  Json next = save;
  next[kPrayerKey] = std::max(prayerLeft(save), prayerHexes(levelOf(save, hero)));
  if (!next["spellUses"].is_object()) next["spellUses"] = Json::object();
  if (!next["spellUses"][hero].is_object()) next["spellUses"][hero] = Json::object();
  const std::string key = "tier" + std::to_string(kPrayerTier);
  next["spellUses"][hero][key] = number(num(next["spellUses"][hero], key).value_or(0) + 1);
  return next;
}

// --- Identificar (ours, the Mago Negro's, docs/SKILLS_MAGE.md) ------------------------------------------------------------

std::vector<std::string> FieldSpells::identifiers(const Json& save, bool test) const {
  std::vector<std::string> out;
  for (const char* h : kHeroes) {
    if (!world_.inParty(h, save, test) || num(child(save, "unitHp"), h).value_or(1) <= 0) continue;
    if (rulesClass(classOf(save, h)) == "mage") out.push_back(h);
  }
  return out;
}

std::optional<Json> FieldSpells::castIdentify(const Json& save, const std::string& hero, const InnRules::UnknownItem& item) const {
  if (rulesClass(classOf(save, hero)) != "mage" || usesLeft(save, hero, kIdentifyTier) <= 0) return std::nullopt;
  const InnRules rules(inn_, world_);
  bool exists = false;
  for (const InnRules::UnknownItem& u : rules.unknownItems(save))
    if (u.kind == item.kind && u.id == item.id && u.hero == item.hero) exists = true;
  if (!exists) return std::nullopt;
  Json next = rules.identify(save, item);
  if (!next["spellUses"].is_object()) next["spellUses"] = Json::object();
  if (!next["spellUses"][hero].is_object()) next["spellUses"][hero] = Json::object();
  const std::string key = "tier" + std::to_string(kIdentifyTier);
  next["spellUses"][hero][key] = number(num(next["spellUses"][hero], key).value_or(0) + 1);
  return next;
}

// --- The Conjurador's runes (ours, docs/SKILLS_CONJURER.md) ---------------------------------------------------------------

std::vector<FieldSpells::Rune> FieldSpells::runes(const Json& save) {
  std::vector<Rune> out;
  const Json& list = child(save, kRunesKey);
  if (!list.is_array()) return out;
  for (const Json& r : list) {
    if (!r.is_object()) continue;
    Rune x;
    x.id = r.value("id", ""), x.place = r.value("place", ""), x.region = r.value("region", ""), x.note = r.value("note", "");
    x.col = r.value("col", 0), x.row = r.value("row", 0), x.day = r.value("day", 0);
    if (!x.id.empty()) out.push_back(std::move(x));
  }
  return out;
}

Json FieldSpells::runeJson(const Rune& r) {
  return Json{{"id", r.id}, {"place", r.place}, {"region", r.region}, {"note", r.note}, {"col", r.col}, {"row", r.row}, {"day", r.day}};
}

std::vector<std::string> FieldSpells::runeMarkers(const Json& save, bool test) const {
  std::vector<std::string> out;
  for (const char* h : kHeroes) {
    if (!world_.inParty(h, save, test) || num(child(save, "unitHp"), h).value_or(1) <= 0) continue;
    if (rulesClass(classOf(save, h)) == "conjurer" && levelOf(save, h) >= kRuneUnlockLevel) out.push_back(h);
  }
  return out;
}

std::vector<std::string> FieldSpells::recallers(const Json& save, bool test) const {
  std::vector<std::string> out;
  for (const char* h : kHeroes) {
    if (!world_.inParty(h, save, test) || num(child(save, "unitHp"), h).value_or(1) <= 0) continue;
    if (rulesClass(classOf(save, h)) == "conjurer" && levelOf(save, h) >= kRecallUnlockLevel) out.push_back(h);
  }
  return out;
}

FieldSpells::Rune FieldSpells::runeHere(const Json& save) const {
  Rune r;
  const Json& pos = child(save, "overworldPos");
  r.col = static_cast<int>(num(pos, "col").value_or(0)), r.row = static_cast<int>(num(pos, "row").value_or(0));
  r.day = static_cast<int>(num(save, "gameClock").value_or(0));
  if (const OverworldCell* c = world_.cell(r.col, r.row)) r.region = c->region;
  // the nearest place (the one on the hex first)
  int best = 1 << 30;
  for (const MapLocation& l : world_.locations()) {
    const int d = Battle::distance({r.col, r.row}, {l.col, l.row});
    if (d < best) best = d, r.place = l.name;
  }
  if (best > 0 && !r.place.empty()) r.place = std::format("{} ({} {})", r.place, best, best == 1 ? "hex" : "hexes");
  r.id = std::format("rune-{}-{}-{}", r.col, r.row, r.day);
  return r;
}

bool FieldSpells::runeAt(const Json& save, int col, int row) {
  for (const Rune& r : runes(save))
    if (r.col == col && r.row == row) return true;
  return false;
}

bool FieldSpells::canMark(const Json& save, const std::string& hero, bool test) const {
  if (usesLeft(save, hero, kRuneTier) <= 0) return false;
  const Rune here = runeHere(save);
  if (runeAt(save, here.col, here.row)) return false;
  const InnRules rules(inn_, world_);
  return test || rules.bagUsed(save) < rules.bagCapacity(save);
}

std::optional<Json> FieldSpells::castMarkRune(const Json& save, const std::string& hero, bool test) const {
  if (rulesClass(classOf(save, hero)) != "conjurer" || levelOf(save, hero) < kRuneUnlockLevel || !canMark(save, hero, test)) return std::nullopt;
  Rune r = runeHere(save);
  Json next = save;
  if (!next[kRunesKey].is_array()) next[kRunesKey] = Json::array();
  // a second rune of the same hex on the same day gets its own id
  int serial = 0;
  for (const Rune& x : runes(save))
    if (x.id.starts_with(r.id)) ++serial;
  if (serial > 0) r.id += std::format("-{}", serial);
  next[kRunesKey].push_back(runeJson(r));
  if (!next["spellUses"].is_object()) next["spellUses"] = Json::object();
  if (!next["spellUses"][hero].is_object()) next["spellUses"][hero] = Json::object();
  const std::string key = "tier" + std::to_string(kRuneTier);
  next["spellUses"][hero][key] = number(num(next["spellUses"][hero], key).value_or(0) + 1);
  return next;
}

std::optional<Json> FieldSpells::castRecall(const Json& save, const std::string& hero, const std::string& runeId) const {
  if (rulesClass(classOf(save, hero)) != "conjurer" || levelOf(save, hero) < kRecallUnlockLevel || usesLeft(save, hero, kRecallTier) <= 0) return std::nullopt;
  const Rune* rune = nullptr;
  const std::vector<Rune> all = runes(save);
  for (const Rune& r : all)
    if (r.id == runeId) rune = &r;
  if (!rune || !world_.isCell(rune->col, rune->row)) return std::nullopt;
  Json next = save;
  next["overworldPos"] = Json{{"col", rune->col}, {"row", rune->row}};
  const std::string hex = std::format("{},{}", rune->col, rune->row);
  if (!next["exploredHexes"].is_array()) next["exploredHexes"] = Json::array();
  if (!has(next["exploredHexes"], hex)) next["exploredHexes"].push_back(hex);
  if (!next["spellUses"].is_object()) next["spellUses"] = Json::object();
  if (!next["spellUses"][hero].is_object()) next["spellUses"][hero] = Json::object();
  const std::string key = "tier" + std::to_string(kRecallTier);
  next["spellUses"][hero][key] = number(num(next["spellUses"][hero], key).value_or(0) + 1);
  next["pendingMission"] = nullptr;
  return next;
}

Json FieldSpells::setRuneNote(const Json& save, const std::string& runeId, const std::string& note) {
  Json next = save;
  if (!next[kRunesKey].is_array()) return next;
  for (Json& r : next[kRunesKey])
    if (r.is_object() && r.value("id", "") == runeId) r["note"] = note;
  return next;
}

Json FieldSpells::discardRune(const Json& save, const std::string& runeId) {
  Json next = save;
  if (!next[kRunesKey].is_array()) return next;
  Json kept = Json::array();
  for (const Json& r : next[kRunesKey])
    if (!(r.is_object() && r.value("id", "") == runeId)) kept.push_back(r);
  next[kRunesKey] = std::move(kept);
  return next;
}

// --- The six field spells of 2026-11-27 (ours): the Mago Negro's Olho Arcano and Véu Ilusório, the Conjurador's Familiar Coletor
// and Elo Vital, the Curandeiro's Purificar and Erguer o Caído ---------------------------------------------------------------

namespace {
// One more use of `tier` spent by `hero`.
void spendUse(Json& next, const std::string& hero, int tier) {
  if (!next["spellUses"].is_object()) next["spellUses"] = Json::object();
  if (!next["spellUses"][hero].is_object()) next["spellUses"][hero] = Json::object();
  const std::string key = "tier" + std::to_string(tier);
  next["spellUses"][hero][key] = number(num(next["spellUses"][hero], key).value_or(0) + 1);
}
}  // namespace

std::vector<std::string> FieldSpells::casters(const Json& save, bool test, const std::string& cls, int level) const {
  std::vector<std::string> out;
  for (const char* h : kHeroes) {
    if (!world_.inParty(h, save, test) || num(child(save, "unitHp"), h).value_or(1) <= 0) continue;
    if (fieldClass(classOf(save, h)) == cls && levelOf(save, h) >= level) out.push_back(h);
  }
  return out;
}

std::string FieldSpells::fieldClass(const std::string& classId) {
  const std::string base = rulesClass(classId);
  return base == "aldric" ? "lancer" : base;
}

// Olho Arcano: the hexes of the board within the radius of the party's that the save has not explored yet.
int FieldSpells::eyeHidden(const Json& save, int level) const {
  const Json& pos = child(save, "overworldPos");
  const int col = static_cast<int>(num(pos, "col").value_or(0)), row = static_cast<int>(num(pos, "row").value_or(0)), radius = eyeRadius(level);
  const Json& explored = child(save, "exploredHexes");
  int count = 0;
  for (int r = row - radius; r <= row + radius; ++r)
    for (int c = col - radius; c <= col + radius; ++c)
      if (world_.isCell(c, r) && Battle::distance({col, row}, {c, r}) <= radius && !has(explored, std::format("{},{}", c, r))) ++count;
  return count;
}

std::optional<Json> FieldSpells::castEye(const Json& save, const std::string& hero, int* revealed) const {
  if (rulesClass(classOf(save, hero)) != "mage" || levelOf(save, hero) < kEyeUnlockLevel || !canEye(save, hero)) return std::nullopt;
  const Json& pos = child(save, "overworldPos");
  const int col = static_cast<int>(num(pos, "col").value_or(0)), row = static_cast<int>(num(pos, "row").value_or(0)), radius = eyeRadius(levelOf(save, hero));
  Json next = save;
  if (!next["exploredHexes"].is_array()) next["exploredHexes"] = Json::array();
  int count = 0;
  for (int r = row - radius; r <= row + radius; ++r)
    for (int c = col - radius; c <= col + radius; ++c) {
      const std::string hex = std::format("{},{}", c, r);
      if (!world_.isCell(c, r) || Battle::distance({col, row}, {c, r}) > radius || has(next["exploredHexes"], hex)) continue;
      next["exploredHexes"].push_back(hex);
      ++count;
    }
  spendUse(next, hero, kEyeTier);
  if (revealed) *revealed = count;
  return next;
}

int FieldSpells::alertDays(const Json& save) { return std::max(0, static_cast<int>(std::ceil(num(save, "alertStreak").value_or(0)))); }

// Véu Ilusório: the alert (Overworld::step: a battle on the road twice as likely while save.alertStreak counts days) ends now.
std::optional<Json> FieldSpells::castVeil(const Json& save, const std::string& hero) const {
  if (rulesClass(classOf(save, hero)) != "mage" || levelOf(save, hero) < kVeilUnlockLevel || !canVeil(save, hero)) return std::nullopt;
  Json next = save;
  next["alertStreak"] = 0;
  spendUse(next, hero, kVeilTier);
  return next;
}

// Familiar Coletor: the familiar brings back ONE POTION (no other field spell gives one): a chest's weighted pick (Overworld::step's
// lootBag roll over tables.potions) among the potions some hero of the party can still carry, into the bag of the first hero with room.
namespace {
// The heroes of the party (in the heroes' order) whose bag still has room for `potion`.
std::vector<std::string> roomFor(const Overworld& world, const Json& save, bool test, const Json& potion) {
  std::vector<std::string> out;
  if (!potion.is_object() || !potion.contains("id") || !potion["id"].is_string()) return out;
  const std::string kind = potion["id"].get<std::string>();
  const double carryMax = num(potion, "carryMax").value_or(0);
  for (const char* h : kHeroes)
    if (world.inParty(h, save, test) && num(child(child(save, "bags"), h), kind).value_or(0.0) < carryMax) out.push_back(h);
  return out;
}
}  // namespace

bool FieldSpells::potionRoom(const Json& save, bool test) const {
  const Json& potions = child(world_.tables(), "potions");
  if (!potions.is_array()) return false;
  for (const Json& p : potions)
    if (!roomFor(world_, save, test, p).empty()) return true;
  return false;
}

std::optional<Json> FieldSpells::castForage(const Json& save, const std::string& hero, bool test, const std::function<double()>& rng, std::string* potion,
                                            std::string* receiver) const {
  if (rulesClass(classOf(save, hero)) != "conjurer" || levelOf(save, hero) < kForageUnlockLevel || !canForage(save, hero, test)) return std::nullopt;
  const Json& potions = child(world_.tables(), "potions");
  std::vector<const Json*> pool;
  double total = 0;
  for (const Json& p : potions)
    if (!roomFor(world_, save, test, p).empty()) pool.push_back(&p), total += num(p, "weight").value_or(1.0);
  if (pool.empty()) return std::nullopt;
  const Json* pick = pool.back();
  double roll = rng() * total;
  for (const Json* p : pool) {
    roll -= num(*p, "weight").value_or(1.0);
    if (roll <= 0) {
      pick = p;
      break;
    }
  }
  const std::string kind = (*pick)["id"].get<std::string>(), to = roomFor(world_, save, test, *pick).front();
  Json next = save;
  if (!next["bags"].is_object()) next["bags"] = Json::object();
  if (!next["bags"][to].is_object()) next["bags"][to] = child(world_.tables(), "emptyBag").is_object() ? child(world_.tables(), "emptyBag") : Json::object();
  next["bags"][to][kind] = number(num(child(child(save, "bags"), to), kind).value_or(0.0) + 1);
  spendUse(next, hero, kForageTier);
  if (potion) *potion = pick->value("name", kind);
  if (receiver) *receiver = to;
  return next;
}

// Elo Vital: the standing heroes' HP put together and shared out by their maximums: every one ends at the same share of its own.
bool FieldSpells::linkUneven(const Json& save, bool test) const {
  const InnRules rules(inn_, world_);
  int standing = 0, total = 0, totalMax = 0;
  for (const char* h : kHeroes) {
    if (!world_.inParty(h, save, test) || num(child(save, "unitHp"), h).value_or(1) <= 0) continue;
    ++standing, total += rules.statusHp(save, h), totalMax += rules.statusMaxHp(save, h);
  }
  if (standing < 2 || totalMax <= 0) return false;
  for (const char* h : kHeroes) {
    if (!world_.inParty(h, save, test) || num(child(save, "unitHp"), h).value_or(1) <= 0) continue;
    const int max = rules.statusMaxHp(save, h);
    const int share = std::clamp(static_cast<int>(std::lround(static_cast<double>(max) * total / totalMax)), 1, max);
    if (share != rules.statusHp(save, h)) return true;
  }
  return false;
}

std::optional<Json> FieldSpells::castLink(const Json& save, const std::string& hero, bool test, int* percent) const {
  if (rulesClass(classOf(save, hero)) != "conjurer" || levelOf(save, hero) < kLinkUnlockLevel || !canLink(save, hero, test)) return std::nullopt;
  const InnRules rules(inn_, world_);
  int total = 0, totalMax = 0;
  for (const char* h : kHeroes) {
    if (!world_.inParty(h, save, test) || num(child(save, "unitHp"), h).value_or(1) <= 0) continue;
    total += rules.statusHp(save, h), totalMax += rules.statusMaxHp(save, h);
  }
  if (totalMax <= 0) return std::nullopt;
  Json next = save;
  if (!next["unitHp"].is_object()) next["unitHp"] = Json::object();
  for (const char* h : kHeroes) {
    if (!world_.inParty(h, save, test) || num(child(save, "unitHp"), h).value_or(1) <= 0) continue;
    const int max = rules.statusMaxHp(save, h);
    next["unitHp"][h] = std::clamp(static_cast<int>(std::lround(static_cast<double>(max) * total / totalMax)), 1, max);
  }
  spendUse(next, hero, kLinkTier);
  if (percent) *percent = static_cast<int>(std::lround(100.0 * total / totalMax));
  return next;
}

// Purificar: every hero of the party (standing or not) rid of its road disease and of its poison, as the inn's cure leaves them.
int FieldSpells::afflicted(const Json& save, bool test) const {
  const InnRules rules(inn_, world_);
  int count = 0;
  for (const char* h : kHeroes)
    if (world_.inParty(h, save, test) && (rules.diseased(save, h) || rules.poisoned(save, h))) ++count;
  return count;
}

std::optional<Json> FieldSpells::castPurify(const Json& save, const std::string& hero, bool test, int* cured) const {
  if (rulesClass(classOf(save, hero)) != "healer" || levelOf(save, hero) < kPurifyUnlockLevel || !canPurify(save, hero, test)) return std::nullopt;
  const InnRules rules(inn_, world_);
  Json next = save;
  int count = 0;
  for (const char* h : kHeroes) {
    if (!world_.inParty(h, save, test) || !(rules.diseased(save, h) || rules.poisoned(save, h))) continue;
    if (next["heroDiseases"].is_object()) next["heroDiseases"].erase(h);
    if (next["heroPoisons"].is_object()) next["heroPoisons"].erase(h);
    ++count;
  }
  spendUse(next, hero, kPurifyTier);
  if (cured) *cured = count;
  return next;
}

// Erguer o Caído: the first fallen hero of the party (in the heroes' order) stands again at a quarter of its HP.
std::vector<std::string> FieldSpells::fallen(const Json& save, bool test) const {
  std::vector<std::string> out;
  for (const char* h : kHeroes)
    if (world_.inParty(h, save, test) && num(child(save, "unitHp"), h).value_or(1) <= 0) out.push_back(h);
  return out;
}

std::optional<Json> FieldSpells::castRaise(const Json& save, const std::string& hero, bool test, std::string* who) const {
  if (rulesClass(classOf(save, hero)) != "healer" || levelOf(save, hero) < kRaiseUnlockLevel || !canRaise(save, hero, test)) return std::nullopt;
  const std::vector<std::string> down = fallen(save, test);
  if (down.empty()) return std::nullopt;
  const InnRules rules(inn_, world_);
  Json next = save;
  if (!next["unitHp"].is_object()) next["unitHp"] = Json::object();
  next["unitHp"][down.front()] = std::max(1, static_cast<int>(std::lround(rules.statusMaxHp(save, down.front()) * 0.25)));
  spendUse(next, hero, kRaiseTier);
  if (who) *who = down.front();
  return next;
}

// --- The weapon classes' six field skills of 2026-11-27 (ours): the Vanguarda's Marcha Forçada and Treino de Campo, the Arqueiro's
// Curtir Peles and Trilha Oculta, the Lanceiro's Curativos de Campo and Partilhar Provisões ------------------------------------

int FieldSpells::marchLeft(const Json& save) { return std::max(0, static_cast<int>(num(save, kMarchKey).value_or(0))); }

// Marcha Forçada: the save counts the hexes it still covers (Overworld::step halves a hex's hours and spends one). A new march starts
// the count over at the caster's own reach (it never adds up).
std::optional<Json> FieldSpells::castMarch(const Json& save, const std::string& hero) const {
  if (fieldClass(classOf(save, hero)) != "vanguard" || levelOf(save, hero) < kMarchUnlockLevel || !canMarch(save, hero)) return std::nullopt;
  Json next = save;
  next[kMarchKey] = std::max(marchLeft(save), marchHexes(levelOf(save, hero)));
  spendUse(next, hero, kMarchTier);
  return next;
}

// Treino de Campo: the travel training each hero chose (save.travelTraining, Overworld::step's skills.ts advanceTravelTraining), three
// of its steps at once, never past the skill cap.
int FieldSpells::trainees(const Json& save, bool test) const {
  const double cap = world_.tables().value("skillCap", 100.0);
  int count = 0;
  for (const char* h : kHeroes) {
    if (!world_.inParty(h, save, test) || num(child(save, "unitHp"), h).value_or(1) <= 0) continue;
    const Json& id = child(child(save, "travelTraining"), h);
    if (!id.is_string() || id.get<std::string>().empty()) continue;
    if (num(child(child(save, "heroSkills"), h), id.get<std::string>()).value_or(0.0) < cap) ++count;
  }
  return count;
}

std::optional<Json> FieldSpells::castDrill(const Json& save, const std::string& hero, bool test, int* trained) const {
  if (fieldClass(classOf(save, hero)) != "vanguard" || levelOf(save, hero) < kDrillUnlockLevel || !canDrill(save, hero, test)) return std::nullopt;
  const double cap = world_.tables().value("skillCap", 100.0), gain = 3.0 * world_.tables().value("skillGain", 0.1);
  Json next = save;
  if (!next["heroSkills"].is_object()) next["heroSkills"] = Json::object();
  int count = 0;
  for (const char* h : kHeroes) {
    if (!world_.inParty(h, save, test) || num(child(save, "unitHp"), h).value_or(1) <= 0) continue;
    const Json& id = child(child(save, "travelTraining"), h);
    if (!id.is_string() || id.get<std::string>().empty()) continue;
    const std::string skill = id.get<std::string>();
    const double now = num(child(child(save, "heroSkills"), h), skill).value_or(0.0);
    if (now >= cap) continue;
    if (!next["heroSkills"][h].is_object()) next["heroSkills"][h] = Json::object();
    next["heroSkills"][h][skill] = number(std::min(cap, std::round((now + gain) * 10.0) / 10.0));
    ++count;
  }
  spendUse(next, hero, kDrillTier);
  if (trained) *trained = count;
  return next;
}

FoodPower FieldSpells::hidesPower(int level) {
  if (level >= 22) return {4, 6, 0, 0};
  if (level >= 12) return {3, 6, 0, 0};
  return {2, 6, 0, 0};
}

// Curtir Peles: Gold (the save's "ember").
std::optional<Json> FieldSpells::castHides(const Json& save, const std::string& hero, const std::function<double()>& rng, int* gold) const {
  if (fieldClass(classOf(save, hero)) != "archer" || levelOf(save, hero) < kHidesUnlockLevel || !canHides(save, hero)) return std::nullopt;
  const FoodPower power = hidesPower(levelOf(save, hero));
  int gained = power.bonus;
  for (int i = 0; i < power.dice; ++i) gained += 1 + static_cast<int>(std::floor(rng() * power.faces));  // rollDice
  Json next = save;
  next["ember"] = number(num(save, "ember").value_or(0) + gained);
  spendUse(next, hero, kHidesTier);
  if (gold) *gold = gained;
  return next;
}

int FieldSpells::trailLeft(const Json& save) { return std::max(0, static_cast<int>(num(save, kTrailKey).value_or(0))); }

// Trilha Oculta: the save counts the hexes it still covers (on them a road encounter takes nothing from the party and leaves no alert: Overworld::step, which spends one; it changes no battle, the Prece does that). A new trail
// starts the count over at the caster's own reach (it never adds up).
std::optional<Json> FieldSpells::castTrail(const Json& save, const std::string& hero) const {
  if (fieldClass(classOf(save, hero)) != "archer" || levelOf(save, hero) < kTrailUnlockLevel || !canTrail(save, hero)) return std::nullopt;
  Json next = save;
  next[kTrailKey] = std::max(trailLeft(save), trailHexes(levelOf(save, hero)));
  spendUse(next, hero, kTrailTier);
  return next;
}

int FieldSpells::dressLeft(const Json& save) { return std::max(0, static_cast<int>(num(save, kDressKey).value_or(0))); }

// Curativos de Campo: wounds cleaned and covered. It heals nobody (the Acampamento does that): while the save counts hexes under it
// nobody catches a road disease, neither the days' own chance nor a rain's cold (Overworld::step, which spends one a hex). A new
// dressing starts the count over at the caster's own reach (it never adds up).
std::optional<Json> FieldSpells::castDress(const Json& save, const std::string& hero) const {
  if (fieldClass(classOf(save, hero)) != "lancer" || levelOf(save, hero) < kDressUnlockLevel || !canDress(save, hero)) return std::nullopt;
  Json next = save;
  next[kDressKey] = std::max(dressLeft(save), dressHexes(levelOf(save, hero)));
  spendUse(next, hero, kDressTier);
  return next;
}

// Partilhar Provisões: a shared hot meal. It fills no hunger bar (Criar Comida e Água does that): every OTHER standing hero of the
// party gets back one spent use of tier 1 (and one of tier 2 from the caster's level 15), the only field spell that gives uses back.
int FieldSpells::weary(const Json& save, const std::string& hero, bool test) const {
  const int tiers = shareTiers(levelOf(save, hero));
  int count = 0;
  for (const char* h : kHeroes) {
    if (hero == h || !world_.inParty(h, save, test) || num(child(save, "unitHp"), h).value_or(1) <= 0) continue;
    bool spent = false;
    for (int t = 1; t <= tiers; ++t) spent = spent || num(child(child(save, "spellUses"), h), "tier" + std::to_string(t)).value_or(0) > 0;
    if (spent) ++count;
  }
  return count;
}

std::optional<Json> FieldSpells::castShare(const Json& save, const std::string& hero, bool test, int* rested) const {
  if (fieldClass(classOf(save, hero)) != "lancer" || levelOf(save, hero) < kShareUnlockLevel || !canShare(save, hero, test)) return std::nullopt;
  const int tiers = shareTiers(levelOf(save, hero));
  Json next = save;
  int count = 0;
  for (const char* h : kHeroes) {
    if (hero == h || !world_.inParty(h, save, test) || num(child(save, "unitHp"), h).value_or(1) <= 0) continue;
    bool any = false;
    for (int t = 1; t <= tiers; ++t) {
      const std::string key = "tier" + std::to_string(t);
      const double used = num(child(child(save, "spellUses"), h), key).value_or(0);
      if (used <= 0) continue;
      next["spellUses"][h][key] = number(used - 1);
      any = true;
    }
    if (any) ++count;
  }
  spendUse(next, hero, kShareTier);
  if (rested) *rested = count;
  return next;
}

std::optional<Json> FieldSpells::castWarp(const Json& save, const std::string& hero, const std::string& cityId) const {
  if (rulesClass(classOf(save, hero)) != "mage" || levelOf(save, hero) < kWarpUnlockLevel) return std::nullopt;
  const MapLocation* city = nullptr;
  for (const MapLocation* l : warpCities(save))
    if (l->id == cityId) city = l;
  if (!city || usesLeft(save, hero, kWarpTier) <= 0) return std::nullopt;
  Json next = save;
  next["overworldPos"] = Json{{"col", city->col}, {"row", city->row}};
  const std::string hex = std::format("{},{}", city->col, city->row);
  if (!next["exploredHexes"].is_array()) next["exploredHexes"] = Json::array();
  if (!has(next["exploredHexes"], hex)) next["exploredHexes"].push_back(hex);
  if (!next["spellUses"].is_object()) next["spellUses"] = Json::object();
  if (!next["spellUses"][hero].is_object()) next["spellUses"][hero] = Json::object();
  const std::string key = "tier" + std::to_string(kWarpTier);
  next["spellUses"][hero][key] = number(num(next["spellUses"][hero], key).value_or(0) + 1);
  next["pendingMission"] = nullptr;
  return next;
}

}  // namespace ember
