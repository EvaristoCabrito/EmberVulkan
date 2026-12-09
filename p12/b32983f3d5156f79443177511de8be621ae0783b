#pragma once
// Céu do Submundo, look 001 (the user, 2026-12-09; shaders/undersky001.hlsl, values content/undersky/undersky-001.json).
// The Underworld's own sky for its battle maps: the equal of the surface's sky (sun, moon, stars, clouds, weather, the clock)
// built beside it, with nothing of it: "A luz deste mundo vem de cogumelos, plantas, insetos e criaturas. Não existe astro
// inventado." The clock is the atlas's own cycle (content/worldmap/underworld-light-fog.json "underCycle", 14.4 h over the
// campaign's whole time): the same phase on both screens. Only the maps listed in the file's "maps" take it (the user, same
// day: "subterrâneo é só tochas e afins", "só quando chegam os cogumelos que tem luz atmosférica").
//
// This header reads the file and, every frame, folds the phase, the weather, the quality and the map's own kinds into
//   - the look's record for the shader (Renderer::UnderSky::p, the indices below),
//   - the scene's light: the key (the Gigantes de copa's awakening wave, the Pendentes, the fire city), the fill, the mist.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <numbers>
#include <string>
#include <string_view>
#include <vector>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "core/Log.h"
#include "render/Renderer.h"
#include "render/WorldMapFx.h"

namespace ember {

class UnderSkySystem {
 public:
  using Curve = std::vector<WorldMapConfig::CurveKey>;
  struct Kind {
    std::string group;  // mushroom, plant, insect, creature
    glm::vec3 color{1.0f}, colorB{1.0f};
    Curve curve;
    float amount = 0.0f;
    std::map<std::string, float> extra;  // the kind's own numbers (openCycles, count, beatsPerMinute, ...)
    float number(const char* key, float fallback) const {
      const auto it = extra.find(key);
      return it == extra.end() ? fallback : it->second;
    }
  };
  static constexpr int kWeathers = 7;
  static constexpr std::array<const char*, kWeathers> kWeatherNames{"gotejamento", "tempestadeEsporos", "mareNevoa", "chuvaBrasas",
                                                                   "revoada",     "auroraMicelial",    "apagao"};
  enum Weather { Gotejamento, TempestadeEsporos, MareNevoa, ChuvaBrasas, Revoada, AuroraMicelial, Apagao };

  struct Inputs {
    std::string map;              // the map's name without its revision ("misty-spore-basin")
    double campaignMinutes = 480;  // the campaign's whole time, minutes
    float time = 0, dt = 0;       // the frame's seconds
    int quality = 2;              // 0 low, 1 medium, 2 high
    glm::vec2 boardCentre{0.0f};
    float boardRadius = 20.0f, groundY = 0.0f;
  };
  struct State {
    bool on = false;
    float phase = 0.0f;
    int weather = -1;  // the weather on now (-1 calm)
    Renderer::UnderSky gpu;
    glm::vec3 keyDirection{0.0f, 1.0f, 0.0f}, keyColor{1.0f}, skyColor{1.0f}, groundColor{1.0f};
    float keyLevel = 0.0f, fillLevel = 0.0f;  // x the indoor fill's / the indoor hemisphere's lux
    float mushroomLights = 1.0f;              // the map's own glowing mushrooms follow the cycle: their light x this
  };

  bool loaded() const { return loaded_; }
  bool enabled() const { return loaded_ && enabled_; }
  bool has(const std::string& map) const { return enabled() && maps_.count(map) != 0; }
  std::string weatherName(int w) const { return w < 0 ? "calmo" : kWeatherNames[static_cast<size_t>(w)]; }

