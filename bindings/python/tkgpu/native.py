"""Bind only the versioned TKGPU host ABI, never Tcl/Tk or _tkinter."""
import ctypes as C
import os
from functools import lru_cache

Handle = C.c_void_p
Vector = C.POINTER(C.c_char_p)
Command = C.CFUNCTYPE(C.c_int, C.c_void_p, Handle, C.c_size_t, Vector)
Dispose = C.CFUNCTYPE(None, C.c_void_p)
ABI = 1
ABI_REVISION = 4


def find_bundled_library():
    """Locate the TKGPU shared library shipped inside an installed wheel or bundle."""
    env_path = os.environ.get("TKGPU_LIBRARY")
    if env_path and os.path.isfile(env_path):
        return env_path
    pkg_dir = os.path.dirname(os.path.abspath(__file__))
    candidates = ("tkgp.dll", "libTKGPUCompat.so", "libTKGPUCompat.dylib")
    for base in (pkg_dir, os.path.dirname(os.path.dirname(pkg_dir))):
        for name in candidates:
            full = os.path.join(base, name)
            if os.path.isfile(full):
                return full
    raise FileNotFoundError(
        "Could not locate bundled TKGPU native library; pass library=... or set TKGPU_LIBRARY"
    )


def load(path=None):
    # Keep one bound library object per canonical path for the process lifetime.
    if path is None:
        path = find_bundled_library()
    return _load(os.path.realpath(str(path)))


@lru_cache(maxsize=16)
def _load(path):
    dll = C.CDLL(path)
    def bind(name, result, *args):
        fn = getattr(dll, "TKGPU_Host" + name)
        fn.restype = result
        fn.argtypes = args
        return fn
    if bind("ABI", C.c_uint)() != ABI:
        raise RuntimeError("Unsupported TKGPU host ABI")
    if bind("ABIRevision", C.c_uint)() < ABI_REVISION:
        raise RuntimeError("TKGPU host ABI 1.4 or later is required")
    bind("IsOwner", C.c_int, Handle)
    bind("Integer", C.c_int, C.c_char_p, C.POINTER(C.c_int64))
    bind("Double", C.c_int, C.c_char_p, C.POINTER(C.c_double))
    bind("Boolean", C.c_int, C.c_char_p, C.POINTER(C.c_int))
    bind("Join", C.c_int, C.c_size_t, Vector, C.POINTER(C.c_void_p))
    bind("Version", C.c_char_p)
    bind("Create", Handle)
    bind("Init", C.c_int, Handle, C.c_int)
    bind("Close", C.c_int, Handle)
    bind("Call", C.c_int, Handle, C.c_size_t, Vector)
    bind("CallResult", C.c_char_p, Handle, C.c_size_t, Vector, C.POINTER(C.c_int))
    bind("CallTagged", C.c_char_p, Handle, C.c_size_t, Vector, C.POINTER(C.c_int), C.POINTER(C.c_int))
    bind("PhotoWrite", C.c_int, Handle, C.c_char_p, C.c_int, C.c_int, C.c_void_p, C.c_size_t)
    bind("PhotoRead", C.c_int, Handle, C.c_char_p, C.c_int, C.c_int, C.c_void_p, C.c_size_t)
    bind("Eval", C.c_int, Handle, C.c_char_p)
    bind("EvalFile", C.c_int, Handle, C.c_char_p)
    bind("Result", C.c_char_p, Handle)
    bind("SetResult", C.c_int, Handle, C.c_char_p)
    bind("Register", C.c_int, Handle, C.c_char_p, Command, C.c_void_p, Dispose)
    bind("Unregister", C.c_int, Handle, C.c_char_p)
    bind("Split", C.c_int, Handle, C.c_char_p, C.POINTER(C.c_int), C.POINTER(Vector))
    bind("Free", None, C.c_void_p)
    bind("Event", C.c_int, C.c_int)
    bind("Windows", C.c_int)
    finalize = getattr(dll, "TKGPU_FinalizeLegacyThread", None)
    if finalize is not None:
        finalize.restype = C.c_int
        finalize.argtypes = ()
    dll._tkgpu_finalize_legacy_thread = finalize
    return dll
