# warehouse-fleet

A simulated fleet of warehouse robots that keeps completing pick-and-deliver
tasks when a robot's sensor data or network link fails, without executing a
task twice and without collisions.

**Status: milestones 1 and 3 in progress.** Implemented and tested: the wire
format, the clock, UDP and TCP sockets, the fault injector, the in-memory queue
and table fakes, and the SQS and DynamoDB adapters. Specified by failing tests and not yet implemented: `BoundedQueue`,
`LinkMonitor`, `CommandGate`, `CommandStreamDecoder`, `LeaseHolder` (C++), `ReservationTable`, `TelemetryConsumer`
(Python). Nothing here has run against LocalStack, Kubernetes or AWS yet.

## Goal and how it is measured

N robots on a grid receive pick-and-deliver tasks from a planner. Faults are
injected at the robot: telemetry loss, stale sensor data, process restart,
network partition. The system is judged on three numbers per fault scenario:

- task completion rate
- recovery time after the fault clears
- total distance travelled, against a no-fault baseline

Every component has to answer to a constraint in that goal. If there is no
constraint, the component is not in the design.

## Constraints and the component each one led to

| Constraint | Component | Why not something simpler |
| --- | --- | --- |
| Telemetry is high-rate; a lost sample does not matter, only the newest one does | UDP telemetry with a sequence number | TCP retransmission makes stale samples queue up behind a lost one |
| A command must not be lost, and must not run after the robot restarts | TCP command channel, epoch + sequence check on the robot (`CommandGate`) | This is the core failure scenario; it has a scripted replay test |
| A stalled consumer must not grow memory without bound | Preallocated `BoundedQueue` with an explicit, counted overflow policy | An unbounded queue turns a slow consumer into an out-of-memory kill |
| Old sensor data must not be acted on as if it were current | Monotonic timestamps and a link state machine (`LinkMonitor`) | Wall clocks jump; freshness and scheduling deadlines are separate things |
| Task and assignment history is queried by time | PostgreSQL (milestone 3) | One relational store is enough at this scale |
| Several robots compete for the same tasks | Min-cost assignment against a greedy baseline (milestone 4) | The comparison table is the justification |
| Hundreds of fault-injection trials are independent | Multi-process batch runner (milestone 4) | Report the speed-up and where it stops scaling |

## Two planes

Stopping is local. A robot stops on its own movement lease and link state, over
UDP and TCP, with no cloud service in the path. SQS delivers at least once and
adds delay, so it carries only what tolerates both: telemetry ingestion, task
dispatch and the event log.

| Cloud piece | Used for | What makes it safe |
| --- | --- | --- |
| SQS | Telemetry and task events into the fleet services | Idempotent consumer keyed on robot, epoch and sequence; dead-letter queue for poison messages |
| DynamoDB | Cell reservation table and latest robot state | Every decision is one conditional write; epoch is the fencing token; leases expire |
| Kubernetes | Gateway and consumers as containers, scaled on queue depth | Killing a pod is a fault-injection case, not an outage |

Target scale: 1,000 to 5,000 simulated robots at 10 Hz, reporting throughput,
p50 and p99 end-to-end latency, and reservation conflicts under duplicate
delivery and pod kills (target zero). MPI is not used: batch trials are
independent, so processes are enough.

## Layout

```
include/fleet/   C++ headers: clock, messages, net, fault_injector (done);
                 bounded_queue, link_monitor, command_gate, stream_decoder, lease (to implement)
src/ tests/      C++ implementations and GoogleTest binaries
cloud/fleetcloud Python cloud layer
  ports.py         Queue and Table interfaces, write conditions
  fakes.py         in-memory queue (at-least-once) and table (conditional writes)
  aws.py           SQS and DynamoDB adapters
  reservations.py  one holder per grid cell                (to implement)
  consumer.py      idempotent telemetry consumer           (to implement)
  worker.py loadgen.py bootstrap.py config.py
cloud/deploy     Dockerfile, LocalStack compose file, kind and Kubernetes manifests
docs/            milestone notes
```

## Build and test

Requires CMake 3.16 or newer and a C++17 compiler. GoogleTest is fetched at
configure time.

```sh
cmake -S . -B build
cmake --build build --parallel
ctest --test-dir build -L ready --output-on-failure   #must pass; CI runs these
ctest --test-dir build -L todo  --output-on-failure   #specs for unimplemented modules
```

Add `-DFLEET_SANITIZE=ON` at configure time for AddressSanitizer and UBSan.

Tests carry one of two labels. `ready` tests pass on `main`. `todo` tests are
the specification of a module that still throws "not implemented"; implementing
the module means making them pass and changing its label in `CMakeLists.txt`.

Cloud layer (Python 3.10 or newer):

```sh
cd cloud && pip install -e ".[dev]"
pytest -m ready   #must pass; CI runs these
pytest -m todo    #specs for unimplemented modules
```

## Roadmap

1. **Core logic, no I/O** (current): messages, clock, bounded queue, link
   monitor, command gate. Deterministic tests only.
2. **One robot, one gateway, real sockets:** UDP telemetry, TCP commands,
   movement leases, fault injection for loss, delay and restart. Two small
   experiments: a wall-clock jump (NTP) and gateway discovery by hostname (DNS).
3. **Cloud layer** (current, runs in parallel with 1 and 2): reservation table
   and idempotent consumer on the fakes, then LocalStack and kind at 1,000
   robots, then one short run on AWS.
4. **Fleet:** multiple robots on a grid, trust-aware reassignment, task
   assignment (min-cost vs greedy), and a fault scenario matrix with a results
   table.

Optional: PostgreSQL for task history, ROS 2 bridge.

The supervision design comes from a multi-UAV course project; see
`docs/DESIGN_FROM_ARES.md`. The cloud layer is described in
`docs/MILESTONE_3_CLOUD.md`.
