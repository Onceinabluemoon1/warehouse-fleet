"""In-process load test on the fakes, in simulated time: checks correctness under duplicates and consumer kills, and shows backlog behaviour. Real throughput comes from the LocalStack run."""
import argparse
import json
from dataclasses import asdict, dataclass

from .audit import StateAuditor
from .chaos import KillingQueue, WorkerKilled
from .consumer import TelemetryConsumer
from .fakes import InMemoryQueue, InMemoryTable
from .metrics import summarize


@dataclass(frozen=True)
class Result:
    robots: int
    sent: int
    applied: int
    stale: int
    malformed: int
    kills: int
    dead_letters: int
    regressions: int
    wrong_final_states: int
    max_depth: int
    p50_ms: float
    p99_ms: float
    drain_s: float


def run(robots: int, hz: float, seconds: float, consumers: int, polls_per_tick: int = 10, duplicate_rate: float = 0.0, kill_rate: float = 0.0, visibility_s: float = 1.0, seed: int = 0, consumer_factory=TelemetryConsumer) -> Result:
    now = [0.0]
    clock = lambda: now[0]
    base = InMemoryQueue(clock, visibility_timeout=visibility_s, max_receives=1_000_000, duplicate_rate=duplicate_rate, seed=seed)
    table = StateAuditor(InMemoryTable(), clock)
    queues = [KillingQueue(base, kill_rate / 2, kill_rate / 2, seed + 1 + i) for i in range(consumers)]
    workers = [consumer_factory(q, table) for q in queues]
    tick, ticks = 1.0 / hz, int(hz * seconds)
    sent_at, totals, max_depth, sent = {}, {"applied": 0, "stale": 0, "malformed": 0}, 0, 0

    def work():
        for w in workers:
            for _ in range(polls_per_tick):
                try: s = w.poll_once(10)
                except WorkerKilled: break  #the replacement pod picks up on the next tick
                for k in totals: totals[k] += getattr(s, k)

    for t in range(ticks):
        now[0] = t * tick
        for r in range(robots):
            base.send(json.dumps({"robot_id": r, "epoch": 1, "seq": t + 1, "x": (r + t) % 100, "y": r % 100}))
            sent_at[(f"state#{r}", 1, t + 1)] = now[0]
        sent += robots
        work()
        max_depth = max(max_depth, base.depth())
    end_of_load = now[0]
    for _ in range(100_000):
        if base.depth() == 0: break
        now[0] += tick
        work()
    latencies = [(table.written_at[k] - sent_at[k]) * 1000.0 for k in table.written_at if k in sent_at]
    wrong = sum(1 for r in range(robots) if table.newest(r) != (1, ticks))
    lat = summarize(latencies)
    return Result(robots, sent, totals["applied"], totals["stale"], totals["malformed"], sum(q.kills for q in queues), len(base.dead_letters), len(table.regressions), wrong, max_depth, round(lat.p50, 1), round(lat.p99, 1), round(now[0] - end_of_load, 2))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--robots", type=int, default=1000)
    p.add_argument("--hz", type=float, default=10)
    p.add_argument("--seconds", type=float, default=5)
    p.add_argument("--consumers", type=int, default=4)
    p.add_argument("--polls-per-tick", type=int, default=30)
    p.add_argument("--dup", type=float, default=0.0)
    p.add_argument("--kill", type=float, default=0.0)
    p.add_argument("--seed", type=int, default=0)
    a = p.parse_args()
    r = run(a.robots, a.hz, a.seconds, a.consumers, a.polls_per_tick, a.dup, a.kill, seed=a.seed)
    for k, v in asdict(r).items(): print(f"{k:>20}  {v}")


if __name__ == "__main__": main()
