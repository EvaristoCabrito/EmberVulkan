#include "world/Battle.h"
#include "world/ActionPoints.h"

#include <algorithm>
#include <limits>
#include <cstdlib>
#include <fstream>

#include <nlohmann/json.hpp>

#include "core/Log.h"
#include "world/BattleExport.h"
#include "world/Progression.h"
#include "world/Spells.h"

namespace ember {

namespace {

using json = nlohmann::json;

int integer(const json& j, const char* key, int fallback = 0) { return j.contains(key) && j[key].is_number() ? j[key].get<int>() : fallback; }
std::string text(const json& j, const char* key) { return j.contains(key) && j[key].is_string() ? j[key].get<std::string>() : std::string(); }
double number(const json& j, const char* key, double fallback = 0) { return j.contains(key) && j[key].is_number() ? j[key].get<double>() : fallback; }
bool yes(const json& j, const char* key) { return j.contains(key) && j[key].is_boolean() && j[key].get<bool>(); }

BattleCell parseCell(const json& c) {
  BattleCell o;
  o.terrain = text(c, "terrain");
  o.passable = yes(c, "passable");
  o.moveCost = integer(c, "moveCost", 1);
  o.def = integer(c, "def");
  o.atk = integer(c, "atk");
  o.blocked = yes(c, "blocked");
  o.cover = integer(c, "cover");
  o.hazardDice = integer(c, "hazardDice");
  o.hazardFaces = integer(c, "hazardFaces", 8);
  if (c.contains("raw")) {
    const json& r = c["raw"];
    o.raw = {integer(r, "def"), integer(r, "atk"), integer(r, "height"), integer(r, "cover"), yes(r, "blocksShot")};
  }
  if (c.contains("shot")) o.shot = {integer(c["shot"], "height"), yes(c["shot"], "blocksShot")};
  return o;
}

// pathfinding.ts footprintFrontRow for a unit with no authored shape: `width` hexes centred on (x, y).
void frontRow(int x, int y, int width, std::vector<BattleHex>& out) {
  const int start = x - (width - 1) / 2;
  for (int i = 0; i < width; ++i) out.push_back({start + i, y});
}

// pathfinding.ts footprint for a body of `size` with an optional authored shape.
std::vector<BattleHex> bodyAt(int size, const std::optional<std::vector<BattleHex>>& offsets, int width, int height, int x, int y) {
  const int s = std::max(1, size);
  if (s <= 1) return {{x, y}};
  std::vector<BattleHex> out;
  if (offsets) {
    // Offsets are authored for an even anchor row; on an odd one an odd-dy row shifts one column right.
    const int shift = y & 1;
    for (const BattleHex& o : *offsets) out.push_back({x + o.x + ((o.y & 1) ? shift : 0), y + o.y});
    return out;
  }
  if (s >= 4) {
    for (int dy = 0; dy > -height; --dy) frontRow(dy % 2 != 0 ? x - 1 : x, y + dy, width, out);
    return out;
  }
  out.push_back({x, y});
  const size_t want = s <= 2 ? 2 : static_cast<size_t>(std::min(4, s));
  for (const BattleHex& n : Battle::neighbors(x, y)) {
    out.push_back(n);
    if (out.size() >= want) break;
  }
  return out;
}

bool fliesOverWater(const BattleUnit& u, const BattleCell& c) {
  // Only these two classes cross water; a blocking decoration on the water still stops them.
  return c.terrain == "water" && (u.classId == "swampBlueCalf" || u.classId == "roccoTheBird") && !c.blocked;
}

bool isTroll(const BattleUnit& u) { return u.classId == "troll"; }

// Every class's own movement (Ember's class table, tools/scripts/data/export_classes.ts), read once: -1 = unknown.
int classMov(const std::string& classId) {
  static const json table = [] {
    std::ifstream in("content/data/classes.json", std::ios::binary);
    json j = in ? json::parse(in, nullptr, false) : json();
    if (!in || j.is_discarded() || !j.contains("classes")) {
      logError("battle: cannot read content/data/classes.json (export it with tools/scripts/data/export_classes.ts)");
      return json::object();
    }
    return j["classes"];
  }();
  return table.contains(classId) ? integer(table[classId], "mov", -1) : -1;
}

// EmberEngine's own classes (content/ember-classes.json; the Corrosive Slime, 2026-10-22): a battle file's exporter knows only the old
// classes, so a unit of ours arrives under a stand-in and is made here what its class says: stats at its level from
// content/data/class-stats.json, movement, body size, weapon, resistances, spell uses and spells, its names.
const json& emberClasses() {
  static const json table = [] {
    std::ifstream in("content/ember-classes.json", std::ios::binary);
    json j = in ? json::parse(in, nullptr, false) : json();
    return j.is_object() && j.contains("classes") && j["classes"].is_object() ? j["classes"] : json::object();
  }();
  return table;
}
const json& classStatTable() {
  static const json table = [] {
    std::ifstream in("content/data/class-stats.json", std::ios::binary);
    json j = in ? json::parse(in, nullptr, false) : json();
    return j.is_object() && j.contains("classes") && j["classes"].is_object() ? j["classes"] : json::object();
  }();
  return table;
}
void applyEmberClass(BattleUnit& o) {
  const json& classes = emberClasses();
  if (!classes.contains(o.classId)) return;
  const json& c = classes[o.classId];
  if (const json& rows = classStatTable(); rows.contains(o.classId) && rows[o.classId].is_array() && !rows[o.classId].empty()) {
    const json& all = rows[o.classId];
    const json& r = all[static_cast<size_t>(std::clamp(o.level, 1, static_cast<int>(all.size())) - 1)];
    const bool whole = o.hp >= o.maxHp;
    o.maxHp = r[0].get<int>(), o.atk = r[1].get<int>(), o.mag = r[2].get<int>(), o.def = r[3].get<int>(), o.dex = r[4].get<int>();
    o.hp = whole ? o.maxHp : std::min(o.hp, o.maxHp);
    o.growth.clear();  // the class table's own row: no gear on top
  } else {
    logError("battle: class '{}' of {} has no rows in content/data/class-stats.json", o.classId, o.name);
  }
  o.mov = integer(c, "mov", o.mov);
  o.size = integer(c, "size", 1);
  o.sprite = text(c, "sprite").empty() ? o.sprite : text(c, "sprite");
  o.className = text(c, "name");
  if (c.contains("weapon") && c["weapon"].is_object()) {
    const json& w = c["weapon"];
    CombatProfile& p = o.combat;
    p.hasWeapon = true, p.dice = integer(w, "dice", 1), p.faces = integer(w, "faces", 4), p.bonus = integer(w, "bonus");
    p.ranged = false, p.arrow = false, p.arcane = false, p.staff = false, p.classBonus = false;
    p.offHandWeapon = p.offHandShield = false;
    o.minRange = integer(w, "minRange", 1), o.maxRange = integer(w, "maxRange", 1);
    o.weaponType.clear(), o.trainsWeapon = false;
  }
  o.combat.resistances.clear();
  if (c.contains("resistances") && c["resistances"].is_object())
    for (const auto& [k, v] : c["resistances"].items())
      if (v.is_number()) o.combat.resistances.emplace_back(k, v.get<double>());
  std::fill(std::begin(o.spells), std::end(o.spells), 0);
  if (c.contains("spells") && c["spells"].is_object())
    for (int t = 0; t < 10; ++t) o.spells[t] = integer(c["spells"], ("tier" + std::to_string(t + 1)).c_str());
  o.spellList.clear();
  if (c.contains("spellList") && c["spellList"].is_array())
    for (const json& k : c["spellList"])
      if (k.is_string()) o.spellList.push_back(k.get<std::string>());
  o.shockCharges = o.frostCharges = o.fantomForceCharges = o.spectralCharges = 0;
  // its own Ignites a fight (the Ember Mushroom's), on top of its tier uses
  o.igniteCharges.reset();
  if (c.contains("igniteCharges") && c["igniteCharges"].is_number()) o.igniteCharges = integer(c, "igniteCharges");
  // its own Blazes a fight (the DeepGround Beetle's two, 2026-11-28)
  o.blazeCharges.reset();
  if (c.contains("blazeCharges") && c["blazeCharges"].is_number()) o.blazeCharges = integer(c, "blazeCharges");
  o.undead = c.value("undead", false);
  o.footprintOffsets.reset();
  if (c.contains("footprintOffsets") && c["footprintOffsets"].is_array()) {
    std::vector<BattleHex> offsets;
    for (const json& f : c["footprintOffsets"]) offsets.push_back({integer(f, "dx"), integer(f, "dy")});
    o.footprintOffsets = std::move(offsets);
  }
}

}  // namespace

int Battle::adjacentLock(size_t unit) const {
  const BattleUnit& u = units_[unit];
  for (const BattleHex& n : neighbors(u.x, u.y)) {
    if (!inBounds(n.x, n.y)) continue;
    for (size_t i = 0; i < locks_.size(); ++i)
      if (!locks_[i].open && locks_[i].x == n.x && locks_[i].y == n.y) return static_cast<int>(i);
  }
  return -1;
}

std::shared_ptr<const LootTables> LootTables::shared() {
  static const std::shared_ptr<const LootTables> tables = []() -> std::shared_ptr<const LootTables> {
    std::ifstream in("content/data/overworld.json");
    if (!in) return nullptr;
    const json j = json::parse(in, nullptr, false);
    if (j.is_discarded() || !j.contains("tables")) return nullptr;
    const json& t = j["tables"];
    auto out = std::make_shared<LootTables>();
    out->maxLevel = integer(t, "maxLevel", 30);
    if (t.contains("chestLoot")) out->chest = t["chestLoot"];
    for (const char* list : {"weapons", "equipment"})
      if (t.contains(list))
        for (const json& w : t[list])
          out->entries.push_back({std::string(list) == "weapons", text(w, "id"), text(w, "name"), number(w, "price"), integer(w, "power", 1), yes(w, "starting")});
    if (t.contains("potions"))
      for (const json& p : t["potions"]) out->potions.push_back({text(p, "id"), text(p, "name"), number(p, "weight"), integer(p, "carryMax", 5)});
    return out;
  }();
  return tables;
}

const UnknownItemRules& UnknownItemRules::shared() {
  static const UnknownItemRules rules = [] {
    UnknownItemRules r;
    std::ifstream in("content/unknown-items.json");
    if (!in) return r;
    const json j = json::parse(in, nullptr, false);
    if (j.is_discarded() || !j.is_object()) return r;
    r.weaponPowerAbove = integer(j, "weaponPowerAbove", r.weaponPowerAbove), r.gearPowerAbove = integer(j, "gearPowerAbove", r.gearPowerAbove);
    r.sellShare = number(j, "sellShare", r.sellShare);
    if (j.contains("potions") && j["potions"].is_array())
      for (const json& p : j["potions"])
        if (p.is_string()) r.potions.push_back(p.get<std::string>());
    return r;
  }();
  return rules;
}

std::optional<Battle> Battle::load(const std::filesystem::path& battleJson) {
  std::ifstream in(battleJson, std::ios::binary);
  const json j = in ? json::parse(in, nullptr, false) : json();
  if (!in || j.is_discarded() || !j.contains("cells") || !j.contains("units")) {
    logError("battle: cannot read {} (export it with tools/scripts/data/export_battle.ts)", battleJson.string());
    return std::nullopt;
  }
  Battle b;
  b.map_ = text(j, "map");
  b.debugFreeCast_ = j.value("debugFreeCast", false);
  b.explore_ = b.roaming_ = j.value("explore", false);
  b.win_ = j.value("win", std::string("rout"));
  if (j.contains("affinityScores") && j["affinityScores"].is_object()) {
    std::map<std::string, double> scores;
    for (const auto& [k, v] : j["affinityScores"].items())
      if (v.is_number()) scores[k] = v.get<double>();
    b.setAffinityScores(std::move(scores));
  }
  if (j.contains("exits") && j["exits"].is_array())
    for (const json& x : j["exits"]) {
      Exit e;
      e.id = text(x, "id"), e.kind = text(x, "kind"), e.targetMapId = text(x, "targetMapId");
      e.returnConnector = x.contains("returnConnector") && x["returnConnector"].is_boolean() && x["returnConnector"].get<bool>();
      e.connectorDirection = text(x, "connectorDirection");
      if (x.contains("cells") && x["cells"].is_array())
        for (const json& c : x["cells"]) e.cells.push_back({c[0].get<int>(), c[1].get<int>()});
      e.x = integer(x, "x", e.cells.empty() ? 0 : e.cells.front().x), e.y = integer(x, "y", e.cells.empty() ? 0 : e.cells.front().y);
      b.exits_.push_back(std::move(e));
    }
  // A file from before `explore` / `baseMov`: an explore mission shows as every unit carrying the whole board as its
  // movement (Ember's free-roam reach). It roams like a new file, each unit moving as its class does, so every map
  // behaves the same whenever its file was made.
  bool olderExplore = false;
  if (!j.contains("explore") && j["units"].is_array() && !j["units"].empty()) {
    const int board = integer(j, "cols") * integer(j, "rows");
    olderExplore = board > 0 && std::all_of(j["units"].begin(), j["units"].end(), [&](const json& u) { return integer(u, "mov") == board; });
    if (olderExplore) {
      b.explore_ = b.roaming_ = true;
      logInfo("battle {}: an explore file from before baseMov: each unit's movement from its class", b.map_);
    }
  }
  b.cols_ = integer(j, "cols");
  b.rows_ = integer(j, "rows");
  for (const json& c : j["cells"]) b.cells_.push_back(parseCell(c));
  if (j.contains("locks") && j["locks"].is_array())
    for (const json& l : j["locks"]) {
      Lock k;
      k.x = integer(l, "x"), k.y = integer(l, "y"), k.kind = text(l, "kind"), k.id = text(l, "id"), k.tier = text(l, "tier");
      if (l.contains("after") && l["after"].is_array())
        for (const json& a : l["after"]) k.after.push_back({a[0].get<int>(), parseCell(a[1])});
      b.locks_.push_back(std::move(k));
    }
  if (j.contains("ownedWeapons") && j["ownedWeapons"].is_array())
    for (const json& w : j["ownedWeapons"])
      if (w.is_string()) b.ownedWeapons_.insert(w.get<std::string>());
  if (j.contains("lockCasts") && j["lockCasts"].is_array())
    for (const json& c : j["lockCasts"]) {
      LockReference r;
      r.lock = integer(c, "lock"), r.caster = integer(c, "caster");
      r.at = {c["at"][0].get<int>(), c["at"][1].get<int>()};
      r.valid = yes(c, "valid");
      if (r.valid) {
        r.seed = c["seed"].get<uint32_t>(), r.calls = integer(c, "calls");
        for (const json& i : c["turnOrder"]) r.turnOrder.push_back(static_cast<size_t>(i.get<int>()));
        for (const json& u : c["ext"]) {
          std::vector<double> v;
          for (const json& x : u) v.push_back(x.get<double>());
          r.ext.push_back(std::move(v));
        }
        r.bags = c["bags"], r.loot = c["loot"], r.affinity = c["affinity"];
      }
      b.lockRefs_.push_back(std::move(r));
    }
  if (b.cells_.size() != static_cast<size_t>(b.cols_ * b.rows_)) {
    logError("battle: {} has {} cells for a {}x{} board", battleJson.string(), b.cells_.size(), b.cols_, b.rows_);
    return std::nullopt;
  }
  for (const json& u : j["units"]) {
    BattleUnit o;
    o.id = text(u, "id");
    o.side = text(u, "side");
    o.name = text(u, "name");
    o.classId = text(u, "classId");
    o.className = text(u, "className");
    if (o.name == "Kael" && (o.classId == "swordsman" || o.classId == "kaelFinal" || o.classId == "kaelEarly" || o.classId == "paladin" || o.classId == "heavyKnight" || o.classId.empty())) {
      o.classId = "vanguard";
      o.className = promotionName("vanguard");
    }
    o.sprite = text(u, "sprite");
    o.x = integer(u, "x");
    o.y = integer(u, "y");
    o.alive = yes(u, "alive");
    // An explore mission's file gives the free-roam reach as "mov" and the unit's own as "baseMov".
    o.mov = u.contains("baseMov") ? integer(u, "baseMov") : integer(u, "mov");
    if (olderExplore && !u.contains("baseMov")) {
      const int own = classMov(text(u, "classId"));
      if (own >= 0) o.mov = own;
      else logError("battle {}: class '{}' of {} is not in content/data/classes.json", b.map_, text(u, "classId"), text(u, "name"));
    }
    o.hp = integer(u, "hp");
    o.maxHp = integer(u, "maxHp");
    o.atk = integer(u, "atk");
    o.def = integer(u, "def");
    o.mag = integer(u, "mag");
    o.dex = integer(u, "dex");
    o.minRange = integer(u, "minRange", 1);
    o.maxRange = integer(u, "maxRange", 1);
    o.size = integer(u, "size", 1);
    o.initiativeBonus = integer(u, "initiativeBonus");
    o.level = integer(u, "level", 1);
    o.summoned = yes(u, "summoned");
    o.undead = yes(u, "undead");
    o.boss = yes(u, "boss");
    if (u.contains("combat") && u["combat"].is_object()) {
      const json& c = u["combat"];
      CombatProfile& p = o.combat;
      if (c.contains("weapon") && c["weapon"].is_object()) {
        const json& w = c["weapon"];
        p.hasWeapon = true;
        p.dice = integer(w, "dice"), p.faces = integer(w, "faces"), p.bonus = integer(w, "bonus");
        p.ranged = yes(w, "ranged"), p.classBonus = yes(w, "classBonus");
      }
      p.enh = integer(c, "weaponEnh");
      if (c.contains("mastery")) p.accuracy = number(c["mastery"], "accuracy", 100), p.damageMul = number(c["mastery"], "damage", 1);
      if (c.contains("offMastery")) p.offAccuracy = number(c["offMastery"], "accuracy", 100), p.offDamageMul = number(c["offMastery"], "damage", 1);
      if (c.contains("offHand") && c["offHand"].is_object()) {
        const json& h = c["offHand"];
        p.offHandWeapon = text(h, "kind") == "weapon";
        p.offHandShield = text(h, "kind") == "shield";
        p.offMinRange = integer(h, "minRange", 1), p.offMaxRange = integer(h, "maxRange", 1);
        p.offDice = integer(h, "dice", 1), p.offFaces = integer(h, "faces", 4), p.offBonus = integer(h, "bonus");
        p.offShieldMul = number(h, "dmgMul", 0.75);
      } else if (o.name == "Neera" || o.sprite == "neera") {
        p.offHandWeapon = true;
        p.offMinRange = 1, p.offMaxRange = 1;
        p.offDice = 1, p.offFaces = 4, p.offBonus = 0;
        p.offShieldMul = 0.75;
        o.offWeaponType = "dagger";
      }
      if (c.contains("staff") && c["staff"].is_object()) {
        p.staff = true;
        p.staffElement = text(c["staff"], "element");
        p.staffBonusPct = number(c["staff"], "bonusPct");
        p.staffLifeStealPct = number(c["staff"], "lifeSteal");
        p.staffRegen = number(c["staff"], "regeneration");
        if (c["staff"].contains("bonuses") && c["staff"]["bonuses"].is_object())
          for (const auto& [k, v] : c["staff"]["bonuses"].items())
            if (v.is_number()) p.staffBonuses.emplace_back(k, v.get<double>());
      }
      p.arcane = yes(c, "arcane"), p.arrow = yes(c, "arrow");
      if (c.contains("resistances") && c["resistances"].is_object())
        for (const auto& [k, v] : c["resistances"].items())
          if (v.is_number()) p.resistances.emplace_back(k, v.get<double>());
      if (c.contains("faceDx") && c["faceDx"].is_number()) o.faceDx = c["faceDx"].get<double>();
      if (c.contains("faceDy") && c["faceDy"].is_number()) o.faceDy = c["faceDy"].get<double>();
      o.facing = integer(c, "facing", 1);
    }
    if (u.contains("footprintOffsets") && u["footprintOffsets"].is_array()) {
      std::vector<BattleHex> offsets;
      for (const json& f : u["footprintOffsets"]) offsets.push_back({integer(f, "dx"), integer(f, "dy")});
      o.footprintOffsets = std::move(offsets);
    }
    if (u.contains("spells") && u["spells"].is_object())
      for (int t = 0; t < 10; ++t) o.spells[t] = integer(u["spells"], ("tier" + std::to_string(t + 1)).c_str());
    o.mana = integer(u, "mana", 0);
    o.maxMana = integer(u, "maxMana", o.mana);
    if (o.maxMana <= 0) {
      o.maxMana = std::max(20, o.mag > 0 ? o.mag * 3 + o.level * 2 : 20);
      o.mana = o.maxMana;
    }
    if (u.contains("spellList") && u["spellList"].is_array())
      for (const json& k : u["spellList"])
        if (k.is_string()) o.spellList.push_back(k.get<std::string>());
    if (o.side == "player") {
      grantClassSpells(o);
    }
    o.shockCharges = integer(u, "shockCharges");
    o.frostCharges = integer(u, "frostCharges");
    o.fantomForceCharges = integer(u, "fantomForceCharges");
    // Raio Espectral: the Espectro em Brasa casts it twice a fight, the Aparição and the Boi Zumbi once (the user, 2026-10-20)
    if (progressionEnabled() && o.side == "enemy")
      o.spectralCharges = o.classId == "emberedWraith" ? 2 : o.classId == "apparition" || o.classId == "undeadOx" ? 1 : 0;
    // The White Cultist (the user, 2026-11-10: "2X Milf Acid Arrow on top of regular spells"): two Flechas Ácidas a fight of its own
    if (progressionEnabled() && o.side == "enemy" && o.classId == "cultistV2") o.acidArrowCharges = 2;
    // Rocco The Bird (the user, 2026-11-17: "you can add 2X ignite to Rocco too"): two Ignites a fight of his own
    if (progressionEnabled() && o.side == "enemy" && o.classId == "roccoTheBird") {
      o.igniteCharges = 2;
      if (std::find(o.spellList.begin(), o.spellList.end(), std::string("ignite")) == o.spellList.end()) o.spellList.push_back("ignite");
    }
    if (u.contains("fantomForceDice") && u["fantomForceDice"].is_object())
      o.fantomDice = integer(u["fantomForceDice"], "dice"), o.fantomFaces = integer(u["fantomForceDice"], "faces");
    o.xp = integer(u, "xp");
    o.guaranteedDrop = yes(u, "guaranteedDrop");
    o.weaponType = text(u, "weaponType");
    o.trainsWeapon = yes(u, "trainsWeapon");
    o.weaponSkill = number(u, "weaponSkill");
    o.healingSkill = number(u, "healingSkill");
    o.offWeaponType = text(u, "offWeaponType");
    o.offTrainsWeapon = yes(u, "offTrainsWeapon");
    o.offWeaponSkill = number(u, "offWeaponSkill");
    if (u.contains("bag") && u["bag"].is_object())
      for (int k = 0; k < 7; ++k) o.bag[k] = integer(u["bag"], kPotionIds[k]);
    if (u.contains("bag") && u["bag"].is_object()) o.lockpick = integer(u["bag"], "lockpick");
    o.diseased = yes(u, "diseased");
    o.diseaseTier = u.value("diseaseTier", std::string("lesser"));
    o.diseaseType = u.value("diseaseType", std::string("disease"));
    o.poisonMinutesLeft = u.value("poisonMinutesLeft", -1);
    o.diseaseMinutesLeft = u.value("diseaseMinutesLeft", -1);
    if (u.contains("diseaseBase") && u["diseaseBase"].is_object()) {
      const json& d = u["diseaseBase"];
      o.diseaseBase = BattleUnit::Stats{integer(d, "atk"), integer(d, "mag"), integer(d, "def"), integer(d, "dex"), integer(d, "mov")};
    }
    o.poisoned = yes(u, "poisoned");
    o.poisonTier = text(u, "poisonTier");
    if (u.contains("fullness") && u["fullness"].is_number()) o.fullness = u["fullness"].get<double>();
    o.hungerPenaltyPct = number(u, "hungerPenaltyPct");
    o.stunned = yes(u, "stunned"), o.stunTurns = integer(u, "stunTurns");
    o.asleep = yes(u, "asleep"), o.sleepTurns = integer(u, "sleepTurns");
    o.bleeding = yes(u, "bleeding"), o.crippled = yes(u, "crippled");
    if (u.contains("bleedRoundsLeft") && u["bleedRoundsLeft"].is_number()) o.bleedRoundsLeft = u["bleedRoundsLeft"].get<int>();
    o.fearTurns = integer(u, "fearTurns"), o.fearSourceId = text(u, "fearSourceId");
    o.blessedHitBonusPct = number(u, "blessedHitBonusPct"), o.blessedRoundsLeft = integer(u, "blessedRoundsLeft");
    o.summonerId = text(u, "summonerId"), o.spellCharges = integer(u, "spellCharges");
    if (u.contains("lifeDrainCharges") && u["lifeDrainCharges"].is_number()) o.lifeDrainCharges = u["lifeDrainCharges"].get<int>();
    if (u.contains("growth") && u["growth"].is_array()) {
      for (const json& row : u["growth"]) {
        std::array<int, 16> r{};
        for (size_t i = 0; i < 16 && i < row.size(); ++i) r[i] = row[i].get<int>();
        o.growth.push_back(r);
      }
      if (o.level >= 1 && static_cast<size_t>(o.level) <= o.growth.size()) {
        const std::array<int, 16>& g = o.growth[static_cast<size_t>(o.level - 1)];
        o.gearHp = o.maxHp - g[0], o.gearAtk = o.atk - g[1], o.gearMag = o.mag - g[2], o.gearDef = o.def - g[3], o.gearDex = o.dex - g[4];
        o.gearMov = o.mov - g[15];
      }
      if (o.side == "player") {
        if (const std::vector<std::array<int, 10>> table = classTierTable(o.classId); !table.empty()) {
          bool changed = false;
          for (size_t i = 0; i < o.growth.size(); ++i)
            for (size_t t = 0; t < 10; ++t)
              if (const int uses = table[std::min(i, table.size() - 1)][t]; o.growth[i][5 + t] != uses) o.growth[i][5 + t] = uses, changed = true;
          if (changed && o.level >= 1 && static_cast<size_t>(o.level) <= o.growth.size())
            for (size_t t = 0; t < 10; ++t) o.spells[t] = o.growth[static_cast<size_t>(o.level - 1)][5 + t];
        }
      }
    }
    o.atkBlows = o.mag - o.gearMag <= 0;  // a class without MAG in the battle file keeps striking with ATK once it has MAG
    if (emberClasses().contains(o.classId)) {
      applyEmberClass(o);
      o.atkBlows = emberClasses()[o.classId].value("strikesWith", std::string("atk")) == "atk";
    }
    applyProgression(o);  // EmberEngine's own growth over Ember's (gear kept; off in the Cooker's checks)
    // Ours (the user, 2026-10-18: "cultista de level 15 pode usar 1X"): a cultist of level 15 or more brings one Tempestade de
    // Gelo (its tier-4 use; Ember's cultists have none). Off in the Cooker's checks, like the progression.
    if (progressionEnabled() && o.side == "enemy" && (o.classId == "cultist" || o.classId == "cultistV2" || o.classId == "blackCultist") && o.level >= 15) o.spells[3] = 1;
    // The Sahagin's Jato d'Água: two a fight (its tier-1 uses; the user, 2026-11-26: "make it a Sahagin Spell")
    if (o.side == "enemy" && o.classId == "sahagin") o.spells[0] = std::max(o.spells[0], 2);
    if (progressionEnabled() && o.side == "enemy" &&
        (o.classId == "birolho" || o.classId == "birolho2" || o.classId == "birolho3" || o.classId == "birolhoLegs" ||
         o.classId == "birolhoLegs2"))
      o.spells[2] = std::max(1, o.spells[2]);  // one T3 use for Névoa Ácida (the slimes' come from content/ember-classes.json)
    o.footprintW = integer(u, "footprintW", 2);
    o.footprintH = integer(u, "footprintH", 4);
    if (u.contains("reach") && u["reach"].is_array())
      for (const json& r : u["reach"])
        if (r.is_array() && r.size() == 5)
          o.reference.push_back({r[0].get<int>(), r[1].get<int>(), r[2].get<int>(), r[3].get<int>(), r[4].get<int>()});
    b.units_.push_back(std::move(o));
  }
  // Action Points: every unit begins the fight with its full reserve (the stage sets the heroes' armor, then computes it again).
  for (BattleUnit& u : b.units_) u.ap = apMax(b, u);
  if (j.contains("affinityBonus") && j["affinityBonus"].is_object())
    for (const auto& [a, row] : j["affinityBonus"].items())
      for (const auto& [n, v] : row.items())
        if (v.is_number()) b.affinity_.emplace_back(a, n, v.get<double>());
  if (j.contains("forecasts"))
    for (const json& f : j["forecasts"])
      if (f.is_array() && f.size() == 11)
        b.forecastRefs_.push_back({f[0].get<int>(), f[1].get<int>(), f[2].get<int>(), f[3].get<int>(), f[4].get<int>(), f[5].get<int>(),
                                   f[6].get<double>(), f[7].get<double>(), f[8].get<int>() != 0, f[9].get<int>() != 0, f[10].get<int>() != 0});
  if (j.contains("rolls"))
    for (const json& r : j["rolls"])
      if (r.is_array() && r.size() == 11)
        b.rollRefs_.push_back({r[0].get<int>(), r[1].get<int>(), r[2].get<int>(), r[3].get<int>(), r[4].get<uint32_t>(), r[5].get<int>(),
                               r[6].get<int>() != 0, r[7].get<int>() != 0, r[8].get<double>(), r[9].get<int>(), r[10].get<int>()});
  if (j.contains("casts"))
    for (const json& c : j["casts"]) {
      if (!c.is_array() || c.size() < 7) continue;
      CastReference r;
      r.caster = c[0].get<int>();
      r.kind = c[1].get<std::string>();
      r.cell = {c[2].get<int>(), c[3].get<int>()};
      r.valid = c[4].get<int>() != 0;
      r.at = {c[5].get<int>(), c[6].get<int>()};
      if (r.valid && c.size() >= 13) {
        r.seed = c[7].get<uint32_t>();
        r.calls = c[8].get<int>();
        for (const json& a : c[9]) {
          CastReference::After o;
          o.hp = a[0].get<int>(), o.alive = a[1].get<int>() != 0;
          if (a[2].is_array()) o.shock = BattleUnit::Echo{a[2][0].get<int>(), a[2][1].get<int>(), a[2][2].get<int>(), a[2][3].get<double>()};
          o.maxHp = a[3].get<int>(), o.level = a[4].get<int>(), o.xp = a[5].get<int>();
          r.after.push_back(o);
        }
        for (int t = 0; t < 10; ++t) r.spells[t] = integer(c[10], ("tier" + std::to_string(t + 1)).c_str());
        r.shockCharges = c[11].get<int>(), r.frostCharges = c[12].get<int>();
      }
      b.castRefs_.push_back(std::move(r));
    }
  if (j.contains("skillCasts"))
    for (const json& c : j["skillCasts"]) {
      if (!c.is_array() || c.size() < 7) continue;
      CastReference r;
      r.skill = true;
      r.caster = c[0].get<int>();
      r.kind = c[1].get<std::string>();
      r.cell = {c[2].get<int>(), c[3].get<int>()};
      r.valid = c[4].get<int>() != 0;
      r.at = {c[5].get<int>(), c[6].get<int>()};
      if (r.valid && c.size() >= 13) {
        r.seed = c[7].get<uint32_t>();
        r.calls = c[8].get<int>();
        for (const json& u : c[9]) {
          std::vector<double> v;
          for (const json& x : u) v.push_back(x.get<double>());
          r.ext.push_back(std::move(v));
        }
        r.zones = c[10], r.enmity = c[11], r.unitCount = c[12].get<int>();
        if (c.size() > 13 && c[13].is_array() && c[13].size() >= 2) r.patchTier = c[13][0].get<int>(), r.patchValue = c[13][1].get<int>();
        if (c.size() > 14) r.affinity = c[14];
      }
      if (c.size() > 15 && c[15].is_object()) r.offHand = c[15];
      b.castRefs_.push_back(std::move(r));
    }
  if (j.contains("turnStarts"))
    for (const json& c : j["turnStarts"]) {
      if (!c.is_array() || c.size() < 9) continue;
      TurnStartReference r;
      r.unit = c[0].get<int>(), r.scenario = c[1].get<std::string>(), r.seed = c[2].get<uint32_t>(), r.calls = c[3].get<int>();
      for (const json& u : c[4]) {
        std::vector<double> v;
        for (const json& x : u) v.push_back(x.get<double>());
        r.ext.push_back(std::move(v));
      }
      r.zones = c[5], r.enmity = c[6];
      r.moved = c[7][0].get<int>() != 0, r.acted = c[7][1].get<int>() != 0, r.restrained = c[7][2].get<int>() != 0;
      for (const json& p : c[8]) r.flee.push_back({p[0].get<int>(), p[1].get<int>()});
      b.turnRefs_.push_back(std::move(r));
    }
  // The support casts and potions, in the hurt scene: [caster, kind, x, y, valid, at x, at y, seed, calls, after, spells,
  // shock, frost, lootRations, potion]; each unit afterwards as [hp, alive, echo, maxHp, level, xp, atk, mag, def, dex,
  // mov, diseased, poisoned, fullness, spells, bag].
  if (j.contains("supportCasts"))
    for (const json& c : j["supportCasts"]) {
      if (!c.is_array() || c.size() < 7) continue;
      CastReference r;
      r.hurt = true;
      r.caster = c[0].get<int>();
      r.kind = c[1].get<std::string>();
      r.cell = {c[2].get<int>(), c[3].get<int>()};
      r.valid = c[4].get<int>() != 0;
      r.at = {c[5].get<int>(), c[6].get<int>()};
      if (c.size() >= 15 && c[14].is_string()) r.potion = c[14].get<std::string>();
      if (r.valid && c.size() >= 14) {
        r.seed = c[7].get<uint32_t>();
        r.calls = c[8].get<int>();
        for (const json& a : c[9]) {
          CastReference::After o;
          o.hp = a[0].get<int>(), o.alive = a[1].get<int>() != 0;
          if (a[2].is_array()) o.shock = BattleUnit::Echo{a[2][0].get<int>(), a[2][1].get<int>(), a[2][2].get<int>(), a[2][3].get<double>()};
          o.maxHp = a[3].get<int>(), o.level = a[4].get<int>(), o.xp = a[5].get<int>();
          if (a.size() >= 16) {
            o.hasStatus = true;
            o.atk = a[6].get<int>(), o.mag = a[7].get<int>(), o.def = a[8].get<int>(), o.dex = a[9].get<int>(), o.mov = a[10].get<int>();
            o.diseased = a[11].get<int>() != 0, o.poisoned = a[12].get<int>() != 0;
            o.fullness = a[13].is_number() ? a[13].get<double>() : 100;
            for (int t = 0; t < 10; ++t) o.spells[t] = integer(a[14], ("tier" + std::to_string(t + 1)).c_str());
            for (int k = 0; k < 7; ++k) o.bag[k] = integer(a[15], kPotionIds[k]);
          }
          r.after.push_back(o);
        }
        for (int t = 0; t < 10; ++t) r.spells[t] = integer(c[10], ("tier" + std::to_string(t + 1)).c_str());
        r.shockCharges = c[11].get<int>(), r.frostCharges = c[12].get<int>();
        r.lootRations = c[13].get<int>();
      }
      b.castRefs_.push_back(std::move(r));
    }
  auto readAi = [&](const json& list, bool near) {
    for (const json& a : list) {
      AiReference r;
      r.unit = integer(a, "unit");
      if (a.contains("spells") && a["spells"].is_array())
        for (const json& s : a["spells"]) {
          AiReference::Cast cast;
          cast.kind = text(s, "kind");
          for (const json& i : s["ids"]) cast.ids.push_back(i.get<int>());
          for (const json& t : s["tiles"]) cast.tiles.push_back({t[0].get<int>(), t[1].get<int>()});
          r.casts.push_back(std::move(cast));
        }
      if (near && a.contains("at") && a["at"].is_array()) r.at = BattleHex{a["at"][0].get<int>(), a["at"][1].get<int>()};
      if (a.contains("gates") && a["gates"].is_array())
        for (const json& g : a["gates"]) r.gates.push_back({g[0].get<int>(), g[1].get<int>()});
      if (a.contains("path") && a["path"].is_array())
        for (const json& p : a["path"]) r.plan.path.push_back({p[0].get<int>(), p[1].get<int>()});
      r.plan.target = integer(a, "target", -1);
      r.spell = !text(a, "other").empty() || !r.casts.empty();
      b.aiRefs_.push_back(std::move(r));
    }
  };
  if (j.contains("ai") && j["ai"].is_array()) readAi(j["ai"], false);
  if (j.contains("aiNear") && j["aiNear"].is_array()) readAi(j["aiNear"], true);
  if (j.contains("aiWarp") && j["aiWarp"].is_array()) readAi(j["aiWarp"], false);
  for (const BattleUnit& unit : b.units_)
    if (unit.classId == "sapling" && unit.side == "enemy") {
      b.saplingTemplate_ = unit;
      break;
    }
  return b;
}

std::vector<BattleHex> Battle::neighbors(int x, int y) {
  static constexpr int even[6][2] = {{1, 0}, {0, -1}, {-1, -1}, {-1, 0}, {-1, 1}, {0, 1}};
  static constexpr int odd[6][2] = {{1, 0}, {1, -1}, {0, -1}, {-1, 0}, {0, 1}, {1, 1}};
  const auto& d = (y & 1) ? odd : even;
  std::vector<BattleHex> out;
  out.reserve(6);
  for (const auto& o : d) out.push_back({x + o[0], y + o[1]});
  return out;
}

int Battle::distance(BattleHex a, BattleHex b) {
  const int aq = a.x - (a.y - (a.y & 1)) / 2, bq = b.x - (b.y - (b.y & 1)) / 2;
  const int dq = aq - bq, dr = a.y - b.y;
  return (std::abs(dq) + std::abs(dr) + std::abs(dq + dr)) / 2;
}

std::vector<BattleHex> Battle::footprint(const BattleUnit& u, int x, int y) {
  return bodyAt(u.size, u.footprintOffsets, u.footprintW, u.footprintH, x, y);
}

std::vector<int> Battle::occupancy() const {
  std::vector<int> occ(cells_.size(), -1);
  for (size_t i = 0; i < units_.size(); ++i) {
    if (!units_[i].alive) continue;
    for (const BattleHex& p : footprint(units_[i], units_[i].x, units_[i].y))
      if (inBounds(p.x, p.y)) occ[static_cast<size_t>(p.y * cols_ + p.x)] = static_cast<int>(i);  // a later unit wins, as there
  }
  return occ;
}

int Battle::unitAt(int x, int y) const {
  for (size_t i = 0; i < units_.size(); ++i) {
    if (!units_[i].alive) continue;
    for (const BattleHex& p : footprint(units_[i], units_[i].x, units_[i].y))
      if (p.x == x && p.y == y) return static_cast<int>(i);
  }
  return -1;
}

// pathfinding.ts footprintCost: what stepping the unit's anchor onto (x, y) costs, or nothing when it cannot.
std::optional<int> Battle::stepCost(int x, int y, const BattleUnit& self, const std::vector<int>& occ, bool stop, int* ap) const {
  // A body with an authored shape checks only its front row for movement (its trailing rows never turn with the
  // walk, and would lock it in place near an edge); others check their whole body (the default size rectangle).
  std::vector<BattleHex> body;
  if (self.footprintOffsets) {
    for (const BattleHex& o : *self.footprintOffsets)
      if (o.y == 0) body.push_back({x + o.x, y});
  } else {
    body = bodyAt(self.size, std::nullopt, 2, 4, x, y);
  }
  int cost = 1, apHere = 0;
  for (const BattleHex& p : body) {
    if (!inBounds(p.x, p.y)) return std::nullopt;
    const BattleCell& c = cell(p.x, p.y);
    const bool flies = fliesOverWater(self, c);
    if (!c.passable && !flies && !(c.terrain == "barricade" && isTroll(self))) return std::nullopt;
    const int here = flies ? 1 : c.terrain == "barricade" && isTroll(self) ? 2 : c.moveCost;
    // MOV counts hexes, not terrain weight: movement 5 reaches five passable hexes. Terrain still changes the separate AP bill.
    // A multi-hex body pays the highest AP of its occupied cells, but spends one movement point for this step.
    if (ap) apHere = std::max(apHere, apStepCost(*this, self, p.x, p.y, here));
    const int who = occ[static_cast<size_t>(p.y * cols_ + p.x)];
    if (who < 0 || units_[static_cast<size_t>(who)].id == self.id) continue;
    const BattleUnit& other = units_[static_cast<size_t>(who)];
    if (other.side != self.side) return std::nullopt;
    // A big creature's body is never walked into or through, friend or foe.
    if (other.footprintOffsets) return std::nullopt;
    if (stop) return std::nullopt;
  }
  if (ap) *ap = apHere;
  return cost;
}

std::vector<ReachCell> Battle::reachable(size_t unit, bool pruneStops) const {
  const BattleUnit& u = units_[unit];
  // Free roam (Ember effectiveUnitForReach on an explore mission): any reachable hex, however far.
  // effectiveUnitForReach: a unit whose cell was webbed when its turn began (turnRestrained) walks one hex at most.
  const bool burialRooted = std::any_of(u.cond.burialRootSources.begin(), u.cond.burialRootSources.end(), [&](const std::string& source) {
    return std::any_of(units_.begin(), units_.end(), [&](const BattleUnit& owner) { return owner.alive && owner.id == source && owner.burialWeightActive; });
  });
  const bool movementImmune = burialRooted || (u.alive && u.burialWeightActive);
  const bool oneHexOnly = turnRestrained_;
  const int mov = movementImmune ? 0 : cols_ * rows_;
  // Action Points (world/ActionPoints.h): every hex entered costs its AP out of the unit's reserve; free roam walks for nothing
  // when the rules say so. With the rules' cappedByMov off only the AP limit a turn's walk (a webbed or rooted unit keeps its clamp).
  const ApRules& apr = apRules();
  const bool apFree = roaming_ && apr.movement.freeWhileRoaming;
  const int apBudget = apFree ? std::numeric_limits<int>::max() : std::max(0, u.ap);
  const bool clamped = roaming_ || movementImmune;
  const int movBudget = clamped ? mov : std::numeric_limits<int>::max();
  const std::vector<int> occ = occupancy();
  // The reach in Ember's insertion order (a Map there): `at` finds a hex's entry.
  std::vector<ReachCell> result;
  std::vector<int> at(cells_.size(), -1);
  auto slot = [&](int x, int y) -> int* { return inBounds(x, y) ? &at[static_cast<size_t>(y * cols_ + x)] : nullptr; };
  result.push_back({u.x, u.y, 0, -1, -1});
  if (int* s = slot(u.x, u.y)) *s = 0;
  // Dijkstra exactly as there: the queue re-sorted by cost before every pop (a stable sort: ties keep their order).
  std::vector<ReachCell> queue{result.front()};
  // Dijkstra exactly as there on the movement cost, the AP of the walk riding with it (apStepCost reads the same tiles, so with the
  // rules' terrain table at its defaults both costs agree hex by hex and the order is Ember's). A hex is kept only when both its
  // movement and its AP can be paid; where the two differ the walk is optimised for AP first (the design's rule), movement second.
  while (!queue.empty()) {
    std::stable_sort(queue.begin(), queue.end(), [](const ReachCell& a, const ReachCell& b) { return a.ap != b.ap ? a.ap < b.ap : a.cost < b.cost; });
    const ReachCell cur = queue.front();
    queue.erase(queue.begin());
    if (cur.cost >= movBudget || cur.ap >= apBudget || (oneHexOnly && (u.moveUsed > 0 || cur.cost > 0))) continue;
    for (const BattleHex& n : neighbors(cur.x, cur.y)) {
      int apStep = 0;
      const std::optional<int> step = stepCost(n.x, n.y, u, occ, false, apFree ? nullptr : &apStep);
      if (!step) continue;
      // Corte Baixo (Kael's, docs/SKILLS_VANGUARD.md): the first lowCutHexes hexes of its walk cost 1 AP more each
      if (!apFree && u.cond.martial.lowCutHexes > 0) {
        const bool first = cur.x == u.x && cur.y == u.y, second = !first && cur.parentX == u.x && cur.parentY == u.y;
        if (first || (second && u.cond.martial.lowCutHexes >= 2)) apStep += 1;
      }
      const int next = cur.cost + *step;
      if (next > movBudget) continue;
      const long long nextApWide = static_cast<long long>(cur.ap) + apStep;
      if (nextApWide > apBudget) continue;
      const int nextAp = static_cast<int>(nextApWide);
      int* s = slot(n.x, n.y);  // a legal step is always on the board
      if (*s >= 0) {
        const ReachCell& known = result[static_cast<size_t>(*s)];
        if (known.ap < nextAp || (known.ap == nextAp && known.cost <= next)) continue;
      }
      const ReachCell c{n.x, n.y, next, cur.x, cur.y, nextAp};
      if (*s >= 0) {
        result[static_cast<size_t>(*s)] = c;  // Map.set keeps the key's place
      } else {
        *s = static_cast<int>(result.size());
        result.push_back(c);
      }
      queue.push_back(c);
    }
  }
  if (!pruneStops) return result;
  // Hexes it may pass through but not stop on (a friend stands there) leave the reach.
  std::vector<ReachCell> kept;
  for (const ReachCell& c : result)
    if ((c.x == u.x && c.y == u.y) || stepCost(c.x, c.y, u, occ, true)) kept.push_back(c);
  return kept;
}

std::vector<BattleHex> Battle::path(const std::vector<ReachCell>& reach, int x, int y) {
  std::vector<BattleHex> out;
  auto find = [&](int cx, int cy) -> const ReachCell* {
    for (const ReachCell& c : reach)
      if (c.x == cx && c.y == cy) return &c;
    return nullptr;
  };
  for (const ReachCell* c = find(x, y); c && out.size() <= reach.size(); c = c->parentX >= 0 ? find(c->parentX, c->parentY) : nullptr)
    out.push_back({c->x, c->y});
  std::reverse(out.begin(), out.end());
  return out;
}

std::vector<BattleHex> Battle::findPath(size_t unit, BattleHex goal, bool requireStop) const {
  if (unit >= units_.size() || !inBounds(goal.x, goal.y)) return {};
  const BattleUnit& u = units_[unit];
  if (goal.x == u.x && goal.y == u.y) return {{u.x, u.y}};

  const bool burialRooted = std::any_of(u.cond.burialRootSources.begin(), u.cond.burialRootSources.end(), [&](const std::string& source) {
    return std::any_of(units_.begin(), units_.end(), [&](const BattleUnit& owner) { return owner.alive && owner.id == source && owner.burialWeightActive; });
  });
  const bool movementImmune = burialRooted || (u.alive && u.burialWeightActive);
  const bool oneHexOnly = turnRestrained_;
  if (movementImmune || (oneHexOnly && u.moveUsed > 0)) return {};

  const ApRules& apr = apRules();
  const bool apFree = roaming_ && apr.movement.freeWhileRoaming;
  const int apBudget = apFree ? std::numeric_limits<int>::max() : std::max(0, u.ap);
  const int movBudget = oneHexOnly ? 1 : (roaming_ ? cols_ * rows_ : std::numeric_limits<int>::max());
  const int minStepAp = apFree ? 0 : std::max(0, apr.movement.minimum);
  const std::vector<int> occ = occupancy();

  const std::vector<std::pair<int, int>> raw = findTurnPenalizedHexPath(
      cols_, rows_, u.x, u.y, goal.x, goal.y, apBudget, movBudget, minStepAp,
      [&](int nx, int ny, int stepsSoFar, bool isGoal) -> std::optional<int> {
        int apStep = 0;
        const std::optional<int> step = stepCost(nx, ny, u, occ, isGoal && requireStop, apFree ? nullptr : &apStep);
        if (!step) return std::nullopt;
        if (!apFree && stepsSoFar < u.cond.martial.lowCutHexes) apStep += 1;
        return apFree ? 0 : apStep;
      });
  std::vector<BattleHex> out;
  out.reserve(raw.size());
  for (const auto& [hx, hy] : raw) out.push_back({hx, hy});
  return out;
}

bool Battle::move(size_t unit, int x, int y) {
  BattleUnit& u = units_[unit];
  for (const ReachCell& c : reachable(unit))
    if (c.x == x && c.y == y) {
      if (!apTrySpend(u, c.ap)) return false;  // the reach was built on its AP, so this holds; still the one spend
      u.x = x, u.y = y;
      u.moveUsed += c.cost;
      u.cond.martial.lowCutHexes = 0, u.cond.martial.lowCutTurns = 0;  // Corte Baixo: its first walk paid it
      return true;
    }
  return false;
}

bool Battle::legalVoluntaryPath(size_t unit, const std::vector<BattleHex>& route) const {
  if (unit >= units_.size() || route.size() < 2) return false;
  const BattleUnit& u = units_[unit];
  if (!u.alive || u.burialWeightActive || route.front().x != u.x || route.front().y != u.y) return false;
  const bool rooted = std::any_of(u.cond.burialRootSources.begin(), u.cond.burialRootSources.end(), [&](const std::string& source) {
    return std::any_of(units_.begin(), units_.end(), [&](const BattleUnit& owner) { return owner.alive && owner.id == source && owner.burialWeightActive; });
  });
  if (rooted) return false;
  const ApRules& apr = apRules();
  const bool apFree = roaming_ && apr.movement.freeWhileRoaming;
  const int apBudget = apFree ? std::numeric_limits<int>::max() : std::max(0, u.ap);
  if (turnRestrained_ && (u.moveUsed > 0 || route.size() > 2)) return false;
  const std::vector<int> occ = occupancy();
  long long ap = 0;
  for (size_t i = 1; i < route.size(); ++i) {
    const std::vector<BattleHex> adjacent = neighbors(route[i - 1].x, route[i - 1].y);
    if (std::find(adjacent.begin(), adjacent.end(), route[i]) == adjacent.end()) return false;
    int apStep = 0;
    const std::optional<int> step = stepCost(route[i].x, route[i].y, u, occ, i + 1 == route.size(), apFree ? nullptr : &apStep);
    if (!step) return false;
    if (!apFree && static_cast<int>(i) <= u.cond.martial.lowCutHexes) apStep += 1;  // Corte Baixo, as reachable prices it
    ap += apStep;
    if (ap > apBudget) return false;  // AP is the only movement budget
  }
  return true;
}

namespace {
std::string affinityPair(const std::string& a, const std::string& b) { return a < b ? a + "|" + b : b + "|" + a; }
bool affinityHero(const std::string& n) {
  return n == "Kael" || n == "Neera" || n == "Voss" || n == "Salazar" || n == "Aldric" || n == "Malrec";
}
}  // namespace

void Battle::adjustAffinity(const std::string& a, const std::string& b, double delta) {
  if (a == b || delta == 0 || !affinityHero(a) || !affinityHero(b)) return;
  double& score = affinityScores_[affinityPair(a, b)];
  score = std::max(-100.0, std::min(100.0, std::floor((score + delta) * 10 + 0.5) / 10));
  scoresKnown_ = true;
  std::string d = std::format("{}", delta);
  const bool en = combatLogEnglish();
  if (const size_t dot = d.find('.'); dot != std::string::npos && !en) d[dot] = ',';
  pushLog(std::format("{} {} + {}: {}{}", en ? "Affinity" : "Afinidade", a, b, delta > 0 ? "+" : "", d));
}

double Battle::affinityBonus(const std::string& a, const std::string& b) const {
  if (scoresKnown_) {
    const auto it = affinityScores_.find(affinityPair(a, b));
    const double score = it == affinityScores_.end() ? 0 : it->second;
    if (score < 0) return score <= -90 ? -0.08 : score <= -50 ? -0.05 : score <= -25 ? -0.02 : 0;
    return score >= 90 ? 0.08 : score >= 50 ? 0.05 : score >= 25 ? 0.02 : 0;
  }
  for (const auto& [x, y, v] : affinity_)
    if (x == a && y == b) return v;
  return 0;
}

bool Battle::isWebCell(int x, int y) const {
  for (const WebZone& z : webZones_)
    if (std::any_of(z.cells.begin(), z.cells.end(), [&](const BattleHex& c) { return c.x == x && c.y == y; })) return true;
  return false;
}

double Battle::webCellSleepChance(int x, int y) const {
  for (const WebZone& z : webZones_)
    if (std::any_of(z.cells.begin(), z.cells.end(), [&](const BattleHex& c) { return c.x == x && c.y == y; })) return z.sleepChance;
  return 0.25;  // WEB_OF_DREAMS.sleepChance
}

double Battle::zoneDamageMul(const BattleUnit& defender) const {
  double mul = 1;
  if (shielded(defender)) return mul;  // a Globo: the auras do nothing inside
  for (const AuraZone& z : auraZones_) {
    if (!std::any_of(z.cells.begin(), z.cells.end(), [&](const BattleHex& c) { return c.x == defender.x && c.y == defender.y; })) continue;
    if (z.kind == "protection" && z.side == defender.side) mul *= 1 - z.pct;
    if (z.kind == "intimidation" && z.side != defender.side) mul *= 1 + z.pct;
  }
  return mul;
}

void Battle::newTurn() {
  for (BattleUnit& u : units_) u.moveUsed = 0, u.acted = false;
}

}  // namespace ember
