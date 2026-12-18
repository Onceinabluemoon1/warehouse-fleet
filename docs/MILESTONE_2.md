# Milestone 2: one robot, one gateway, real sockets

## What is already there

- `net.hpp`: `UdpSocket`, `TcpStream`, `TcpListener` over POSIX sockets, with
  timeouts through `poll`. Peers are resolved with `getaddrinfo`, so a gateway
  can be found by hostname. Tested on loopback.
- `fault_injector.hpp`: per-datagram loss, duplication, delay and blackout
  windows, driven by a seed so a failing run replays exactly.

## Task 4: `CommandStreamDecoder` (`src/stream_decoder.cpp`)

TCP delivers bytes, not messages. One command may arrive in three reads, and
three commands may arrive in one. Spec: `tests/test_stream_decoder.cpp`.

- Frames are exactly `kCommandWireSize` bytes; decode each with `decode_command`.
- `feed` returns every command the new bytes complete, in order, and keeps a
  trailing partial frame for the next call.
- A frame that fails to decode marks the stream broken. Commands decoded before
  it in the same call are still returned. A broken stream returns nothing and
  holds nothing; the caller closes the connection.
- `buffered()` is always smaller than one frame.

Be ready to explain: why TCP has no message boundaries and UDP does; what a
partial read is; why a bad frame closes the connection instead of scanning for
the next magic number; how a length-prefixed format would differ; what bounds
the memory this uses.

## Task 5: `LeaseHolder` (`src/lease.cpp`)

The robot may only step into cells the gateway leased to it, and only while
the lease is live. If the link dies, the lease runs out and the robot stops by
itself, without any message arriving. Spec: `tests/test_lease.cpp`.

- A lease is a path of cells and a duration. It is live while
  `now < granted_at + duration` on the robot's own monotonic clock.
- The path must be connected 4-neighbour steps starting next to the robot's
  current cell. Anything else is `std::invalid_argument` and leaves the current
  lease untouched.
- `may_enter(cell)` is true only for the next cell of a live lease.
- `renew` extends a live lease from now and cannot revive an expired one.
- On expiry or `revoke` the robot stays in the cell it is in.

Be ready to explain: why the lease carries a duration and not an absolute
time; how far the robot can travel after the link dies, and how that bound is
derived from lease length and speed; why an expired lease cannot be renewed;
how this relates to the braking governor in the UAV project.

## Still to build, after tasks 1 to 5

- `robot_agent` and `gateway` executables wiring the modules together.
- Scenario runs: loss, delay, blackout, restart. Report stop time after link
  loss and stale commands executed after restart (target zero).
- Wall-clock jump experiment and the hostname-discovery demo.
