#pragma once
#include <cstdint>

#include "fleet/messages.hpp"

namespace fleet {

//Where the robot keeps its boot counter across restarts.
class EpochStore {
 public:
  virtual ~EpochStore() = default;
  virtual std::uint32_t load() const = 0;        //0 if never written
  virtual void save(std::uint32_t epoch) = 0;    //must be durable before returning
};

class InMemoryEpochStore final : public EpochStore {
 public:
  std::uint32_t load() const override { return epoch_; }
  void save(std::uint32_t epoch) override { epoch_ = epoch; }

 private:
  std::uint32_t epoch_ = 0;
};

enum class Verdict {
  Execute,      //new, in order, for this boot: run it and acknowledge
  Duplicate,    //already executed in this epoch: do NOT run again, acknowledge again
  StaleEpoch,   //issued for an earlier boot: refuse
  FutureEpoch,  //issued for a boot that has not happened: protocol error, refuse
  WrongRobot,   //addressed to another robot: refuse
  Gap,          //seq skips ahead: an earlier command is missing, refuse
};

//Decides, on the robot, whether a received command may be executed.
class CommandGate {
 public:
  CommandGate(std::uint32_t robot_id, EpochStore& store);

  Verdict check(const Command& cmd) const;
  void commit(const Command& cmd);

  std::uint32_t epoch() const;
  std::uint64_t last_committed_seq() const;  //0 if none in this epoch

 private:
  std::uint32_t robot_id_;
  //TODO(task 3): epoch and last committed seq.
};

}  //namespace fleet