  void load(const std::filesystem::path& file) {
    loaded_ = false;
    std::ifstream in(file);
    if (!in) {
      logWarn("undersky: {} not found", file.string());
      return;
    }
    nlohmann::json j = nlohmann::json::parse(in, nullptr, false);
    if (!j.is_object()) {
      logWarn("undersky: {} is not valid JSON", file.string());
      return;
    }
    enabled_ = j.value("enabled", true);
    const WorldMapConfig cycle = WorldMapConfig::load(j.value("cycleFile", std::string("content/worldmap/underworld-light-fog.json")), true);
    cycleHours_ = cycle.cycleHours > 0.0f ? cycle.cycleHours : 14.4f;
    cycleOffset_ = cycle.cycleOffset;
    phaseMiddle_ = {0.10f, 0.35f, 0.625f, 0.875f};
    if (cycle.phases.size() == 4)
      for (size_t i = 0; i < 4; ++i) phaseMiddle_[i] = cycle.phases[i].start + 0.5f * cycle.phases[i].length;
    // The file itself is the base sky. "skies" holds the named skies (the user, 2026-12-09: "teremos diversas imagens de céu com
    // diferentes tipos de luminosidades mas a ideia básica vai ser a mesma, só uma questão de reconfigurar cores e intensidades"):
    // each one is only what differs from the base (colours, intensities, any value of this file), laid over it; a map picks its
    // own with "sky". The cycle, the weather's logic and the kinds stay one.
    looks_.clear();
    looks_[""] = Look{j, parseKinds(j)};
    if (const auto sk = j.find("skies"); sk != j.end() && sk->is_object())
      for (auto it = sk->begin(); it != sk->end(); ++it) {
        if (!it->is_object()) continue;
        nlohmann::json merged = j;
        merged.merge_patch(*it);
        looks_[it.key()] = Look{merged, parseKinds(merged)};
      }
    maps_.clear();
    if (const auto m = j.find("maps"); m != j.end() && m->is_object())
      for (auto it = m->begin(); it != m->end(); ++it) {
        if (!it->is_object()) continue;
        MapKinds mk;
        mk.nearFireCity = it->value("nearFireCity", false);
        mk.sky = it->value("sky", std::string());
        if (const auto k = it->find("kinds"); k != it->end() && k->is_object())
          for (auto e = k->begin(); e != k->end(); ++e)
            if (e->is_number()) mk.amount[e.key()] = e->get<float>();
        maps_[it.key()] = std::move(mk);
      }
    loaded_ = true;
    logInfo("undersky: look {} loaded, {} kinds, {} named skies, {} maps, cycle {:.1f} h, {}", j.value("look", std::string("001")), looks_[""].kinds.size(),
            looks_.size() - 1, maps_.size(), cycleHours_, enabled_ ? "on" : "OFF (enabled false)");
  }

  // The cycle's phase (0..1) at this moment of the campaign: the atlas's own (WorldMapFx::underworldPhase).
  float phaseAt(double campaignMinutes) const {
    const double turns = campaignMinutes / 60.0 / static_cast<double>(cycleHours_) + static_cast<double>(cycleOffset_);
    return static_cast<float>(turns - std::floor(turns));
  }

