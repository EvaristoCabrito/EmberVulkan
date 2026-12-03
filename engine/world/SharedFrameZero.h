#pragma once

#include <algorithm>
#include <cmath>
#include <span>

namespace ember {

// The source clock stays at 240 ticks/second in every sprite quality. Only
// redundant pictures of the connection pose are removed; motion ticks keep
// their recorded cadence. The incoming clip owns no second copy of F0.
inline int sharedZeroFrame(int frame, int fullFrames, int drawnFrames) {
  return std::min(std::max(drawnFrames, 1) - 1,
                  static_cast<int>(static_cast<long long>(std::max(frame, 0)) * std::max(drawnFrames, 1) / std::max(fullFrames, 1)));
}

inline int sharedZeroLead(std::span<const int> pace, int fullFrames, int drawnFrames, int zeroFrames = 1) {
  if (pace.empty()) return 0;
  const int direction = pace.back() >= pace.front() ? 1 : -1;
  const int a = sharedZeroFrame(pace.front(), fullFrames, drawnFrames);
  const int b = sharedZeroFrame(pace.front() + direction * (std::max(zeroFrames, 1) - 1), fullFrames, drawnFrames);
  int tick = 0;
  while (tick < static_cast<int>(pace.size())) {
    const int frame = sharedZeroFrame(pace[tick], fullFrames, drawnFrames);
    if (frame < std::min(a,b) || frame > std::max(a,b)) break;
    ++tick;
  }
  return tick;
}

// The shared point is the ARRIVAL at F0. The incoming clip renders that same
// picture once at its own cadence; it is not an additional hold on the old clip.
inline int sharedZeroArrival(std::span<const int> pace, int fullFrames, int drawnFrames, int zeroFrames = 1) {
  if (pace.empty()) return 0;
  const int direction = pace.back() >= pace.front() ? 1 : -1;
  const int a = sharedZeroFrame(pace.back(), fullFrames, drawnFrames);
  const int b = sharedZeroFrame(pace.back() - direction * (std::max(zeroFrames, 1) - 1), fullFrames, drawnFrames);
  int begin = static_cast<int>(pace.size());
  while (begin > 0) {
    const int frame = sharedZeroFrame(pace[begin - 1], fullFrames, drawnFrames);
    if (frame < std::min(a,b) || frame > std::max(a,b)) break;
    --begin;
  }
  return begin;
}

inline int sharedZeroEnd(std::span<const int> pace, int fullFrames, int drawnFrames, int zeroFrames = 1) {
  if (pace.empty()) return 0;
  int one = 1;
  while (one < static_cast<int>(pace.size()) && pace[pace.size()-one-1] == pace.back()) ++one;
  return std::min(static_cast<int>(pace.size()), sharedZeroArrival(pace,fullFrames,drawnFrames,zeroFrames)+one);
}

inline int sharedZeroRedundantLead(std::span<const int> pace, int fullFrames, int zeroFrames = 1) {
  if (pace.empty()) return 0;
  int one = 1;
  while (one < static_cast<int>(pace.size()) && pace[one] == pace.front()) ++one;
  return std::max(0, sharedZeroLead(pace,fullFrames,fullFrames,zeroFrames)-one);
}

// The idle continues until its next F0. Its one connection picture is displayed
// once, then the queued clip resumes at its first motion tick. A late update
// carries its elapsed fraction forward instead of restarting either clock.
inline double sharedZeroIdleBoundary(std::span<const int> pace, int zeroFrame, double period,
                                     double epoch, double now, double ticksPerSecond = 240.0,
                                     int fullFrames = 0, int drawnFrames = 0) {
  if (pace.empty() || period <= 0.0) return now;
  const auto at = std::find(pace.begin(), pace.end(), zeroFrame);
  if (at == pace.end()) return now;
  const double tick = std::max(0.0, (now - epoch) * ticksPerSecond);
  const int count = std::max(1, static_cast<int>(std::min(pace.size(), static_cast<size_t>(std::ceil(period)))));
  const auto visible = [&](int frame) { return fullFrames > 0 && drawnFrames > 0 ? sharedZeroFrame(frame, fullFrames, drawnFrames) : frame; };
  const int zero = visible(zeroFrame);
  const int index = std::min(count-1, static_cast<int>(std::fmod(tick, period)));
  const double whole = std::floor(tick);
  if (visible(pace[index]) == zero) {
    int run = 0;
    while (run < count && visible(pace[(index-run+count)%count]) == zero) ++run;
    if (run == count) return epoch;
    double start = whole-run+1;
    if (tick < period) start = std::max(start, 0.0); // no preceding cycle at initial entry
    return epoch + start / ticksPerSecond;
  }
  if (std::abs(tick-whole) <= 1e-6 && visible(pace[(index+count-1)%count]) == zero) {
    int run=0;
    while (run<count && visible(pace[(index-run-1+count)%count])==zero) ++run;
    return epoch + std::max(0.0,whole-run) / ticksPerSecond;
  }
  for (int ahead = 1; ahead <= count; ++ahead)
    if (visible(pace[(index+ahead)%count]) == zero) return epoch + (whole+ahead) / ticksPerSecond;
  return now;
}

struct SharedZeroHandoff {
  double visibleAt;
  double sourceAt;
  double endAt;
};

inline SharedZeroHandoff sharedZeroHandoff(double boundary, double duration, double redundantLead) {
  const double source = boundary - std::clamp(redundantLead, 0.0, duration);
  return {boundary, source, source + duration};
}

}  // namespace ember
