#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <numbers>
#include <optional>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "render/Renderer.h"

namespace ember {

// Spells identifiers
inline constexpr const char* kSpellArcaneBeam = "arcaneBeam";      // Mage — Feixe de Luz
inline constexpr const char* kSpellAnchoredLight = "anchoredLight";  // Conjurer/Sorcerer — Luz Ancorada
inline constexpr const char* kSpellLuminousHalo = "luminousHalo";    // Priest/Healer — Halo Luminoso

// Spell families
inline constexpr const char* kFamilyMage = "mage";
inline constexpr const char* kFamilyConjurer = "conjurer";
inline constexpr const char* kFamilyHealer = "healer";

// Colors: predominantly white, with warm-neutral / pale magical temperature tints (no neon oversaturation)
// Mage: Pale silver-white arcane beam
inline const glm::vec3 kColorArcaneBeam{0.88f, 0.94f, 1.0f};
// Conjurer/Sorcerer: Warm-neutral pearl white with subtle amethyst tint
inline const glm::vec3 kColorAnchoredLight{0.96f, 0.91f, 1.0f};
// Priest/Healer: Warm pale golden-white lantern light
inline const glm::vec3 kColorLuminousHalo{1.0f, 0.95f, 0.84f};

// Hex distance to world scale: in Hex.h, kHexRadius = 1.0, so hex step = sqrt(3) ~= 1.7320508 world units
inline constexpr float kHexToWorldUnits = 1.7320508f;

// Binding type
enum class LightBindType : uint32_t {
  FixedPositionFacing = 0,  // Mage cone: fixed position & orientation at cast
  FixedPosition = 1,        // Conjurer sphere: fixed position at cast
  CasterEntity = 2          // Priest halo: moves with caster entity across floors
};

// Power metrics for a given power tier (1..15)
struct LightSpellMetrics {
  int power = 1;
  int durationMinutes = 60;
  float coneLengthHex = 9.0f;
  float coneLengthWorld = 9.0f * kHexToWorldUnits;
  float coneAngleDegrees = 65.0f;
  float conjurerRadiusHex = 6.5f;
  float conjurerRadiusWorld = 6.5f * kHexToWorldUnits;
  float conjurerRangeHex = 6.0f;
  float conjurerRangeWorld = 6.0f * kHexToWorldUnits;
  float healerRadiusHex = 6.0f;
  float healerRadiusWorld = 6.0f * kHexToWorldUnits;
};

inline constexpr int kLightingScaleSteps = 15;

// Tier assignment: Feixe de Luz is Tier 2; Luz Ancorada and Halo Luminoso are Tier 3.
inline int lightingSpellTier(const std::string& kind) {
  if (kind == kSpellArcaneBeam) return 2;
  if (kind == kSpellAnchoredLight || kind == kSpellLuminousHalo) return 3;
  return 0;
}

// First level the caster family unlocks that tier (battle-rules.json: T2 at level 3, T3 at level 6 across mage/conjurer/healer).
inline int lightingSpellLearnLevel(const std::string& kind) {
  if (kind == kSpellArcaneBeam) return 3;
  if (kind == kSpellAnchoredLight || kind == kSpellLuminousHalo) return 6;
  return 1;
}

// Progressive scaling rank (1..15) anchored at the spell's learn level: T2 scales levels 3..17; T3 scales levels 6..20.
inline int effectiveLightPower(const std::string& kind, int casterLevel) {
  const int learn = lightingSpellLearnLevel(kind);
  return std::clamp(casterLevel - learn + 1, 1, kLightingScaleSteps);
}

// Compute metrics across the 15-rank progressive scale (ranks 1..15 from learn level through learn + 14: T2 Lv 3..17, T3 Lv 6..20)
inline LightSpellMetrics lightMetricsForPower(int power) {
  power = std::clamp(power, 1, kLightingScaleSteps);
  LightSpellMetrics m;
  m.power = power;

  // Feixe de Luz (Mage cone, Tier 2, levels 3..17):
  // Rank 1 (Lv 3): 9 hexes, 65° -> +1 hex / +2.5° per level -> Rank 15 (Lv 17): 23 hexes, 100°
  m.coneLengthHex = 8.0f + static_cast<float>(power);
  m.coneLengthWorld = m.coneLengthHex * kHexToWorldUnits;
  m.coneAngleDegrees = 65.0f + 2.5f * static_cast<float>(power - 1);

  // Luz Ancorada (Conjurer sphere & reach, Tier 3, levels 6..20):
  // Rank 1 (Lv 6): radius 6.5 hexes, reach 6.0 hexes -> +0.5 hex per level -> Rank 15 (Lv 20): radius 13.5 hexes, reach 13.0 hexes
  m.conjurerRadiusHex = 6.0f + 0.5f * static_cast<float>(power);
  m.conjurerRadiusWorld = m.conjurerRadiusHex * kHexToWorldUnits;
  m.conjurerRangeHex = 5.5f + 0.5f * static_cast<float>(power);
  m.conjurerRangeWorld = m.conjurerRangeHex * kHexToWorldUnits;

  // Halo Luminoso (Healer radiant aura, Tier 3, levels 6..20):
  // Rank 1 (Lv 6): radius 6.0 hexes -> +0.5 hex per level -> Rank 15 (Lv 20): radius 13.0 hexes
  m.healerRadiusHex = 5.5f + 0.5f * static_cast<float>(power);
  m.healerRadiusWorld = m.healerRadiusHex * kHexToWorldUnits;

  // Duration: 60 min (1h) at rank 1 -> +30 min per level -> 480 min (8h) at rank 15
  m.durationMinutes = 30 + 30 * power;

  return m;
}

// Explicit mapping from screen / floor ID to logical map ID
inline std::string logicalMapOfScreen(const std::string& screenId) {
  if (screenId.starts_with("watchtower-") || screenId == "watchtower") return "watchtower";
  if (screenId.starts_with("farol")) return "farol";
  if (screenId.starts_with("misty-") || screenId.starts_with("cave") || screenId.starts_with("gruta")) return "misty-cave";
  if (screenId.starts_with("inn-") || screenId == "inn" || screenId.starts_with("estalagem")) return "inn";
  if (screenId.starts_with("monastery") || screenId.starts_with("mosteiro")) return "monastery";
  if (screenId.starts_with("cemetery") || screenId.starts_with("cemiterio-esquecidos")) return "cemetery";
  if (screenId.starts_with("crypt-of-whispers") || screenId.starts_with("cripta")) return "crypt-of-whispers";
  if (screenId.starts_with("frozen-swamp")) return "frozen-swamp";
  if (screenId.starts_with("deep-ashen")) return "deep-ashen";
  if (screenId.starts_with("farmlands")) return "farmlands";
  return screenId;
}

// One persistent lighting spell instance
struct LightSpellInstance {
  std::string instanceId;
  std::string spellKind;     // "arcaneBeam", "anchoredLight", "luminousHalo"
  std::string casterId;      // stable caster identifier (hero name/ID)
  std::string logicalMapId;  // ID of logical map
  std::string floorId;       // screen/floor where it was anchored
  LightBindType bindType = LightBindType::FixedPosition;

