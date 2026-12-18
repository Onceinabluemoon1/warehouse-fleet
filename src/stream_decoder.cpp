#include "fleet/stream_decoder.hpp"

#include "fleet/todo.hpp"

namespace fleet {

std::vector<Command> CommandStreamDecoder::feed(const std::uint8_t* data, std::size_t len) {
  (void)data;
  (void)len;
  FLEET_TODO();
}

bool CommandStreamDecoder::broken() const { FLEET_TODO(); }

std::size_t CommandStreamDecoder::buffered() const { FLEET_TODO(); }

}  //namespace fleet
