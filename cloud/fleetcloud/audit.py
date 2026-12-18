"""Independent checkers that watch a run and record every violation of the two safety properties."""
from typing import Callable, Optional

from .consumer import state_key
from .reservations import Outcome


class StateAuditor:
    """Table wrapper: records any write that moves a robot's stored (epoch, seq) backwards, and when each sample was first written."""

    def __init__(self, table, clock: Callable[[], float]):
        self._t, self._clock = table, clock
        self._newest: dict[str, tuple] = {}
        self.regressions: list[tuple] = []
        self.written_at: dict[tuple, float] = {}

    def get(self, key): return self._t.get(key)

    def delete(self, key, condition=None): self._t.delete(key, condition)

    def put(self, key, item, condition=None):
        self._t.put(key, item, condition)
        if not key.startswith("state#"): return
        version = (item["epoch"], item["seq"])
        if key in self._newest and version < self._newest[key]: self.regressions.append((key, self._newest[key], version))
        self._newest[key] = max(version, self._newest.get(key, version))
        self.written_at.setdefault((key, *version), self._clock())

    def newest(self, robot_id: int) -> Optional[tuple]: return self._newest.get(state_key(robot_id))


class ReservationAuditor:
    """Wraps a reservation table and checks every answer against a plain model of who holds what."""

    def __init__(self, inner):
        self._inner = inner
        self._leases: dict[tuple, tuple] = {}  #cell -> (robot, expires_at)
        self.conflicts: list[tuple] = []  #a second robot was let into a cell whose lease was still live
        self.false_refusals: int = 0  #HELD although the model says the cell was free

    def _live_holder(self, cell, now):
        lease = self._leases.get(cell)
        return lease[0] if lease and lease[1] > now else None

    def reserve(self, x, y, robot_id, epoch, now, ttl):
        outcome = self._inner.reserve(x, y, robot_id, epoch, now, ttl)
        cell, holder = (x, y), self._live_holder((x, y), now)
        if outcome in (Outcome.GRANTED, Outcome.RENEWED):
            if holder is not None and holder != robot_id: self.conflicts.append((cell, holder, robot_id, now))
            self._leases[cell] = (robot_id, now + ttl)
        elif outcome is Outcome.HELD and holder is None: self.false_refusals += 1
        return outcome

    def release(self, x, y, robot_id, epoch):
        ok = self._inner.release(x, y, robot_id, epoch)
        if ok and self._leases.get((x, y), (None,))[0] == robot_id: del self._leases[(x, y)]
        return ok

    def holder(self, x, y, now): return self._inner.holder(x, y, now)
