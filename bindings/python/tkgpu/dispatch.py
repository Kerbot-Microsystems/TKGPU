"""Bounded owner-thread mailbox; producers never execute native GUI code."""
from collections import deque
from concurrent.futures import Future
from threading import Lock, Event


class Mailbox:
    def __init__(self, capacity=1024):
        self._capacity = capacity
        self._items = deque()
        self._lock = Lock()
        self._wake = Event()
        self._closed = False

    def submit(self, args, operation=None):
        future = Future()
        with self._lock:
            if self._closed:
                raise RuntimeError("TKGPU mailbox is closed")
            if len(self._items) >= self._capacity:
                # Reclaim cancelled requests only under pressure. Preserve FIFO
                # order of live calls and never execute work on a producer.
                self._items = deque(item for item in self._items if not item[0].cancelled())
                if len(self._items) >= self._capacity:
                    raise RuntimeError("TKGPU mailbox is full")
            self._items.append((future, args, operation))
            self._wake.set()
        return future

    def drain(self, call, limit):
        # Caller enforces owner thread. No user code executes under the lock.
        count = 0
        while count < limit:
            with self._lock:
                if not self._items:
                    self._wake.clear()
                    break
                future, args, operation = self._items.popleft()
                if not self._items:
                    self._wake.clear()
            count += 1
            if future.set_running_or_notify_cancel():
                try:
                    value = (operation or call)(*args)
                except BaseException as exc:
                    future.set_exception(exc)
                else:
                    future.set_result(value)
        return count

    def wait(self, seconds):
        self._wake.wait(seconds)

    def close(self):
        with self._lock:
            self._closed = True
            pending = tuple(self._items)
            self._items.clear()
            self._wake.set()
        for future, _, _ in pending:
            future.cancel()
