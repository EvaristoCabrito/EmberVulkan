#pragma once

// The player's choices (Ember src/game/gamePreferences.ts + audio.ts), kept in %LOCALAPPDATA%\Ember\game-preferences.json,
// and the interface's language: tr() is Ember's uiText (its English dictionary, content/data/ui-text.json from
// tools/scripts/data/export_help.ts, or the English a screen gives inline); translated() is its translatedText for
// dialogue lines. The Opções window (EmberMenus.h) changes them.

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

#include <nlohmann/json.hpp>

namespace ember {

// --- the player's choices (gamePreferences.ts + audio.ts) -------------------------------------------------------------

struct GamePrefs {
  bool muted = false;
  bool cutsceneEnabled = true;  // audio.ts cutsceneEnabled (the films' own sound toggle too)
  float music = 1.0f, sfx = 1.0f, cutscene = 1.0f;
  std::string uiLanguage = "pt", dialogueLanguage = "pt", subtitleLanguage = "pt";
  bool subtitles = true;
  float dialogueScale = 1.0f;  // 1 / 1.15 / 1.3
  // Opções > Gráficos > Personagens (ours, the user 2026-10-18): "alta" = the cast's sprites at full resolution, "leve" =
  // at half (content/sprite-quality.json lists who has both); taken when a fight loads. "media" (the user, 2026-10-21: "com a
  // opção de medium e high nas configurações de video, o padrão será medium", the default): the poses that have a medium
  // copy (a sprite set "<set>-media", e.g. voss-veo-media: every clip at ~610 px of figure) draw it, the others as in Alta;
  // Leve halves that copy where there is one (Voss ~305 px), the full clip elsewhere.
  // Saved as "characterArt"; a file with only the old "characters" keeps an explicit "leve", its "alta" (the old default)
  // becomes the new default.
  // "extra" = Extra baixa (the user, 2026-11-06: "resolução extra baixa com a metade da resolução da baixa e frames de 36
  // normais"): Leve's copies (the 36-frame cuts where a pose has one), every clip held at half its resolution.
  std::string characters = "media";
  // Opções > Gráficos > Invocações (the user, 2026-11-12: "Summon Resolution should have its own toggle in the graphics options"):
  // the summons' art (content/data/summons.json classes and EmberEngine's own of role Invocação) by its own Alta / Média / Leve,
  // as Personagens is for everyone else; "extra" = Extra baixa here too (the user, 2026-11-18, "o extra Leve que eu já pedi diversas
  // vezes"), likewise for Inimigos and Texturas 3D (256). Saved as "summonArt"; a file without it
  // takes Personagens' choice (Leve for Extra baixa).
  std::string summons = "media";
  // Opções > Gráficos > Inimigos (the user, 2026-11-12: "we should also split the Enemy Units graphical quailty"): the enemy side's
  // art by its own Alta / Média / Leve; Personagens keeps the party and the neutrals. Saved as "enemyArt"; a file without it takes
  // Personagens' choice (Leve for Extra baixa).
  std::string enemies = "media";
  // Opções > Gráficos > Luz do grupo (the user, 2026-10-28: "o efeito pode existir guardado para depois"): on the world map at
  // night, a soft circle of light around the party and the rest of the map darker. OFF by default.
  bool partyLight = false;
  // Opções > Gráficos > Texturas 3D (the user, 2026-10-29: Alta 2K, Média 1K, Leve 512, all from the one cooked file, capped at 2K):
  // the largest size any 3D object's texture loads at; a smaller texture keeps its own size. Default Alta (what every map showed
  // before). Read when a map opens; MeshScene streams within it, the characters' sprites served first. Saved as "meshTextures"; a
  // file with only the old "textures3d" keeps its look ("media" was the cooked size = Alta, "leve" one size under = Média).
  std::string textures3d = "alta";
  // Opções > Gráficos > Câmera: the camera's type (the user, 2026-11-26: "não deveria ter opção de desligar a camera e ponto final
  // apenas se houvesse de trocar o estilo", "vai me dar um menu para escolher todos os tipos de camera incluir a primeira e criar
  // uma nova"). None is "off": every type frames the blows, shots and spells and follows an enemy that walks; they differ in what
  // the camera does while a unit walks (MapStage::applyActionShot):
  //   "original"     the first one: on the player's own walk the camera stays in the player's hand;
  //   "segue"        it follows the player's walking unit too, the unit held in the middle;
  //   "profundidade" it follows across the screen and lets the depth play (the unit goes away / comes nearer);
  //   "travelling"   the new one, the default ("tudo entra ligado"): it swings behind the walker's shoulder and looks down its way,
  //                  low, as the shots at range do, and gives the player's view back when the walk ends.
  bool combatCinematicCamera = true;  // Opções > Gráficos: automatic combat framing, independent of walk style.
  std::string cameraType = "travelling";
  static constexpr const char* kCameraTypes[4] = {"original", "segue", "profundidade", "travelling"};
  static int cameraTypeIndex(const std::string& v) {
    for (int i = 0; i < 4; ++i)
      if (v == kCameraTypes[i]) return i;
    return 3;
  }
  // Opções > Gráficos > Giro da câmera em paradas (the user, 2026-11-26: "eu simplesmente não sei se eu gosto ou não dos 30 graus
  // até alguém me dar a gloriosa oportunidade de testar"): ON, the turn buttons go 30 degrees a press and a turn by hand comes to
  // rest on the nearest 30; OFF, 15 degrees a press and free by hand. ON by default (the user, 2026-11-26: "tudo entra ligado").
  bool cameraTurnStops = true;
  // Opções > Gráficos > Normal maps (the user, 2026-11-30: "add the choice to turn normal maps on and off in the choices menu"):
  // ON, a sprite whose art came with a normal map (its "<clip>~n" twin, e.g. the Chain-Bound Penitent) is lit pixel by pixel with
  // it; OFF, every card lit as before, by its one tilted normal. Taken every frame (MapStage::addCard). ON by default.
  bool normalMaps = true;

