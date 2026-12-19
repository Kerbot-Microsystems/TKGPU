# Windows 3.1 experimental canvas demo

Spectrum uses the TKGPU rectangle API, the shared clipping implementation and a Win16 GDI drawing callback. The sample animates synthetic bars on a timer. The film used precomputed spectrum values instead.

This target builds only the drawing subset. It provides no Python, Tkinter, Tcl interpreter, widget toolkit or GPU backend. A successful launch demonstrates this sample only.

## Build

Use a Windows host with CMake 3.20+, Ninja and Open Watcom 2.0. Run the Watcom environment setup first so that wcl, the Windows headers and the 16-bit libraries are available. From the repository root run

    cmake -S . -B build/win16 -G Ninja -DTKGPU_WIN16_DEMO=ON
    cmake --build build/win16 --target tkgpu_win16_demo

Copy build/win16/examples/win16/spectrum.exe to Windows 3.1 and run it from Program Manager. The window should show moving orange bars and a progress line. Close it using the system menu. Tested in Windows 3.1 standard mode at 1024 by 768 in VirtualBox. No operating-system files are included.

## Host test

From the repository root, with a C99 compiler, run

    cc -std=c99 -Iinclude -Isrc/render examples/win16/test.c examples/win16/canvas.c -x c src/render/raster/TKGPUClip.C -o canvas_test
    ./canvas_test

This checks clipping, RGB masking and error handling in the drawing callback.
