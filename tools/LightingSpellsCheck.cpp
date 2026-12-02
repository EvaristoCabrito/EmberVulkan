#ifdef NDEBUG
#undef NDEBUG
#endif
#include <algorithm>
#include <cassert>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include "world/ActionPoints.h"
#include "world/Battle.h"
#include "world/LightingSpells.h"
#include "world/Spells.h"

using namespace ember;

static void assertAlmostEqual(float a, float b, float eps = 1e-3f, const std::string& msg = "") {
  if (std::abs(a - b) > eps) {
    std::cerr << "FAIL: " << msg << " (expected " << b << ", got " << a << ")\n";
    std::exit(1);
  }
}

static bool hasSpell(const std::vector<std::string>& list, const std::string& kind) {
  return std::find(list.begin(), list.end(), kind) != list.end();
}

static void testPowerProgressionTable() {
  std::cout << "[1/11] Testing 15-rank progression table anchored at Tier 2 (Lv 3..17) and Tier 3 (Lv 6..20)...\n";

  // Tier and learn level checks (battle-rules.json: T2 at Lv 3, T3 at Lv 6)
  assert(lightingSpellTier("arcaneBeam") == 2);
  assert(lightingSpellTier("anchoredLight") == 3);
  assert(lightingSpellTier("luminousHalo") == 3);
  assert(lightingSpellLearnLevel("arcaneBeam") == 3);
  assert(lightingSpellLearnLevel("anchoredLight") == 6);
  assert(lightingSpellLearnLevel("luminousHalo") == 6);
  assert(spellLearnLevel("arcaneBeam") == 3);
  assert(spellLearnLevel("anchoredLight") == 6);
  assert(spellLearnLevel("luminousHalo") == 6);

  // Feixe de Luz (T2, learn 3 -> Lv 3..17 maps to rank 1..15, clamped below 3 / above 17)
  assert(effectiveLightPower("arcaneBeam", 1) == 1);
  assert(effectiveLightPower("arcaneBeam", 2) == 1);
  for (int lv = 3; lv <= 17; ++lv) {
    assert(effectiveLightPower("arcaneBeam", lv) == lv - 2);
  }
  assert(effectiveLightPower("arcaneBeam", 18) == 15);
  assert(effectiveLightPower("arcaneBeam", 20) == 15);
  assert(effectiveLightPower("arcaneBeam", 30) == 15);

  // Luz Ancorada and Halo Luminoso (T3, learn 6 -> Lv 6..20 maps to rank 1..15, clamped below 6 / above 20)
  for (const char* t3Kind : {"anchoredLight", "luminousHalo"}) {
    assert(effectiveLightPower(t3Kind, 1) == 1);
    assert(effectiveLightPower(t3Kind, 5) == 1);
    for (int lv = 6; lv <= 20; ++lv) {
      assert(effectiveLightPower(t3Kind, lv) == lv - 5);
    }
    assert(effectiveLightPower(t3Kind, 21) == 15);
    assert(effectiveLightPower(t3Kind, 30) == 15);
  }

  // Rank 1 baseline (T2 Lv 3 / T3 Lv 6)
  const LightSpellMetrics m1 = lightMetricsForPower(1);
  assert(m1.power == 1);
  assert(m1.durationMinutes == 60);
  assertAlmostEqual(m1.coneLengthHex, 9.0f, 1e-4f, "cone length hex rank 1");
  assertAlmostEqual(m1.coneAngleDegrees, 65.0f, 1e-4f, "cone angle deg rank 1");
  assertAlmostEqual(m1.conjurerRadiusHex, 6.5f, 1e-4f, "conjurer radius hex rank 1");
  assertAlmostEqual(m1.conjurerRangeHex, 6.0f, 1e-4f, "conjurer range hex rank 1");
  assertAlmostEqual(m1.healerRadiusHex, 6.0f, 1e-4f, "healer radius hex rank 1");

  // Rank 8 midpoint (T2 Lv 10 / T3 Lv 13)
  const LightSpellMetrics m8 = lightMetricsForPower(8);
  assert(m8.power == 8);
  assert(m8.durationMinutes == 270);
  assertAlmostEqual(m8.coneLengthHex, 16.0f, 1e-4f, "cone length hex rank 8");
  assertAlmostEqual(m8.coneAngleDegrees, 82.5f, 1e-4f, "cone angle deg rank 8");
  assertAlmostEqual(m8.conjurerRadiusHex, 10.0f, 1e-4f, "conjurer radius hex rank 8");
  assertAlmostEqual(m8.conjurerRangeHex, 9.5f, 1e-4f, "conjurer range hex rank 8");
  assertAlmostEqual(m8.healerRadiusHex, 9.5f, 1e-4f, "healer radius hex rank 8");

  // Rank 15 cap (T2 Lv 17 / T3 Lv 20)
  const LightSpellMetrics m15 = lightMetricsForPower(15);
  assert(m15.power == 15);
  assert(m15.durationMinutes == 480);
  assertAlmostEqual(m15.coneLengthHex, 23.0f, 1e-4f, "cone length hex rank 15");
  assertAlmostEqual(m15.coneAngleDegrees, 100.0f, 1e-4f, "cone angle deg rank 15");
  assertAlmostEqual(m15.conjurerRadiusHex, 13.5f, 1e-4f, "conjurer radius hex rank 15");
  assertAlmostEqual(m15.conjurerRangeHex, 13.0f, 1e-4f, "conjurer range hex rank 15");
  assertAlmostEqual(m15.healerRadiusHex, 13.0f, 1e-4f, "healer radius hex rank 15");

  // Every single rank from 1 to 15 strictly grows across ALL metrics:
  LightSpellMetrics prev = m1;
  for (int rank = 2; rank <= 15; ++rank) {
    const LightSpellMetrics cur = lightMetricsForPower(rank);
    assert(cur.power == rank);
    assert(cur.coneLengthHex > prev.coneLengthHex);
    assert(cur.coneAngleDegrees > prev.coneAngleDegrees);
    assert(cur.conjurerRadiusHex > prev.conjurerRadiusHex);
    assert(cur.conjurerRangeHex > prev.conjurerRangeHex);
    assert(cur.healerRadiusHex > prev.healerRadiusHex);
    assert(cur.durationMinutes > prev.durationMinutes);
    prev = cur;
  }

  // Tier-specific metrics check at max cap level
  assertAlmostEqual(lightMetricsForPower(effectiveLightPower("arcaneBeam", 30)).coneLengthHex, 23.0f, 1e-4f, "cone length cap");
  assertAlmostEqual(lightMetricsForPower(effectiveLightPower("anchoredLight", 30)).conjurerRangeHex, 13.0f, 1e-4f, "conjurer range cap");
}

