// GaramFormsCheck: Garam's forms (world/HeroForms.h, content/data/hero-forms.json; docs/SKILLS_MOONWARDEN.md "Forms") through the game's
// own rules, no window. A real battle (aldeia015) is loaded, its Kael is seated as Garam the way the battle screen seats a hero
// (setPromotion moonwarden, his level, his class's skills), then: the moon's forced forms, each form's stats over the class's, a
// level-up in a form, Transformar cast and played (its AP, no tier use, the HP share, there and back), the moon's form locked, and his
// guards' share in the wolf forms. Run from the project root: build\release\bin\GaramFormsCheck.exe

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <format>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "world/ActionPoints.h"
#include "world/Battle.h"
#include "world/BattleExport.h"
#include "world/HeroForms.h"
#include "world/Spells.h"

using namespace ember;

namespace {

int gFailed = 0, gPassed = 0;
void check(bool ok, const std::string& what) {
  ok ? ++gPassed : ++gFailed;
  std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what.c_str());
}

const char* kBattle = "content/data/battles/aldeia015.battle.json";

struct Scene {
  Battle b;
  size_t g = 0;  // Garam
};

// The battle with only Garam (Kael's seat, renamed) at `level` on the board.
std::optional<Scene> scene(int level) {
  std::optional<Battle> loaded = Battle::load(kBattle);
  if (!loaded) return std::nullopt;
  Scene s{*loaded};
  Battle& b = s.b;
  b.endRoaming();
  int at = -1;
  for (size_t i = 0; i < b.units().size(); ++i)
    if (b.units()[i].name == "Kael" && b.units()[i].side == "player") at = static_cast<int>(i);
  if (at < 0) return std::nullopt;
  s.g = static_cast<size_t>(at);
  for (size_t i = 0; i < b.units().size(); ++i)
    if (i != s.g) b.units()[i].alive = false, b.units()[i].x = b.units()[i].y = -10;
  BattleUnit& g = b.units()[s.g];
  g.name = "Garam";
  setPromotion(g, "moonwarden");
  raiseToLevel(g, level, 0);
  grantClassSpells(g);
  for (int& t : g.spells) t = std::max(t, 5);
  g.ap = apMax(b, g);
  return s;
}

bool has(const std::vector<std::string>& v, const std::string& k) { return std::find(v.begin(), v.end(), k) != v.end(); }
int pct(int v, int p) { return std::max(1, static_cast<int>(std::lround(v * (100.0 + p) / 100.0))); }

// Casts `kind` on his own hex and plays it; the steps (empty when refused, `why` says why).
std::vector<BattleStep> cast(Scene& s, const std::string& kind, std::string* why = nullptr) {
  const BattleUnit& g = s.b.units()[s.g];
  std::optional<std::vector<BattleStep>> steps = castSpell(s.b, s.g, kind, {{g.x, g.y}}, why, true);
  if (!steps) return {};
  apCommitSteps(s.b, s.g, *steps);
  Mulberry32 rng(1);
  std::vector<BattleEffect> fx;
  playSteps(s.b, *steps, rng, fx);
  return *steps;
}

}  // namespace

