"""Cell reservation table: at most one robot holds a grid cell at any time. TASK C1."""
from enum import Enum

from .ports import Table


class Outcome(Enum):
    GRANTED = "granted"  #cell was free or its lease had expired
    RENEWED = "renewed"  #caller already held it; lease extended
    HELD = "held"  #another robot holds an unexpired lease
    STALE_EPOCH = "stale_epoch"  #caller's epoch is older than the newest seen for that robot


def cell_key(x: int, y: int) -> str: return f"cell#{x},{y}"


def robot_key(robot_id: int) -> str: return f"robot#{robot_id}"


class ReservationTable:
    """Every decision is one conditional write, so it stays correct with many gateways and redelivered requests."""

    def __init__(self, table: Table):
        self._t = table

    def reserve(self, x: int, y: int, robot_id: int, epoch: int, now: int, ttl: int) -> Outcome:
        raise NotImplementedError("task C1")

    def release(self, x: int, y: int, robot_id: int, epoch: int) -> bool:
        raise NotImplementedError("task C1")

    def holder(self, x: int, y: int, now: int):
        """Robot id holding an unexpired lease on the cell, else None."""
        raise NotImplementedError("task C1")
