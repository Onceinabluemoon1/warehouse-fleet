from fleetcloud.fakes import InMemoryTable


class Clock:
    def __init__(self, t=0.0): self.t = t
    def __call__(self): return self.t


class RacingTable(InMemoryTable):
    """Runs `intruder` once, just before the first write to `key`, to play a competing writer that gets in between a read and a write."""

    def __init__(self, key, intruder):
        super().__init__()
        self._key, self._intruder, self._fired = key, intruder, False

    def put(self, key, item, condition=None):
        if key == self._key and not self._fired:
            self._fired = True
            self._intruder(self)
        super().put(key, item, condition)
