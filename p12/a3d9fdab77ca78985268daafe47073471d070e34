// ACES filmic as three.js fits it (Stephen Hill's RRT + ODT fit, input scaled by 1 / 0.6): shared by the tonemap pass
// and the bloom's bright pass, so both judge "bright" on the same display values.
#ifndef EMBER_ACES_HLSLI
#define EMBER_ACES_HLSLI

float3 rrtAndOdtFit(float3 v) {
  const float3 a = v * (v + 0.0245786) - 0.000090537;
  const float3 b = v * (0.983729 * v + 0.4329510) + 0.238081;
  return a / b;
}

float3 acesFilmic(float3 color) {
  // Hue-preserving filmic tone curve (shared by tonemap and bloom): maps luminance through the filmic S-curve
  // so strong orange stays orange and strong blue stays blue without hue skew.
  color = max(color, 0.0);
  const float l = dot(color, float3(0.2126, 0.7152, 0.0722));
  if (l <= 1e-6) return 0.0;
  const float targetL = saturate(rrtAndOdtFit((l / 0.6).xxx).x);
  float3 c = color * (targetL / l);
  const float peak = max(c.r, max(c.g, c.b));
  if (peak > 1.0) {
    const float t = (1.0 - targetL) / max(peak - targetL, 1e-6);
    c = lerp(targetL.xxx, c, saturate(t));
  }
  return saturate(c);
}

#endif
