#pragma once

// The darkness spells, ours, in 3D on the effect runtime (2026-11-27, the user's brief on darkness: black that covers, never
// adds; eaten away through a noise; dark fragments drifting in and out; a thin coloured rim, the core staying black; light
// stolen from the scene round it; space pulled inward; slow, creeping, tendrils that reach out and retract). Everything is the
// Darkness material (shaders/vfx.hlsl) on real meshes: bodies (spheres, facetted blades, bands), tendrils (tubes built along a
// path each frame), fragments (instanced facetted shards) and shells that steal the light behind them. The rim is deep violet;
// the blood spells' is a sick red; the bones' bone white; the souls' pale.
//
// Each spell is the second version of its own (the first stays, the enemies'):
//   Mark        Marca da Ruína (one foe, marked): black gathers in the hand and flies, a tendril trailing; it closes on the chest
//               as a knot of black with three bands turning round it, and stays there a while;
//   Lance       Lança de Ossos (a line): a black lance edged in bone flies down the whole line, two tendrils winding behind it;
//               splinters at every body it runs through, and it bursts at the line's far end;
//   Drain       Dreno de Vida (one foe, the caster healed): three tendrils reach out of the caster's hand, take hold of the foe's
//               chest and pull, drops running back along them; black swells in the hand; they retract;
//   ShroudCast  Mortalha de Sombras' cast: a dome of black comes up over the area and is eaten away (the field follows);
//   ShroudZone  ... and its field: low black smoke creeping over every hex and the area's light stolen, for as long as the rules
//               keep it;
//   Hemorrhage  Hemorragia (one foe, bleeding): a black blade cuts across the body, the gash stays, drops and thin tendrils run
//               down to the feet;
//   Silence     Silêncio Profano (an area): the area's light goes, a black band runs out over the ground, and a band closes
//               round the head of everyone standing there;
//   Decay       Maldição da Decadência (one foe, wasting): tendrils come up out of the ground and climb round the body, fragments
//               falling from its head to its feet; they let go and sink back;
//   Harvest     Colheita de Almas (an area, the caster fed): two scythes of black sweep round the area; out of every body struck a
//               pale soul flies to the caster's hand, a tendril behind it;
//   Void        Vazio Devorador (one foe): a point of black swells over the body, tendrils reaching out of it and drawing back,
//               fragments falling in, the light round it gone; then it folds in on itself and throws its fragments out.
//
// World space (y up), one hex radius = 1. The hit lands at `impact`.

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

#include "render/Camera.h"
#include "render/VfxDraw.h"

namespace ember {

class DarknessSpell {
 public:
  enum class Style { Mark, Lance, Drain, ShroudCast, ShroudZone, Hemorrhage, Silence, Decay, Harvest, Void };
  struct Target {
    glm::vec3 feet{0.0f};
    float height = 0.0f;  // the body's card height; 0 = an empty hex
  };
  // The caster's feet and card height; what the rules strike (an area: its aimed hex first); the cast gathers from `start` and
  // lands at `impact`. A ShroudZone has no caster: it starts at `start` and stands until stop().
  DarknessSpell(Style style, glm::vec3 casterFeet, float casterHeight, std::vector<Target> targets, float start, float impact, uint32_t seed);

  float end() const { return end_; }
  bool done(float now) const { return now >= end_; }
  bool standing() const { return style_ == Style::ShroudZone && !stopped_; }  // a field the rules still keep (not "playing")
  void stop(float now);  // the field's end: it is eaten away from `now`
  int id = 0;            // a ShroudZone's zone

  void build(float now, const Camera& camera, VfxFrame& frame, std::vector<VfxLight>& lights) const;

 private:
  Style style_;
  glm::vec3 feet_{0.0f}, hand_{0.0f}, centre_{0.0f};
  float start_ = 0.0f, impact_ = 0.0f, end_ = 0.0f, radius_ = 1.0f, stopAt_ = 0.0f;
  bool stopped_ = false;
  std::vector<Target> targets_;
  uint32_t seed_ = 0;
};

}  // namespace ember
