#include <gtest/gtest.h>

#include <stdexcept>
#include <vector>

#include "fleet/command_gate.hpp"

using namespace fleet;

namespace {

constexpr std::uint32_t kRobot = 7;

Command cmd(std::uint32_t epoch, std::uint64_t seq, std::uint32_t robot = kRobot) {
  Command c;
  c.robot_id = robot;
  c.epoch = epoch;
  c.seq = seq;
  c.type = CommandType::MoveTo;
  c.cell_x = static_cast<std::int32_t>(seq);
  c.cell_y = static_cast<std::int32_t>(epoch);
  return c;
}

//What a robot does with an incoming command
Verdict deliver(CommandGate& gate, const Command& c, std::vector<Command>& executed) {
  const Verdict v = gate.check(c);
  if (v == Verdict::Execute) {
    executed.push_back(c);
    gate.commit(c);
  }
  return v;
}

}  //namespace

TEST(CommandGate, EachBootGetsANewEpochAndSavesItFirst) {
  InMemoryEpochStore store;
  {
    CommandGate gate(kRobot, store);
    EXPECT_EQ(gate.epoch(), 1U);
    EXPECT_EQ(store.load(), 1U);
    EXPECT_EQ(gate.last_committed_seq(), 0U);
  }
  CommandGate gate(kRobot, store);  //second boot, same disk
  EXPECT_EQ(gate.epoch(), 2U);
  EXPECT_EQ(store.load(), 2U);
}

TEST(CommandGate, ExecutesInOrderWithinAnEpoch) {
  InMemoryEpochStore store;
  CommandGate gate(kRobot, store);
  std::vector<Command> executed;
  EXPECT_EQ(deliver(gate, cmd(1, 1), executed), Verdict::Execute);
  EXPECT_EQ(deliver(gate, cmd(1, 2), executed), Verdict::Execute);
  EXPECT_EQ(deliver(gate, cmd(1, 3), executed), Verdict::Execute);
  EXPECT_EQ(gate.last_committed_seq(), 3U);
  EXPECT_EQ(executed.size(), 3U);
}

TEST(CommandGate, CheckDoesNotChangeState) {
  InMemoryEpochStore store;
  CommandGate gate(kRobot, store);
  EXPECT_EQ(gate.check(cmd(1, 1)), Verdict::Execute);
  EXPECT_EQ(gate.check(cmd(1, 1)), Verdict::Execute);
  EXPECT_EQ(gate.last_committed_seq(), 0U);
}

TEST(CommandGate, RedeliveryIsADuplicateNotASecondExecution) {
  //The acknowledgement was lost, so the gateway sends the command again.
  InMemoryEpochStore store;
  CommandGate gate(kRobot, store);
  std::vector<Command> executed;
  deliver(gate, cmd(1, 1), executed);
  deliver(gate, cmd(1, 2), executed);
  EXPECT_EQ(deliver(gate, cmd(1, 2), executed), Verdict::Duplicate);
  EXPECT_EQ(deliver(gate, cmd(1, 1), executed), Verdict::Duplicate);
  EXPECT_EQ(executed.size(), 2U);
}

TEST(CommandGate, RefusesAGapInSequence) {
  InMemoryEpochStore store;
  CommandGate gate(kRobot, store);
  std::vector<Command> executed;
  deliver(gate, cmd(1, 1), executed);
  EXPECT_EQ(deliver(gate, cmd(1, 3), executed), Verdict::Gap);
  EXPECT_EQ(gate.last_committed_seq(), 1U);
  EXPECT_EQ(deliver(gate, cmd(1, 2), executed), Verdict::Execute);
  EXPECT_EQ(deliver(gate, cmd(1, 3), executed), Verdict::Execute);
}

TEST(CommandGate, SeqZeroIsNeverExecutable) {
  InMemoryEpochStore store;
  CommandGate gate(kRobot, store);
  EXPECT_EQ(gate.check(cmd(1, 0)), Verdict::Duplicate);
}

TEST(CommandGate, RefusesCommandsForAnotherRobotWhateverElseIsTrue) {
  InMemoryEpochStore store;
  CommandGate gate(kRobot, store);
  EXPECT_EQ(gate.check(cmd(1, 1, kRobot + 1)), Verdict::WrongRobot);
  EXPECT_EQ(gate.check(cmd(9, 1, kRobot + 1)), Verdict::WrongRobot);
}

TEST(CommandGate, RefusesFutureEpoch) {
  InMemoryEpochStore store;
  CommandGate gate(kRobot, store);
  EXPECT_EQ(gate.check(cmd(2, 1)), Verdict::FutureEpoch);
}

TEST(CommandGate, CommitOfANonExecutableCommandIsAProgrammingError) {
  InMemoryEpochStore store;
  CommandGate gate(kRobot, store);
  EXPECT_THROW(gate.commit(cmd(1, 2)), std::logic_error);  //gap
  EXPECT_THROW(gate.commit(cmd(2, 1)), std::logic_error);  //future epoch
  gate.commit(cmd(1, 1));
  EXPECT_THROW(gate.commit(cmd(1, 1)), std::logic_error);  //duplicate
}

//The scenario the whole design exists for.
TEST(CommandGate, ReplayRestartDoesNotExecuteCommandsFromThePreviousBoot) {
  InMemoryEpochStore disk;
  std::vector<Command> executed;

  //Boot 1.
  {
    CommandGate gate(kRobot, disk);
    ASSERT_EQ(gate.epoch(), 1U);
    EXPECT_EQ(deliver(gate, cmd(1, 1), executed), Verdict::Execute);
    EXPECT_EQ(deliver(gate, cmd(1, 2), executed), Verdict::Execute);
  }

  //Boot 2.
  CommandGate gate(kRobot, disk);
  ASSERT_EQ(gate.epoch(), 2U);
  EXPECT_EQ(deliver(gate, cmd(1, 2), executed), Verdict::StaleEpoch);
  EXPECT_EQ(deliver(gate, cmd(1, 3), executed), Verdict::StaleEpoch);

  //The gateway sees epoch 2 in telemetry, replans, and starts a new sequence.
  EXPECT_EQ(deliver(gate, cmd(2, 1), executed), Verdict::Execute);
  //A straggler from boot 1 shows up late on the old connection.
  EXPECT_EQ(deliver(gate, cmd(1, 3), executed), Verdict::StaleEpoch);
  EXPECT_EQ(deliver(gate, cmd(2, 2), executed), Verdict::Execute);

  const std::vector<Command> expected = {cmd(1, 1), cmd(1, 2), cmd(2, 1), cmd(2, 2)};
  EXPECT_EQ(executed, expected);
}