int main() {
  std::printf("garam forms check: %s\n", kBattle);

  std::printf("the moon\n");
  check(heroFormTonight("Garam", "werewolf", "full") == "fullWolf", "full moon: the Lobo Completo, whatever he chose");
  check(heroFormTonight("Garam", "human", "blood") == "redWolf", "blood moon: the Lobo Vermelho, whatever he chose");
  check(heroFormTonight("Garam", "werewolf", "waxingCrescent") == "werewolf", "another moon: his choice (werewolf)");
  check(heroFormTonight("Garam", "", "new") == "human", "no choice yet: the first, human");
  check(heroFormTonight("Garam", "redWolf", "new") == "human", "a wolf of the moon is never his to choose: human");
  check(heroFormTonight("Kael", "werewolf", "full").empty(), "a hero without forms: none");

  std::printf("the stats of each form (over the class's, level 10)\n");
  std::optional<Scene> s = scene(10);
  check(s.has_value(), "the battle loads with Garam seated");
  if (!s) return 1;
  BattleUnit& g = s->b.units()[s->g];
  check(g.classId == "moonwarden" && has(g.spellList, "shiftForm") && has(g.spellList, "digIn"), "a Guardião da Lua with Transformar and Firmar o Pé");
  applyHeroForm(g, "human");
  const int hp = g.maxHp, atk = g.atk, def = g.def, mov = g.mov;
  check(g.form == "human", std::format("human: VIT {} ATK {} DEF {} MOV {}", hp, atk, def, mov));
  const auto row = g.growth[static_cast<size_t>(g.level - 1)];
  for (const auto& [form, h, a, d, m] : std::vector<std::tuple<std::string, int, int, int, int>>{
           {"werewolf", 20, 25, -25, 1}, {"fullWolf", 25, 35, -35, 2}, {"redWolf", 35, 50, -45, 2}, {"human", 0, 0, 0, 0}}) {
    applyHeroForm(g, form);
    const bool ok = g.maxHp == pct(row[0], h) + g.pointHp + g.gearHp && g.atk == pct(row[1], a) + g.pointAtk + g.gearAtk &&
                    g.def == pct(row[3], d) + g.pointDef + g.gearDef && g.mov == mov + m;
    check(ok && g.form == form, std::format("{}: VIT {} ATK {} DEF {} MOV {}", form, g.maxHp, g.atk, g.def, g.mov));
  }
  check(g.maxHp == hp && g.atk == atk && g.def == def && g.mov == mov, "back to human: the class's stats exactly");
  applyHeroForm(g, "werewolf");
  raiseToLevel(g, 11, 0);
  const auto next = g.growth[static_cast<size_t>(g.level - 1)], base = g.formBase[static_cast<size_t>(g.level - 1)];
  check(g.level == 11 && next[1] == pct(base[1], 25) && g.atk == next[1] + g.pointAtk + g.gearAtk, "a level-up as a werewolf keeps the werewolf's ATK");

  std::printf("Transformar in the fight\n");
  s = scene(10);
  BattleUnit& h = s->b.units()[s->g];
  applyHeroForm(h, "human");
  h.hp = h.maxHp / 2;
  const int uses = h.spells[0], ap0 = h.ap, cost = apCost(s->b, h, ApAction::cast("shiftForm"));
  check(cost == 4, std::format("Transformar costs {} AP (4)", cost));
  check(spellUsesLeft(s->b, s->g, "shiftForm") == 1, "it can be used in a form he chose");
  std::string why;
  std::vector<BattleStep> steps = cast(*s, "shiftForm", &why);
  check(!steps.empty() && steps.front().kind == "shiftForm", "cast on himself: one step" + (why.empty() ? "" : " (" + why + ")"));
  check(h.form == "werewolf", "human -> werewolf");
  check(h.ap == ap0 - 4 && h.spells[0] == uses, std::format("it took 4 AP ({} -> {}) and no tier use ({} -> {})", ap0, h.ap, uses, h.spells[0]));
  check(std::abs(static_cast<double>(h.hp) / h.maxHp - 0.5) < 0.03, std::format("the HP keeps its share: {} of {}", h.hp, h.maxHp));
  h.ap = apMax(s->b, h);
  steps = cast(*s, "shiftForm", &why);
  check(!steps.empty() && h.form == "human" && h.atk == atk && h.def == def, "werewolf -> human again, the class's stats back");

  std::printf("the moon's form is never left\n");
  applyHeroForm(h, "fullWolf");
  h.ap = apMax(s->b, h);
  check(spellUsesLeft(s->b, s->g, "shiftForm") == 0, "Lobo Completo: Transformar has no use");
  why.clear();
  steps = cast(*s, "shiftForm", &why);
  check(steps.empty() && h.form == "fullWolf", "cast as the Lobo Completo: refused (" + why + ")");
  applyHeroForm(h, "redWolf");
  check(spellUsesLeft(s->b, s->g, "shiftForm") == 0, "Lobo Vermelho: Transformar has no use");

  std::printf("his guards in the wolf forms\n");
  int human = 0;
  for (const auto& [form, share] : std::vector<std::pair<std::string, int>>{{"human", 100}, {"werewolf", 75}, {"fullWolf", 50}, {"redWolf", 40}}) {
    std::optional<Scene> d = scene(10);
    BattleUnit& u = d->b.units()[d->g];
    applyHeroForm(u, form);
    steps = cast(*d, "digIn");
    const int bonus = steps.empty() ? -1 : steps.front().bonus;
    if (form == "human") human = bonus;
    check(bonus == human * share / 100, std::format("Firmar o Pé as {}: -{}% ({}% of the human's {})", form, bonus, share, human));
  }

  std::printf("garam forms check: %d passed, %d failed\n", gPassed, gFailed);
  return gFailed ? 1 : 0;
}