static void testSpellPropertiesAndProgressionGrant() {
  std::cout << "[2/11] Testing spell properties, Tier 2/3 gates, mana and AP costs...\n";
  assert(isLightingSpell("arcaneBeam"));
  assert(isLightingSpell("anchoredLight"));
  assert(isLightingSpell("luminousHalo"));
  assert(!isLightingSpell("fireball"));

  assert(spellTierNumber("arcaneBeam") == 2);
  assert(spellTierNumber("anchoredLight") == 3);
  assert(spellTierNumber("luminousHalo") == 3);

  // Fixed costs (AP and Mana are fixed, never scale down)
  assert(lightingSpellApCost("arcaneBeam", 3) == 4);
  assert(lightingSpellApCost("anchoredLight", 6) == 4);
  assert(lightingSpellApCost("luminousHalo", 6) == 4);
  assert(lightingSpellManaCost("arcaneBeam", 3) == 6);
  assert(lightingSpellManaCost("anchoredLight", 6) == 7);
  assert(lightingSpellManaCost("luminousHalo", 6) == 6);

  // Across levels: AP is always 4 PA, mana is always 7 / 6
  assert(lightingSpellApCost("arcaneBeam", 17) == 4);
  assert(lightingSpellApCost("anchoredLight", 20) == 4);
  assert(lightingSpellApCost("luminousHalo", 20) == 4);
  assert(lightingSpellManaCost("arcaneBeam", 17) == 6);
  assert(lightingSpellManaCost("anchoredLight", 20) == 7);
  assert(lightingSpellManaCost("luminousHalo", 20) == 6);

  assert(lightingSpellApCost("arcaneBeam", 30) == 4);
  assert(lightingSpellApCost("anchoredLight", 30) == 4);
  assert(lightingSpellApCost("luminousHalo", 30) == 4);
  assert(lightingSpellManaCost("arcaneBeam", 30) == 6);
  assert(lightingSpellManaCost("anchoredLight", 30) == 7);
  assert(lightingSpellManaCost("luminousHalo", 30) == 6);

  // Mage unlocks Feixe de Luz at Tier 2 (level 3)
  BattleUnit mage;
  mage.classId = "mage";
  mage.side = "player";
  mage.mag = 10;
  mage.level = 1;
  grantClassSpells(mage);
  assert(!hasSpell(mage.spellList, "arcaneBeam"));
  mage.level = 2;
  mage.spellList.push_back("arcaneBeam");  // Legacy pre-level-3 snapshot entry must be pruned
  grantClassSpells(mage);
  assert(!hasSpell(mage.spellList, "arcaneBeam"));
  mage.level = 3;
  grantClassSpells(mage);
  assert(hasSpell(mage.spellList, "arcaneBeam"));
  assert(mage.mana == mage.maxMana && mage.maxMana >= 30);

  // Conjurer unlocks Luz Ancorada at Tier 3 (level 6)
  BattleUnit conjurer;
  conjurer.classId = "sorcerer";  // Arcanista
  conjurer.side = "player";
  conjurer.mag = 10;
  conjurer.level = 5;
  grantClassSpells(conjurer);
  assert(!hasSpell(conjurer.spellList, "anchoredLight"));
  conjurer.level = 6;
  grantClassSpells(conjurer);
  assert(hasSpell(conjurer.spellList, "anchoredLight"));

  // Healer unlocks Halo Luminoso at Tier 3 (level 6)
  BattleUnit priest;
  priest.classId = "priest";  // Priest maps to healer family
  priest.side = "player";
  priest.mag = 10;
  priest.level = 5;
  grantClassSpells(priest);
  assert(!hasSpell(priest.spellList, "luminousHalo"));
  priest.level = 6;
  grantClassSpells(priest);
  assert(hasSpell(priest.spellList, "luminousHalo"));

  // Tooltip header formatting checks
  BattleUnit mageLv3;
  mageLv3.level = 3;
  assert(spellTooltip(mageLv3, "arcaneBeam").find("T2 · Arcano") != std::string::npos);
  assert(spellTooltip(mageLv3, "arcaneBeam").find("Grau 1/15 (níveis 3–17)") != std::string::npos);
  BattleUnit t3Lv6;
  t3Lv6.level = 6;
  assert(spellTooltip(t3Lv6, "anchoredLight").find("T3 · Arcano") != std::string::npos);
  assert(spellTooltip(t3Lv6, "anchoredLight").find("Grau 1/15 (níveis 6–20)") != std::string::npos);
  assert(spellTooltip(t3Lv6, "luminousHalo").find("T3 · Sagrado") != std::string::npos);
  assert(spellTooltip(t3Lv6, "luminousHalo").find("Grau 1/15 (níveis 6–20)") != std::string::npos);
}

