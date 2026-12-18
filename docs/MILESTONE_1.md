# Milestone 1: core logic, no I/O

Three modules, each specified by a test file. For each one: read the header
comment, read the tests, implement until the tests pass, then move the test
from `todo` to `ready` in `CMakeLists.txt` and open a pull request.

Run one module's tests while working:

```sh
cmake --build build --parallel && ./build/test_bounded_queue
```

## Task 1: `BoundedQueue<T>` (`include/fleet/bounded_queue.hpp`)

A ring buffer over storage allocated once in the constructor.

- Decide the data members first: storage, index of the oldest item, item count.
- `push` on a full queue is where the two policies differ. Both count a loss.
- The wrap-around test fails if an index is advanced without wrapping.

Be ready to explain: why a ring buffer and not `std::deque`; what "never
allocates after construction" buys on a robot; what each policy loses and
which data each one suits; the time complexity of every operation.

Task 1b (later, separate PR): make it safe for one producer thread and one
consumer thread, and prove it with ThreadSanitizer.

## Task 2: `LinkMonitor` (`src/link_monitor.cpp`)

Turns "how old is the newest accepted telemetry sample" into a link state,
with a stricter rule for coming back from `SafeStop` than for entering it.

- `state()` is `const` and depends on the clock, so it cannot be a stored enum
  that is only updated when a sample arrives.
- The recovery rule needs memory: whether the link is currently earning its
  way back, and how many good samples in a row it has.
- Draw the state diagram on paper before writing code. Put it in this file
  when the task is done.

Be ready to explain: why monotonic and not wall-clock time; why the sender's
timestamp is not used for freshness; why recovery needs several samples; what
happens with a reordered datagram and why.

## Task 3: `CommandGate` (`src/command_gate.cpp`)

Decides on the robot whether a received command may run.

- The order of the checks in `check()` matters. Decide which verdict wins
  when two apply (a command for another robot with a stale epoch).
- `commit` must refuse anything `check` would not execute.
- The replay test at the bottom of `tests/test_command_gate.cpp` is the
  scenario to be able to narrate from memory.

Be ready to explain: what goes wrong without epochs, step by step; why the
epoch is saved before the first command is accepted; why `check` and `commit`
are separate; what this guarantees (at-most-once execution per epoch, in
order) and what it does not (it does not tell the gateway which commands ran
before the crash).

## Module requirements

The headers carry one-line comments; the full requirements live here and in the tests.

### BoundedQueue

Fixed-capacity FIFO queue.

Why it exists: if the consumer stalls (planner busy, database slow, link
down), an unbounded queue grows until the process is killed. This queue has
a hard memory ceiling decided at construction and an explicit, counted
policy for what is lost when it is full.

Requirements (tests/test_bounded_queue.cpp is the specification):
- All storage is allocated in the constructor. push() and try_pop() never allocate.
- FIFO order.
- capacity == 0 is a programming error: throw std::invalid_argument.
- dropped() counts every item lost to either policy since construction.
- Single-threaded for now. Task 1b makes it safe for one producer thread and one consumer thread.

### LinkMonitor

Tracks how old the newest telemetry sample is and turns that age into a
LinkState.

"Freshness" here is measured on the RECEIVER's monotonic clock at the moment
a sample is accepted. The sender's timestamp is never compared with the
local clock: the two clocks are unrelated.

Requirements (tests/test_link_monitor.cpp is the specification):
- Before any sample: SafeStop. A robot nobody has heard from is not usable.
- on_sample(seq) accepts a sample only if seq is greater than the last accepted seq (UDP may reorder or duplicate). Returns whether it was accepted. A rejected sample does not refresh the link.
- reset(): a new robot epoch started; forget seq and go back to SafeStop.
- state() is computed from clock.now(), so it changes as time passes even if nothing arrives.
- age <= degraded_after -> Nominal; age <= safe_stop_after -> Degraded; otherwise SafeStop. (Then apply the recovery rule above.)
- Config is validated in the constructor: 0 < degraded_after < safe_stop_after and recover_samples >= 1, else std::invalid_argument.

### CommandGate

Decides, on the robot, whether a received command may be executed.

The failure this prevents: the gateway sends "move to (4,7)". The robot
reboots. TCP reconnects and the gateway, which never saw an acknowledgement,
sends the command again -- but by now the planner has reassigned that task,
or the robot is somewhere else. Executing the old command causes a duplicate
pick or a collision.

The rule: every boot gets a new epoch (previous + 1, saved before the robot
accepts anything). The robot announces its epoch in telemetry. A command
carries the epoch it was issued for and a seq that starts at 1 in each epoch.

Requirements (tests/test_command_gate.cpp is the specification):
- Constructor: epoch = store.load() + 1, saved to the store immediately.
- check(cmd) classifies without changing state.
- commit(cmd) records that cmd was executed; only legal when check(cmd) is Execute, otherwise std::logic_error. Two steps, because the robot must finish the action before it is allowed to forget it was pending.
- Within an epoch, the only executable seq is last_committed + 1.

## Definition of done for the milestone

- `ctest --test-dir build` passes with no label filter.
- The same under `-DFLEET_SANITIZE=ON`.
- CI is green on Linux and macOS.
- Each module has a short "why" paragraph in the README that you wrote.
