#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>

#include "fleet/todo.hpp"

namespace fleet {

//What to do when push() finds the queue full.
enum class OverflowPolicy {
  RejectNew,   //keep what is queued, refuse the new item (commands: never drop silently)
  DropOldest,  //discard the oldest item to make room (telemetry: newest value wins)
};

enum class PushResult { Ok, Rejected, DroppedOldest };

//Fixed-capacity FIFO queue.
template <typename T>
class BoundedQueue {
 public:
  BoundedQueue(std::size_t capacity, OverflowPolicy policy) {
    (void)capacity;
    (void)policy;
    FLEET_TODO();
  }

  BoundedQueue(const BoundedQueue&) = delete;
  BoundedQueue& operator=(const BoundedQueue&) = delete;

  PushResult push(const T& item) {
    (void)item;
    FLEET_TODO();
  }

  //Removes and returns the oldest item, or nullopt when empty.
  std::optional<T> try_pop() { FLEET_TODO(); }

  std::size_t size() const { FLEET_TODO(); }
  std::size_t capacity() const { FLEET_TODO(); }
  bool empty() const { return size() == 0; }
  bool full() const { return size() == capacity(); }

  //Items lost so far: rejected pushes plus dropped-oldest evictions.
  std::uint64_t dropped() const { FLEET_TODO(); }

 private:
  //TODO(task 1): storage, head, count, policy, dropped counter.
};

}  //namespace fleet