  State update(const Inputs& in) {
    State s;
    const auto mapIt = maps_.find(in.map);
    if (!enabled() || mapIt == maps_.end()) return s;
    const MapKinds& map = mapIt->second;
    s.on = true;
    s.phase = phaseAt(in.campaignMinutes);
    const float phase = s.phase;
    const int quality = std::clamp(in.quality, 0, 2);
    const auto lookIt = looks_.find(map.sky);
    const Look& look = lookIt != looks_.end() ? lookIt->second : looks_.at("");  // the map's own sky, else the base
    const auto& j = look.j;
    const nlohmann::json none = nlohmann::json::object();
    auto block = [&](const char* key) -> const nlohmann::json& {
      const auto it = j.find(key);
      return it != j.end() && it->is_object() ? *it : none;
    };
    const nlohmann::json& vault = block("vault");
    const nlohmann::json& wave = block("wave");
    const nlohmann::json& light = block("light");
    const nlohmann::json& veils = block("veils");
    const nlohmann::json& mist = block("mist");
    const nlohmann::json& weather = block("weather");
    const nlohmann::json& states = weather.contains("states") && weather["states"].is_object() ? weather["states"] : none;

    // --- the weather: drawn by the campaign's own time, eased on screen --------------------------------------------------
    const int now = weatherAt(in.campaignMinutes, weather, states, map.nearFireCity);
    s.weather = now;
    const float ease = in.dt / std::max(weather.value("transitionSeconds", 25.0f), 0.1f);
    for (int w = 0; w < kWeathers; ++w) {
      const float target = w == now ? 1.0f : 0.0f;
      float& a = weatherAmount_[static_cast<size_t>(w)];
      a = first_ ? target : a + std::clamp(target - a, -ease, ease);
    }
    first_ = false;
    auto amountOf = [&](int w) {
      const float a = weatherAmount_[static_cast<size_t>(w)];
      return a * a * (3.0f - 2.0f * a);
    };
    auto stateOf = [&](int w) -> const nlohmann::json& {
      const auto it = states.find(kWeatherNames[static_cast<size_t>(w)]);
      return it != states.end() && it->is_object() ? *it : none;
    };
    const float drip = amountOf(Gotejamento), storm = amountOf(TempestadeEsporos), tide = amountOf(MareNevoa), embers = amountOf(ChuvaBrasas);
    const float swarm = amountOf(Revoada), aurora = amountOf(AuroraMicelial), blackout = amountOf(Apagao);
    // A change of weather is near (the Pulsantes beat faster as a warning): the next draw differs and is a few minutes away.
    const double every = std::max(weather.value("drawEveryMinutes", 90.0), 1.0);
    const double toNext = every - std::fmod(in.campaignMinutes, every);
    const bool warning = toNext < 4.0 && weatherAt(in.campaignMinutes + toNext + 0.5, weather, states, map.nearFireCity) != now;
    const float alive = 1.0f - blackout * (1.0f - light.value("blackoutFloor", 0.04f));

    // --- every kind's brightness now -------------------------------------------------------------------------------------
    const nlohmann::json& qualityBlock = block("quality");
    auto groupScale = [&](const std::string& group) {
      if (quality == 2 || (group != "insect" && group != "creature")) return 1.0f;
      const char* tier = quality == 1 ? "medium" : "low";
      const auto it = qualityBlock.find(tier);
      if (it == qualityBlock.end() || !it->is_object()) return 0.5f;
      return it->value(group == "insect" ? "insects" : "creatures", 0.5f);
    };
    auto kind = [&](const char* name) -> const Kind& {
      static const Kind missing;
      const auto it = look.kinds.find(name);
      return it == look.kinds.end() ? missing : it->second;
    };
    auto amount = [&](const char* name) {
      const auto it = map.amount.find(name);
      const Kind& k = kind(name);
      return (it != map.amount.end() ? it->second : k.amount) * groupScale(k.group);
    };
    auto bright = [&](const char* name) { return WorldMapFx::curveAt(kind(name).curve, phase, 0.0f) * amount(name); };

    Renderer::UnderSky& g = s.gpu;
    g.enabled = true;
    g.quality = static_cast<uint32_t>(quality);
    auto& p = g.p;
    const float tau = 2.0f * std::numbers::pi_v<float>;

    const glm::vec3 haze = phaseColor(vault, "haze", glm::vec3(0.06f, 0.15f, 0.19f), phase);
    const float moss = bright("mossVeil");
    p[0] = {phaseColor(vault, "rock", glm::vec3(0.03f, 0.05f, 0.07f), phase), in.groundY + vault.value("height", 420.0f)};
    p[1] = {haze + kind("mossVeil").color * moss * 0.06f, vault.value("hazeDensity", 0.62f) * 0.5f * (1.0f + 0.8f * storm)};
    const nlohmann::json& veins = vault.contains("veins") && vault["veins"].is_object() ? vault["veins"] : none;
    p[2] = {vec3(veins, "color", glm::vec3(0.72f, 0.88f, 1.0f)), veins.value("amount", 0.22f)};
    // "draw": false = a sky whose painting already has its own vault: the painting stays whole, only the lights, the air, the
    // weather and the cycle's colour act on it.
    p[3] = {veins.value("width", 0.035f), veins.value("glow", 0.35f), vault.value("draw", true) ? glm::radians(vault.value("fromDegrees", 9.0f)) : 4.0f,
            glm::radians(std::max(vault.value("blendDegrees", 5.0f), 0.5f))};
    for (int i = 0; i < 3; ++i) p[static_cast<size_t>(4 + i)] = glm::vec4(0.0f);
    if (const auto st = vault.find("stalactites"); st != vault.end() && st->is_array())
      for (size_t i = 0; i < std::min<size_t>(st->size(), 3); ++i)
        p[4 + i] = {(*st)[i].value("scale", 0.08f), (*st)[i].value("length", 0.2f), (*st)[i].value("air", 0.5f), 1.0f};

    const Kind& worms = kind("ceilingWorms");
    p[7] = {worms.color, bright("ceilingWorms") * 1.6f};
    p[8] = {worms.number("density", 0.55f), tau / std::max(worms.number("blinkSeconds", 7.0f), 0.5f), worms.number("threads", 0.35f), 26.0f};
    const Kind& pend = kind("pendants");
    // The Pendentes open and close over several cycles (the moon's phases, without a moon).
    const double cycles = in.campaignMinutes / 60.0 / static_cast<double>(cycleHours_);
    const float open = 0.5f - 0.5f * std::cos(tau * static_cast<float>(std::fmod(cycles / std::max(pend.number("openCycles", 7.0f), 1.0f), 1.0)));
    const float pendB = bright("pendants") * (pend.number("closedShare", 0.25f) + (1.0f - pend.number("closedShare", 0.25f)) * open);
    p[9] = {pend.color, bright("pendants") * 1.2f};
    p[10] = {pend.number("size", 0.02f), pend.number("density", 0.22f), open, 0.0f};

    const float smoke = bright("smoke");
    const float veilCover = glm::mix(phaseNumber(veils, "coverage", 0.35f, phase), stateOf(TempestadeEsporos).value("veilCoverage", 0.92f), storm);
    p[11] = {phaseColor(veils, "color", glm::vec3(0.2f, 0.55f, 0.6f), phase), veilCover * (0.6f + 0.4f * std::min(smoke * 2.0f, 1.0f))};
    p[12] = {veils.value("speed", 0.006f) * (1.0f + 2.0f * storm), veils.value("scale", 2.6f), veils.value("layers", 2.0f), veils.value("glow", 0.55f)};

    // The awakening wave of the Gigantes de copa: where it comes from turns through the cycle, as the sun's arc.
    const float giantsB = bright("canopyGiants");
    const float progress = std::clamp(phase / 0.75f, 0.0f, 1.0f);
    const float waveAzimuth = glm::radians(wave.value("startAzimuthDegrees", 250.0f) + wave.value("turnDegrees", 165.0f) * progress);
    const float waveElevation = glm::radians(phaseNumber(wave, "elevationDegrees", 24.0f, phase));
    const glm::vec3 toGiants{std::cos(waveElevation) * std::cos(waveAzimuth), std::sin(waveElevation), std::cos(waveElevation) * std::sin(waveAzimuth)};
    const float width = wave.value("widthShare", 0.28f);
    const float wake = std::clamp(phase / std::max(phaseMiddle_[0] * 2.0f, 0.02f), 0.0f, 1.0f);  // 0..1 through the Despertar
    p[13] = {kind("canopyGiants").color, giantsB};
    // the wave travels away from where its light comes from
    p[14] = {-std::cos(waveAzimuth), -std::sin(waveAzimuth), phase < 0.9f ? -0.02f + (1.04f + width) * wake : 0.0f, width};

    const nlohmann::json& fire = light.contains("fire") && light["fire"].is_object() ? light["fire"] : none;
    const glm::vec3 fireColor = vec3(fire, "color", glm::vec3(1.0f, 0.3f, 0.1f));
    const float fireLevel = fire.value("strength", 0.22f) * (map.nearFireCity ? 1.6f : 1.0f);
    const float fireAzimuth = glm::radians(fire.value("azimuthDegrees", 70.0f)), fireElevation = glm::radians(fire.value("elevationDegrees", 6.0f));
    p[15] = {fireColor, fireLevel * (map.nearFireCity ? 2.4f : 0.8f)};
    p[16] = {fireAzimuth, fire.value("flicker", 0.12f), fire.value("flickerSpeed", 1.3f), 0.0f};

    const nlohmann::json& auroraState = stateOf(AuroraMicelial);
    glm::vec3 auroraA{0.3f, 1.0f, 0.7f}, auroraB{0.7f, 0.4f, 1.0f};
    if (const auto c = auroraState.find("colors"); c != auroraState.end() && c->is_array() && c->size() >= 2)
      auroraA = vec3Of((*c)[0], auroraA), auroraB = vec3Of((*c)[1], auroraB);
    p[17] = {auroraA, aurora * 1.4f};
    p[18] = {auroraB, auroraState.value("speed", 0.05f) * 4.0f};
    p[19] = {kind("airRays").color, bright("airRays") * 0.9f};
    p[20] = {kind("airRays").number("count", 3.0f), kind("airRays").number("span", 0.05f), 0.0f, 0.0f};
    p[21] = {kind("sparkBats").color, bright("sparkBats") * 1.5f};
    const float vines = WorldMapFx::curveAt(kind("threadVines").curve, phase, 0.0f);
    p[22] = {kind("threadVines").color, bright("threadVines") * 0.8f};
    p[23] = {kind("threadVines").number("swaySpeed", 0.25f), std::clamp(vines * 1.2f, 0.0f, 1.0f), 0.0f, 0.0f};
    p[24] = {kind("columns").color, bright("columns") * 0.7f};
    p[25] = {amount("columns") > 0.0f ? kind("columns").number("count", 9.0f) : 0.0f, 0.0f, 0.0f, 0.0f};
    p[26] = {kind("mistJellies").color, bright("mistJellies")};
    p[27] = {in.groundY, in.boardCentre.x, in.boardCentre.y, in.boardRadius};

    // the things in the air
    const Kind& flies = kind("swarmFireflies");
    const float sporeTime = phaseBlend({0.0f, 0.0f, 1.0f, 0.3f}, phase);
    const float wF = bright("swarmFireflies"), wM = bright("dustMoths") * 0.4f;
    const float wS = smoke * 0.3f + storm * stateOf(TempestadeEsporos).value("spores", 1.0f) * 2.5f;
    const float wE = embers * stateOf(ChuvaBrasas).value("embers", 0.8f) * 1.8f + bright("emberLarvae") * 0.4f;
    const float wD = drip * stateOf(Gotejamento).value("drops", 0.7f) * 1.8f;
    p[28] = {glm::mix(flies.color, flies.colorB, sporeTime), wF};
    p[29] = {glm::mix(phaseColor(veils, "color", glm::vec3(0.6f), phase), glm::vec3(1.0f), 0.35f), wS};
    p[30] = {vec3(stateOf(ChuvaBrasas), "color", glm::vec3(1.0f, 0.5f, 0.15f)), wE};
    p[31] = {vec3(stateOf(Gotejamento), "dropColor", glm::vec3(0.55f, 0.95f, 1.0f)), wD};
    p[32] = {kind("dustMoths").color, wM};
    const bool particles = quality > 0;
    const float swarmOn = swarm * (particles ? 1.0f : 0.0f);
    p[33] = {2.6f, particles ? (quality == 2 ? 14.0f : 8.0f) : 0.0f, 46.0f, std::min(0.14f * (wF + wS + wE + wD + wM), 0.6f)};
    // The Revoada: a huge cloud of insects crossing the scene slowly.
    const nlohmann::json& revoada = stateOf(Revoada);
    const float cross = std::fmod(in.time / std::max(revoada.value("crossSeconds", 140.0f), 10.0f), 1.0f);
    const glm::vec2 across{std::cos(waveAzimuth + 1.1f), std::sin(waveAzimuth + 1.1f)};
    const glm::vec2 swarmAt = in.boardCentre + across * ((cross - 0.5f) * in.boardRadius * 3.2f);
    p[34] = {swarmAt.x, swarmAt.y, std::max(in.boardRadius * 0.55f, 6.0f), swarmOn * 0.5f};
    p[35] = {vec3(revoada, "color", flies.color), 0.0f};
    const glm::vec3 mistColor = phaseColor(mist, "color", glm::vec3(0.3f, 0.75f, 0.8f), phase);
    const float mistLight = phaseNumber(mist, "light", 0.12f, phase) * alive;
    p[36] = {mistColor * (0.25f + 0.75f * mistLight * 3.0f) * 0.5f,
             storm * (1.0f - stateOf(TempestadeEsporos).value("visibility", 0.45f)) * 0.035f + tide * 0.004f};
    p[37] = {in.groundY + 0.6f + tide * stateOf(MareNevoa).value("rise", 1.0f) * 3.5f, tide * stateOf(MareNevoa).value("density", 0.8f) * 0.12f, blackout,
             1.0f - blackout * 0.75f};
    // The map's painted sky follows the cycle too: its colour and level per phase (1 = the painting as it is).
    const nlohmann::json& painting = block("painting");
    p[38] = {phaseColor(painting, "tint", glm::vec3(1.0f), phase) * phaseNumber(painting, "level", 1.0f, phase) * (1.0f - 0.6f * blackout), 0.0f};
    p[39] = glm::vec4(0.0f);

    // the far ground's kinds: colour x brightness, then cell (world units), fill, blink (rad/s), flags
    //   flags: 1 lit by the awakening wave, 4 it moves, 8 a big soft glow, 16 a beat, 32 fauna (stays on in the Apagão)
    struct Ground {
      const char* a;
      const char* b;
      float cell, fill, blink, flags, scale;
    };
    const Kind& pulsing = kind("pulsing");
    const float beat = (warning ? pulsing.number("warningBeatsPerMinute", 78.0f) : pulsing.number("beatsPerMinute", 26.0f)) * tau / 60.0f;
    const std::array<Ground, 20> ground{{
        {"canopyGiants", nullptr, 26.0f, 0.55f, 0.0f, 1.0f + 8.0f, 2.2f},
        {"lanterns", nullptr, 11.0f, 0.30f, 0.8f, 0.0f, 1.4f},
        {"pulsing", nullptr, 13.0f, 0.35f, beat, 16.0f, 1.6f},
        {"spiral", nullptr, 12.0f, 0.30f, 0.3f, 0.0f, 1.2f},
        {"smoke", nullptr, 19.0f, 0.30f, 0.2f, 8.0f, 1.2f},
        {"mirror", nullptr, 15.0f, 0.30f, 0.25f, 8.0f, 1.0f},
        {"crystal", nullptr, 14.0f, 0.30f, 0.5f, 0.0f, 1.5f},
        {"sleep", nullptr, 16.0f, 0.40f, 0.0f, 8.0f, 2.0f},
        {"chaliceFlowers", nullptr, 9.0f, 0.30f, 0.0f, 0.0f, 1.0f},
        {"nightFlowers", nullptr, 7.0f, 0.40f, 0.4f, 0.0f, 1.0f},
        {"veinRoots", nullptr, 8.0f, 0.50f, tau / std::max(kind("veinRoots").number("pulseSeconds", 5.0f), 0.5f), 16.0f + 1.0f, 0.8f},
        {"trailAlgae", nullptr, 6.0f, 0.50f, 0.3f, 0.0f, 0.7f},
        {"spiralFerns", nullptr, 8.0f, 0.35f, 0.0f, 1.0f, 0.8f},
        {"lampReeds", nullptr, 10.0f, 0.30f, 0.6f, 0.0f, 0.8f},
        {"boneTrees", "bellPlants", 12.0f, 0.30f, 0.15f, 0.0f, 0.8f},
        {"lanternBeetles", nullptr, 9.0f, 0.30f, 0.0f, 4.0f + 32.0f, 0.9f},
        {"darkEyes", nullptr, 10.0f, 0.25f, 1.3f, 32.0f, 1.0f},
        {"darkEyes", nullptr, 10.0f, 0.25f, 0.9f, 32.0f, 1.0f},
        {"sparkDragonflies", "lanternFish", 9.0f, 0.30f, 0.3f, 4.0f + 32.0f, 0.9f},
        {"glassSlugs", "crystalCrabs", 11.0f, 0.30f, 0.2f, 32.0f, 0.7f},
    }};
    for (size_t i = 0; i < ground.size(); ++i) {
      const Ground& gk = ground[i];
      const Kind& a = kind(gk.a);
      float b = bright(gk.a);
      glm::vec3 colour = i == 17 ? a.colorB : a.color;
      float share = amount(gk.a);
      if (std::string_view(gk.a) == "sleep") b = aurora * amount("sleep");  // they only light in the micelial aurora
      if (gk.b) {  // two kinds sharing a field: the stronger one's colour leads
        const float b2 = bright(gk.b);
        colour = b + b2 > 1e-4f ? (colour * b + kind(gk.b).color * b2) / (b + b2) : colour;
        b = std::max(b, b2), share = std::max(share, amount(gk.b));
      }
      if (i == 19) {  // the moss deer graze with them at the Pico
        const float deer = bright("mossDeer");
        colour = b + deer > 1e-4f ? (colour * b + kind("mossDeer").color * deer) / (b + deer) : colour;
        b = std::max(b, deer);
      }
      p[40 + 2 * i] = {colour, b * gk.scale};
      p[41 + 2 * i] = {gk.cell, gk.fill * std::clamp(share, 0.0f, 1.0f), gk.blink, gk.flags};
    }
    g.air = particles || storm > 0.01f || tide > 0.01f;
    g.mist = true;
    g.mistColor = mistColor;
    g.mistLight = mistLight;

    // --- the scene's light -----------------------------------------------------------------------------------------------
    const float keyGiants = light.value("giants", 1.0f) * giantsB * alive;
    const float keyPendants = light.value("pendants", 0.42f) * pendB * alive + aurora * auroraState.value("light", 0.5f);
    const glm::vec3 toPendants = glm::normalize(glm::vec3(0.15f, 1.0f, 0.1f));
    const glm::vec3 toFire{std::cos(fireElevation) * std::cos(fireAzimuth), std::sin(fireElevation), std::cos(fireElevation) * std::sin(fireAzimuth)};
    const glm::vec3 keySum = toGiants * keyGiants + toPendants * keyPendants + toFire * fireLevel;
    s.keyLevel = keyGiants + keyPendants + fireLevel;
    s.keyDirection = glm::length(keySum) > 1e-4f ? glm::normalize(keySum) : toPendants;
    if (s.keyDirection.y < 0.08f) s.keyDirection = glm::normalize(glm::vec3(s.keyDirection.x, 0.08f, s.keyDirection.z));
    const glm::vec3 pendColor = glm::mix(pend.color, 0.5f * (auroraA + auroraB), aurora > 0.0f ? std::min(aurora, 0.6f) : 0.0f);
    s.keyColor = whole((kind("canopyGiants").color * keyGiants + pendColor * keyPendants + fireColor * fireLevel) / std::max(s.keyLevel, 1e-4f));
    const float swarmLight = swarmOn * revoada.value("light", 0.5f);
    s.fillLevel = light.value("fill", 0.3f) * (0.35f + 0.65f * std::min(moss / std::max(kind("mossVeil").amount, 0.05f), 1.0f)) * alive + swarmLight * 0.5f;
    s.skyColor = whole(glm::mix(haze * 4.0f + pend.color * pendB * 0.3f + worms.color * 0.08f, vec3(revoada, "color", flies.color), std::min(swarmLight, 0.6f)));
    s.groundColor = whole(kind("mossVeil").color * (0.3f + moss) + kind("canopyGiants").color * giantsB * 0.4f + fireColor * fireLevel * 0.5f);
    g.lightDirection = s.keyDirection;
    s.mushroomLights = std::max(WorldMapFx::curveAt(kind("canopyGiants").curve, phase, 1.0f) * alive, 0.06f);
    return s;
  }

