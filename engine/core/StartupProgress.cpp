#include "core/StartupProgress.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <map>
#include <mutex>
#include <unordered_map>

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <tlhelp32.h>

namespace ember::startup {

namespace {

using Clock = std::chrono::steady_clock;

std::mutex gLock;
std::string gStep;
Clock::time_point gStarted;
int gDone = 0;
std::string gSlowName;
double gSlowMs = 0.0;

uint64_t ticks(const FILETIME& t) { return (uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime; }

struct CpuSampler {
  Clock::time_point last{};
  bool primed = false;
  uint64_t idle = 0, kernel = 0, user = 0;
  std::unordered_map<DWORD, uint64_t> busy;  // pid -> kernel + user time (100 ns)
  CpuReport report;

  CpuReport sample() {
    const auto now = Clock::now();
    if (primed && now - last < std::chrono::seconds(2)) return report;
    FILETIME fi{}, fk{}, fu{};
    if (!GetSystemTimes(&fi, &fk, &fu)) return report;
    const uint64_t i = ticks(fi), k = ticks(fk), u = ticks(fu);  // kernel includes idle
    std::unordered_map<DWORD, uint64_t> nowBusy;
    std::unordered_map<DWORD, std::string> names;
    if (HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); snap != INVALID_HANDLE_VALUE) {
      PROCESSENTRY32W e{};
      e.dwSize = sizeof(e);
      for (BOOL ok = Process32FirstW(snap, &e); ok; ok = Process32NextW(snap, &e)) {
        if (e.th32ProcessID == 0) continue;
        HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, e.th32ProcessID);
        if (!p) continue;
        FILETIME c{}, x{}, pk{}, pu{};
        if (GetProcessTimes(p, &c, &x, &pk, &pu)) {
          nowBusy[e.th32ProcessID] = ticks(pk) + ticks(pu);
          std::string name;
          for (const wchar_t* w = e.szExeFile; *w; ++w) name += *w < 128 ? static_cast<char>(*w) : '?';
          names[e.th32ProcessID] = name;
        }
        CloseHandle(p);
      }
      CloseHandle(snap);
    }
    if (primed) {
      const uint64_t total = (k - kernel) + (u - user);  // every core's time in the interval
      if (total > 0) {
        report.totalPercent = 100.0 * double(total - (i - idle)) / double(total);
        std::map<std::string, CpuUse> grouped;
        for (const auto& [pid, t] : nowBusy) {
          const auto before = busy.find(pid);
          if (before == busy.end() || t < before->second) continue;
          CpuUse& g = grouped[names[pid]];
          g.name = names[pid];
          g.count += 1;
          g.percent += 100.0 * double(t - before->second) / double(total);
        }
        report.top.clear();
        for (auto& [name, g] : grouped)
          if (g.percent >= 1.0) report.top.push_back(g);
        std::sort(report.top.begin(), report.top.end(), [](const CpuUse& a, const CpuUse& b) { return a.percent > b.percent; });
        if (report.top.size() > 5) report.top.resize(5);
      }
    }
    idle = i, kernel = k, user = u;
    busy = std::move(nowBusy);
    last = now;
    primed = true;
    return report;
  }
};

}  // namespace

void beginStep(const std::string& name) {
  std::lock_guard lock(gLock);
  gStep = name;
  gStarted = Clock::now();
}

void endStep(double ms) {
  std::lock_guard lock(gLock);
  if (ms > gSlowMs) gSlowMs = ms, gSlowName = gStep;
  gStep.clear();
  ++gDone;
}

Snapshot snapshot() {
  std::lock_guard lock(gLock);
  Snapshot s;
  s.step = gStep;
  if (!gStep.empty()) s.stepMs = std::chrono::duration<double, std::milli>(Clock::now() - gStarted).count();
  s.done = gDone;
  s.slowName = gSlowName;
  s.slowMs = gSlowMs;
  return s;
}

CpuReport cpuReport() {
  static CpuSampler sampler;
  return sampler.sample();
}

}  // namespace ember::startup
