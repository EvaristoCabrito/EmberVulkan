#pragma once

// The Ember element, ours, in 3D on the effect runtime (2026-11-27, the user's technical spec for the coder, out of two reference clips:
// "Ember is not fire. No flames. It is sparks, glowing threads and soot"). Hot parts go dark red -> red -> salmon -> pale pink, never
// orange or yellow; what cools turns into thin charcoal threads. Red light + black soot is the signature.
//
// The spec's GPU particle buffer and its 16-point trail ring are this runtime's closed forms: every spark and thread has its place by its
// age alone (thrown hard, slowed by drag, then floating on a slow swirl; a thread's trail is its own place a little earlier), so a frame
// at any moment is the same frame. Everything is the Ember material (shaders/vfx.hlsl) on real meshes:
//   sparks   small ellipsoids stretched along their motion (short dashes): a pale core, a red glow, a thin dark rim;
//   threads  thin tubes through a thread's last places: a hot red head cooling into black soot behind it, eaten away through a noise;
//   the arc  the swing's body (a curved lens along the blade's path): brightest at its leading edge, streaked along the swing, breaking
//            apart into threads; it never just fades.
// The light is the scene's: a deep red point light on the blade and a low one under it (the pool on the floor).
//
//   swordAttack  an ember sword's plain blow (a weapon whose attack element is Brasa): nothing, then the charge on the blade while the
//                pose winds up (threads coiling, sparks, the light rising), the arc on the swing, the burst at its end (a spray of
//                sparks along the swing, the threads that turn into soot curls), and the sparks left floating until they die one by one;
//   hit          the blow found the body: sparks off it, then it smoulders (thin soot curls rising, a spark now and then, a weak red
//                glow pulsing) for `seconds`;
//   streak       the ranged shape: one long spark flying straight to the body, a soot trail behind it.
//
// World space (y up), one hex radius = 1. Points are pulled toward the eye so they show over the cards, as CombatFx does.

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

#include "render/Camera.h"
#include "render/VfxDraw.h"

namespace ember {

class EmberFx {
 public:
  struct Target {
    glm::vec3 feet{0.0f};
    float height = 1.8f;  // the card's height
  };

  // The striker's pose begins at `start`, its blade lands on `foe` at `impact`.
  void swordAttack(const Target& striker, const Target& foe, float start, float impact);
  // The blow landed on `body` at `at`, struck from `from` (where the striker stands); it smoulders for `seconds`.
  void hit(const Target& body, glm::vec3 from, float at, float seconds = 2.6f);
  // The ranged shape: let go at `release`, it reaches `foe` at `impact`.
  void streak(const Target& striker, const Target& foe, float release, float impact);

