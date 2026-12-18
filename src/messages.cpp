#include "fleet/messages.hpp"

#include <cstring>

namespace fleet {
namespace {

class Writer {
 public:
  explicit Writer(std::size_t size) { buf_.reserve(size); }
  void u8(std::uint8_t v) { buf_.push_back(v); }
  void u16(std::uint16_t v) { le(v, 2); }
  void u32(std::uint32_t v) { le(v, 4); }
  void u64(std::uint64_t v) { le(v, 8); }
  void i32(std::int32_t v) { u32(static_cast<std::uint32_t>(v)); }
  void i64(std::int64_t v) { u64(static_cast<std::uint64_t>(v)); }
  void f32(float v) {
    std::uint32_t bits;
    std::memcpy(&bits, &v, sizeof bits);
    u32(bits);
  }
  std::vector<std::uint8_t> take() { return std::move(buf_); }

 private:
  void le(std::uint64_t v, int bytes) {
    for (int i = 0; i < bytes; ++i) buf_.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
  }
  std::vector<std::uint8_t> buf_;
};

class Reader {
 public:
  Reader(const std::uint8_t* p, std::size_t n) : p_(p), n_(n) {}
  std::uint8_t u8() { return p_[i_++]; }
  std::uint16_t u16() { return static_cast<std::uint16_t>(le(2)); }
  std::uint32_t u32() { return static_cast<std::uint32_t>(le(4)); }
  std::uint64_t u64() { return le(8); }
  std::int32_t i32() { return static_cast<std::int32_t>(u32()); }
  std::int64_t i64() { return static_cast<std::int64_t>(u64()); }
  float f32() {
    const std::uint32_t bits = u32();
    float v;
    std::memcpy(&v, &bits, sizeof v);
    return v;
  }
  bool done() const { return i_ == n_; }

 private:
  std::uint64_t le(int bytes) {
    std::uint64_t v = 0;
    for (int i = 0; i < bytes; ++i) v |= static_cast<std::uint64_t>(p_[i_++]) << (8 * i);
    return v;
  }
  const std::uint8_t* p_;
  std::size_t n_;
  std::size_t i_ = 0;
};

void header(Writer& w, MsgKind kind) {
  w.u16(kMagic);
  w.u8(kWireVersion);
  w.u8(static_cast<std::uint8_t>(kind));
}

bool header_ok(Reader& r, MsgKind kind) {
  const bool magic = r.u16() == kMagic;
  const bool version = r.u8() == kWireVersion;
  const bool k = r.u8() == static_cast<std::uint8_t>(kind);
  return magic && version && k;
}

}  //namespace

bool Telemetry::operator==(const Telemetry& o) const {
  return robot_id == o.robot_id && epoch == o.epoch && seq == o.seq && sent_at == o.sent_at &&
         x == o.x && y == o.y && battery_pct == o.battery_pct && state == o.state;
}

bool Command::operator==(const Command& o) const {
  return robot_id == o.robot_id && epoch == o.epoch && seq == o.seq && type == o.type &&
         cell_x == o.cell_x && cell_y == o.cell_y;
}

std::vector<std::uint8_t> encode(const Telemetry& t) {
  Writer w(kTelemetryWireSize);
  header(w, MsgKind::Telemetry);
  w.u32(t.robot_id);
  w.u32(t.epoch);
  w.u64(t.seq);
  w.i64(t.sent_at);
  w.f32(t.x);
  w.f32(t.y);
  w.u8(t.battery_pct);
  w.u8(static_cast<std::uint8_t>(t.state));
  return w.take();
}

std::vector<std::uint8_t> encode(const Command& c) {
  Writer w(kCommandWireSize);
  header(w, MsgKind::Command);
  w.u32(c.robot_id);
  w.u32(c.epoch);
  w.u64(c.seq);
  w.u8(static_cast<std::uint8_t>(c.type));
  w.i32(c.cell_x);
  w.i32(c.cell_y);
  return w.take();
}

std::optional<Telemetry> decode_telemetry(const std::uint8_t* data, std::size_t len) {
  if (data == nullptr || len != kTelemetryWireSize) return std::nullopt;
  Reader r(data, len);
  if (!header_ok(r, MsgKind::Telemetry)) return std::nullopt;
  Telemetry t;
  t.robot_id = r.u32();
  t.epoch = r.u32();
  t.seq = r.u64();
  t.sent_at = r.i64();
  t.x = r.f32();
  t.y = r.f32();
  t.battery_pct = r.u8();
  const std::uint8_t state = r.u8();
  if (t.battery_pct > 100 || state > static_cast<std::uint8_t>(RobotState::SafeStop)) {
    return std::nullopt;
  }
  t.state = static_cast<RobotState>(state);
  return t;
}

std::optional<Command> decode_command(const std::uint8_t* data, std::size_t len) {
  if (data == nullptr || len != kCommandWireSize) return std::nullopt;
  Reader r(data, len);
  if (!header_ok(r, MsgKind::Command)) return std::nullopt;
  Command c;
  c.robot_id = r.u32();
  c.epoch = r.u32();
  c.seq = r.u64();
  const std::uint8_t type = r.u8();
  c.cell_x = r.i32();
  c.cell_y = r.i32();
  if (type < static_cast<std::uint8_t>(CommandType::MoveTo) ||
      type > static_cast<std::uint8_t>(CommandType::Hold)) {
    return std::nullopt;
  }
  c.type = static_cast<CommandType>(type);
  return c;
}

}  //namespace fleet
