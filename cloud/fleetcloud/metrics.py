"""Latency summaries for the load tests."""
from dataclasses import dataclass


def percentile(values: list[float], p: float) -> float:
    """Nearest-rank percentile, p in [0, 100]; raises on an empty list."""
    if not values: raise ValueError("no samples")
    if not 0 <= p <= 100: raise ValueError("p must be in [0, 100]")
    ordered = sorted(values)
    rank = max(1, -(-len(ordered) * p // 100))
    return ordered[int(rank) - 1]


@dataclass(frozen=True)
class Summary:
    count: int
    p50: float
    p99: float
    max: float


def summarize(values: list[float]) -> Summary: return Summary(len(values), percentile(values, 50), percentile(values, 99), max(values))
