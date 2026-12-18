import json
import random

import pytest

from fleetcloud.consumer import TelemetryConsumer, state_key
from fleetcloud.fakes import InMemoryQueue, InMemoryTable
from helpers import Clock, RacingTable

pytestmark = pytest.mark.todo


def sample(robot_id, epoch, seq, x=0, y=0): return json.dumps({"robot_id": robot_id, "epoch": epoch, "seq": seq, "x": x, "y": y})


def drain(consumer, rounds=50):
    total = {"applied": 0, "stale": 0, "malformed": 0}
    for _ in range(rounds):
        s = consumer.poll_once(10)
        for k in total: total[k] += getattr(s, k)
    return total


def test_applies_a_new_sample_and_acknowledges_it():
    q, t = InMemoryQueue(Clock()), InMemoryTable()
    q.send(sample(7, 1, 1, x=3, y=4))
    s = TelemetryConsumer(q, t).poll_once()
    assert (s.applied, s.stale, s.malformed) == (1, 0, 0)
    assert t.get(state_key(7)) == {"epoch": 1, "seq": 1, "x": 3, "y": 4}
    assert q.depth() == 0


def test_empty_queue_is_not_an_error():
    s = TelemetryConsumer(InMemoryQueue(Clock()), InMemoryTable()).poll_once()
    assert (s.applied, s.stale, s.malformed) == (0, 0, 0)


def test_duplicate_delivery_is_applied_once():
    q, t = InMemoryQueue(Clock(), duplicate_rate=1.0), InMemoryTable()
    q.send(sample(7, 1, 1))
    assert drain(TelemetryConsumer(q, t)) == {"applied": 1, "stale": 1, "malformed": 0}
    assert q.depth() == 0


def test_older_sample_arriving_late_does_not_overwrite_newer_state():
    q, t = InMemoryQueue(Clock()), InMemoryTable()
    c = TelemetryConsumer(q, t)
    q.send(sample(7, 1, 5, x=5))
    c.poll_once()
    q.send(sample(7, 1, 3, x=3))
    s = c.poll_once()
    assert (s.applied, s.stale) == (0, 1)
    assert t.get(state_key(7))["x"] == 5 and q.depth() == 0


def test_new_epoch_wins_even_with_a_lower_sequence_number():
    q, t = InMemoryQueue(Clock()), InMemoryTable()
    c = TelemetryConsumer(q, t)
    q.send(sample(7, 1, 900, x=1))
    c.poll_once()
    q.send(sample(7, 2, 1, x=2))  #robot restarted; seq starts again
    c.poll_once()
    q.send(sample(7, 1, 901, x=9))  #straggler from the previous boot
    s = c.poll_once()
    assert (s.applied, s.stale) == (0, 1)
    assert t.get(state_key(7)) == {"epoch": 2, "seq": 1, "x": 2, "y": 0}


def test_robots_do_not_affect_each_other():
    q, t = InMemoryQueue(Clock()), InMemoryTable()
    q.send(sample(7, 1, 5))
    q.send(sample(8, 1, 1))
    assert drain(TelemetryConsumer(q, t))["applied"] == 2


@pytest.mark.parametrize("body", ["not json", "[]", json.dumps({"robot_id": 7}), json.dumps({"robot_id": "7", "epoch": 1, "seq": 1, "x": 0, "y": 0})])
def test_malformed_message_is_left_for_the_dead_letter_queue(body):
    clock = Clock()
    q, t = InMemoryQueue(clock, visibility_timeout=1, max_receives=3), InMemoryTable()
    c = TelemetryConsumer(q, t)
    q.send(body)
    q.send(sample(7, 1, 1))
    seen = {"applied": 0, "malformed": 0}
    for _ in range(5):
        s = c.poll_once()
        seen["applied"] += s.applied
        seen["malformed"] += s.malformed
        clock.t += 1
    assert seen == {"applied": 1, "malformed": 3}
    assert q.dead_letters == [body] and q.depth() == 0


def test_another_consumer_writing_newer_state_in_between_is_not_overwritten():
    #a second consumer stores seq 9 after this one has read the state but before it writes seq 5
    def intruder(table): table.put(state_key(7), {"epoch": 1, "seq": 9, "x": 9, "y": 9})
    t = RacingTable(state_key(7), intruder)
    q = InMemoryQueue(Clock())
    q.send(sample(7, 1, 5, x=5))
    s = TelemetryConsumer(q, t).poll_once()
    assert (s.applied, s.stale) == (0, 1)
    assert t.get(state_key(7))["seq"] == 9 and q.depth() == 0


def test_shuffled_duplicated_stream_converges_to_the_newest_sample_per_robot():
    q, t = InMemoryQueue(Clock(), duplicate_rate=0.3, seed=4), InMemoryTable()
    rng, newest = random.Random(1), {}
    msgs = [(robot, epoch, seq) for robot in range(5) for epoch in (1, 2) for seq in range(1, 21)]
    rng.shuffle(msgs)
    for robot, epoch, seq in msgs:
        q.send(sample(robot, epoch, seq, x=seq, y=epoch))
        newest[robot] = max(newest.get(robot, (0, 0)), (epoch, seq))
    total = drain(TelemetryConsumer(q, t), rounds=200)
    assert q.depth() == 0 and total["malformed"] == 0
    assert total["applied"] + total["stale"] >= len(msgs)
    for robot, (epoch, seq) in newest.items(): assert t.get(state_key(robot)) == {"epoch": epoch, "seq": seq, "x": seq, "y": epoch}
