"""Experimental standard-library Tkinter API facade over the independent host.

The numeric compatibility labels satisfy Tkinter's Python-level sanity checks.
They are NOT a dependency on a Tcl/Tk binary, header or ABI. ABI 1 is negotiated
by native.load(). Known core result types are returned when wantobjects is enabled; unknown results remain strings.
"""
import sys
import types
import threading
import weakref
from concurrent.futures import TimeoutError as FutureTimeout
from .host import Host, TKGPUError
from .images import decode_image


class TkApp(Host):
    def __init__(self, library=None, gui=False, wantobjects=False):
        super().__init__(library, gui)
        self._photo_names = set()
        self._wantobjects = bool(wantobjects)
        if self._native_call is not None:
            self._native_call.attach(weakref.WeakMethod(self.call), weakref.WeakMethod(self.getint), self._wantobjects)
            self.call = self._native_call.tkcall
            self.getint = self._native_call.tkgetint

    def _base_call(self, *args):
        return self._call(self._wantobjects, *args)

    def _owner_operation(self, operation, *args):
        if threading.get_ident() == self._owner:
            return operation(*args)
        future = self._mailbox.submit(args, operation=operation)
        try:
            return future.result(timeout=5)
        except FutureTimeout:
            if future.done():
                return future.result()
            if future.cancel():
                raise TKGPUError("TKGPU GUI thread did not process the request; cancelled")
            raise TKGPUError("TKGPU GUI operation is already running; completion is unknown")

    def eval(self, script):
        return self._owner_operation(super().eval, script)

    def evalfile(self, path):
        return self._owner_operation(super().evalfile, path)

    def exprstring(self, expression):
        return str(self.call("expr", expression))

    def exprlong(self, expression):
        return self.getint(self.exprstring(expression))

    def exprdouble(self, expression):
        return self.getdouble(self.exprstring(expression))

    def exprboolean(self, expression):
        return int(self.getboolean(self.exprstring(expression)))

    def createcommand(self, name, function):
        return self._owner_operation(super().createcommand, name, function)

    def deletecommand(self, name):
        return self._owner_operation(super().deletecommand, name)

    def splitlist(self, value):
        return self._owner_operation(super().splitlist, value)

    def getint(self, value):
        # wantobjects queries already return Python integers. Tkinter calls
        # getint again (e.g. winfo_exists); do not round-trip them through C.
        if type(value) is int:
            return self._owner_operation(self._integer_result, value)
        return self._owner_operation(super().getint, value)

    def _integer_result(self, value):
        self._guard()
        return value

    def getdouble(self, value):
        return self._owner_operation(super().getdouble, value)

    def getboolean(self, value):
        return self._owner_operation(super().getboolean, value)

    def photo_write(self, name, width, height, rgba):
        return self._owner_operation(super().photo_write, name, width, height, rgba)

    def photo_read(self, name, width, height):
        return self._owner_operation(super().photo_read, name, width, height)

    def call(self, *args):
        if threading.get_ident() != self._owner:
            def freeze(value):
                if isinstance(value, (tuple, list)):
                    return tuple(freeze(item) for item in value)
                return value
            return self._owner_operation(self.call, *(freeze(arg) for arg in args))
        words = args[0] if len(args) == 1 and isinstance(args[0], (tuple, list)) else args
        if not words:
            return self._base_call(*args)
        if not self._active and words[0] == "update":
            self.drain_calls()
        create = (words[0] == "image" and len(words) >= 4 and
                  words[1] == "create" and words[2] == "photo")
        configure = (len(words) >= 2 and isinstance(words[0], str) and
                     words[0] in self._photo_names and words[1] in ("config", "configure"))
        if create or configure:
            prefix = 4 if create else 2
            options = words[prefix:]
            if len(options) % 2 == 0 and any(key in ("-file", "-data") for key in options[::2]):
                # Decode on the Python side, never through Tcl strings or an external Tcl pointer.
                opts = dict(zip(options[::2], options[1::2]))
                image = decode_image(file=opts.pop("-file", None), data=opts.pop("-data", None))
                opts.pop("-format", None)
                width, height = image.size
                for key, value in (("-width", width), ("-height", height)):
                    if key in opts and int(opts[key]) not in (0, value):
                        raise TKGPUError("Photo source dimensions do not match requested dimensions")
                    opts[key] = value
                name = str(words[3] if create else words[0])
                flat = tuple(value for item in opts.items() for value in item)
                result = super().call(*(tuple(words[:prefix]) + flat))
                try:
                    self.photo_write(name, width, height, image.tobytes())
                except BaseException:
                    if create:
                        super().call("image", "delete", name)
                    raise
                if create:
                    self._photo_names.add(name)
                return result
        result = self._base_call(*args)
        if (self._wantobjects and len(words) == 3 and words[1] == "pane"
                and isinstance(result, tuple) and len(result) == 2
                and result[0] == "-weight"):
            # This native pane option is an integer; preserve its Tcl_Obj
            # query contract without coercing arbitrary numeric-looking text.
            result = (result[0], self.getint(result[1]))
        if create:
            self._photo_names.add(str(words[3]))
        elif words[0] == "image" and len(words) == 3 and words[1] == "delete":
            self._photo_names.discard(str(words[2]))
        return result

    def getvar(self, name, element=None):
        return self.call("set", self._variable(name, element))

    def setvar(self, name, *args):
        if len(args) == 1:
            self.call("set", name, args[0])
        elif len(args) == 2:
            self.call("set", self._variable(name, args[0]), args[1])
        else:
            raise TypeError("setvar expects name and value, or name, element and value")

    def unsetvar(self, name, element=None):
        self.call("unset", self._variable(name, element))

    @staticmethod
    def _variable(name, element):
        return str(name) if element is None else "{}({})".format(name, element)

    def globalgetvar(self, name, element=None):
        return self.getvar("::" + str(name).lstrip(":"), element)

    def globalsetvar(self, name, *args):
        return self.setvar("::" + str(name).lstrip(":"), *args)

    def globalunsetvar(self, name, element=None):
        return self.unsetvar("::" + str(name).lstrip(":"), element)

    def wantobjects(self, flag=None):
        if flag is not None:
            self._wantobjects = bool(flag)
            if self._native_call is not None:
                self._native_call.wantobjects(self._wantobjects)
        return self._wantobjects

    def interpaddr(self):
        # An opaque TKGPU handle must never be passed to an external Tcl C API.
        raise TKGPUError("The independent TKGPU host is not a Tcl_Interp ABI")

    def settrace(self, function):
        raise TKGPUError("Tkinter command tracing is not yet implemented")


