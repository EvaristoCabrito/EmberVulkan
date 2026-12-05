#include "world/SharedFrameZero.h"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {
void require(bool good, const char* message) {
  if (!good) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}
std::vector<int> pace(int frames, int ticks = 10, bool reversed = false) {
  std::vector<int> out;
  for (int i = 0; i < frames; ++i)
    for (int t = 0; t < ticks; ++t) out.push_back(reversed ? frames - i - 1 : i);
  return out;
}
bool near(double a, double b) { return std::abs(a-b) < 1e-8; }
}

int main() {
  const auto full = pace(4);
  require(ember::sharedZeroLead(full, 4, 4) == 10, "one incoming F0, not ten source frames");
  require(ember::sharedZeroEnd(full, 4, 4) == 40, "full outgoing movement and its one F0 are retained");
  const auto lower = pace(8);
  require(ember::sharedZeroLead(lower, 8, 4) == 20, "measure the incoming zero picture without shortening its natural cadence");
  require(ember::sharedZeroEnd(lower, 8, 4) == 70, "lower quality retains one source-frame duration of final F0");
  require(ember::sharedZeroLead(pace(6), 6, 6, 2) == 20, "all declared redundant leading zero frames are consumed");
  require(ember::sharedZeroEnd(pace(6), 6, 6, 2) == 50, "all but one declared trailing zero frame are removed");
  require(ember::sharedZeroLead(pace(4, 10, true), 4, 4) == 10, "reverse playback shares its first F0");
  require(ember::sharedZeroEnd(pace(8, 10, true), 8, 4) == 70, "reverse lower-quality playback shares its final F0");

  require(ember::sharedZeroArrival(full,4,4)==30, "handoff occurs at arrival at the outgoing zero");
  require(ember::sharedZeroArrival(lower,8,4)==60, "lower quality keeps every motion picture up to zero");
  require(ember::sharedZeroRedundantLead(pace(6),6,2)==10, "only declared duplicate native zeros are removed");
  require(ember::sharedZeroRedundantLead(lower,8)==0, "quality sampling never accelerates the incoming motion");
  const auto lowNext=ember::sharedZeroHandoff(60.0/240,60.0/240,0);
  require(near(lowNext.sourceAt+ember::sharedZeroLead(lower,8,4)/240.0,80.0/240), "the incoming lower-quality picture retains its original duration");

  const double frame = 10.0/240.0, duration = 3*frame;
  const auto b = ember::sharedZeroHandoff(duration, duration, 0);
  require(near(b.visibleAt, duration) && near(b.sourceAt, 3*frame) && near(b.endAt, 6*frame), "successor starts at the exact boundary with one shared F0");
  std::string sequence;
  for (int tick = 0; tick < 7; ++tick) {
    const double t = tick*frame + 1e-10;
    if (t < b.visibleAt) sequence += "0ab0"[static_cast<int>(t/frame)];
    else sequence += "0cd0"[static_cast<int>((t-b.sourceAt)/frame)];
  }
  require(sequence == "0ab0cd0", "F0 occurs exactly once at each join; no idle, extra zero or missing motion");
  const double late = b.visibleAt + 0.017;
  require(near(late-b.sourceAt, 0.017), "late updates carry overshoot rather than restarting the successor");
  const auto c = ember::sharedZeroHandoff(b.endAt, duration, 0);
  require(near(c.visibleAt, b.endAt) && near(c.endAt, 9*frame), "queued sequences keep source cadence over multiple joins");

  const std::vector<int> idle{0,0,1,1,2,2,1,1};
  require(near(ember::sharedZeroIdleBoundary(idle, 0, 8, 0, 3.0/240), 8.0/240), "a mid-idle request waits for the real return to zero");
  require(near(ember::sharedZeroIdleBoundary(idle, 0, 8, 0, 2.0/240), 0.0/240), "an exact boundary does not add an idle cycle");
  require(near(ember::sharedZeroIdleBoundary(idle, 0, 8, 12, 12+3.0/240), 12+8.0/240), "idle epoch is preserved after another animation");
  const std::vector<int> lowIdle{0,0,1,1,2,2,3,3,2,2,1,1};
  require(near(ember::sharedZeroIdleBoundary(lowIdle, 0, 12, 0, 5.0/240, 240, 4, 2), 10.0/240), "lower-quality idle's F0 at both sides of wrap is shared once");
  require(near(ember::sharedZeroIdleBoundary(lowIdle, 0, 12, 0, 3.0/240, 240, 4, 2), 0.0/240), "already displayed F0 is not held for a redundant lower-quality interval");
  require(near(ember::sharedZeroIdleBoundary(lowIdle, 0, 12, 0, 13.0/240, 240, 4, 2), 10.0/240), "an idle wrap does not accumulate two zero pictures");
  require(ember::sharedZeroLead({}, 0, 0) == 0 && ember::sharedZeroEnd({}, 0, 0) == 0, "empty inputs do not manufacture frames");
  std::cout << "PASS: Shared Frame Zero cadence, full motion, reverse/quality mapping, duplicate zero runs, queue boundaries, idle and late updates\n";
}
