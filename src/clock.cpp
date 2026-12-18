#include "fleet/clock.hpp"

#include <chrono>
#include <stdexcept>

namespace fleet {

MonoNs SteadyClock::now() const {
  using namespace std::chrono;
  return duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count();
}

void FakeClock::advance(MonoNs delta) {
  if (delta < 0) throw std::invalid_argument("a monotonic clock cannot go backwards");
  now_ += delta;
}

}  //namespace fleet