static void testMageArcaneBeamStationary() {
  std::cout << "[3/11] Testing Mage - Feixe de Luz stationary cone upon moving/turning...\n";
  LightingSpellRegistry& reg = LightingSpellRegistry::get();
  reg.clear();
  reg.setLogicalMap("watchtower", 100);

  const glm::vec3 castPos{5.0f, 1.0f, 5.0f};
  const glm::vec3 castFacing{1.0f, 0.0f, 0.0f};  // East
  std::string err;
  bool ok = reg.cast("arcaneBeam", "mage1", "watchtower", "watchtower-f1", 3, castPos, castFacing, 100, &err);
  assert(ok);

  auto getCasterPos = [](const std::string&) -> std::optional<glm::vec3> {
    // Mage moved to a completely different location!
    return glm::vec3{20.0f, 1.0f, 30.0f};
  };

  std::vector<LocalLight> lights = reg.activeLightsForFloor("watchtower-f1", "watchtower", 100, getCasterPos);
  assert(lights.size() == 1);
  const LocalLight& l = lights[0];
  // Origin and facing must remain locked at cast point!
  assertAlmostEqual(l.position.x, castPos.x, 1e-3f, "Feixe de Luz position X");
  assertAlmostEqual(l.position.z, castPos.z, 1e-3f, "Feixe de Luz position Z");
  assertAlmostEqual(l.facing.x, castFacing.x, 1e-3f, "Feixe de Luz facing X");
  assertAlmostEqual(l.facing.z, castFacing.z, 1e-3f, "Feixe de Luz facing Z");
  assert(l.behind < 0.0f);  // Directional cone
}

