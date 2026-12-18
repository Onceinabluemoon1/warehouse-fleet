"""Consumer process: one per pod. Polls the telemetry queue until killed."""
import logging
import signal

from . import config
from .consumer import TelemetryConsumer


def main():
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(message)s")
    running = True

    def stop(*_):
        nonlocal running
        running = False

    signal.signal(signal.SIGTERM, stop)
    consumer, applied, stale, malformed = TelemetryConsumer(config.queue(), config.table()), 0, 0, 0
    while running:
        s = consumer.poll_once(10)
        applied, stale, malformed = applied + s.applied, stale + s.stale, malformed + s.malformed
        if s.applied or s.stale or s.malformed: logging.info("applied=%d stale=%d malformed=%d", applied, stale, malformed)


if __name__ == "__main__": main()
