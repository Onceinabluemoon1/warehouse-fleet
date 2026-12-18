"""Telemetry consumer: applies each robot's newest sample exactly once in effect, on an at-least-once queue. TASK C2."""
from dataclasses import dataclass

from .ports import Queue, Table


@dataclass
class Stats:
    applied: int = 0  #newer than stored state; written
    stale: int = 0  #duplicate or older than stored state; acknowledged, not written
    malformed: int = 0  #could not be parsed; left on the queue for the dead-letter path


def state_key(robot_id: int) -> str: return f"state#{robot_id}"


class TelemetryConsumer:
    def __init__(self, queue: Queue, table: Table):
        self._q, self._t = queue, table

    def poll_once(self, max_messages: int = 10) -> Stats:
        raise NotImplementedError("task C2")