static void testConjurerAnchoredLightStationary() {
  std::cout << "[4/11] Testing Conjurer - Luz Ancorada stationary sphere...\n";
  LightingSpellRegistry& reg = LightingSpellRegistry::get();
  reg.clear();
  reg.setLogicalMap("watchtower", 100);

  const glm::vec3 placedPoint{12.0f, 0.6f, 14.0f};
  std::string err;
  bool ok = reg.cast("anchoredLight", "conjurer1", "watchtower", "watchtower-f1", 6, placedPoint, {0, 0, 1}, 100, &err);
  assert(ok);

  auto getCasterPos = [](const std::string&) -> std::optional<glm::vec3> {
    // Conjurer walked away
    return glm::vec3{0.0f, 1.0f, 0.0f};
  };

  std::vector<LocalLight> lights = reg.activeLightsForFloor("watchtower-f1", "watchtower", 100, getCasterPos);
  assert(lights.size() == 1);
  const LocalLight& l = lights[0];
  assertAlmostEqual(l.position.x, placedPoint.x, 1e-3f, "Luz Ancorada position X");
  assertAlmostEqual(l.position.z, placedPoint.z, 1e-3f, "Luz Ancorada position Z");
  assert(l.behind > 0.0f);  // Omni sphere
}

static void testPriestLuminousHaloFollowing() {
  std::cout << "[5/11] Testing Priest/Healer - Halo Luminoso following caster...\n";
  LightingSpellRegistry& reg = LightingSpellRegistry::get();
  reg.clear();
  reg.setLogicalMap("watchtower", 100);

  std::string err;
  bool ok = reg.cast("luminousHalo", "priest1", "watchtower", "watchtower-f1", 6, {2.0f, 1.0f, 2.0f}, {0, 0, 1}, 100, &err);
  assert(ok);

  glm::vec3 priestPos{10.0f, 1.0f, 15.0f};
  auto getCasterPos = [&](const std::string& id) -> std::optional<glm::vec3> {
    if (id == "priest1") return priestPos;
    return std::nullopt;
  };

  // Step 1: at (10, 1, 15)
  std::vector<LocalLight> lights = reg.activeLightsForFloor("watchtower-f1", "watchtower", 100, getCasterPos);
  assert(lights.size() == 1);
  assertAlmostEqual(lights[0].position.x, priestPos.x, 1e-3f, "Halo X");
  assertAlmostEqual(lights[0].position.z, priestPos.z, 1e-3f, "Halo Z");

  // Step 2: priest moves to (18, 1, 22)
  priestPos = glm::vec3{18.0f, 1.0f, 22.0f};
  lights = reg.activeLightsForFloor("watchtower-f1", "watchtower", 100, getCasterPos);
  assert(lights.size() == 1);
  assertAlmostEqual(lights[0].position.x, 18.0f, 1e-3f, "Halo updated X");
  assertAlmostEqual(lights[0].position.z, 22.0f, 1e-3f, "Halo updated Z");
}

static void testTowerFloorTransitionsSameLogicalMap() {
  std::cout << "[6/11] Testing tower floor 1 & 2 transitions in same logical map...\n";
  LightingSpellRegistry& reg = LightingSpellRegistry::get();
  reg.clear();
  reg.setLogicalMap("watchtower", 200);

  // Cast all 3 spells on Floor 1
  reg.cast("arcaneBeam", "mage1", "watchtower", "watchtower-f1", 3, {5.0f, 1.2f, 5.0f}, {1, 0, 0}, 200);
  reg.cast("anchoredLight", "conjurer1", "watchtower", "watchtower-f1", 6, {8.0f, 0.6f, 8.0f}, {0, 0, 1}, 200);
  reg.cast("luminousHalo", "priest1", "watchtower", "watchtower-f1", 6, {3.0f, 1.0f, 3.0f}, {0, 0, 1}, 200);

  glm::vec3 priestPos{3.0f, 1.0f, 3.0f};
  auto getCasterPos = [&](const std::string& id) -> std::optional<glm::vec3> {
    if (id == "priest1") return priestPos;
    return std::nullopt;
  };

  // 1. On Floor 1: all 3 lights are present
  std::vector<LocalLight> f1Lights = reg.activeLightsForFloor("watchtower-f1", "watchtower", 200, getCasterPos);
  assert(f1Lights.size() == 3);

  // 2. On Floor 2: cone and sphere must NOT be present!
  // But Halo follows the priest who is now on floor 2
  priestPos = glm::vec3{3.0f, 1.0f, 3.0f};
  std::vector<LocalLight> f2Lights = reg.activeLightsForFloor("watchtower-f2", "watchtower", 210, getCasterPos);
  assert(f2Lights.size() == 1);  // Only Halo!

  // 3. Return to Floor 1 at minute 220:
  // Cone and sphere are still at origin, duration decremented by 20 min
  f1Lights = reg.activeLightsForFloor("watchtower-f1", "watchtower", 220, getCasterPos);
  assert(f1Lights.size() == 3);

  const LightSpellInstance* coneInst = reg.findCasterSpell("mage1");
  assert(coneInst != nullptr);
  assert(coneInst->minutesRemaining(220) == 40);  // 60 - 20
}

