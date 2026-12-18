#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "fleet/messages.hpp"

namespace fleet {

//Turns the TCP byte stream back into commands. TASK 4: implement in src/stream_decoder.cpp.
class CommandStreamDecoder {
 public:
  std::vector<Command> feed(const std::uint8_t* data, std::size_t len);  //every command completed by these bytes, in order
  bool broken() const;                                                   //a frame failed to decode; close the connection
  std::size_t buffered() const;                                          //bytes held waiting for the rest of a frame

 private:
  //TODO(task 4): partial-frame buffer and broken flag.
};

}  //namespace fleet