 private:
  struct Look {
    nlohmann::json j;
    std::map<std::string, Kind> kinds;
  };
  static std::map<std::string, Kind> parseKinds(const nlohmann::json& j) {
    std::map<std::string, Kind> kinds;
    if (const auto k = j.find("kinds"); k != j.end() && k->is_object())
      for (auto it = k->begin(); it != k->end(); ++it) {
        if (!it->is_object()) continue;
        Kind kind;
        kind.group = it->value("group", std::string());
        kind.color = vec3(*it, "color", glm::vec3(1.0f));
        kind.colorB = vec3(*it, "colorB", vec3(*it, "sporeColor", kind.color));
        kind.amount = it->value("amount", 0.0f);
        if (const auto c = it->find("curve"); c != it->end() && c->is_array())
          for (const auto& key : *c)
            if (key.is_array() && key.size() >= 2) kind.curve.push_back({key[0].get<float>(), key[1].get<float>()});
        for (auto e = it->begin(); e != it->end(); ++e)
          if (e->is_number()) kind.extra[e.key()] = e->get<float>();
        kinds[it.key()] = std::move(kind);
      }
    return kinds;
  }
  struct MapKinds {
    bool nearFireCity = false;
    std::string sky;  // the named sky this map takes ("" = the base)
    std::map<std::string, float> amount;
  };