static void testLogicalMapExitTerminatesImmediately() {
  std::cout << "[7/11] Testing exit to outside logical map terminates spells immediately...\n";
  LightingSpellRegistry& reg = LightingSpellRegistry::get();
  reg.clear();
  reg.setLogicalMap("watchtower", 300);

  reg.cast("arcaneBeam", "mage1", "watchtower", "watchtower-f1", 3, {5.0f, 1.0f, 5.0f}, {1, 0, 0}, 300);
  reg.cast("anchoredLight", "conjurer1", "watchtower", "watchtower-f1", 6, {8.0f, 0.6f, 8.0f}, {0, 0, 1}, 300);
  reg.cast("luminousHalo", "priest1", "watchtower", "watchtower-f1", 6, {3.0f, 1.0f, 3.0f}, {0, 0, 1}, 300);
  assert(reg.instances().size() == 3);

  // Exit watchtower to exterior: logical map changes to "wisp-forest"
  reg.setLogicalMap("wisp-forest", 305);
  assert(reg.instances().empty());

  // Return to watchtower: old spells remain terminated!
  reg.setLogicalMap("watchtower", 310);
  assert(reg.instances().empty());
}

static void testExpirationWhileFloorUnloaded() {
  std::cout << "[8/11] Testing expiration while floor is unloaded...\n";
  LightingSpellRegistry& reg = LightingSpellRegistry::get();
  reg.clear();
  reg.setLogicalMap("watchtower", 400);

  // 60 min duration -> expires at 460
  reg.cast("arcaneBeam", "mage1", "watchtower", "watchtower-f1", 3, {5.0f, 1.0f, 5.0f}, {1, 0, 0}, 400);

  // Go to floor 2 and advance 70 minutes (minute 470)
  reg.updateTime(470);

  // Query Floor 1 lights: spell has expired
  std::vector<LocalLight> lights = reg.activeLightsForFloor("watchtower-f1", "watchtower", 470, [](const std::string&) { return std::nullopt; });
  assert(lights.empty());
  assert(reg.findCasterSpell("mage1") == nullptr);
}

static void testSaveLoadPreservation() {
  std::cout << "[9/11] Testing save/load preservation and expired filtering...\n";
  LightingSpellRegistry& reg = LightingSpellRegistry::get();
  reg.clear();
  reg.setLogicalMap("watchtower", 500);

  reg.cast("arcaneBeam", "mage1", "watchtower", "watchtower-f1", 4, {5.0f, 1.5f, 5.0f}, {1, 0, 0}, 500, nullptr, 2, 0.25f);  // T2 lv 4 -> rank 2 (90 min -> 590)
  reg.cast("anchoredLight", "conjurer1", "watchtower", "watchtower-f1", 6, {8.0f, 0.85f, 8.0f}, {0, 0, 1}, 500, nullptr, 1, 0.0f); // T3 lv 6 -> rank 1 (60 min -> 560)

  // Advance to minute 520 (20 min passed)
  reg.updateTime(520);

  nlohmann::json snap = reg.toJson();
  assert(snap.contains("instances"));
  assert(snap["instances"].size() == 2);

  // Clear and restore
  reg.clear();
  assert(reg.instances().empty());
  reg.fromJson(snap, 520);
  assert(reg.instances().size() == 2);

  const LightSpellInstance* beam = reg.findCasterSpell("mage1");
  assert(beam != nullptr);
  assert(beam->minutesRemaining(520) == 70);  // 90 - 20
  assert(beam->power == 2);
  assert(beam->look == 2);
  assertAlmostEqual(beam->groundY, 0.25f, 1e-4f, "saved groundY");
  const LightSpellInstance* anchored = reg.findCasterSpell("conjurer1");
  assert(anchored != nullptr);
  assert(anchored->power == 1);
  assert(anchored->look == 1);

  // Now restore at minute 570: anchoredLight (expired at 560) must be discarded!
  reg.clear();
  reg.fromJson(snap, 570);
  assert(reg.instances().size() == 1);
  assert(reg.findCasterSpell("mage1") != nullptr);
  assert(reg.findCasterSpell("conjurer1") == nullptr);
}

