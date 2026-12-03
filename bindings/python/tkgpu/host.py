"""Owner-thread Python host for the independent TKGPU ABI."""
import ctypes as C
from functools import lru_cache
import importlib.util
import os
import threading
import weakref

from . import native
from .dispatch import Mailbox

# Keep native callback trampolines alive even if a host is abandoned on a
# non-owner GC thread. Explicit close releases these pins on the owner.
_callback_pins = {}
_thread_hosts = {}


class TKGPUError(RuntimeError):
    pass


def _encode(value):
    if isinstance(value, bool):
        value = "1" if value else "0"
    elif not isinstance(value, (str, bytes)):
        value = str(value)
    data = value if isinstance(value, bytes) else value.encode("utf-8")
    if b"\x00" in data:
        raise ValueError("TKGPU host ABI 1 does not accept embedded NUL")
    return data


def _decode(value):
    return value.decode("utf-8") if value is not None else ""


def _string_vector(args):
    values = tuple(_encode(arg) for arg in args)
    return (C.c_char_p * len(values))(*values)


class _CallFrame:
    def __init__(self):
        self.status = C.c_int()
        self.kind = C.c_int()
        self.status_ptr = C.byref(self.status)
        self.kind_ptr = C.byref(self.kind)


class Host:
    def __init__(self, library=None, gui=False):
        self._dll = native.load(library)
        self._owner = threading.get_ident()
        self._handle = self._dll.TKGPU_HostCreate()
        self._commands = {}
        self._next_command = 0
        self._active = 0
        # Cache only marshaled immutable arguments, never native results.
        # Keep retention bounded and release it with this host.
        self._string_vector = lru_cache(maxsize=1024)(_string_vector)
        self._call_frames = []
        self._quit = False
        self._mailbox = Mailbox()
        self._native_call = None
        if not self._handle:
            raise TKGPUError("Could not create TKGPU host")
        ref = weakref.ref(self)

        @native.Command
        def dispatch(token, handle, argc, argv):
            host = ref()
            if host is None:
                return 1
            host._active += 1
            try:
                result = host._commands[token](*(_decode(argv[k]) for k in range(1, argc)))
                return host._dll.TKGPU_HostSetResult(handle, host._value("" if result is None else result))
            except BaseException as exc:
                message = str(exc).replace("\x00", "?").encode("utf-8", "replace")[:4000]
                host._dll.TKGPU_HostSetResult(handle, message.decode("utf-8", "ignore").encode("utf-8"))
                return 1
            finally:
                host._active -= 1

        @native.Dispose
        def dispose(token):
            host = ref()
            if host is not None:
                host._commands.pop(token, None)

        self._dispatch, self._dispose = dispatch, dispose
        _callback_pins[self._handle] = (self._dll, dispatch, dispose)
        key = (self._owner, id(self._dll))
        _thread_hosts[key] = _thread_hosts.get(key, 0) + 1
        try:
            self._check(self._dll.TKGPU_HostInit(self._handle, int(gui)))
            if (os.environ.get("TKGPU_PYTHON_ACCELERATOR") != "0" and
                    importlib.util.find_spec(__package__ + "._accelerator") is not None):
                from . import _accelerator
                functions = ("CallTagged", "Split", "Free", "Double", "Boolean")
                addresses = [C.cast(getattr(self._dll, "TKGPU_Host" + name), C.c_void_p).value
                             for name in functions]
                self._native_call = _accelerator.bind(self._handle, self._dll, TKGPUError, *addresses)
        except BaseException:
            self.close()
            raise

    @property
    def version(self):
        return _decode(self._dll.TKGPU_HostVersion())

    def _guard(self):
        if threading.get_ident() != self._owner:
            raise TKGPUError("TKGPU host is owner-thread affine")
        if not self._handle:
            raise TKGPUError("TKGPU host is closed")

    def _check(self, status):
        if status:
            raise TKGPUError(_decode(self._dll.TKGPU_HostResult(self._handle)) or "TKGPU operation failed")

    def _value(self, value):
        if isinstance(value, (tuple, list)):
            return self._join(value)
        return _encode(value)

    def _join(self, values):
        self._guard()
        encoded = [self._value(value) for value in values]
        vector = (C.c_char_p * len(encoded))(*encoded)
        output = C.c_void_p()
        if self._dll.TKGPU_HostJoin(len(encoded), vector, C.byref(output)):
            raise TKGPUError("Invalid or oversized TKGPU list")
        try:
            return C.string_at(output)
        finally:
            self._dll.TKGPU_HostFree(output)

    def _convert(self, name, value, kind):
        self._guard()
        result = kind()
        if getattr(self._dll, "TKGPU_Host" + name)(_encode(value), C.byref(result)):
            raise TKGPUError("Invalid TKGPU " + name.lower())
        return result.value

    def getint(self, value):
        return self._convert("Integer", value, C.c_int64)

    def getdouble(self, value):
        return self._convert("Double", value, C.c_double)

    def getboolean(self, value):
        return bool(self._convert("Boolean", value, C.c_int))

    def call_typed(self, kind, *args):
        # Explicit conversion only: preserve numeric-looking strings by default.
        converters = {"string": lambda v: v, "integer": self.getint,
                      "double": self.getdouble, "boolean": self.getboolean,
                      "list": self.splitlist}
        if kind not in converters:
            raise ValueError("Unknown TKGPU result kind")
        return converters[kind](self.call(*args))

    def call(self, *args):
        return self._call(False, *args)

    def call_tagged(self, *args):
        return self._call(True, *args)

    def _call(self, tagged, *args):
        self._guard()
        if len(args) == 1 and isinstance(args[0], (tuple, list)):
            args = args[0]
        if not args:
            return ""
        if self._native_call is not None:
            self._active += 1
            try:
                result = self._native_call(args, tagged)
            finally:
                self._active -= 1
            if result is not NotImplemented:
                return result
        if (len(args) <= 8 and
                all(type(arg) is str and len(arg) <= 256 for arg in args)):
            vector = self._string_vector(tuple(args))
            count = len(args)
        else:
            values = []
            for arg in args:
                if arg is None:
                    break
                values.append(self._value(arg))
            if not values:
                return ""
            count = len(values)
            vector = (C.c_char_p * count)(*values)
        # A callback can re-enter this host. Its status/kind storage must not
        # overwrite the outer call's outputs while ctypes has released the GIL.
        frame = self._call_frames.pop() if self._call_frames else _CallFrame()
        self._active += 1
        try:
            if tagged:
                result = self._dll.TKGPU_HostCallTagged(self._handle, count, vector, frame.status_ptr, frame.kind_ptr)
            else:
                result = self._dll.TKGPU_HostCallResult(self._handle, count, vector, frame.status_ptr)
            if frame.status.value or result is None:
                raise TKGPUError(_decode(result) or "TKGPU operation failed")
            value = _decode(result)
            if tagged:
                kind = frame.kind.value
                if kind == 1:
                    return int(value)
                if kind == 2:
                    return self.getboolean(value)
                if kind == 3:
                    return self.splitlist(value)
                if kind == 4:
                    return self.getdouble(value)
                if kind in (5, 6):
                    convert = int if kind == 5 else self.getdouble
                    return tuple(convert(item) for item in self.splitlist(value))
            return value
        finally:
            self._active -= 1
            self._call_frames.append(frame)

    def _script(self, fn, script):
        self._guard()
        self._active += 1
        try:
            self._check(fn(self._handle, _encode(script)))
            return _decode(self._dll.TKGPU_HostResult(self._handle))
        finally:
            self._active -= 1

    @staticmethod
    def _photo_size(width, height):
        if not isinstance(width, int) or not isinstance(height, int) or not (0 < width <= 4096 and 0 < height <= 4096):
            raise ValueError("Invalid TKGPU image dimensions")
        return width * height * 4

    def photo_write(self, name, width, height, rgba):
        self._guard()
        length = self._photo_size(width, height)
        if not isinstance(rgba, bytes) or len(rgba) != length:
            raise ValueError("Expected exact RGBA8 bytes")
        if self._dll.TKGPU_HostPhotoWrite(self._handle, _encode(name), width, height, C.c_char_p(rgba), length):
            raise TKGPUError("TKGPU image write failed")

    def photo_read(self, name, width, height):
        self._guard()
        length = self._photo_size(width, height)
        buffer = C.create_string_buffer(length)
        if self._dll.TKGPU_HostPhotoRead(self._handle, _encode(name), width, height, buffer, length):
            raise TKGPUError("TKGPU image read failed")
        return buffer.raw

    def eval(self, script):
        return self._script(self._dll.TKGPU_HostEval, script)

    def evalfile(self, path):
        return self._script(self._dll.TKGPU_HostEvalFile, path)

    def loadtk(self):
        self._guard()
        self._check(self._dll.TKGPU_HostInit(self._handle, 1))

    def splitlist(self, value):
        self._guard()
        if isinstance(value, (tuple, list)):
            return tuple(value)
        count, vector = C.c_int(), native.Vector()
        self._check(self._dll.TKGPU_HostSplit(self._handle, _encode(value), C.byref(count), C.byref(vector)))
        try:
            return tuple(_decode(vector[k]) for k in range(count.value))
        finally:
            self._dll.TKGPU_HostFree(C.cast(vector, C.c_void_p))

    def createcommand(self, name, function):
        self._guard()
        if not callable(function):
            raise TypeError("command must be callable")
        encoded = _encode(name)
        self._next_command += 1
        token = self._next_command
        self._commands[token] = function
        status = self._dll.TKGPU_HostRegister(self._handle, encoded, self._dispatch, token, self._dispose)
        if status:
            self._commands.pop(token, None)
            self._check(status)

    def deletecommand(self, name):
        self._guard()
        self._check(self._dll.TKGPU_HostUnregister(self._handle, _encode(name)))

    def dooneevent(self, flags=0):
        self._guard()
        self._active += 1
        try:
            return self._dll.TKGPU_HostEvent(flags)
        finally:
            self._active -= 1

    def submit_call(self, *args):
        """Schedule a literal call; wait on its Future from a producer thread.
        An owner mainloop or explicit drain_calls is required for progress.
        Arguments are copied into immutable scalar/tuple form at submission.
        """
        def freeze(value):
            if isinstance(value, (list, tuple)):
                return tuple(freeze(item) for item in value)
            if value is None or isinstance(value, (str, bytes, bool, int, float)):
                return value
            raise TypeError("Queued TKGPU calls require scalar or tuple/list arguments")
        return self._mailbox.submit(tuple(freeze(arg) for arg in args))

    def drain_calls(self, limit=32):
        self._guard()
        if self._active:
            raise TKGPUError("Cannot drain TKGPU mailbox during a native call")
        if not isinstance(limit, int) or limit < 1 or limit > 1024:
            raise ValueError("Invalid TKGPU mailbox drain limit")
        self._active += 1
        try:
            return self._mailbox.drain(self.call, limit)
        finally:
            self._active -= 1

    def mainloop(self, threshold=0):
        self._guard()
        self._quit = False
        while not self._quit and self._dll.TKGPU_HostWindows() > threshold:
            self.drain_calls()
            if self._quit or self._dll.TKGPU_HostWindows() <= threshold:
                break
            if not self.dooneevent(2):
                self._mailbox.wait(0.005)

    def quit(self):
        self._guard()
        self._quit = True

    def close(self):
        if not self._handle:
            return
        self._guard()
        if self._active:
            raise TKGPUError("Cannot close an active TKGPU host")
        handle = self._handle
        self._check(self._dll.TKGPU_HostClose(handle))
        self._handle = None
        if self._native_call is not None:
            self._native_call.close()
        self._string_vector.cache_clear()
        self._call_frames.clear()
        self._commands.clear()
        self._mailbox.close()
        _callback_pins.pop(handle, None)
        key = (self._owner, id(self._dll))
        remaining = _thread_hosts.get(key, 1) - 1
        if remaining > 0:
            _thread_hosts[key] = remaining
        else:
            _thread_hosts.pop(key, None)
            finalize = getattr(self._dll, "_tkgpu_finalize_legacy_thread", None)
            if finalize is not None and self._dll.TKGPU_HostWindows() == 0:
                finalize()

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()

    def __del__(self):
        # Native handles must never be destroyed on an arbitrary GC thread.
        if getattr(self, "_handle", None) and getattr(self, "_owner", None) == threading.get_ident():
            try:
                self.close()
            except Exception:
                pass
