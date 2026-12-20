import ctypes as c, sys, pathlib, os
os.environ.setdefault('TCL_LIBRARY', str(pathlib.Path(sys.base_prefix) / 'tcl/tcl8.6'))
P = c.c_void_p
S = c.c_char_p
I = c.c_int

class Prefix(c.Structure):
    _fields_ = [('refs', I), ('data', P), ('length', I), ('type', P), ('rep', P * 2)]

def collect(path):
    d = c.CDLL(str(path))

    def bind(name, out, *args):
        fn = getattr(d, name)
        fn.restype = out
        fn.argtypes = args
        return fn
    i = bind('Tcl_CreateInterp', P)()
    assert i
    init = bind('Tcl_Init', I, P)(i)
    if init:
        raise RuntimeError(f'Tcl_Init failed for {path}')
    run = bind('Tcl_Eval', I, P, S)
    result = bind('Tcl_GetStringResult', S, P)
    new = bind('Tcl_NewStringObj', c.POINTER(Prefix), S, I)
    free = bind('TclFreeObj', None, P)
    cases = [b'expr {1+2*3}', b'set x {a b}', b'list $x c', b'llength {a {b c}}', b'lindex {a b c} end', b'expr {5/2}', b'expr {-5/2}', b'expr {1/0}', b'dict get {a 1} a', b'string length abc', b'set missing', b'catch {error abc}']
    cases += ['string length {Привіт}'.encode(), 'string length {😀}'.encode(), b'string length {}', b'string length', b'dict get {a 1 a 2} a', b'dict get {a {b 4}} a b', b'dict get {a 1} b', b'dict get {a 1 b} a', b'dict get {a 1 a 2}', b'dict exists {a 1} a', b'dict exists {a 1} b', b'dict exists {a 1 b} a', b'dict exists {a 1} a b', b'expr {0 && 1/0}', b'expr {1 || 1/0}', b'expr {5%0}', b'set z 0', b'expr {2/$z}']
    cases += [b'dict size {a 1 a 2}', b'dict get {}', b'dict get {a {b c} d e a f}', b'dict get {x}', b'dict exists {} x', b'dict get {{} 123} {}', b'dict get {a {b {c 2}}} a b c', b'string length {a b c}', b'expr {2/(3-3)}', b'expr {8/2}']
    try:
        for _ in range(1000):
            obj = new(b'a\x00b', 3)
            assert obj.contents.refs == 0 and obj.contents.length == 3
            assert c.string_at(obj.contents.data, 3) == b'a\x00b'
            obj.contents.refs = 1
            obj.contents.refs -= 1
            free(obj)
        return [(s, run(i, s), result(i)) for s in cases]
    finally:
        bind('Tcl_DeleteInterp', None, P)(i)
a = collect(pathlib.Path(sys.base_prefix) / 'DLLs/tcl86t.dll')
b = collect(pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else 'libTKGPUCompat.dll').resolve())
for x, y in zip(a, b):
    print(x, 'OK' if x == y else y)
print('matched', sum((x == y for x, y in zip(a, b))), len(a))
if a != b:
    raise SystemExit(1)
