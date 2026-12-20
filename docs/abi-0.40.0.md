# TKGPU 0.40.0 | Native interfaces and compatibility

The default build exposes the Host ABI 1.4 and the independent table registry. The optional Windows preview adds Tcl/Tk 8.6 tables for reviewed clients. Keep these builds in separate directories. Neither build replaces a system Tcl/Tk installation.

## Native clients

Include `TKGPUTables.h` and link the TKGPU compatibility library. Query by name, major version, minimum minor version and required size. Check availability before use. Tables are borrowed and remain valid while the module is loaded.

```c
#include "TKGPUTables.h"
unsigned layout_columns(unsigned width) {
    const TKGPUAdaptiveStubs *api = TKGPU_QueryTable(
        "TKGPUAdaptiveStubs", 1, 1, sizeof(TKGPUAdaptiveStubs));
    if (!api || !api->info.available || !api->columns) return 1;
    unsigned n = api->columns(width, 240, 12);
    return n ? n : 1;
}
```

Host, Compat, Canvas, Animation, Adaptive and Media tables use revision 1.1. Render, Platform, Font, Accessibility, Profiler and TTKGPU expose initial operations. Web is reserved and unavailable. Media accepts image buffers. It does not decode video. Host calls retain their owner-thread and result-lifetime rules.

## Windows x64 preview

Use a matching 8.6 header tree with Tcl, Tk and the Windows X11 compatibility headers. This run used headers from 8.6.19. The header path below is an example.

```powershell
cmake -S . -B makebuild -G "MinGW Makefiles" -DCMAKE_C_COMPILER=gcc -DCMAKE_BUILD_TYPE=Release -DTKGPU_PYTHON_ACCELERATOR=OFF -DTKGPU_PREVIEW86=ON "-DTKGPU_HEADERS86=C:/sdk/tcltk86/include"
python tests/qualification040/suite.py
python tests/qualification040/regression.py makebuild/libTKGPUCompat.dll
python tests/qualification040/tk_compare.py makebuild/libTKGPUCompat.dll
```

The last two scripts use Windows Python 3.12 with Tcl/Tk installed. For the standard build use a fresh build directory and omit the two preview options.

The test client explicitly attaches a reviewed slot list before calling Tcl_InitStubs and Tk_InitStubs. The initialization sources in tests/abi are adapted from the Tcl and Tk 8.6 stub libraries. See the adjacent license files. Only version 8.6 is accepted. Unlisted slots remain null. Do not load arbitrary binary extensions.

| Windows x64 Release check | Result |
| --- | --- |
| TclStubs offsets and non-null pointers | 417 |
| TkStubs offsets and non-null pointers | 25 |
| Selected CTest cases | 65 passed |
| Tcl status and result comparisons | 40 matched |
| Tk option and scrolling comparisons | 235 matched |

These counts do not certify the behavior of every slot. The scripts compare selected Tcl expressions, dictionary lookups, UTF-8 string lengths, error messages, Tk option names and scrolling. Dictionary and string commands are subsets. No full upstream conformance or leak-sanitizer run is claimed.

[CTest log](../tests/qualification040/release-tests.txt) · [Client and comparison results](../tests/qualification040/release-checks.txt) · [Retro rendering examples](../examples/retro/README.md)
