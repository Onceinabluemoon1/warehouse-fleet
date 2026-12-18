"""Fault wrappers for the queue: a consumer that dies at the two moments that matter."""
import random


class WorkerKilled(Exception):
    """The consumer process died here."""


class KillingQueue:
    """Raises WorkerKilled after a receive (messages taken, nothing processed) or before a delete (processed, not acknowledged)."""

    def __init__(self, queue, kill_after_receive: float = 0.0, kill_before_delete: float = 0.0, seed: int = 0):
        self._q, self._after_receive, self._before_delete = queue, kill_after_receive, kill_before_delete
        self._rng = random.Random(seed)
        self.kills = 0

    def send(self, body): self._q.send(body)

    def receive(self, max_messages=10):
        msgs = self._q.receive(max_messages)
        if msgs and self._rng.random() < self._after_receive:
            self.kills += 1
            raise WorkerKilled("after receive")
        return msgs

    def delete(self, receipt):
        if self._rng.random() < self._before_delete:
            self.kills += 1
            raise WorkerKilled("before delete")
        self._q.delete(receipt)
