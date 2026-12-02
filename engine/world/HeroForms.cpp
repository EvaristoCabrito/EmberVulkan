#include "world/HeroForms.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>

#include <nlohmann/json.hpp>

#include "core/Log.h"
#include "world/Battle.h"
#include "world/Spells.h"

namespace ember {

namespace {
std::vector<HeroForms> loadForms() {
  std::vector<HeroForms> out;
  std::ifstream in("content/data/hero-forms.json", std::ios::binary);
  const nlohmann::json j = in ? nlohmann::json::parse(in, nullptr, false) : nlohmann::json();
  if (!j.is_object() || !j.contains("heroes") || !j["heroes"].is_object()) {
    logWarn("hero forms: content/data/hero-forms.json not read");
    return out;
  }
  for (const auto& [hero, h] : j["heroes"].items()) {
    if (!h.is_object()) continue;
    HeroForms f;
    f.hero = hero;
    if (h.contains("forms") && h["forms"].is_object())
      for (const auto& [id, v] : h["forms"].items()) {
        if (!v.is_object()) continue;
        HeroForm m;
        m.id = id, m.name = v.value("name", id), m.nameEn = v.value("nameEn", m.name), m.art = v.value("art", std::string());
        m.hpPct = v.value("hpPct", 0), m.atkPct = v.value("atkPct", 0), m.defPct = v.value("defPct", 0), m.mov = v.value("mov", 0);
        m.bodySize = v.value("bodySize", 0);
        m.guardPct = v.value("guardPct", 100);
        m.about = v.value("about", std::string()), m.aboutEn = v.value("aboutEn", m.about);
        f.forms.push_back(std::move(m));
      }
    if (h.contains("choices") && h["choices"].is_array())
      for (const nlohmann::json& c : h["choices"])
        if (c.is_string()) f.choices.push_back(c.get<std::string>());
    if (h.contains("forced") && h["forced"].is_object())
      for (const auto& [moon, form] : h["forced"].items())
        if (form.is_string()) f.forced.emplace_back(moon, form.get<std::string>());
    out.push_back(std::move(f));
  }
  return out;
}
}  // namespace

const std::vector<HeroForms>& heroFormTable() {
  static const std::vector<HeroForms> table = loadForms();
  return table;
}

const HeroForms* heroForms(std::string_view hero) {
  for (const HeroForms& f : heroFormTable())
    if (f.hero == hero) return &f;
  return nullptr;
}

const HeroForm* heroForm(std::string_view hero, std::string_view form) {
  const HeroForms* f = heroForms(hero);
  if (!f) return nullptr;
  for (const HeroForm& m : f->forms)
    if (m.id == form) return &m;
  return nullptr;
}

std::string forcedHeroForm(std::string_view hero, std::string_view moon) {
  const HeroForms* f = heroForms(hero);
  if (!f) return {};
  for (const auto& [m, form] : f->forced)
    if (m == moon) return form;
  return {};
}

std::string heroFormTonight(std::string_view hero, std::string_view chosen, std::string_view moon) {
  const HeroForms* f = heroForms(hero);
  if (!f) return {};
  if (std::string forced = forcedHeroForm(hero, moon); !forced.empty()) return forced;
  if (std::find(f->choices.begin(), f->choices.end(), chosen) != f->choices.end()) return std::string(chosen);
  return f->choices.empty() ? std::string() : f->choices.front();
}

void applyHeroForm(BattleUnit& u, std::string_view form) {
  const HeroForm* m = heroForm(u.name, form);
  if (!m) return;
  // Every change starts from the class's own rows (the first call keeps them), so going back to a form gives its stats again.
  if (u.formBase.empty()) {
    u.formBase = u.growth;
    u.formBaseSize = u.size;
  } else {
    u.growth = u.formBase;
    u.size = u.formBaseSize;
  }
  u.form = m->id;
  if (m->bodySize > 0) u.size = m->bodySize;
  const auto scale = [](int v, int pct) { return std::max(1, static_cast<int>(std::lround(v * (100.0 + pct) / 100.0))); };
  for (std::array<int, 16>& row : u.growth) {
    row[0] = scale(row[0], m->hpPct);
    row[1] = scale(row[1], m->atkPct);
    row[3] = scale(row[3], m->defPct);
    row[15] += m->mov;
  }
  // the HP in the same share of the new maximum (full stays full, half stays half)
  const double share = u.maxHp > 0 ? std::clamp(static_cast<double>(u.hp) / u.maxHp, 0.0, 1.0) : 1.0;
  const bool up = u.hp > 0;
  reapplyGear(u);
  u.hp = up ? std::clamp(static_cast<int>(std::lround(share * u.maxHp)), 1, u.maxHp) : 0;
  logInfo("{}: form {} (VIT {} ATK {} DEF {} MOV {})", u.name, m->id, u.maxHp, u.atk, u.def, u.mov);
}

int heroFormGuardPct(const BattleUnit& u) {
  if (u.form.empty()) return 100;
  const HeroForm* m = heroForm(u.name, u.form);
  return m ? m->guardPct : 100;
}

std::string nextHeroForm(const BattleUnit& u) {
  const HeroForms* f = heroForms(u.name);
  if (!f || f->choices.size() < 2) return {};
  const auto it = std::find(f->choices.begin(), f->choices.end(), u.form);
  if (it == f->choices.end()) return {};  // the moon's form: never left in the fight
  return std::next(it) == f->choices.end() ? f->choices.front() : *std::next(it);
}

bool heroFormCanShift(const BattleUnit& u) { return !nextHeroForm(u).empty(); }

}  // namespace ember
