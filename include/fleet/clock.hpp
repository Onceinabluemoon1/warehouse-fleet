#pragma once
#include <cstdint>

namespace fleet {

//Nanoseconds on a monotonic clock.
using MonoNs = std::int64_t;

constexpr MonoNs kNsPerMs = 1'000'000;
constexpr MonoNs kNsPerSec = 1'000'000'000;

//Time source injected into every component that reasons about age or deadlines, so tests can advance time by hand and replay a failure exactly.
class Clock {
 public:
  virtual ~Clock() = default;
  virtual MonoNs now() const = 0;
};

//std::chrono::steady_clock.
class SteadyClock final : public Clock {
 public:
  MonoNs now() const override;
};

//Test clock: time moves only when the test says so.
class FakeClock final : public Clock {
 public:
  explicit FakeClock(MonoNs start = 0) : now_(start) {}
  MonoNs now() const override { return now_; }
  void advance(MonoNs delta);  //delta must be >= 0
  void advance_ms(std::int64_t ms) { advance(ms * kNsPerMs); }

 private:
  MonoNs now_;
};

}  //namespace fleet