  // Personagens / Invocações / Inimigos, in the menu's order (EmberMenus): "cine-media" / "cine-leve" = Cinemática Média / Leve
  // (the user, 2026-11-21): every frame at ~610 px of figure, Leve that held at half (MapStage ArtTier).
  static constexpr const char* kArtChoices[6] = {"alta", "cine-media", "media", "leve", "cine-leve", "extra"};
  static bool artChoice(const std::string& v) {
    for (const char* c : kArtChoices)
      if (v == c) return true;
    return false;
  }
  static int artIndex(const std::string& v) {
    for (int i = 0; i < 6; ++i)
      if (v == kArtChoices[i]) return i;
    return 2;  // Média, the default
  }

  static std::filesystem::path path() {
    const char* base = std::getenv("LOCALAPPDATA");
    return std::filesystem::path(base ? base : ".") / "Ember" / "game-preferences.json";
  }
  static GamePrefs load() {
    GamePrefs p;
    std::ifstream in(path(), std::ios::binary);
    if (!in) return p;
    const nlohmann::json j = nlohmann::json::parse(in, nullptr, false);
    if (!j.is_object()) return p;
    auto lang = [&](const char* k, std::string& out) {
      const std::string v = j.value(k, out);
      if (v == "pt" || v == "en") out = v;
    };
    auto unit = [&](const char* k, float& out) { out = std::clamp(j.value(k, out), 0.0f, 1.0f); };
    p.muted = j.value("muted", p.muted);
    p.cutsceneEnabled = j.value("cutsceneEnabled", p.cutsceneEnabled);
    unit("music", p.music), unit("sfx", p.sfx), unit("cutscene", p.cutscene);
    lang("uiLanguage", p.uiLanguage), lang("dialogueLanguage", p.dialogueLanguage), lang("subtitleLanguage", p.subtitleLanguage);
    p.subtitles = j.value("subtitles", p.subtitles);
    const float scale = j.value("dialogueScale", p.dialogueScale);
    if (scale == 1.0f || std::abs(scale - 1.15f) < 1e-3f || std::abs(scale - 1.3f) < 1e-3f) p.dialogueScale = scale;
    const std::string art = j.value("characterArt", std::string());
    if (artChoice(art)) p.characters = art;
    else if (j.value("characters", std::string()) == "leve") p.characters = "leve";
    const std::string summonArt = j.value("summonArt", std::string());
    if (artChoice(summonArt)) p.summons = summonArt;
    else p.summons = p.characters == "extra" ? "leve" : p.characters;
    const std::string enemyArt = j.value("enemyArt", std::string());
    if (artChoice(enemyArt)) p.enemies = enemyArt;
    else p.enemies = p.characters == "extra" ? "leve" : p.characters;
    p.partyLight = j.value("partyLight", p.partyLight);
    p.cameraType = kCameraTypes[cameraTypeIndex(j.value("cameraType", p.cameraType))];
    p.combatCinematicCamera = j.value("combatCinematicCamera", p.combatCinematicCamera);
    p.cameraTurnStops = j.value("cameraTurnStops", p.cameraTurnStops);
    p.normalMaps = j.value("normalMaps", p.normalMaps);
    const std::string tex = j.value("meshTextures", std::string());
    if (tex == "alta" || tex == "media" || tex == "leve" || tex == "extra") p.textures3d = tex;
    else if (j.value("textures3d", std::string()) == "leve") p.textures3d = "media";
    return p;
  }
  bool save() const {
    const nlohmann::json j = {{"muted", muted},           {"cutsceneEnabled", cutsceneEnabled}, {"music", music},
                              {"sfx", sfx},               {"cutscene", cutscene},               {"uiLanguage", uiLanguage},
                              {"dialogueLanguage", dialogueLanguage}, {"subtitleLanguage", subtitleLanguage},
                              {"subtitles", subtitles},   {"dialogueScale", dialogueScale},     {"characterArt", characters},
                              {"summonArt", summons},     {"enemyArt", enemies},                {"partyLight", partyLight}, {"meshTextures", textures3d},
                              {"combatCinematicCamera", combatCinematicCamera}, {"cameraType", cameraType}, {"cameraTurnStops", cameraTurnStops}, {"normalMaps", normalMaps}};
    std::error_code ec;
    std::filesystem::create_directories(path().parent_path(), ec);
    const std::filesystem::path tmp = path().string() + ".tmp";
    {
      std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
      if (!out) return false;
      out << j.dump(1);
      if (!out) return false;
    }
    std::filesystem::remove(path(), ec);
    std::filesystem::rename(tmp, path(), ec);
    return !ec;
  }
};
// The one copy every screen reads (loaded on first use, written on every change).
inline GamePrefs& gamePrefs() {
  static GamePrefs prefs = GamePrefs::load();
  return prefs;
}

// --- the interface's language (gamePreferences.ts uiText / translatedText) ----------------------------------------------

inline bool uiEnglish() { return gamePrefs().uiLanguage == "en"; }
// Ember's dictionary (content/data/ui-text.json, export_help.ts): Portuguese -> English.
inline const nlohmann::json& uiDictionary() {
  static const nlohmann::json dict = [] {
    std::ifstream in("content/data/ui-text.json", std::ios::binary);
    const nlohmann::json j = in ? nlohmann::json::parse(in, nullptr, false) : nlohmann::json();
    return j.is_object() && j.contains("english") && j["english"].is_object() ? j["english"] : nlohmann::json::object();
  }();
  return dict;
}
// uiText(pt): the dictionary's English when the interface is in English, else the Portuguese.
inline std::string tr(const std::string& pt) {
  if (!uiEnglish()) return pt;
  const nlohmann::json& d = uiDictionary();
  const auto it = d.find(pt);
  return it != d.end() && it->is_string() ? it->get<std::string>() : pt;
}
// uiText(pt, { en }): the given English when the interface is in English.
inline std::string tr(const std::string& pt, const std::string& en) { return uiEnglish() && !en.empty() ? en : pt; }
// translatedText(original, translations, language): a dialogue line's own translation, else the original.
inline std::string translated(const std::string& original, const nlohmann::json& translations, const std::string& language) {
  if (language == "pt" || !translations.is_object()) return original;
  const std::string t = translations.value(language, std::string());
  return t.find_first_not_of(" \t\n") == std::string::npos ? original : t;
}

}  // namespace ember
