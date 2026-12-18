import pytest

from fleetcloud.fakes import InMemoryQueue, InMemoryTable
from fleetcloud.ports import AllOf, AnyOf, ConditionFailed, Eq, Le, Lt, NotExists
from helpers import Clock

pytestmark = pytest.mark.ready


def test_put_if_absent_only_succeeds_once():
    t = InMemoryTable()
    t.put("k", {"v": 1}, NotExists())
    with pytest.raises(ConditionFailed): t.put("k", {"v": 2}, NotExists())
    assert t.get("k") == {"v": 1}


def test_conditions_on_attributes():
    t = InMemoryTable()
    t.put("k", {"owner": "a", "n": 5})
    t.put("k", {"owner": "a", "n": 6}, Eq("owner", "a"))
    with pytest.raises(ConditionFailed): t.put("k", {"owner": "b", "n": 7}, Eq("owner", "b"))
    with pytest.raises(ConditionFailed): t.put("k", {"owner": "a", "n": 0}, Lt("n", 6))
    t.put("k", {"owner": "a", "n": 9}, Le("n", 6))
    t.put("k", {"owner": "c", "n": 1}, AnyOf((NotExists(), AllOf((Eq("owner", "a"), Lt("n", 10))))))
    assert t.get("k") == {"owner": "c", "n": 1}


def test_condition_on_missing_item_or_attribute_fails():
    t = InMemoryTable()
    with pytest.raises(ConditionFailed): t.put("k", {"v": 1}, Eq("v", 1))
    with pytest.raises(ConditionFailed): t.delete("k", Eq("v", 1))
    t.put("k", {"v": 1})
    with pytest.raises(ConditionFailed): t.put("k", {"v": 2}, Lt("other", 3))


def test_conditional_delete():
    t = InMemoryTable()
    t.put("k", {"owner": "a"})
    with pytest.raises(ConditionFailed): t.delete("k", Eq("owner", "b"))
    t.delete("k", Eq("owner", "a"))
    assert t.get("k") is None


def test_get_returns_a_copy():
    t = InMemoryTable()
    t.put("k", {"v": 1})
    t.get("k")["v"] = 99
    assert t.get("k") == {"v": 1}


def test_message_is_hidden_until_the_visibility_timeout_then_redelivered():
    clock = Clock()
    q = InMemoryQueue(clock, visibility_timeout=30)
    q.send("a")
    first = q.receive()
    assert [m.body for m in first] == ["a"] and first[0].receive_count == 1
    assert q.receive() == []
    clock.t = 30
    again = q.receive()
    assert [m.body for m in again] == ["a"] and again[0].receive_count == 2


def test_deleted_message_is_gone():
    clock = Clock()
    q = InMemoryQueue(clock, visibility_timeout=30)
    q.send("a")
    q.delete(q.receive()[0].receipt)
    clock.t = 100
    assert q.receive() == [] and q.depth() == 0


def test_message_moves_to_dead_letters_after_max_receives():
    clock = Clock()
    q = InMemoryQueue(clock, visibility_timeout=1, max_receives=3)
    q.send("poison")
    for i in range(3):
        assert len(q.receive()) == 1
        clock.t += 1
    assert q.receive() == []
    assert q.dead_letters == ["poison"] and q.depth() == 0


def test_duplicate_rate_one_delivers_every_message_twice():
    q = InMemoryQueue(Clock(), duplicate_rate=1.0)
    for i in range(5): q.send(str(i))
    assert sorted(m.body for m in q.receive(100)) == sorted(list("01234") * 2)
