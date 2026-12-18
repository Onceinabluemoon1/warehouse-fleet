#include "fleet/command_gate.hpp"

#include "fleet/todo.hpp"

namespace fleet {

CommandGate::CommandGate(std::uint32_t robot_id, EpochStore& store) : robot_id_(robot_id) {
  (void)robot_id_;
  (void)store;
  FLEET_TODO();
}

Verdict CommandGate::check(const Command& cmd) const {
  (void)cmd;
  FLEET_TODO();
}

void CommandGate::commit(const Command& cmd) {
  (void)cmd;
  FLEET_TODO();
}

std::uint32_t CommandGate::epoch() const { FLEET_TODO(); }

std::uint64_t CommandGate::last_committed_seq() const { FLEET_TODO(); }

}  //namespace fleet
