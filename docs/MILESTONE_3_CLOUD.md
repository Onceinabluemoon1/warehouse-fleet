# Milestone 3: cloud layer

SQS, DynamoDB and Kubernetes around the fleet, at 1,000 to 5,000 simulated
robots. The rule that shapes everything: stopping is local and never waits on a
cloud call.

## What is already there

- `ports.py`: the `Queue` and `Table` interfaces and the write conditions.
- `fakes.py`: an in-memory queue with visibility timeout, redelivery, optional
  duplicates and a dead-letter list; an in-memory table with atomic conditional
  put and delete.
- `aws.py`: the same interfaces on SQS and DynamoDB, tested against a mocked AWS.
- `worker.py`, `loadgen.py`, `bootstrap.py`, `config.py` and `deploy/`.

The two tasks below are written against the interfaces, so the same code runs
on the fakes, on LocalStack and on AWS.

## Task C1: `ReservationTable` (`cloud/fleetcloud/reservations.py`)

At most one robot holds a grid cell at any time. Spec: `tests/test_reservations.py`.

- A cell item holds the holder, its epoch and `expires_at`. A lease is live
  while `now < expires_at`.
- `reserve` returns GRANTED for a free or expired cell, RENEWED when the caller
  already holds it (also across a restart of that robot), HELD when another
  robot holds a live lease, STALE_EPOCH when the request carries an epoch older
  than the newest one seen for that robot.
- `release` succeeds only for the current holder with a current epoch.
- Every decision must be a single conditional write. Reading the item and then
  writing without a condition passes most tests and fails the race test and
  the eight-thread test.

Be ready to explain: why read-then-write is wrong with two gateways; what a
fencing token is and what breaks without it; why leases expire instead of
relying on release; what happens to a cell when its holder crashes; how the
condition maps to a DynamoDB `ConditionExpression`; what DynamoDB TTL does and
why the code cannot rely on it for correctness (deletion is delayed).

## Task C2: `TelemetryConsumer` (`cloud/fleetcloud/consumer.py`)

Applies each robot's newest sample on a queue that delivers at least once and
out of order. Spec: `tests/test_consumer.py`.

- A sample is newer when its (epoch, seq) pair is greater than the stored one.
- Newer samples are written; duplicates and older ones are acknowledged and
  dropped; both are deleted from the queue.
- A message that cannot be parsed is not deleted, so the queue moves it to the
  dead-letter queue after its receive limit.
- The write must be conditional, so two consumers cannot move a robot's state
  backwards.

Be ready to explain: at-least-once versus exactly-once, and why idempotency
gives exactly-once in effect; what the visibility timeout is and what happens
when processing takes longer than it; standard versus FIFO queues and why this
uses standard; what a dead-letter queue is for; how the consumer scales and
what limits it.

## Load test on the fakes

`fleetcloud/bench.py` runs robots, the queue and several consumers in one
process in simulated time. It needs task C2; until then it raises
`NotImplementedError`.

```sh
python -m fleetcloud.bench --robots 1000 --hz 10 --seconds 5 --consumers 4 --dup 0.05 --kill 0.02
```

It reports samples sent, applied and stale, consumer kills, dead letters, the
largest backlog, p50 and p99 delay from send to state write, and two numbers
that must be zero: `regressions` (a robot's stored state moved backwards) and
`wrong_final_states` (a robot did not end on its newest sample).

What it is for: correctness under duplicate delivery and consumer death, and
how backlog and delay respond to the number of consumers. What it is not: a
throughput measurement. Times are simulated, so the delay figures say nothing
about SQS or DynamoDB. Real numbers come from the LocalStack and AWS runs.

Expect most samples to be counted stale when the backlog is large: a standard
queue is unordered, so once a robot's newest sample is stored, its older ones
are dropped on arrival. That is the design working, not data loss.

Supporting pieces, all implemented and tested:

- `audit.py`: `StateAuditor` records any backwards write; `ReservationAuditor`
  checks every reservation answer against a simple model and records a conflict
  when a second robot is let into a cell whose lease is still live.
- `chaos.py`: `KillingQueue` kills a consumer right after it receives or right
  before it acknowledges.
- `deploy/chaos/kill_pods.sh`: the same idea on Kubernetes. Not run yet.

Not done: delay measurement across processes. That needs a send timestamp in
the message and a place to record the write time, and belongs with the
LocalStack run.

## Running it for real (not yet verified)

These steps have not been run. Expect to fix details the first time.

```sh
cd cloud
docker compose -f deploy/docker-compose.yml up -d
export FLEET_ENDPOINT_URL=http://localhost:4566 AWS_ACCESS_KEY_ID=test AWS_SECRET_ACCESS_KEY=test AWS_DEFAULT_REGION=us-west-2
python -m fleetcloud.bootstrap
python -m fleetcloud.worker &
python -m fleetcloud.loadgen 1000 10 30
```

Then Kubernetes: build the image from `deploy/Dockerfile`, create a kind
cluster from `deploy/k8s/kind.yaml`, load the image, run LocalStack inside the
cluster, apply `deploy/k8s/consumer.yaml`. `scale-on-queue-depth.yaml` needs
KEDA.

## Acceptance

1. `pytest` passes with no marker filter.
2. LocalStack, 1,000 robots at 10 Hz for 60 s: throughput, p50 and p99 latency
   from send to state write, dead-letter count.
3. Same load while killing a consumer pod every 10 s: no robot state moves
   backwards, zero reservation conflicts.
4. 5,000 robots: where it stops scaling and why.
5. One short run on AWS with the same numbers. Until this is done, results are
   reported as LocalStack results and the resume does not say AWS.

Known limit to measure, not hide: the load generator sends one message per
call. At 10,000 messages a second it will need batching and several processes.
