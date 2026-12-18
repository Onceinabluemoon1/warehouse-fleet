"""In-memory queue and table with the semantics that matter: at-least-once delivery and atomic conditional writes."""
import heapq
import itertools
import random
import threading
from typing import Callable, Optional

from .ports import AllOf, AnyOf, Condition, ConditionFailed, Eq, Le, Lt, Message, NotExists


def holds(cond: Condition, item: Optional[dict]) -> bool:
    if isinstance(cond, NotExists): return item is None
    if isinstance(cond, AnyOf): return any(holds(c, item) for c in cond.conds)
    if isinstance(cond, AllOf): return all(holds(c, item) for c in cond.conds)
    if item is None or cond.attr not in item: return False
    if isinstance(cond, Eq): return item[cond.attr] == cond.value
    if isinstance(cond, Lt): return item[cond.attr] < cond.value
    if isinstance(cond, Le): return item[cond.attr] <= cond.value
    raise TypeError(f"unknown condition {cond!r}")


class InMemoryTable:
    def __init__(self):
        self._items: dict[str, dict] = {}
        self._lock = threading.Lock()

    def get(self, key):
        with self._lock:
            item = self._items.get(key)
            return dict(item) if item is not None else None

    def put(self, key, item, condition=None):
        with self._lock:
            if condition is not None and not holds(condition, self._items.get(key)): raise ConditionFailed(key)
            self._items[key] = dict(item)

    def delete(self, key, condition=None):
        with self._lock:
            if condition is not None and not holds(condition, self._items.get(key)): raise ConditionFailed(key)
            self._items.pop(key, None)

    def scan(self) -> dict[str, dict]:
        with self._lock: return {k: dict(v) for k, v in self._items.items()}


class InMemoryQueue:
    """SQS-like standard queue: unordered, redelivers after the visibility timeout, moves to a dead-letter list after max_receives."""

    def __init__(self, clock: Callable[[], float], visibility_timeout: float = 30.0, max_receives: int = 5, duplicate_rate: float = 0.0, seed: int = 0):
        self._clock, self._visibility, self._max_receives, self._dup = clock, visibility_timeout, max_receives, duplicate_rate
        self._rng = random.Random(seed)
        self._ids = itertools.count()
        self._msgs: dict[int, dict] = {}
        self._ready: list[int] = []  #ids that can be received now
        self._hidden: list[tuple[float, int]] = []  #heap of (visible_at, id)
        self._receipts: dict[str, int] = {}
        self.dead_letters: list[str] = []
        self._lock = threading.Lock()

    def send(self, body):
        with self._lock:
            copies = 2 if self._rng.random() < self._dup else 1
            for _ in range(copies):
                i = next(self._ids)
                self._msgs[i] = {"body": body, "count": 0}
                self._ready.append(i)

    def receive(self, max_messages=10):
        with self._lock:
            now = self._clock()
            while self._hidden and self._hidden[0][0] <= now:
                _, i = heapq.heappop(self._hidden)
                if i in self._msgs: self._ready.append(i)
            out = []
            while self._ready and len(out) < max_messages:
                j = self._rng.randrange(len(self._ready))
                self._ready[j], self._ready[-1] = self._ready[-1], self._ready[j]
                i = self._ready.pop()
                m = self._msgs[i]
                if m["count"] >= self._max_receives:
                    self.dead_letters.append(m["body"])
                    del self._msgs[i]
                    continue
                m["count"] += 1
                heapq.heappush(self._hidden, (now + self._visibility, i))
                receipt = f"{i}-{m['count']}"
                self._receipts[receipt] = i
                out.append(Message(m["body"], receipt, m["count"]))
            return out

    def delete(self, receipt):
        with self._lock:
            i = self._receipts.pop(receipt, None)
            if i is not None: self._msgs.pop(i, None)

    def depth(self) -> int:
        with self._lock: return len(self._msgs)
