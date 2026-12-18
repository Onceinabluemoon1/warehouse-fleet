import pytest

from fleetcloud.bench import run

pytestmark = pytest.mark.todo  #passes once TelemetryConsumer (task C2) is implemented


def test_clean_run_applies_every_sample_once():
    r = run(robots=20, hz=10, seconds=2, consumers=2)
    assert r.sent == 400 and r.applied + r.stale == 400
    assert (r.regressions, r.wrong_final_states, r.dead_letters, r.malformed) == (0, 0, 0, 0)


def test_duplicates_and_kills_never_move_state_backwards():
    r = run(robots=50, hz=10, seconds=3, consumers=3, duplicate_rate=0.2, kill_rate=0.1, seed=3)
    assert r.kills > 0
    assert (r.regressions, r.wrong_final_states, r.dead_letters) == (0, 0, 0)


def test_too_few_consumers_builds_a_backlog_and_latency_shows_it():
    fast = run(robots=100, hz=10, seconds=2, consumers=4, polls_per_tick=10)
    slow = run(robots=100, hz=10, seconds=2, consumers=1, polls_per_tick=2)
    assert slow.max_depth > fast.max_depth and slow.p99_ms > fast.p99_ms and slow.drain_s > fast.drain_s
    assert slow.wrong_final_states == 0
