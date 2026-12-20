import ctypes as c
from pathlib import Path
import sys,tkinter
root=Path(sys.base_prefix)/'DLLs'
win=tkinter.Tk()
win.withdraw()
reference=c.CDLL(str(root/'tcl86t.dll'))
tk=c.CDLL(str(root/'tk86t.dll'))
gpu=c.CDLL(str(Path(sys.argv[1] if len(sys.argv)>1 else 'libTKGPUCompat.dll').resolve()))
gpu.Tcl_CreateInterp.restype=c.c_void_p
interp=c.c_void_p(gpu.Tcl_CreateInterp())
def sample(t,k,i):
 t.Tcl_GetStringResult.restype=c.c_char_p
 results={}
 for kind in ('Anchor','Justify','Relief','CapStyle','JoinStyle'):
  get=getattr(k,'Tk_Get'+kind)
  name=getattr(k,'Tk_NameOf'+kind)
  name.restype=c.c_char_p
  words={b'',b'unknown',b'CENTER',b' x',b'0',b'r',b's',b'l',b'c'}
  for j in range(-2,12):
   val=name(j)
   results[kind,j]=val
   if val and not val.startswith(b'unknown'):
    words.update(val[:m] for m in range(1,len(val)+1))
    words.add(val+b'x')
  for val in sorted(words):
   t.Tcl_ResetResult(i)
   out=c.c_int(-99)
   code=get(i,val,c.byref(out))
   results[kind,val]=(code,out.value,t.Tcl_GetStringResult(i))
 for cmd in ['moveto 0.25','m 1.4','moveto bad','moveto .5 3','scroll -2 units','s 4 p','scroll 3 x','scroll 3','zoom 1','scroll abc units','scroll 0 u','scroll 7 pages']:
  a=('.w yview '+cmd).encode().split()
  arr=(c.c_char_p*len(a))(*a)
  dbl=c.c_double(-9)
  iv=c.c_int(-9)
  t.Tcl_ResetResult(i)
  results[cmd]=(k.Tk_GetScrollInfo(i,len(a),arr,c.byref(dbl),c.byref(iv)),dbl.value,iv.value,t.Tcl_GetStringResult(i))
 return results
try:
 a=sample(reference,tk,c.c_void_p(win.tk.interpaddr()))
 b=sample(gpu,gpu,interp)
 bad=[k for k in a.keys()|b.keys() if a.get(k)!=b.get(k)]
 for k in bad:print(k,a.get(k),b.get(k))
 print('Tk options',len(a)-len(bad),'/',len(a))
 if bad:raise SystemExit(1)
finally:
 gpu.Tcl_DeleteInterp(interp)
 win.destroy()
