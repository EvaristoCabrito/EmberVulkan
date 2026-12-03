// HDR scene colour -> display. ACES filmic as three.js fits it (Stephen Hill's RRT + ODT fit, input scaled by
// exposure / 0.6), so EmberEngine compares like for like with Ember's prototype (the colour floor); the
// film look is tuned later. Exposure itself lives in the lights (lighting.hlsli); push.exposure is 1.
#include "common.hlsli"
#include "aces.hlsli"

struct Push {
  uint source;
  uint samplerIndex;
  float exposure;
  float bloom;  // Ember's full-scene bloom strength (the map's bloomIntensity); 0 = none
  uint bloomTexture;  // the bloom pyramid (shaders/bloom.hlsl): level 0 holds the finished bloom
  uint glareTexture;  // the sun's glare and rays (shaders/sunglare.hlsl, half resolution); kNoTexture = none
  uint depthTexture;  // reversed-Z scene depth for selective focus (tilt-shift DoF); kNoTexture = off
  float dofFocusDist;
  float dofStrength;
  float dofNearPlane;
};
[[vk::push_constant]] Push push;

FullscreenOut VSMain(uint id : SV_VertexID) {
  return fullscreenTriangle(id);
}

float3 linearToSrgb(float3 c) {
  return select(c <= 0.0031308, c * 12.92, 1.055 * pow(c, 1.0 / 2.4) - 0.055);
}

// Ember's bloom, built by bloom.hlsl as a mip pyramid; level 0 (half resolution) is sampled bilinearly here.
float3 bloomAt(float2 uv) {
  return push.bloomTexture != 0xFFFFFFFFu ? gTextures[push.bloomTexture].SampleLevel(gSamplers[push.samplerIndex], uv, 0).rgb
                                          : float3(0.0, 0.0, 0.0);
}

float depthToDist(float2 uv) {
  const float raw = gTextures[push.depthTexture].SampleLevel(gSamplers[push.samplerIndex], uv, 0).r;
  return raw > 1e-5 ? push.dofNearPlane / raw : 500.0;
}

float3 sampleDofHdr(float2 uv) {
  const float3 center = gTextures[push.source].SampleLevel(gSamplers[push.samplerIndex], uv, 0).rgb;
  if (push.depthTexture == 0xFFFFFFFFu || push.dofStrength <= 0.001 || push.dofFocusDist <= 0.01) return center;
  const float centerDist = depthToDist(uv);
  const float coc = saturate(abs(centerDist - push.dofFocusDist) / max(push.dofFocusDist * 0.6, 2.5)) * push.dofStrength;
  if (coc <= 0.01) return center;
  static const float2 kPoisson[8] = {
    float2(-0.7071, -0.7071), float2(0.0, -1.0), float2(0.7071, -0.7071), float2(1.0, 0.0),
    float2(0.7071, 0.7071), float2(0.0, 1.0), float2(-0.7071, 0.7071), float2(-1.0, 0.0),
  };
  const float2 radius = float2(0.0045, 0.0080) * coc;
  float3 sum = center;
  float weight = 1.0;
  [unroll] for (int i = 0; i < 8; ++i) {
    const float2 tapUv = clamp(uv + kPoisson[i] * radius, 0.001, 0.999);
    const float tapDist = depthToDist(tapUv);
    const float tapCoc = saturate(abs(tapDist - push.dofFocusDist) / max(push.dofFocusDist * 0.6, 2.5)) * push.dofStrength;
    const float w = tapDist >= centerDist - 1.0 ? 1.0 : saturate(tapCoc * 2.0);
    sum += gTextures[push.source].SampleLevel(gSamplers[push.samplerIndex], tapUv, 0).rgb * w;
    weight += w;
  }
  return sum / weight;
}

float4 PSMain(FullscreenOut i) : SV_Target0 {
  const float3 hdr = push.exposure < 0.0
      ? gTextures[push.source].SampleLevel(gSamplers[push.samplerIndex], i.uv, 0).rgb
      : sampleDofHdr(i.uv);
  if (push.exposure < 0.0) return float4(hdr, 1.0);  // debug views: values written as they are
  float3 c = hdr * push.exposure;
  if (push.bloom > 0.0) c += bloomAt(i.uv) * push.bloom;
  if (push.glareTexture != 0xFFFFFFFFu) c += gTextures[push.glareTexture].SampleLevel(gSamplers[push.samplerIndex], i.uv, 0).rgb;
  return float4(linearToSrgb(acesFilmic(c)), 1.0);
}
