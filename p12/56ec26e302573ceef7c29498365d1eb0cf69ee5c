#pragma once

// A hero's forms: Garam's (the user, 2026-11-28: "prefiro que o jogador possa escolher a forma e cada forma teria um gameplay
// distinto, com a forma do lobo vermelho sim só aparecendo nas bloodmoons para ser algo especial"; "durante bloodmoon e lua cheia ele
// não se controla e fica em forma de lobo obrigatório"; "o botão de escolha de formas deve ser no party menu por enquanto ... no
// worldmap"). The data: content/data/hero-forms.json. The player's choice: save.heroForms[hero] (the Party screen, OverworldStage.h).
// A fight opens in the form of tonight's moon (forced) or the chosen one, for the whole fight: no change in the middle. One code path.

#include <string>
#include <string_view>
#include <vector>

namespace ember {

struct BattleUnit;

struct HeroForm {
  std::string id, name, nameEn, art;  // art: the catalog key drawn in this form ("" = the hero's own)
  int hpPct = 0, atkPct = 0, defPct = 0, mov = 0;  // over the class's stats at every level; mov: hexes more
  int bodySize = 0;  // occupied hexes; 0 keeps the class's body size
  int guardPct = 100;  // his guards' share (Firmar o Pé, Cerrar Fileiras, Assumir o Peso) x this %
  // "items": false = no items in this form (the user, 2026-12-04: "Garam's Full Wolf and Red Wolf forms. cant use itens, so their hot
  // bar will be diferent, no itens automaticaly in there, just skills")
  bool items = true;
  std::string about, aboutEn;  // the Party screen's line
};

struct HeroForms {
  std::string hero;
  std::vector<HeroForm> forms;
  std::vector<std::string> choices;                         // the forms the player picks between
  std::vector<std::pair<std::string, std::string>> forced;  // moon (kMoonPhases name) -> the form it forces
};

// Every hero with forms (content/data/hero-forms.json, read once).
const std::vector<HeroForms>& heroFormTable();
const HeroForms* heroForms(std::string_view hero);
const HeroForm* heroForm(std::string_view hero, std::string_view form);
// The form tonight's moon forces on the hero ("" = none: the player's choice).
std::string forcedHeroForm(std::string_view hero, std::string_view moon);
// The form the hero fights in under `moon`: the forced one, else `chosen` when it is one of the choices, else the first choice;
// "" for a hero without forms.
std::string heroFormTonight(std::string_view hero, std::string_view chosen, std::string_view moon);
// In a fight: the form's stats over the class's at every level (its growth rows, so a level-up and the gear keep them), and the
// form on the unit. A hero without forms, or an unknown form: nothing changes.
void applyHeroForm(BattleUnit& u, std::string_view form);
// The unit's form's guard share (100 = the class's own).
int heroFormGuardPct(const BattleUnit& u);
// Whether the unit's form may use items (potions): false in Garam's wolf forms; true for every unit without a form.
bool heroFormUsesItems(const BattleUnit& u);
// Transformar in a fight: the form it goes to from the one it is in (the next of the choices), "" when it may not change (a form the
// moon forced, or a hero with fewer than two choices).
std::string nextHeroForm(const BattleUnit& u);
bool heroFormCanShift(const BattleUnit& u);

}  // namespace ember
