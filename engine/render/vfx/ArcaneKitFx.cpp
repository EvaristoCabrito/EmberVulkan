#include "render/vfx/ArcaneKitFx.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include <glm/gtc/matrix_transform.hpp>

#include "render/vfx/ArcaneKitParts.h"

namespace ember {

using namespace arcanekit;

bool ArcaneKitFx::handles(const std::string& kind) {
  static const char* kKinds[] = {"magicMissile", "magicMissileV2", "phantasmalForce", "phantasmalForce2", "fantomForce", "witchStitch", "arcaneReflection",
                                 "globeOfInvulnerability", "cloudOfDaggers", "sacrificeBond", "detonateSummon", "nightmare", "dispelMagic", "placeSwap", "warp", "arcaneBlade", "webOfDreams"};
  return std::any_of(std::begin(kKinds), std::end(kKinds), [&](const char* k) { return kind == k; });
}

int ArcaneKitFx::tier(const std::string& kind) {
  // world/Spells.cpp's tiers
  if (kind == "magicMissile" || kind == "magicMissileV2" || kind == "phantasmalForce" || kind == "placeSwap" || kind == "arcaneBlade") return 1;
  if (kind == "webOfDreams") return 2;
  if (kind == "arcaneReflection" || kind == "dispelMagic" || kind == "warp") return 3;
  if (kind == "cloudOfDaggers" || kind == "nightmare") return 4;
  if (kind == "detonateSummon" || kind == "sacrificeBond" || kind == "globeOfInvulnerability") return 5;
  if (kind == "phantasmalForce2") return 6;
  return 0;  // the familiars' and the monsters': Força Fantasma, Costura da Bruxa
}

glm::vec3 ArcaneKitFx::colour(const std::string& kind) {
  // Each spell keeps the colour it always had; the purple ramp is the plain arcane one (the user, 2026-11-27: "use other colors not all
  // spells purple, keep og portal colors").
  if (kind == "warp") return {0.2f, 0.45f, 1.0f};                    // the first Portal's electric blue
  if (kind == "fantomForce") return {1.0f, 0.18f, 0.45f};            // red and magenta
  if (kind == "witchStitch") return {0.88f, 0.12f, 0.16f};           // the stitch's blood red
  if (kind == "arcaneReflection") return {1.0f, 0.74f, 0.26f};       // the ward's rune gold
  if (kind == "globeOfInvulnerability") return {0.3f, 0.72f, 1.0f};  // the globe's blue
  if (kind == "cloudOfDaggers") return {0.62f, 0.7f, 0.88f};         // steel
  if (kind == "dispelMagic") return {0.66f, 0.8f, 1.0f};             // pale, the magic torn off
  if (kind == "nightmare") return {0.35f, 0.27f, 0.88f};             // the nightmare's indigo
  if (kind == "sacrificeBond") return {0.85f, 0.15f, 0.25f};         // blood
  if (kind == "webOfDreams") return {0.72f, 0.62f, 1.0f};            // the silk's pale lilac
  return glm::vec3(-1.0f);                                           // the purple ramp
}

void ArcaneKitFx::cast(const std::string& kind, const Target& caster, const std::vector<Target>& targets, const std::vector<Target>& bodies, float radius, float start,
                       float release, float impact) {
  Effect e;
  e.caster = {caster.feet, bodyHeight(caster.height)};
  for (const Target& t : targets) e.targets.push_back({t.feet, bodyHeight(t.height)});
  for (const Target& t : bodies) e.bodies.push_back({t.feet, bodyHeight(t.height)});
  e.tier = tier(kind), e.scale = tierScale(e.tier), e.radius = radius;
  e.start = std::min(start, impact - 0.05f), e.release = std::clamp(release, e.start, impact), e.impact = impact;
  e.seed = 0xa5c1u + 7919u * ++serial_;
  e.colour = colour(kind);
  if (kind == "magicMissile" || kind == "magicMissileV2") e.recipe = Recipe::Bolt, e.end = impact + 0.9f;
  else if (kind == "phantasmalForce" || kind == "phantasmalForce2" || kind == "fantomForce" || kind == "witchStitch") e.recipe = Recipe::Seize, e.end = impact + 0.7f;
  else if (kind == "sacrificeBond") e.recipe = Recipe::Bond, e.end = impact + 1.1f;
  else if (kind == "detonateSummon" || kind == "nightmare" || kind == "dispelMagic" || kind == "webOfDreams") e.recipe = Recipe::Blast, e.end = impact + 1.3f;
  else if (kind == "placeSwap") e.recipe = Recipe::Swap, e.end = impact + 1.0f;
  else if (kind == "warp") e.recipe = Recipe::Gate, e.end = impact + 1.1f;
  else if (kind == "arcaneBlade") e.recipe = Recipe::Blade, e.end = impact + 0.7f;
  else e.recipe = Recipe::Ward, e.end = impact + 1.0f;
  if ((e.recipe == Recipe::Bolt || e.recipe == Recipe::Seize || e.recipe == Recipe::Blade) && e.targets.empty()) return;
  if (e.recipe == Recipe::Swap && e.targets.size() < 2) return;
  effects_.push_back(std::move(e));
}

void ArcaneKitFx::plainBolt(const Target& caster, const Target& foe, float start, float release, float impact) {
  Effect e;
  e.caster = {caster.feet, bodyHeight(caster.height)};
  e.targets.push_back({foe.feet, bodyHeight(foe.height)});
  e.tier = 0, e.scale = kPlainScale, e.radius = 1.0f;
  e.start = std::min(start, impact - 0.05f), e.release = std::clamp(release, e.start, impact), e.impact = impact;
  e.seed = 0xa5c1u + 7919u * ++serial_;
  e.colour = glm::vec3(-1.0f);  // the purple ramp, the plain arcane
  e.recipe = Recipe::Bolt, e.end = impact + 0.9f;
  effects_.push_back(std::move(e));
}

bool ArcaneKitFx::active(float now) const {
  return std::any_of(effects_.begin(), effects_.end(), [&](const Effect& e) { return e.end > now; });
}
float ArcaneKitFx::latestEnd() const {
  float end = -1.0f;
  for (const Effect& e : effects_) end = std::max(end, e.end);
  return end;
}

void ArcaneKitFx::build(float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) {
  std::erase_if(effects_, [&](const Effect& e) { return e.end <= now; });
  if (effects_.empty()) return;
  const Parts parts = begin(frame, camera.position);
  for (const Effect& e : effects_) {
    if (now < e.start) continue;
    const Parts p = e.colour.x < 0.0f ? parts : parts.in(e.colour);
    switch (e.recipe) {
      case Recipe::Bolt: bolt(e, now, p, lights); break;
      case Recipe::Seize: seize(e, now, p, lights); break;
      case Recipe::Ward:
      case Recipe::Bond: ward(e, now, p, lights); break;
      case Recipe::Blast: blast(e, now, p, lights); break;
      case Recipe::Swap: swap(e, now, p, lights); break;
      case Recipe::Gate: gate(e, now, p, lights); break;
      case Recipe::Blade: blade(e, now, p, lights); break;
    }
  }
}

// Míssil Mágico.
void ArcaneKitFx::bolt(const Effect& e, float now, const Parts& p, std::vector<VfxLight>& lights) const {
  const float s = e.scale, t = now - e.start, seed = hash01(e.seed, 0, 9) * 10.0f;
  const Target& foe = e.targets.front();
  const glm::vec3 chest = foe.feet + kUp * (foe.height * 0.55f);
  glm::vec3 way = chest - (e.caster.feet + kUp * (e.caster.height * 0.6f));
  const float dist = std::max(glm::length(way), 0.01f);
  way /= dist;
  const glm::vec3 hand = e.caster.feet + kUp * (e.caster.height * 0.6f) + way * std::min(0.55f, dist * 0.4f);
  const glm::vec3 sight = e.caster.feet;
  const float knot = 0.15f * s;
  if (now < e.release) {
    // the runes turn in front of the hand, the knot of energy grows inside them and stalls
    const float gather = ease(e.start, e.release, now);
    const glm::vec3 at0 = pulled(hand, p.eye, kPull);
    p.runes(at0, way, 0.36f * s * (1.25f - 0.25f * gather), 0.16f * s, 0.6f, t, 0.95f, 1.0f - ease(e.start, e.start + (e.release - e.start) * 0.5f, now), seed, sight);
    p.shell(at0, glm::vec3(knot * gather), t, 1.3f, 0.9f, 0.0f, seed, sight);
    lights.push_back({hand, p.light, 1.0f + 3.0f * gather * s, 2.2f});
    return;
  }
  const float age = now - e.impact;
  if (age < 0.0f) {
    // the flight: the knot, a tight spiral, the trail behind it
    const float f = (now - e.release) / std::max(e.impact - e.release, 1e-3f);
    const glm::vec3 side = glm::normalize(glm::cross(way, kUp) + glm::vec3(1e-4f, 0.0f, 0.0f)), over = glm::cross(side, way);
    const float turn = f * dist * 1.6f + seed, wide = 0.07f * s * std::sin(kPi * f);
    const glm::vec3 head = hand + (chest - hand) * f + (side * std::cos(turn) + over * std::sin(turn)) * wide;
    const glm::vec3 at0 = pulled(head, p.eye, kPull);
    const float tail = std::min(1.9f * s, glm::length(head - hand));
    p.trail(at0 - way * tail, at0 + way * (knot * 0.5f), knot * 0.9f, t, 0.95f, 0.0f, seed, sight);
    p.shell(at0, glm::vec3(knot * 0.9f, knot * 0.9f, knot * 0.9f), t, 1.6f, 1.0f, 0.0f, seed, sight);
    // the runes it left at the hand are eaten away
    p.runes(pulled(hand, p.eye, kPull), way, 0.36f * s * (1.0f + 0.5f * f), 0.16f * s, 0.6f, t, 0.9f, ease(e.release, e.release + 0.25f, now), seed, sight);
    lights.push_back({head, p.light, 4.0f * s, 2.4f});
    return;
  }
  // on the body: a ring of energy across the flight, a shell eaten away, shards
  const glm::vec3 at0 = pulled(chest, p.eye, kPull);
  p.wave(at0, way, (0.2f + 0.75f * easeOut(0.0f, 0.5f, age)) * s, 1.3f * s, t, 1.0f - ease(0.2f, 0.7f, age), ease(0.25f, 0.7f, age) * 0.8f, seed, foe.feet);
  p.shell(at0, glm::vec3((0.2f + 0.45f * easeOut(0.0f, 0.35f, age)) * s), t, 1.6f, 0.9f, ease(0.0f, 0.45f, age), seed + 1.0f, foe.feet);
  p.shards(chest, 5 + 2 * e.tier, age, 1.2f * s, 0.07f * s, foe.height * 0.8f, e.seed, t, foe.feet);
  lights.push_back({chest, p.light, 9.0f * s * (1.0f - ease(0.0f, 0.5f, age)), 2.6f});
}

// Força Fantasmagórica (I, II), Força Fantasma, Costura da Bruxa.
void ArcaneKitFx::seize(const Effect& e, float now, const Parts& p, std::vector<VfxLight>& lights) const {
  const float s = e.scale, t = now - e.start, seed = hash01(e.seed, 0, 9) * 10.0f;
  const Target& foe = e.targets.front();
  const float h = foe.height, k = std::clamp(h / 2.0f, 0.7f, 1.4f) * s;
  const glm::vec3 base = pulled(foe.feet, p.eye, kPull), chest = foe.feet + kUp * (h * 0.5f);
  const float gather = ease(e.start, e.impact, now), age = now - e.impact, after = std::max(age, 0.0f);
  const float lead = e.impact - e.start;
  // the runes: one closes under the foe, one over its head, turning against each other; on the beat both fall in to the chest
  for (int i = 0; i < 2; ++i) {
    const float side = i == 0 ? 1.0f : -1.0f;
    const float r = glm::mix(1.1f, 0.6f, gather) * k * (1.0f - 0.6f * ease(0.0f, 0.3f, after));
    const float y = glm::mix(i == 0 ? 0.14f : h * 1.08f, h * 0.5f, ease(0.0f, 0.3f, after));
    const float gone = age < 0.0f ? 1.0f - ease(e.start, e.start + lead * 0.45f, now) : ease(0.15f, 0.55f, age);
    p.runes(base + kUp * y, kUp, r, 0.24f * k, side * 0.5f, t, 0.95f, gone, seed + static_cast<float>(i), foe.feet);
  }
  // the wall of energy between them: it burns in, tightens, then folds in on the body and is gone
  {
    const float r = glm::mix(0.8f, 0.5f, gather) * k * (1.0f - 0.55f * ease(0.0f, 0.3f, after));
    const float gone = age < 0.0f ? 1.0f - 0.9f * ease(e.start + lead * 0.2f, e.impact, now) : 0.1f + 0.9f * ease(0.05f, 0.5f, age);
    p.wall(base, r, h * 1.05f, t, 1.1f + 1.2f * (1.0f - ease(0.0f, 0.3f, after)) * (age >= 0.0f ? 1.0f : 0.0f), 0.8f, gone, seed, foe.feet);
  }
  if (age >= 0.0f) {
    p.wave(pulled(chest, p.eye, kPull), kUp, (0.25f + 0.7f * easeOut(0.0f, 0.5f, age)) * k, 1.2f * k, t, 1.0f - ease(0.2f, 0.65f, age), ease(0.25f, 0.65f, age) * 0.8f, seed, foe.feet);
    p.shards(chest, 4 + 2 * e.tier, age, 1.0f * k, 0.065f * k, h * 0.7f, e.seed, t, foe.feet);
  }
  const float light = age < 0.0f ? 1.0f + 4.0f * gather : 9.0f * (1.0f - ease(0.0f, 0.5f, age));
  if (light > 0.01f) lights.push_back({chest, p.light, light * s, 2.6f * k});
}

// Reflexo Arcano, Globo de Invulnerabilidade (its cast), Nuvem de Adagas (what comes before the daggers); Elo de Sacrifício adds a
// trail of energy to every summon.
void ArcaneKitFx::ward(const Effect& e, float now, const Parts& p, std::vector<VfxLight>& lights) const {
  const float s = e.scale, t = now - e.start, seed = hash01(e.seed, 0, 9) * 10.0f;
  const float h = e.caster.height, k = std::clamp(h / 2.0f, 0.7f, 1.4f) * s;
  const glm::vec3 feet = e.caster.feet, chest = feet + kUp * (h * 0.5f);
  const float gather = ease(e.start, e.impact, now), age = now - e.impact, after = std::max(age, 0.0f);
  const float swell = 1.0f + 0.3f * easeOut(0.0f, 0.6f, after);
  const glm::vec3 centre = pulled(chest, p.eye, kPull);
  // the shell round the caster: it burns in, flares on the beat, and is eaten away
  p.shell(centre, glm::vec3(0.62f * k, h * 0.6f, 0.62f * k) * swell, t, 0.9f + 1.4f * (age >= 0.0f ? 1.0f - ease(0.0f, 0.35f, age) : 0.0f), 0.7f,
          age < 0.0f ? 1.0f - 0.85f * gather : 0.15f + 0.85f * ease(0.1f, 0.9f, age), seed, feet);
  // the runes at its waist, and a second band at its feet turning the other way
  for (int i = 0; i < 2; ++i) {
    const float side = i == 0 ? 1.0f : -1.0f;
    const float y = (i == 0 ? h * 0.5f : 0.16f) + (i == 0 ? h * 0.3f : 0.0f) * easeOut(0.0f, 0.7f, after);
    const float r = glm::mix(1.2f, 0.7f, gather) * k * (1.0f + (i == 0 ? 0.5f : 0.9f) * easeOut(0.0f, 0.7f, after));
    p.runes(pulled(feet + kUp * y, p.eye, kPull), kUp, r, 0.22f * k, side * 0.45f, t, 0.95f, age < 0.0f ? 1.0f - ease(e.start, e.start + (e.impact - e.start) * 0.5f, now) : ease(0.2f, 0.9f, age),
            seed + static_cast<float>(i), feet);
  }
  if (age >= 0.0f) p.wave(pulled(feet + kUp * 0.12f, p.eye, kGroundPull), kUp, (0.4f + 1.1f * easeOut(0.0f, 0.6f, age)) * k, 1.3f * k, t, 1.0f - ease(0.2f, 0.8f, age), ease(0.3f, 0.8f, age) * 0.8f, seed, feet);
  if (e.recipe == Recipe::Bond) {
    // the bond: a trail of energy from the caster to every summon once the shell stands, runes at each one's feet
    for (size_t i = 0; i < e.targets.size(); ++i) {
      const Target& summon = e.targets[i];
      const glm::vec3 to = summon.feet + kUp * (summon.height * 0.5f);
      const float reach = ease(e.start + (e.impact - e.start) * 0.3f, e.impact, now), fi = static_cast<float>(i);
      const float gone = age < 0.0f ? 0.0f : ease(0.3f, 1.0f, age);
      p.trail(pulled(chest, p.eye, kPull), pulled(chest + (to - chest) * reach, p.eye, kPull), 0.09f * s, t, 0.9f, gone, seed + fi, feet);
      p.runes(pulled(summon.feet + kUp * 0.16f, p.eye, kPull), kUp, 0.55f * k, 0.2f * k, 0.4f, t, 0.9f * reach, gone, seed + 2.0f + fi, summon.feet);
      if (age >= 0.0f) lights.push_back({to, p.light, 5.0f * s * (1.0f - ease(0.0f, 0.6f, age)), 2.2f});
    }
  }
  const float light = age < 0.0f ? 1.0f + 3.0f * gather : 8.0f * (1.0f - ease(0.0f, 0.6f, age));
  if (light > 0.01f) lights.push_back({chest, p.light, light * s, 2.8f * k});
}

// Detonar Invocação, Pesadelo, Dissipar Magia.
void ArcaneKitFx::blast(const Effect& e, float now, const Parts& p, std::vector<VfxLight>& lights) const {
  const float s = e.scale, t = now - e.start, seed = hash01(e.seed, 0, 9) * 10.0f;
  const Target& mid = e.targets.empty() ? e.caster : e.targets.front();
  const float R = std::max(e.radius, 1.2f);
  const glm::vec3 centre = mid.feet, heart = centre + kUp * (0.5f * s + 0.25f);
  const float gather = ease(e.start, e.impact, now), age = now - e.impact, after = std::max(age, 0.0f);
  const float spread = easeOut(0.0f, 0.45f, after);
  // the runes close in over the area, low over the ground; on the beat they run back out to its edge
  for (int i = 0; i < 2; ++i) {
    const float side = i == 0 ? 1.0f : -1.0f;
    const float r = age < 0.0f ? glm::mix(R, R * (i == 0 ? 0.55f : 0.3f), gather) : glm::mix(R * (i == 0 ? 0.55f : 0.3f), R, spread);
    p.runes(pulled(centre + kUp * (0.18f + 0.1f * static_cast<float>(i)), p.eye, kGroundPull), kUp, r, 0.26f * s, side * 0.3f, t, 0.9f,
            age < 0.0f ? 1.0f - ease(e.start, e.start + (e.impact - e.start) * 0.5f, now) : ease(0.3f, 1.0f, age), seed + static_cast<float>(i), centre);
  }
  // the energy swelling at the middle, then the shell running out to the edge and eaten away
  if (age < 0.0f) {
    const float r = (0.18f + 0.3f * gather) * s;
    p.shell(pulled(heart, p.eye, kPull), glm::vec3(r), t, 1.2f + 0.6f * gather, 0.9f, 1.0f - gather, seed, centre);
  } else {
    const float r = glm::mix(0.5f * s, R, spread);
    p.shell(heart, glm::vec3(r, r * 0.55f, r), t, 1.5f, 0.75f, ease(0.05f, 0.75f, age), seed, centre);
    for (int i = 0; i < 2; ++i) {
      const float a = age - 0.1f * static_cast<float>(i);
      if (a < 0.0f || a > 0.95f) continue;
      const float r2 = glm::mix(0.4f, R * (1.0f - 0.12f * static_cast<float>(i)), easeOut(0.0f, 0.55f, a));
      p.wave(pulled(centre + kUp * 0.12f, p.eye, kGroundPull), kUp, r2, 1.5f * s, t, 1.0f - ease(0.3f, 0.95f, a), ease(0.4f, 0.95f, a) * 0.8f, seed + static_cast<float>(i), centre);
    }
    p.shards(heart, 8 + 3 * e.tier, age, R * 0.85f, 0.08f * s, 1.6f * s, e.seed, t, centre);
    // every body the wave reaches flares as it passes
    for (size_t i = 0; i < e.bodies.size(); ++i) {
      const Target& b = e.bodies[i];
      const float reachAt = 0.45f * std::clamp(glm::length(b.feet - centre) / R, 0.0f, 1.0f), a = age - reachAt;
      if (a < 0.0f || a > 0.7f) continue;
      const glm::vec3 chest = b.feet + kUp * (b.height * 0.5f);
      const float k = std::clamp(b.height / 2.0f, 0.7f, 1.4f);
      p.wave(pulled(chest, p.eye, kPull), kUp, (0.25f + 0.5f * easeOut(0.0f, 0.5f, a)) * k, 1.1f * s, t, 1.0f - ease(0.2f, 0.7f, a), ease(0.3f, 0.7f, a) * 0.8f,
             seed + 3.0f + static_cast<float>(i), b.feet);
      lights.push_back({chest, p.light, 5.0f * s * (1.0f - ease(0.0f, 0.5f, a)), 2.2f});
    }
  }
  const float light = age < 0.0f ? 1.5f + 5.0f * gather : 13.0f * (1.0f - ease(0.0f, 0.6f, age)) + 2.0f * (1.0f - ease(0.6f, 1.3f, age));
  if (light > 0.01f) lights.push_back({heart, p.light, light * s, std::max(3.0f, R)});
}

// Troca de Lugar.
void ArcaneKitFx::swap(const Effect& e, float now, const Parts& p, std::vector<VfxLight>& lights) const {
  const float s = e.scale, t = now - e.start, seed = hash01(e.seed, 0, 9) * 10.0f;
  const float finish = e.impact + 0.42f;  // the bodies change places from the beat until then
  const float in = ease(e.start, e.impact, now), out = ease(finish, finish + 0.5f, now);
  glm::vec3 chests[2];
  for (int i = 0; i < 2; ++i) {
    const Target& b = e.targets[static_cast<size_t>(i)];
    const float k = std::clamp(b.height / 2.0f, 0.7f, 1.4f) * s, fi = static_cast<float>(i);
    const glm::vec3 base = pulled(b.feet, p.eye, kPull);
    chests[i] = b.feet + kUp * (b.height * 0.5f);
    p.wall(base, 0.55f * k, b.height * 1.05f, t, 1.2f, 0.8f, std::max(1.0f - in, out), seed + fi, b.feet);
    p.runes(base + kUp * 0.16f, kUp, 0.62f * k, 0.22f * k, i == 0 ? 0.5f : -0.5f, t, 0.95f, std::max(1.0f - in, out), seed + 2.0f + fi, b.feet);
    if (now >= finish) p.wave(pulled(b.feet + kUp * 0.12f, p.eye, kGroundPull), kUp, (0.4f + 0.8f * easeOut(finish, finish + 0.5f, now)) * k, 1.2f * k, t, 1.0f - out, out * 0.8f, seed + fi, b.feet);
    lights.push_back({chests[i], p.light, (2.0f + 5.0f * in) * (1.0f - out) * s, 2.4f});
  }
  // the trail joining them while they cross
  if (now >= e.impact - 0.1f && out < 1.0f) {
    const glm::vec3 a = pulled(chests[0], p.eye, kPull), b = pulled(chests[1], p.eye, kPull);
    p.trail(a, b, 0.1f * s, t, 0.9f * ease(e.impact - 0.1f, e.impact + 0.1f, now), out, seed, e.targets[0].feet);
    p.trail(b, a, 0.1f * s, t + 2.0f, 0.9f * ease(e.impact - 0.1f, e.impact + 0.1f, now), out, seed + 5.0f, e.targets[1].feet);
  }
}

// Portal.
void ArcaneKitFx::gate(const Effect& e, float now, const Parts& p, std::vector<VfxLight>& lights) const {
  const float s = e.scale, t = now - e.start, seed = hash01(e.seed, 0, 9) * 10.0f;
  const float open = easeOut(e.start, e.impact, now), close = ease(e.impact + 0.45f, e.end, now);
  const float gone = std::max(1.0f - ease(e.start, e.start + (e.impact - e.start) * 0.7f, now), close);
  const std::vector<Target> own{e.caster};
  const std::vector<Target>& spots = e.targets.empty() ? own : e.targets;
  for (size_t i = 0; i < spots.size(); ++i) {
    const Target& spot = spots[i];
    const float fi = static_cast<float>(i), r = 1.3f * s * (0.25f + 0.75f * open) * (1.0f - 0.5f * close);
    const float wide = r * 0.62f;  // an upright oval, as the first Portal's
    const glm::vec3 mid = spot.feet + kUp * (1.3f * s + 0.1f);
    glm::vec3 toEye = p.eye - mid;
    toEye.y = 0.0f;
    toEye = glm::dot(toEye, toEye) > 1e-6f ? glm::normalize(toEye) : glm::vec3(0.0f, 0.0f, 1.0f);
    const glm::vec3 at0 = pulled(mid, p.eye, kPull);
    // the lens of energy inside the gate, the ring round it, the runes turning round the ring
    const glm::mat4 stand = facing(at0, toEye);
    p.draw(p.sphere, p.sphereCount, stand * glm::scale(glm::mat4(1.0f), {wide * 0.94f, r * 0.1f, r * 0.94f}), kBody, t, 1.25f, 0.9f, {2.0f, 2.0f}, -0.35f, seed + fi, 0.22f, 0.3f, gone,
           spot.feet);
    p.draw(p.ring, p.ringCount, stand * glm::scale(glm::mat4(1.0f), {wide, 1.5f * s, r}), kTrail, t, 1.6f, 1.0f, {4.0f, 1.0f}, 1.4f, seed + fi, 0.06f, 0.0f, gone * 0.9f, spot.feet);
    p.draw(p.band, p.bandCount, stand * glm::scale(glm::mat4(1.0f), {wide * 1.16f, 0.2f * s, r * 1.1f}), kRunes, t, 1.4f, 0.9f, {2.0f, 1.0f}, 0.35f, seed + 2.0f + fi, 0.0f, 0.0f, gone,
           spot.feet);
    if (now >= e.impact) p.shards(mid, 6, now - e.impact, 1.1f * s, 0.06f * s, 1.4f, e.seed + static_cast<uint32_t>(i), t, spot.feet);
    lights.push_back({mid, p.light, (2.0f + 6.0f * open) * (1.0f - close) * s, 3.0f});
  }
}

// Lâmina Arcana: the light on the blade before the blow.
void ArcaneKitFx::blade(const Effect& e, float now, const Parts& p, std::vector<VfxLight>& lights) const {
  const float s = e.scale, t = now - e.start, seed = hash01(e.seed, 0, 9) * 10.0f;
  const Target& foe = e.targets.front();
  const float h = e.caster.height, k = std::clamp(h / 2.0f, 0.7f, 1.4f) * s;
  glm::vec3 flat = foe.feet - e.caster.feet;
  flat.y = 0.0f;
  flat = glm::dot(flat, flat) > 1e-6f ? glm::normalize(flat) : glm::vec3(0.0f, 0.0f, 1.0f);
  const glm::vec3 along = glm::normalize(flat * 0.85f - kUp * 0.2f);
  const glm::vec3 hand = pulled(e.caster.feet + kUp * (h * 0.5f) + flat * (0.3f * k), p.eye, kPull);
  const float gather = ease(e.start, e.impact, now), age = now - e.impact, fade = ease(0.0f, 0.25f, std::max(age, 0.0f));
  // the runes round the weapon hand and the trail along the blade, growing as the blow comes
  p.runes(hand, along, 0.24f * k, 0.12f * k, 0.7f, t, 0.95f, std::max(1.0f - ease(e.start, e.start + (e.impact - e.start) * 0.5f, now), fade), seed, e.caster.feet);
  p.trail(hand, hand + along * (0.7f * k * (0.3f + 0.7f * gather)), 0.07f * k, t, 0.95f * gather, fade, seed, e.caster.feet);
  if (age >= 0.0f) {
    const glm::vec3 chest = foe.feet + kUp * (foe.height * 0.5f);
    p.wave(pulled(chest, p.eye, kPull), along, (0.15f + 0.45f * easeOut(0.0f, 0.4f, age)) * k, 1.1f * k, t, 1.0f - ease(0.15f, 0.55f, age), ease(0.2f, 0.55f, age) * 0.8f, seed, foe.feet);
    p.shards(chest, 5, age, 0.8f * k, 0.055f * k, foe.height * 0.5f, e.seed, t, foe.feet);
    lights.push_back({chest, p.light, 6.0f * s * (1.0f - ease(0.0f, 0.4f, age)), 2.2f});
  }
  lights.push_back({hand, p.light, (1.0f + 3.0f * gather) * (1.0f - fade) * s, 2.0f});
}

}  // namespace ember
