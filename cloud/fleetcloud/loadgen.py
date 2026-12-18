"""Simulated robots: each sends one telemetry sample per tick. Usage: python -m fleetcloud.loadgen ROBOTS HZ SECONDS"""
import json
import sys
import time

from . import config


def main(robots: int, hz: float, seconds: float):
    q, sent, start = config.queue(0), 0, time.monotonic()
    for tick in range(int(hz * seconds)):
        for r in range(robots):
            q.send(json.dumps({"robot_id": r, "epoch": 1, "seq": tick + 1, "x": (r + tick) % 100, "y": r % 100}))
            sent += 1
        time.sleep(max(0.0, start + (tick + 1) / hz - time.monotonic()))
    elapsed = time.monotonic() - start
    print(f"sent={sent} elapsed={elapsed:.1f}s rate={sent / elapsed:.0f}/s")


if __name__ == "__main__": main(int(sys.argv[1]), float(sys.argv[2]), float(sys.argv[3]))
