"""Run against an independently built TKGPU library; no stock Tk imports."""
import pathlib
import sys
import threading

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / "bindings" / "python"))
from tkgpu import ABI, Host, TKGPUError
from tkgpu.dispatch import Mailbox
if len(sys.argv) > 2:
    import tkgpu
    tkgpu.__path__.append(str(pathlib.Path(sys.argv[2]).resolve().parent))

# A timed-out producer must not permanently consume mailbox capacity.
mailbox = Mailbox(capacity=2)
discarded = mailbox.submit(("discard",))
kept = mailbox.submit(("first",))
assert discarded.cancel()
last = mailbox.submit(("second",))
assert mailbox.drain(lambda value: value, 2) == 2
assert kept.result() == "first" and last.result() == "second"
mailbox.close()
assert ABI == 1
with Host(sys.argv[1]) as host:
    if len(sys.argv) > 2:
        assert host._native_call is not None, "compiled bridge was not loaded"
    assert host.version
    host.call("image", "create", "photo", "testphoto", "-width", 2, "-height", 1)
    pixels = bytes((1, 2, 3, 0, 4, 5, 6, 255))
    host.photo_write("testphoto", 2, 1, pixels)
    assert host.photo_read("testphoto", 2, 1) == pixels
    try:
        host.photo_write("testphoto", 2, 1, pixels[:-1])
    except ValueError:
        pass
    else:
        raise AssertionError("short image buffer accepted")
    assert host.getint("0x10") == 16
    assert host.getdouble("2.5") == 2.5
    assert host.getboolean("off") is False
    assert host.call_typed("integer", "set", "count", "42") == 42
    assert host.call("set", "count") == "42"
    assert host.call_typed("list", "list", "a", "b c") == ("a", "b c")
    assert host.call("set", "tuple", ("a", "b c")) == "a {b c}"
    host.call("canvas", ".typed_canvas")
    item = host.call_tagged(".typed_canvas", "create", "line", "1", "2", "3", "4")
    assert type(item) is int
    assert host.call_tagged(".typed_canvas", "coords", str(item)) == (1.0, 2.0, 3.0, 4.0)
    assert host.call_tagged(".typed_canvas", "find", "all") == (item,)
    host.call("ttk::button", ".typed_button")
    assert host.call_tagged(".typed_button", "instate", "disabled") is False
    assert host._dll.TKGPU_HostIsOwner(host._handle) == 1
    assert host.call("set", "x", "literal $ [test]") == "literal $ [test]"
    assert host.eval("set x") == "literal $ [test]"
    assert host.splitlist(host.call("list", "one", "two words")) == ("one", "two words")
    host.createcommand("nested", lambda value: host.call("set", "inner", value))
    assert host.call("nested", "answer") == "answer"
    assert host.call("set", "inner") == "answer"
    host.createcommand("nested", lambda value: "new " + value)
    assert host.call("nested", "answer") == "new answer"
    # Repeated literal arguments must still execute the native command. Changes
    # made by scripts, variables, callbacks and widget recreation stay visible.
    host.call("ttk::label", ".query", "-text", "initial")
    for text in ("initial", "007", "Привіт $ [literal]", ""):
        host.call(".query", "configure", "-text", text)
        assert host.call(".query", "cget", "-text") == text
        assert host.call_tagged("winfo", "exists", ".query") == 1
    host.eval(".query configure -text scripted")
    assert host.call(".query", "cget", "-text") == "scripted"
    host.call(".query", "configure", "-textvariable", "query_text")
    host.eval("set query_text traced")
    assert host.call(".query", "cget", "-text") == "traced"
    host.call("destroy", ".query")
    assert host.call_tagged("winfo", "exists", ".query") == 0
    try:
        host.call(".query", "cget", "-text")
    except TKGPUError:
        pass
    else:
        raise AssertionError("query of destroyed widget succeeded")
    host.call("ttk::label", ".query", "-text", "recreated")
    assert host.call(".query", "cget", "-text") == "recreated"
    host.call("destroy", ".query")
    # The callback is dispatched even for arguments used by an earlier call.
    def nested_query(value):
        assert host.call_tagged("llength", "a b") == 2
        try:
            host.call_tagged("error", "nested failure")
        except TKGPUError as exc:
            assert str(exc) == "nested failure"
        return value
    host.createcommand("nested", nested_query)
    assert host.call_tagged("nested", "007") == "007"
    assert host.call("set", "bytes_value", b"literal") == "literal"
    assert host.call(["set", "list_value", ["one", "two words"]]) == "one {two words}"
    assert host.call("set", "count", True, None, "ignored") == "1"
    # Both scalar bridges preserve truncation at None and bytes validation.
    assert host.call("set", "count", "002", None, "ignored") == "002"
    assert host.call("set", "long_value", "x" * 2000) == "x" * 2000
    class Literal:
        def __str__(self):
            return "custom literal"
    assert host.call("set", "custom_value", Literal()) == "custom literal"
    mutable = ["one"]
    assert host.call("set", "mutable", mutable) == "one"
    mutable.append("two words")
    assert host.call("set", "mutable", mutable) == "one {two words}"
    for _ in range(2):
        try:
            host.call("set", "bad_nul", "a\x00b")
        except ValueError:
            pass
        else:
            raise AssertionError("embedded NUL accepted")
    host.deletecommand("nested")
    assert not host._commands
    errors = []
    def foreign():
        try:
            host.call("set", "x")
        except TKGPUError:
            errors.append("rejected")
    thread = threading.Thread(target=foreign)
    thread.start()
    thread.join()
    assert errors == ["rejected"]
    queued = []
    def producer():
        queued.append(host.submit_call("set", "queued", "from worker"))
    thread = threading.Thread(target=producer)
    thread.start()
    thread.join()
    assert not queued[0].done()
    assert host.drain_calls() == 1
    assert queued[0].result() == "from worker"
    cancelled = host.submit_call("set", "queued", "must not execute")
    assert cancelled.cancel()
    assert host.drain_calls() == 1
    assert host.call("set", "queued") == "from worker"
    failed = host.submit_call("error", "queued failure")
    host.drain_calls()
    assert isinstance(failed.exception(), TKGPUError)
    pending = host.submit_call("set", "queued", "after close")
assert pending.cancelled()
try:
    host.call("set", "count")
except TKGPUError:
    pass
else:
    raise AssertionError("closed host accepted a repeated call")
assert "_tkinter" not in sys.modules and "tkinter" not in sys.modules
print("Independent Python TKGPU host checks passed")
