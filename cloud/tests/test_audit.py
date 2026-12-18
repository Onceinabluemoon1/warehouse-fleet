import pytest

from fleetcloud.audit import ReservationAuditor, StateAuditor
from fleetcloud.chaos import KillingQueue, WorkerKilled
from fleetcloud.consumer import state_key
from fleetcloud.fakes import InMemoryQueue, InMemoryTable
from fleetcloud.reservations import Outcome
from helpers import Clock

pytestmark = pytest.mark.ready


def state(epoch, seq): return {"epoch": epoch, "seq": seq, "x": 0, "y": 0}


def test_state_auditor_passes_forward_writes_and_records_first_write_time():
    clock = Clock(1.0)
    a = StateAuditor(InMemoryTable(), clock)
    a.put(state_key(7), state(1, 1))
    clock.t = 2.0
    a.put(state_key(7), state(1, 2))
    a.put(state_key(7), state(2, 1))
    assert a.regressions == [] and a.newest(7) == (2, 1)
    assert a.written_at[(state_key(7), 1, 1)] == 1.0 and a.written_at[(state_key(7), 1, 2)] == 2.0


def test_state_auditor_catches_a_write_that_goes_backwards():
    a = StateAuditor(InMemoryTable(), Clock())
    a.put(state_key(7), state(1, 5))
    a.put(state_key(7), state(1, 3))
    a.put(state_key(8), state(2, 1))
    a.put(state_key(8), state(1, 99))
    assert [r[0] for r in a.regressions] == [state_key(7), state_key(8)]
    assert a.newest(7) == (1, 5)


def test_state_auditor_ignores_other_keys_and_failed_writes():
    from fleetcloud.ports import ConditionFailed, NotExists
    a = StateAuditor(InMemoryTable(), Clock())
    a.put("cell#1,2", {"holder": 7})
    a.put(state_key(7), state(1, 5))
    with pytest.raises(ConditionFailed): a.put(state_key(7), state(1, 1), NotExists())
    assert a.regressions == []


class Scripted:
    """Stands in for a reservation table and answers whatever the test tells it to."""

    def __init__(self, outcomes): self._outcomes = list(outcomes)
    def reserve(self, *a): return self._outcomes.pop(0)
    def release(self, *a): return True
    def holder(self, *a): return None


def test_reservation_auditor_accepts_a_correct_history():
    a = ReservationAuditor(Scripted([Outcome.GRANTED, Outcome.HELD, Outcome.RENEWED, Outcome.GRANTED]))
    a.reserve(1, 2, 7, 1, now=0, ttl=10)
    a.reserve(1, 2, 8, 1, now=5, ttl=10)
    a.reserve(1, 2, 7, 1, now=8, ttl=10)
    a.reserve(1, 2, 8, 1, now=18, ttl=10)  #7's lease ran out at 18
    assert a.conflicts == [] and a.false_refusals == 0


def test_reservation_auditor_catches_a_double_grant():
    a = ReservationAuditor(Scripted([Outcome.GRANTED, Outcome.GRANTED]))
    a.reserve(1, 2, 7, 1, now=0, ttl=10)
    a.reserve(1, 2, 8, 1, now=5, ttl=10)
    assert a.conflicts == [((1, 2), 7, 8, 5)]


def test_reservation_auditor_frees_the_cell_on_release():
    a = ReservationAuditor(Scripted([Outcome.GRANTED, Outcome.GRANTED]))
    a.reserve(1, 2, 7, 1, now=0, ttl=10)
    a.release(1, 2, 7, 1)
    a.reserve(1, 2, 8, 1, now=1, ttl=10)
    assert a.conflicts == []


def test_reservation_auditor_counts_refusals_of_a_free_cell():
    a = ReservationAuditor(Scripted([Outcome.HELD]))
    a.reserve(1, 2, 7, 1, now=0, ttl=10)
    assert a.false_refusals == 1 and a.conflicts == []


def test_killing_queue_never_kills_at_rate_zero_and_always_at_rate_one():
    base = InMemoryQueue(Clock())
    for i in range(3): base.send(str(i))
    calm = KillingQueue(base)
    for m in calm.receive(): calm.delete(m.receipt)
    assert base.depth() == 0 and calm.kills == 0
    base.send("x")
    with pytest.raises(WorkerKilled): KillingQueue(base, kill_after_receive=1.0).receive()


def test_message_survives_a_kill_before_delete_and_comes_back():
    clock = Clock()
    base = InMemoryQueue(clock, visibility_timeout=1)
    base.send("x")
    q = KillingQueue(base, kill_before_delete=1.0)
    with pytest.raises(WorkerKilled): q.delete(q.receive()[0].receipt)
    assert base.depth() == 1 and base.receive() == []
    clock.t = 1
    assert [m.body for m in base.receive()] == ["x"]


def test_queue_handles_a_large_backlog_quickly():
    q = InMemoryQueue(Clock())
    for i in range(50_000): q.send(str(i))
    seen = 0
    while True:
        batch = q.receive(10)
        if not batch: break
        for m in batch: q.delete(m.receipt)
        seen += len(batch)
    assert seen == 50_000 and q.depth() == 0
