import random
import threading

import pytest

from fleetcloud.fakes import InMemoryTable
from fleetcloud.reservations import Outcome, ReservationTable, cell_key
from helpers import RacingTable

pytestmark = pytest.mark.todo
TTL = 10


def test_free_cell_is_granted():
    r = ReservationTable(InMemoryTable())
    assert r.holder(1, 2, now=0) is None
    assert r.reserve(1, 2, robot_id=7, epoch=1, now=0, ttl=TTL) is Outcome.GRANTED
    assert r.holder(1, 2, now=0) == 7


def test_second_robot_is_refused_while_the_lease_is_live():
    r = ReservationTable(InMemoryTable())
    r.reserve(1, 2, 7, 1, now=0, ttl=TTL)
    assert r.reserve(1, 2, 8, 1, now=5, ttl=TTL) is Outcome.HELD
    assert r.holder(1, 2, now=5) == 7


def test_cells_are_independent():
    r = ReservationTable(InMemoryTable())
    assert r.reserve(1, 2, 7, 1, now=0, ttl=TTL) is Outcome.GRANTED
    assert r.reserve(2, 1, 8, 1, now=0, ttl=TTL) is Outcome.GRANTED


def test_holder_can_renew_and_the_lease_is_extended():
    r = ReservationTable(InMemoryTable())
    r.reserve(1, 2, 7, 1, now=0, ttl=TTL)
    assert r.reserve(1, 2, 7, 1, now=8, ttl=TTL) is Outcome.RENEWED
    assert r.reserve(1, 2, 8, 1, now=12, ttl=TTL) is Outcome.HELD  #would have expired at 10 without the renewal
    assert r.holder(1, 2, now=17) == 7


def test_lease_expires_exactly_at_now_plus_ttl():
    r = ReservationTable(InMemoryTable())
    r.reserve(1, 2, 7, 1, now=0, ttl=TTL)
    assert r.holder(1, 2, now=9) == 7
    assert r.holder(1, 2, now=10) is None
    assert r.reserve(1, 2, 8, 1, now=10, ttl=TTL) is Outcome.GRANTED
    assert r.holder(1, 2, now=10) == 8


def test_release_by_holder_frees_the_cell():
    r = ReservationTable(InMemoryTable())
    r.reserve(1, 2, 7, 1, now=0, ttl=TTL)
    assert r.release(1, 2, 7, 1) is True
    assert r.holder(1, 2, now=0) is None
    assert r.reserve(1, 2, 8, 1, now=0, ttl=TTL) is Outcome.GRANTED


def test_release_by_anyone_else_changes_nothing():
    r = ReservationTable(InMemoryTable())
    r.reserve(1, 2, 7, 1, now=0, ttl=TTL)
    assert r.release(1, 2, 8, 1) is False
    assert r.release(3, 3, 7, 1) is False  #never reserved
    assert r.holder(1, 2, now=0) == 7


def test_redelivered_request_does_not_create_a_second_holder():
    r = ReservationTable(InMemoryTable())
    assert r.reserve(1, 2, 7, 1, now=0, ttl=TTL) is Outcome.GRANTED
    assert r.reserve(1, 2, 7, 1, now=0, ttl=TTL) is Outcome.RENEWED
    assert r.holder(1, 2, now=0) == 7


def test_request_from_before_a_restart_is_refused():
    r = ReservationTable(InMemoryTable())
    assert r.reserve(1, 2, 7, epoch=2, now=0, ttl=TTL) is Outcome.GRANTED
    assert r.reserve(3, 3, 7, epoch=1, now=1, ttl=TTL) is Outcome.STALE_EPOCH  #late message from the previous boot
    assert r.holder(3, 3, now=1) is None
    assert r.release(1, 2, 7, epoch=1) is False
    assert r.holder(1, 2, now=1) == 7


def test_robot_keeps_its_cell_across_a_restart():
    r = ReservationTable(InMemoryTable())
    r.reserve(1, 2, 7, epoch=1, now=0, ttl=TTL)
    assert r.reserve(1, 2, 7, epoch=2, now=5, ttl=TTL) is Outcome.RENEWED  #it is still physically there
    assert r.release(1, 2, 7, epoch=2) is True


def test_losing_a_race_between_read_and_write_is_reported_as_held():
    #another gateway grants the cell to robot 8 after robot 7's request has looked at it but before it writes
    def intruder(table): ReservationTable(table).reserve(1, 2, 8, 1, now=0, ttl=TTL)
    r = ReservationTable(RacingTable(cell_key(1, 2), intruder))
    assert r.reserve(1, 2, 7, 1, now=0, ttl=TTL) is Outcome.HELD
    assert r.holder(1, 2, now=0) == 8


def test_no_two_robots_ever_hold_the_same_cell():
    r = ReservationTable(InMemoryTable())
    owners, guard, failures = {}, threading.Lock(), []

    def robot(robot_id):
        try: run(robot_id)
        except Exception as e: failures.append(repr(e))

    def run(robot_id):
        rng = random.Random(robot_id)
        for _ in range(400):
            cell = (rng.randrange(3), rng.randrange(3))
            if r.reserve(*cell, robot_id, 1, now=0, ttl=1_000_000) in (Outcome.GRANTED, Outcome.RENEWED):
                with guard:
                    owners.setdefault(cell, set()).add(robot_id)
                    if len(owners[cell]) > 1: failures.append((cell, set(owners[cell])))
                with guard: owners[cell].discard(robot_id)
                r.release(*cell, robot_id, 1)

    threads = [threading.Thread(target=robot, args=(i,)) for i in range(8)]
    for t in threads: t.start()
    for t in threads: t.join()
    assert failures == []