static void testCombatTurnClockAndResting() {
  std::cout << "[10/11] Testing combat turn clock (1 round = 1 min) and resting...\n";
  LightingSpellRegistry& reg = LightingSpellRegistry::get();
  reg.clear();
  reg.setLogicalMap("watchtower", 600);
  reg.cast("luminousHalo", "priest1", "watchtower", "watchtower-f1", 6, {0, 1, 0}, {0, 0, 1}, 600);

  // Simulate battle round advancement: 1 combat turn = 1 game minute
  Battle b;
  b.advanceConditionMinutes(1);
  assert(reg.findCasterSpell("priest1")->minutesRemaining(reg.currentMinute()) == 59);

  // Resting / accelerated time: 30 minutes pass
  b.advanceConditionMinutes(30);
  assert(reg.findCasterSpell("priest1")->minutesRemaining(reg.currentMinute()) == 29);
}

static void testRecastingAndSimultaneousLamps() {
  std::cout << "[11/11] Testing recasting replacement and simultaneous different casters...\n";
  LightingSpellRegistry& reg = LightingSpellRegistry::get();
  reg.clear();
  reg.setLogicalMap("watchtower", 700);

  // Mage 1 casts (learn level 3 -> 60 min)
  reg.cast("arcaneBeam", "mage1", "watchtower", "watchtower-f1", 3, {0, 1, 0}, {1, 0, 0}, 700);
  assert(reg.instances().size() == 1);
  assert(reg.findCasterSpell("mage1")->minutesRemaining(700) == 60);

  // 10 minutes pass
  reg.updateTime(710);
  assert(reg.findCasterSpell("mage1")->minutesRemaining(710) == 50);

  // Mage 1 recasts: replaces previous instance with full integral duration!
  reg.cast("arcaneBeam", "mage1", "watchtower", "watchtower-f1", 3, {1, 1, 0}, {0, 0, 1}, 710);
  assert(reg.instances().size() == 1);  // No duplicate!
  assert(reg.findCasterSpell("mage1")->minutesRemaining(710) == 60);

  // Different caster (Mage 2) casts: maintains simultaneous light!
  reg.cast("arcaneBeam", "mage2", "watchtower", "watchtower-f1", 3, {5, 1, 5}, {0, 0, 1}, 710);
  assert(reg.instances().size() == 2);
  assert(reg.findCasterSpell("mage1") != nullptr);
  assert(reg.findCasterSpell("mage2") != nullptr);

  // Check overlap intensity dampening (two overlapping lights near each other)
  std::vector<LocalLight> lights = reg.activeLightsForFloor("watchtower-f1", "watchtower", 710, [](const std::string&) { return std::nullopt; });
  assert(lights.size() == 2);
  // Intensity is softly dampened to avoid blown out colors
  const float undampedLuma = glm::length(kColorArcaneBeam * reg.findCasterSpell("mage1")->intensity);
  for (const LocalLight& l : lights) {
    assert(glm::length(l.color) < undampedLuma);
  }

  std::cout << "All 11 tests passed successfully!\n";
}

int main() {
  testPowerProgressionTable();
  testSpellPropertiesAndProgressionGrant();
  testMageArcaneBeamStationary();
  testConjurerAnchoredLightStationary();
  testPriestLuminousHaloFollowing();
  testTowerFloorTransitionsSameLogicalMap();
  testLogicalMapExitTerminatesImmediately();
  testExpirationWhileFloorUnloaded();
  testSaveLoadPreservation();
  testCombatTurnClockAndResting();
  testRecastingAndSimultaneousLamps();
  std::cout << "\n========================================\n";
  std::cout << "LIGHTING SPELLS VERIFICATION: 100% PASSED\n";
  std::cout << "========================================\n";
  return 0;
}
