#include <gtest/gtest.h>

#include "fleet/messages.hpp"

using namespace fleet;

namespace {

Telemetry sample_telemetry() {
  Telemetry t;
  t.robot_id = 7;
  t.epoch = 3;
  t.seq = 123456789012ULL;
  t.sent_at = 987654321;
  t.x = 4.5F;
  t.y = -2.25F;
  t.battery_pct = 81;
  t.state = RobotState::Moving;
  return t;
}

Command sample_command() {
  Command c;
  c.robot_id = 7;
  c.epoch = 3;
  c.seq = 42;
  c.type = CommandType::MoveTo;
  c.cell_x = -4;
  c.cell_y = 19;
  return c;
}

}  //namespace

TEST(Messages, TelemetryRoundTrip) {
  const Telemetry t = sample_telemetry();
  const auto bytes = encode(t);
  ASSERT_EQ(bytes.size(), kTelemetryWireSize);
  const auto back = decode_telemetry(bytes.data(), bytes.size());
  ASSERT_TRUE(back.has_value());
  EXPECT_EQ(*back, t);
}

TEST(Messages, CommandRoundTrip) {
  const Command c = sample_command();
  const auto bytes = encode(c);
  ASSERT_EQ(bytes.size(), kCommandWireSize);
  const auto back = decode_command(bytes.data(), bytes.size());
  ASSERT_TRUE(back.has_value());
  EXPECT_EQ(*back, c);
}

TEST(Messages, LayoutIsLittleEndianAndStable) {
  //Pins the first bytes so an accidental layout change breaks a test, not a robot in the field talking to an older gateway.
  const auto bytes = encode(sample_command());
  EXPECT_EQ(bytes[0], 0xE7);  //magic, low byte first
  EXPECT_EQ(bytes[1], 0xF1);
  EXPECT_EQ(bytes[2], kWireVersion);
  EXPECT_EQ(bytes[3], static_cast<std::uint8_t>(MsgKind::Command));
  EXPECT_EQ(bytes[4], 7);  //robot_id = 7
  EXPECT_EQ(bytes[5], 0);
}

TEST(Messages, RejectsWrongLength) {
  auto bytes = encode(sample_telemetry());
  EXPECT_FALSE(decode_telemetry(bytes.data(), bytes.size() - 1).has_value());
  bytes.push_back(0);
  EXPECT_FALSE(decode_telemetry(bytes.data(), bytes.size()).has_value());
  EXPECT_FALSE(decode_telemetry(nullptr, 0).has_value());
}

TEST(Messages, RejectsWrongMagicVersionOrKind) {
  for (std::size_t i : {0U, 2U, 3U}) {
    auto bytes = encode(sample_command());
    bytes[i] ^= 0xFF;
    EXPECT_FALSE(decode_command(bytes.data(), bytes.size()).has_value()) << "byte " << i;
  }
}

TEST(Messages, RejectsAMessageOfTheOtherKind) {
  const auto bytes = encode(sample_command());
  EXPECT_FALSE(decode_telemetry(bytes.data(), bytes.size()).has_value());
}

TEST(Messages, RejectsOutOfRangeEnumsAndBattery) {
  auto t = encode(sample_telemetry());
  t[kTelemetryWireSize - 1] = 200;  //state
  EXPECT_FALSE(decode_telemetry(t.data(), t.size()).has_value());

  t = encode(sample_telemetry());
  t[kTelemetryWireSize - 2] = 101;  //battery_pct
  EXPECT_FALSE(decode_telemetry(t.data(), t.size()).has_value());

  auto c = encode(sample_command());
  c[4 + 4 + 4 + 8] = 0;  //command type
  EXPECT_FALSE(decode_command(c.data(), c.size()).has_value());
}
