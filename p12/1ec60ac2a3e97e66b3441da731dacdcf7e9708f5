#pragma once
#include "world/Tempo.h"
#include <cmath>

namespace ember::tempo {
// Projection into the existing effects. The full three-layer state remains available to cloud renderers.
struct Controls {
  float coverage=0, base=0, thickness=0, gray=0, scale=0;
  float rain=0, heavyRain=0, lightning=0, windX=0, windZ=0;
  float fogMultiplier=1, valleyExtra=0, mieScale=1;
};
inline Controls controls(const Sample& s) {
  Controls c;
  const auto f=[&](int field){return static_cast<float>(s.value(field));};
  c.coverage=1-(1-f(Low))*(1-f(Middle)*.75f)*(1-f(High)*.5f);
  c.base=f(Base); c.thickness=f(Thickness)*(1+f(Vertical));
  c.gray=std::clamp(f(Rain)*.7f+f(Vertical)*.25f,0.0f,1.0f);
  c.scale=300+180*f(Shape)+220*f(Vertical);
  c.rain=f(Rain); c.heavyRain=f(HeavyRain); c.lightning=f(Lightning);
  const double angle=s.value(WindDirection)*3.14159265358979323846/180;
  const float speed=f(WindSpeed)*(1+f(Gust)*.35f);
  c.windX=static_cast<float>(std::cos(angle))*speed;
  c.windZ=static_cast<float>(std::sin(angle))*speed;
  c.fogMultiplier=1.0f+f(Fog)*1.2f;
  c.valleyExtra=f(ValleyFog)*0.35f;
  c.mieScale=1.0f+f(Humidity)*0.15f+f(Haze)*0.35f;
  return c;
}
// What the weather and the season leave on the world's surfaces (lighting.hlsli applyWeather; the user, 2026-12-04: "eu queria
// weather effects e mudança de estações"): the water and the snow lying on the ground now, the rain falling now (the puddles'
// rings), how far the pools reach in this wet spell (`extent`: the strongest fall it has had), and the season.
struct Ground {
  float wet=0, snow=0, rain=0, autumn=0, winter=0, extent=0;
};
inline float smooth01(float a, float b, float x) {
  const float u=std::clamp((x-a)/(b-a),0.0f,1.0f);
  return u*u*(3-2*u);
}
// The season from the day of the year (the calendar the sun already follows): autumn from September into December, winter from
// late November to March; northern year, as tempo::summer. `chosen` (the Choices menu's "Estação"): 0 the calendar, 1 spring,
// 2 summer, 3 autumn, 4 winter.
struct Season {
  float autumn=0, winter=0;
};
inline Season season(I minute, int chosen) {
  if(chosen==1 || chosen==2) return {};
  if(chosen==3) return {1.0f,0.0f};
  if(chosen==4) return {0.0f,1.0f};
  const float day=static_cast<float>(mod(floorDiv(minute,1440),365));
  Season s;
  s.autumn=smooth01(244,275,day)*(1-smooth01(320,350,day));
  s.winter=day>=200 ? smooth01(320,350,day) : 1-smooth01(50,80,day);
  return s;
}
// The ground's own memory of what fell on it. Before (2026-12-04) the wetness came from the forecast's Wetness field, which is the
// SOIL's moisture (Atmos 2: a soil that holds 30 mm; the seeded Tempo: twelve hours of rain): the ground stood under water on a dry,
// clear day (the user, 2026-12-05: "parece sempre tem chão molhado mesmo sem chuva agora"). Now the surface follows only what falls
// on it: rain wets it within minutes and it dries in under an hour once the rain stops (sooner in wind and warmth); snow builds up
// while it falls, stays while the air is frozen and melts into water when it warms. Time is the game's clock, and never less than
// one game minute per real second, so the drying and the melting are seen happening whatever pace the clock keeps.
struct GroundState {
  float wet=0, snow=0, extent=0;
  I gameAt=0;
  double realAt=0;
  bool started=false;
  // `rain` / `snowfall`: what falls now, 0..1 (the same strengths the particles are drawn with); `temperature` in C; `wind` in m/s.
  // `soaked`: the wetness the first water was drawn with (the forecast's soil moisture, or the map's own Clima): while it rains the
  // ground is at least that wet, so the pools are the first version's, the size the user chose (2026-12-05, of its picture: "isso
  // parece água, todo o resto que veio depois não"); without rain it counts for nothing and the ground dries.
  Ground step(float rain, float snowfall, float temperature, float wind, I milliseconds, double seconds, Season season, float soaked=0) {
    rain=std::clamp(rain,0.0f,1.0f); snowfall=std::clamp(snowfall,0.0f,1.0f);
    const float frozen=1-smooth01(-1.0f,2.0f,temperature);
    // Any rain that falls leaves water (a 1 % drizzle drew its streaks over a dry board; the user, 2026-12-07: "tem chuva mas não
    // fica mais molhado"), a weak one less of it: under kLightRain the ground is only a little wet, so its pools are few and small
    // and the soil keeps its colour ("não pode criar um chão menos molhado?", "nunca escuro", "poças pequenas ou nada":
    // lighting.hlsli applyWeather). From kLightRain up, the first water's own wetness, as it was.
    constexpr float kLightRain=0.02f;
    const float wetTarget=rain>=kLightRain ? std::max(0.4f+0.6f*rain,std::clamp(soaked,0.0f,1.0f))
                          : rain>0.0f ? 0.15f+0.25f*rain/kLightRain : 0.0f;
    const float snowTarget=snowfall>0.02f ? std::min(1.0f,0.55f+0.6f*snowfall) : 0.0f;
    // (the snow never starts lying: it builds up from bare ground while it falls; the user, 2026-12-05: "ela não deve cobrir tudo
    // imediatamente")
    if(!started) { wet=wetTarget; snow=0; extent=wetTarget; started=true; }
    else {
      const float minutes=std::clamp(std::max(static_cast<float>(milliseconds-gameAt)/60000.0f,static_cast<float>(seconds-realAt)),0.0f,600.0f);
      const auto toward=[&](float& v, float target, float tau) { v+=(target-v)*(1-std::exp(-minutes/tau)); };
      if(snowTarget>snow) toward(snow,snowTarget,90.0f);  // first patches in about 15, half the ground in about 60, all of it in about 180
      else if(snowfall<=0.02f && frozen<1.0f) {
        const float before=snow;
        toward(snow,0.0f,std::clamp(120.0f/(1.0f+std::max(temperature,0.0f)),12.0f,120.0f));
        wet=std::min(1.0f,wet+(before-snow)*0.8f);  // the melt water
      }
      if(wetTarget>wet) toward(wet,wetTarget,5.0f);
      else toward(wet,wetTarget,40.0f*(1.0f+3.0f*frozen)/(1.0f+0.12f*std::max(wind,0.0f)+std::max(temperature-10.0f,0.0f)/12.0f));
      if(snow<0.004f) snow=0;
      if(wet<0.004f) wet=0;
    }
    // The pools keep the reach of the spell's strongest fall while they fill and while they dry (they fill and dry in place:
    // lighting.hlsli applyWeather); a dry ground forgets it.
    extent=wet>0 ? std::max({extent,wetTarget,wet}) : 0.0f;
    gameAt=milliseconds; realAt=seconds;
    Ground g;
    g.wet=wet; g.snow=snow; g.rain=rain; g.autumn=season.autumn; g.winter=season.winter;
    g.extent=extent;
    return g;
  }
};
// One seeded decision per game minute; frame order and frame rate cannot change its probability.
inline bool lightningAtMinute(I minute,const Config& c,const Sample& s) {
  return hash(minute,c.seed,91)%Q < static_cast<std::uint32_t>(s.v[Lightning]);
}
} // namespace ember::tempo