  // Brasa Primordial 03 (an area, the ground left in embers): threads and sparks gather in the caster's hand while embers rise from the
  // ground of every hex; at `impact` the area bursts from its middle outward (hex by hex): sprays of sparks thrown up and out, threads
  // that turn into soot curls, coals left glowing and pulsing on the ground, ash falling after. No flames. `hexes`: the aimed one first.
  void primordial(const Target& caster, const std::vector<glm::vec3>& hexes, float start, float impact);
  // Chuva de Brasas (the Arcanista's and the Necromante's T7; an area, the ground left in embers): threads and sparks gather in the
  // caster's hand, which throws embers up to the sky; from `impact` they rain on every hex for `kRainSeconds`: long red sparks falling
  // on a slant, each one bursting on the ground into a small spray and, some, a soot curl; the coals they leave glow and pulse. No flames.
  void rain(const Target& caster, const std::vector<glm::vec3>& hexes, float start, float impact);
  static constexpr float kRainSeconds = 1.1f;
  // Lança de Brasa / Brasa de Sangue (the T9 of Brasa, one foe): threads and sparks coil in the caster's hand for the whole gesture;
  // `kLanceFlight` before `impact` the lance leaves it (one long thick spark, a soot trail shed behind it) and bursts on the foe, which
  // is left smouldering (hit). `blood` (the Necromante's): first embers are drawn out of his own body into the hand, a red glow pulsing
  // on him; the lance is heavier (two more beside it) and its burst bigger. No flames.
  void lance(const Target& caster, const Target& foe, float start, float impact, bool blood);
  static constexpr float kLanceFlight = 0.24f;
  // A plain ranged blow from a staff's gem (Isolde's attack and counter): threads and sparks on `gem` from `start`, the shot (the lance
  // at a plain blow's size) leaves it at `release` and reaches `foe` at `impact`. Nothing on the body: the stage calls hit when it lands.
  void staffShot(glm::vec3 gem, const Target& caster, const Target& foe, float start, float release, float impact);
  static float lanceLead(bool blood) { return blood ? 1.4f : 1.0f; }  // the gesture, then the flight
  // The enemies' Brasa. Fagulha (T3) is streak + hit. Estouro de Brasa (T6) is a streak lobbed at the aimed hex + burst.
  // burst: at `at` the area bursts from its first hex outward, ring by ring: sprays of sparks thrown up and out, threads that turn into
  // soot curls, coals left glowing for a while; `scale` = how big (1 = the T6's). No flames. `hexes`: the aimed one first.
  void burst(const std::vector<glm::vec3>& hexes, float at, float scale = 1.0f);
  // Cataclismo de Brasa (T9): for the whole gesture sparks and threads are torn off the ground of every hex and off the caster and rise
  // into one point high over the area, a red star growing there, the caster glowing; `kLanceFlight` before `impact` the star falls as
  // three thick sparks and the area bursts twice (the second wave smaller), ash falling after.
  void cataclysm(const Target& caster, const std::vector<glm::vec3>& hexes, float start, float impact);
  static constexpr float kCataclysmLead = 1.8f;
  // The ground left in embers (a zone, standing until groundEnd): coals pulsing on every hex, a spark rising now and then, thin soot
  // curls, a low red light over the patch.
  void groundStart(int id, const std::vector<glm::vec3>& hexes, float now);
  void groundEnd(int id, float now);

  bool active(float now) const;  // something playing (a standing ground is not)
  float latestEnd() const;
  void clear() { effects_.clear(); }
  void build(float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights);

  // One spark or thread: where it is at any age (EmberFx.cpp moteAt).
  struct Mote {
    glm::vec3 from{0.0f}, vel{0.0f};
    float born = 0.0f, life = 1.0f;  // a thread's life is its glow's; its soot outlives it
    float size = 0.02f, heat = 1.0f;
    float rise = 0.0f;                // what it drifts at once the drag has stopped it (up > 0)
    float swirl = 0.1f, turn = 2.0f, phase = 0.0f;
    float floor = -1.0e9f;
    bool thread = false;
  };

 private:
  enum class Kind { Sword, Hit, Streak, Primordial, Rain, Lance, Burst, Ground };
  struct Effect {
    Kind kind = Kind::Sword;
    glm::vec3 sight{0.0f};
    float start = 0.0f, impact = 0.0f, end = 0.0f;
    uint32_t seed = 0;
    std::vector<Mote> motes;
    // Sword: the charge's blade (hilt -> tip), the swing's arc (round `centre`, in the plane of `dir` and `lift`, `radius`, a0 -> a1)
    glm::vec3 hilt{0.0f}, tip{0.0f}, centre{0.0f}, dir{0.0f, 0.0f, 1.0f}, lift{0.0f, 1.0f, 0.0f};
    float radius = 1.0f, swingAt = 0.0f, ground = 0.0f;
    // Hit: the body; Streak: hilt -> tip is its flight
    glm::vec3 body{0.0f};
    float seconds = 0.0f;
    // Primordial / Rain / Ground: the hexes (Primordial, Rain: hilt = the caster's hand, body = the area's middle, radius = its reach)
    std::vector<glm::vec3> cells;
    int id = 0;
    bool stopped = false;
    float stopAt = 0.0f;
    // Lance: hilt = the hand, tip = the foe's body, swingAt = when it leaves the hand, body = the caster's chest
    // (the Cataclismo's star is one: hilt = the point over the area, tip = the area's middle)
    bool blood = false;
    // Burst: the hexes, body = the first, radius = its reach, seconds = its scale
  };

  std::vector<Effect> effects_;
  uint32_t serial_ = 0;
};

}  // namespace ember
