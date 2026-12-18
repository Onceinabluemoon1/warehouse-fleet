#pragma once
#include <cstdint>
#include <vector>

#include "fleet/clock.hpp"

namespace fleet {

struct Cell {
  std::int32_t x = 0;
  std::int32_t y = 0;
  bool operator==(const Cell& o) const { return x == o.x && y == o.y; }
  bool operator!=(const Cell& o) const { return !(*this == o); }
};

//Robot-side movement lease: the robot may only step into cells the gateway has leased to it, and only while the lease is live. TASK 5: implement in src/lease.cpp.
class LeaseHolder {
 public:
  LeaseHolder(const Clock& clock, Cell start);
  void grant(const std::vector<Cell>& path, MonoNs duration);  //replaces any current lease
  void renew(MonoNs duration);                                  //extends a live lease from now; no effect once expired
  void revoke();
  bool may_enter(Cell next) const;
  void enter(Cell next);  //std::logic_error unless may_enter(next)
  bool live() const;      //there is a lease and it has not expired
  Cell current() const;
  std::size_t remaining() const;  //leased cells not yet entered; 0 when not live

 private:
  const Clock& clock_;
  //TODO(task 5): current cell, path, progress, expiry.
};

}  //namespace fleet