  glm::vec3 position{0.0f};  // world position
  glm::vec3 facing{0.0f};    // horizontal direction vector for cone

  int power = 1;
  int look = 2;            // 1 = V1 3D clássico, 2 = V2 luz 3D real persistente
  float groundY = 0.0f;    // ground elevation beneath originPos for ground-anchored meshes
  float range = 0.0f;        // world radius or cone length
  float coneAngleDeg = 60.0f;
  glm::vec3 color{1.0f};
  float intensity = 1.0f;
  float decay = 2.0f;

  int64_t castMinute = 0;
  int64_t expireMinute = 0;

  bool isExpired(int64_t currentMinute) const {
    return currentMinute >= expireMinute;
  }
  int64_t minutesRemaining(int64_t currentMinute) const {
    return std::max<int64_t>(0, expireMinute - currentMinute);
  }
};

// Global / scene registry managing persistent light spells
class LightingSpellRegistry {
 public:
  static LightingSpellRegistry& get();

  const std::string& activeLogicalMapId() const { return currentLogicalMapId_; }

  // Set logical map. If it differs from the previous one, immediately ends all spells from the abandoned map.
  void setLogicalMap(const std::string& newLogicalMapId, int64_t currentMinute);

  // Cast a lighting spell. If caster already has an active spell of this kind, replaces it with full duration.
  bool cast(const std::string& kind,
            const std::string& casterId,
            const std::string& logicalMapId,
            const std::string& floorId,
            int casterLevel,
            glm::vec3 originPos,
            glm::vec3 facingDir,
            int64_t currentMinute,
            std::string* error = nullptr,
            int look = 1,
            std::optional<float> groundY = std::nullopt);

  // Update time and prune expired spells
  void updateTime(int64_t currentMinute);

  int64_t currentMinute() const { return lastMinute_; }
  void advanceMinutes(int minutes) { updateTime(lastMinute_ + minutes); }

  // Build local lights for the current frame and floor
  std::vector<LocalLight> activeLightsForFloor(
      const std::string& floorId,
      const std::string& logicalMapId,
      int64_t currentMinute,
      const std::function<std::optional<glm::vec3>(const std::string& casterId)>& getCasterPos) const;

  // Active spells list
  const std::vector<LightSpellInstance>& instances() const { return instances_; }

  // Find active spell for caster
  const LightSpellInstance* findCasterSpell(const std::string& casterId, const std::string& kind, int64_t currentMinute) const;
  const LightSpellInstance* findAnyCasterSpell(const std::string& casterId, int64_t currentMinute) const;
  const LightSpellInstance* findCasterSpell(const std::string& casterId) const {
    return findAnyCasterSpell(casterId, lastMinute_);
  }

  // Save / Load serialization
  nlohmann::json toJson() const;
  void fromJson(const nlohmann::json& j, int64_t currentMinute);

  void clear();

 private:
  std::vector<LightSpellInstance> instances_;
  std::string currentLogicalMapId_;
  int64_t lastMinute_ = 0;
  uint64_t nextIdSeq_ = 1;
};

// Checks if kind is a lighting spell
inline bool isLightingSpell(const std::string& kind) {
  return kind == kSpellArcaneBeam || kind == kSpellAnchoredLight || kind == kSpellLuminousHalo;
}

inline std::string lightingSpellDisplayName(const std::string& kind) {
  if (kind == kSpellArcaneBeam) return "Feixe de Luz";
  if (kind == kSpellAnchoredLight) return "Luz Ancorada";
  if (kind == kSpellLuminousHalo) return "Halo Luminoso";
  return kind;
}

// Cost helpers: fixed AP and Mana cost (AP never scales down with level)
inline int lightingSpellApCost(const std::string& /*kind*/, int /*level*/ = 1) {
  return 4;  // Fixed 4 AP
}

inline int lightingSpellManaCost(const std::string& kind, int /*level*/ = 1) {
  if (kind == kSpellAnchoredLight) return 7;
  return 6;  // arcaneBeam: 6, luminousHalo: 6
}

}  // namespace ember