  static glm::vec3 vec3Of(const nlohmann::json& a, glm::vec3 fallback) {
    if (!a.is_array() || a.size() < 3) return fallback;
    return {a[0].get<float>(), a[1].get<float>(), a[2].get<float>()};
  }
  static glm::vec3 vec3(const nlohmann::json& j, const char* key, glm::vec3 fallback) {
    if (!j.is_object()) return fallback;
    const auto it = j.find(key);
    return it == j.end() ? fallback : vec3Of(*it, fallback);
  }
  // A colour kept whole: its strongest channel at 1 (the level is carried apart).
  static glm::vec3 whole(glm::vec3 c) {
    const float m = std::max({c.r, c.g, c.b, 1e-4f});
    return c / m;
  }
  // The four phases' values, passed from one to the next between the phases' middles (never a jump).
  std::array<float, 4> weights(float phase) const {
    std::array<float, 4> w{};
    for (size_t i = 0; i < 4; ++i) {
      const size_t n = (i + 1) % 4;
      float a = phaseMiddle_[i], b = phaseMiddle_[n], x = phase;
      if (b <= a) b += 1.0f;
      if (x < a) x += 1.0f;
      if (x >= a && x <= b) {
        float t = (x - a) / std::max(b - a, 1e-4f);
        t = t * t * (3.0f - 2.0f * t);
        w[i] = 1.0f - t, w[n] = t;
        return w;
      }
    }
    w[0] = 1.0f;
    return w;
  }
  float phaseBlend(std::array<float, 4> v, float phase) const {
    const std::array<float, 4> w = weights(phase);
    return v[0] * w[0] + v[1] * w[1] + v[2] * w[2] + v[3] * w[3];
  }
  glm::vec3 phaseColor(const nlohmann::json& j, const char* key, glm::vec3 fallback, float phase) const {
    const auto it = j.is_object() ? j.find(key) : j.end();
    if (!j.is_object() || it == j.end() || !it->is_array()) return fallback;
    if (it->size() == 3 && (*it)[0].is_number()) return vec3Of(*it, fallback);
    const std::array<float, 4> w = weights(phase);
    glm::vec3 c{0.0f};
    for (size_t i = 0; i < 4; ++i) c += w[i] * (i < it->size() ? vec3Of((*it)[i], fallback) : fallback);
    return c;
  }
  float phaseNumber(const nlohmann::json& j, const char* key, float fallback, float phase) const {
    const auto it = j.is_object() ? j.find(key) : j.end();
    if (!j.is_object() || it == j.end()) return fallback;
    if (it->is_number()) return it->get<float>();
    if (!it->is_array()) return fallback;
    std::array<float, 4> v{fallback, fallback, fallback, fallback};
    for (size_t i = 0; i < std::min<size_t>(it->size(), 4); ++i)
      if ((*it)[i].is_number()) v[i] = (*it)[i].get<float>();
    return phaseBlend(v, phase);
  }
  static uint32_t mix(uint64_t v) {
    v ^= v >> 33, v *= 0xff51afd7ed558ccdULL, v ^= v >> 33, v *= 0xc4ceb9fe1a85ec53ULL, v ^= v >> 33;
    return static_cast<uint32_t>(v);
  }
  // The weather at a moment of the campaign: one draw per slot of `drawEveryMinutes`, by each state's chance in the slot's
  // phase; it lasts its own minutes from the slot's start, then the cavern is calm until the next draw. The same moment of the
  // same campaign always gives the same weather.
  int weatherAt(double campaignMinutes, const nlohmann::json& weather, const nlohmann::json& states, bool nearFireCity) const {
    const std::string force = weather.value("force", std::string());
    if (!force.empty())
      for (int w = 0; w < kWeathers; ++w)
        if (force == kWeatherNames[static_cast<size_t>(w)]) return w;
    const double every = std::max(weather.value("drawEveryMinutes", 90.0), 1.0);
    const std::int64_t slot = static_cast<std::int64_t>(std::floor(campaignMinutes / every));
    const double start = static_cast<double>(slot) * every;
    const std::array<float, 4> w4 = weights(phaseAt(start));
    const float roll = static_cast<float>(mix(static_cast<uint64_t>(slot) * 2654435761ULL + 17) % 100000u) / 100000.0f;
    float at = 0.0f;
    for (int w = 0; w < kWeathers; ++w) {
      const auto it = states.find(kWeatherNames[static_cast<size_t>(w)]);
      if (it == states.end() || !it->is_object()) continue;
      if (it->value("nearFireCityOnly", false) && !nearFireCity) continue;
      float chance = 0.0f;
      if (const auto c = it->find("chance"); c != it->end() && c->is_array())
        for (size_t i = 0; i < std::min<size_t>(c->size(), 4); ++i) chance += w4[i] * (*c)[i].get<float>();
      at += chance;
      if (roll < at) {
        float lo = 20.0f, hi = 60.0f;
        if (const auto m = it->find("minutes"); m != it->end() && m->is_array() && m->size() >= 2) lo = (*m)[0].get<float>(), hi = (*m)[1].get<float>();
        const float r = static_cast<float>(mix(static_cast<uint64_t>(slot) * 40503ULL + 91) % 10000u) / 10000.0f;
        const double lasts = std::min<double>(lo + (hi - lo) * r, every);
        return campaignMinutes - start < lasts ? w : -1;
      }
    }
    return -1;
  }

  bool loaded_ = false, enabled_ = false, first_ = true;
  float cycleHours_ = 14.4f, cycleOffset_ = 0.0f;
  std::array<float, 4> phaseMiddle_{0.10f, 0.35f, 0.625f, 0.875f};
  std::map<std::string, Look> looks_;
  std::map<std::string, MapKinds> maps_;
  std::array<float, kWeathers> weatherAmount_{};
};

}  // namespace ember
