"""Exercise real Wayland/EGL creation, resize, caching and CPU fallback under Weston."""
import os
from pathlib import Path
import sys
import time
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/"bindings/python"))
os.environ.update(TKGPU_GPU_RASTER="1",TKGPU_NATIVE_TEXT="1",TKGPU_TEXT_BACKEND="vector",TKGPU_WINDOW_BACKEND="wayland")
from tkgpu.host import Host

def stats(host):
    parts=host.eval("tkgpu::gpu_stats").split()
    return {parts[k]:int(parts[k+1]) for k in range(0,len(parts),2)}

def pump(host,seconds=.3):
    deadline=time.monotonic()+seconds
    while time.monotonic()<deadline:
        host.eval("update");time.sleep(.01)

with Host(sys.argv[1],gui=True) as host:
    host.eval("wm geometry . 320x240; canvas .c -bg #102030; pack .c -fill both -expand 1; .c create text 10 10 -anchor nw -text {Aa Lowercase} -fill white -font {{Noto Sans} -20}")
    pump(host)
    assert host.eval("tkgpu::window_backend")=="wayland"
    assert host.eval("tkgpu::raster_backend")=="gles2",host.eval("tkgpu::raster_backend")
    assert host.eval("tkgpu::present_backend")=="egl-gles2"
    first=stats(host);assert first["frames"]>0 and first["texture_uploads"]>0
    host.eval(".c create rectangle 3 40 80 60 -fill blue -outline {}")
    pump(host);second=stats(host)
    assert second["texture_hits"]>first["texture_hits"]
    host.eval("wm geometry . 480x300");pump(host)
    assert host.eval("tkgpu::raster_backend")=="gles2"
    host.eval("wm withdraw .");pump(host,.1);host.eval("wm deiconify .");pump(host)
    assert host.eval("tkgpu::raster_backend")=="gles2"
    assert stats(host)["texture_hits"]>=second["texture_hits"]
    # Cache exhaustion declines the entire direct frame before touching its target.
    for k in range(260):
        host.eval(f"image create photo p{k} -width 1 -height 1; p{k} put #{k:06x} -to 0 0; .c create image {k%200} {90+k//200} -image p{k} -anchor nw -tags overflow")
    pump(host)
    assert host.eval("tkgpu::raster_backend")=="cpu",host.eval("tkgpu::raster_backend")
    assert host.eval("tkgpu::present_backend")=="egl-gles2"
    host.eval(".c delete overflow");pump(host)
    assert host.eval("tkgpu::raster_backend")=="gles2"
    host.eval("toplevel .child; wm geometry .child 180x100; label .child.text -text {Second window}; pack .child.text")
    pump(host)
    assert host.eval("tkgpu::window_backend .child")=="wayland"
    host.eval("destroy .child");pump(host,.1)
    assert host.eval("tkgpu::raster_backend")=="gles2"
    print("PASS: native Wayland direct GLES2, glyph cache, resize/remap, CPU fallback and recovery, multiple windows")
