#pragma once

#include <cstdint>

#include <glm/glm.hpp>

namespace ember {

// One sprite card to draw this frame. Matches SpriteInstance in shaders/sprites.hlsl (80 bytes).
struct SpriteInstance {
  glm::vec3 origin;  // world position of the trimmed picture's bottom centre
  float width;       // world size of the trimmed picture
  float height;
  uint32_t textureIndex;
  uint32_t layer;    // frame
  uint32_t flags;    // kSprite*
  glm::vec2 uvScale;
  glm::vec2 right{0.0f};      // the card's horizontal axis (x, z); zero = face the camera
  glm::vec3 emitColor{0.0f};  // painted light (a flame): the colour its pixels are close to, linear
  float emitLevel = 0.0f;     // 0 = nothing glows; Ember FLAME_EMIT = 2.5 at full flicker
  glm::vec3 emitAt{0.0f};     // where the light sits on the card (texture u, v); z: texture u -> card heights
  float emitScaleV = 0.0f;    // texture v -> card heights (the glow's radius is 0.1 card heights)
  // With kSpriteNormalMap: the art's normal map (the clip's "<clip>~n" twin, the same layout and frames; red right, green up,
  // blue toward the viewer), lighting each pixel instead of the card's one tilted normal (sprites.hlsl)
  uint32_t normalTexture = 0;
  uint32_t pad[3]{};
};
static_assert(sizeof(SpriteInstance) == 96);

inline constexpr uint32_t kSpriteMirrored = 1;
inline constexpr uint32_t kSpriteLit = 2;    // lit by the scene (lighting.hlsli; Ember's card model)
inline constexpr uint32_t kSpriteFront = 4;  // a unit: drawn 1.2 units nearer the camera in depth only
inline constexpr uint32_t kSpriteCastsShadow = 8;  // drawn into the sun's card shadow map
inline constexpr uint32_t kSpriteFlat = 16;  // lies flat facing up, its top toward -z (the 2D view, Tática)
// With kSpriteFront: no architecture wall beside the unit, so it slides only 0.25 nearer (sprites_standing; the Inn's cards ignore it)
inline constexpr uint32_t kSpriteFrontNear = 32;
// A moving unit (walking, leaping, path): gets visual preference over standing cards (stay in front layer)
inline constexpr uint32_t kSpriteMoving = 64;
// The card carries its art's normal map (normalTexture; the user, 2026-11-30, the Chain-Bound Penitent's Hydra sheets)
inline constexpr uint32_t kSpriteNormalMap = 128;
// Bits 24..31: how far the card has faded out, 0..255 (a fallen unit; sprites_standing only, the Inn's cards ignore it)
inline constexpr uint32_t kSpriteFadeShift = 24;

}  // namespace ember