def install(library):
    """Install in this process only, before importing tkinter. No stock fallback."""
    if "_tkinter" in sys.modules or "tkinter" in sys.modules:
        raise TKGPUError("Install the independent host before importing tkinter")
    # Ask the core for the Python API compatibility label; do not inspect or
    # load any installed _tkinter/Tcl/Tk binary.
    with Host(library) as probe:
        label = probe.call("set", "tcl_version")
    module = types.ModuleType("_tkinter", "TKGPU independent Python API adapter")
    module.TclError = TKGPUError
    module.TCL_VERSION = module.TK_VERSION = label
    from .native import ABI, ABI_REVISION
    module.TKGPU_HOST_ABI = ABI
    module.TKGPU_HOST_ABI_REVISION = ABI_REVISION
    module.READABLE, module.WRITABLE, module.EXCEPTION = 2, 4, 8
    module.DONT_WAIT = 2
    module.WINDOW_EVENTS, module.FILE_EVENTS, module.TIMER_EVENTS, module.IDLE_EVENTS = 4, 8, 16, 32
    module.ALL_EVENTS = -3
    class Tcl_Obj:
        """Marker for compatibility checks; native Tcl objects are not exposed."""
    module.Tcl_Obj = Tcl_Obj
    def create(screenName=None, baseName=None, className="Tk", interactive=False,
               wantobjects=False, wantTk=True, sync=False, use=None):
        if screenName or sync or use or interactive:
            raise TKGPUError("Requested Tkinter host option is not implemented")
        return TkApp(library, gui=bool(wantTk), wantobjects=wantobjects)
    module.create = create
    sys.modules["_tkinter"] = module
    return module
