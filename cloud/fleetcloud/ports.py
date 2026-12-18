"""Interfaces the cloud layer is written against, so logic runs the same on fakes, LocalStack and AWS."""
from dataclasses import dataclass
from typing import Any, Optional, Protocol, Union


@dataclass(frozen=True)
class NotExists:
    """The item must not exist."""


@dataclass(frozen=True)
class Eq:
    attr: str
    value: Any


@dataclass(frozen=True)
class Lt:
    attr: str
    value: Any


@dataclass(frozen=True)
class Le:
    attr: str
    value: Any


@dataclass(frozen=True)
class AnyOf:
    conds: tuple


@dataclass(frozen=True)
class AllOf:
    conds: tuple


Condition = Union[NotExists, Eq, Lt, Le, AnyOf, AllOf]


class ConditionFailed(Exception):
    """A conditional write lost: the item did not match the condition at write time."""


@dataclass(frozen=True)
class Message:
    body: str
    receipt: str
    receive_count: int


class Queue(Protocol):
    def send(self, body: str) -> None: ...
    def receive(self, max_messages: int = 10) -> list[Message]: ...
    def delete(self, receipt: str) -> None: ...


class Table(Protocol):
    def get(self, key: str) -> Optional[dict]: ...
    def put(self, key: str, item: dict, condition: Optional[Condition] = None) -> None: ...
    def delete(self, key: str, condition: Optional[Condition] = None) -> None: ...
