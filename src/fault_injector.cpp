#include "fleet/fault_injector.hpp"

#include <stdexcept>

namespace fleet {

FaultInjector::FaultInjector(FaultPlan plan, std::uint64_t seed) : plan_(std::move(plan)), state_(seed) {
  const auto rate_ok = [](double r) { return r >= 0.0 && r <= 1.0; };
  if (!rate_ok(plan_.loss) || !rate_ok(plan_.duplicate)) throw std::invalid_argument("rates must be in [0, 1]");
  if (plan_.delay_min < 0 || plan_.delay_max < plan_.delay_min) throw std::invalid_argument("bad delay range");
  for (const auto& b : plan_.blackouts) {
    if (b.second < b.first) throw std::invalid_argument("blackout ends before it starts");
  }
}

//splitmix64: tiny, and the same on every compiler, unlike the std distributions
double FaultInjector::uniform() {
  std::uint64_t z = (state_ += 0x9E3779B97F4A7C15ULL);
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
  z ^= z >> 31;
  return static_cast<double>(z >> 11) * (1.0 / 9007199254740992.0);
}

std::vector<MonoNs> FaultInjector::schedule(MonoNs now) {
  ++sent_;
  for (const auto& b : plan_.blackouts) {
    if (now >= b.first && now < b.second) {
      ++dropped_;
      return {};
    }
  }
  if (uniform() < plan_.loss) {
    ++dropped_;
    return {};
  }
  const int copies = uniform() < plan_.duplicate ? 2 : 1;
  if (copies == 2) ++duplicated_;
  std::vector<MonoNs> out;
  const MonoNs span = plan_.delay_max - plan_.delay_min;
  for (int i = 0; i < copies; ++i) out.push_back(now + plan_.delay_min + static_cast<MonoNs>(uniform() * static_cast<double>(span + 1)));
  return out;
}

}  //namespace fleet
