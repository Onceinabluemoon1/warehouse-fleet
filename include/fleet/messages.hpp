#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "fleet/clock.hpp"

namespace fleet {

//Wire format, version 1.
constexpr std::uint16_t kMagic = 0xF1E7;
constexpr std::uint8_t kWireVersion = 1;

enum class MsgKind : std::uint8_t { Telemetry = 1, Command = 2 };

enum class RobotState : std::uint8_t { Idle = 0, Moving = 1, Holding = 2, SafeStop = 3 };

//Robot -> gateway, over UDP, at a fixed rate.
struct Telemetry {
  std::uint32_t robot_id = 0;
  std::uint32_t epoch = 0;   //boot counter of the robot, see CommandGate
  std::uint64_t seq = 0;     //increases by one per datagram within an epoch
  MonoNs sent_at = 0;        //sender's monotonic clock, for diagnostics only
  float x = 0.0F;            //grid coordinates, in cells
  float y = 0.0F;
  std::uint8_t battery_pct = 0;
  RobotState state = RobotState::Idle;

  bool operator==(const Telemetry& o) const;
};

enum class CommandType : std::uint8_t { MoveTo = 1, Pick = 2, Drop = 3, Hold = 4 };

//Gateway -> robot, over TCP.
struct Command {
  std::uint32_t robot_id = 0;
  std::uint32_t epoch = 0;   //the robot epoch this command was issued for
  std::uint64_t seq = 0;     //starts at 1 in each epoch
  CommandType type = CommandType::Hold;
  std::int32_t cell_x = 0;
  std::int32_t cell_y = 0;

  bool operator==(const Command& o) const;
};

constexpr std::size_t kTelemetryWireSize = 4 + 4 + 4 + 8 + 8 + 4 + 4 + 1 + 1;  //38
constexpr std::size_t kCommandWireSize = 4 + 4 + 4 + 8 + 1 + 4 + 4;            //29

std::vector<std::uint8_t> encode(const Telemetry& t);
std::vector<std::uint8_t> encode(const Command& c);

//Return nullopt for anything that is not exactly one well-formed message of that kind
std::optional<Telemetry> decode_telemetry(const std::uint8_t* data, std::size_t len);
std::optional<Command> decode_command(const std::uint8_t* data, std::size_t len);

}  //namespace fleet
