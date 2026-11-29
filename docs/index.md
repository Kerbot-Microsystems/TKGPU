# TKGPU Framework Documentation

Welcome to the official technical documentation for **TKGPU** — an independent, high-performance C99 GUI framework developed by **Kerbot Microsystems**. TKGPU features a Tcl/Tk-compatible language and widget runtime, a retained Scene and Canvas rendering engine, multi-threaded CPU and hardware-accelerated (Direct3D 11 / X11 MIT-SHM) presentation backends, and high-performance Python bindings.

---

## Documentation Sitemap

| Document | Purpose | Key Topics Covered |
| :--- | :--- | :--- |
| **[Enterprise Application Guide](application_development_guide.md)** | Production architecture & design systems | Clean Architecture / MVVM, process bootstrap, dark theme tokens, asynchronous workers, modal dialogs, quality gates. |
| **[Production App Cookbook](enterprise_app_cookbook.md)** | Ready-to-use software templates | Complete Python Ground Control Suite (60 FPS Canvas plot, Treeview, threads) & pure C99 standalone engineering tool. |
| **[Packaging & Distribution](packaging_and_distribution.md)** | Enterprise deployment & installers | Zero-dependency deployment, PyInstaller spec, Openstaller integration, Linux AppImage/Flatpak, code signing with SignTool. |
| **[Migration & Enterprise Parity](migration_and_compatibility.md)** | Migration & diagnostics decision tree | 1-to-1 Tkinter parity, migration from PyQt/Electron, troubleshooting flowchart, runtime symptom lookup table. |
| **[Architecture & Runtime](architecture.md)** | Core system topology and runtime design | C99 parser, AST-less execution, memory arena, scene graph, threading model, `TG_MAX_PAINT_THREADS`, damage tracking. |
| **[C API & Host ABI Reference](c_api_reference.md)** | Complete C programming interface | Native Host ABI (ABI 1.x / Rev 4), Tcl/Tk C ABI compatibility (`TKGPUCompat.H`), low-level UI API (`TKGPUUi.H`), signatures, error codes. |
| **[Widget Catalog & Reference](widget_catalog.md)** | Exhaustive widget & controls reference | Standard Tk & modern Ttk widgets, option matrices, subcommands, geometry managers (`pack`, `grid`, `place`), event bindings. |
| **[Canvas & Retained 2D Graphics](canvas_reference.md)** | Canvas vector graphics engine | Retained items, z-ordering, coordinates, transformations, hit testing, drag-panning, HUD and chart drawing examples. |
| **[Rendering Pipeline & Backends](rendering_backends.md)** | Graphics hardware and software rasterizer | Direct3D 11, X11 MIT-SHM, software fallback, parallel scanline rasterization, Uniscribe & Pango/Cairo typography, RGBA8 blending. |
| **[Python Integration & Tkinter Guide](python_binding.md)** | Python adapter and drop-in Tkinter replacement | `tkgpu.Host`, `tkinter_adapter`, thread-safe mailbox dispatch, zero-copy Pillow image transfer, wantobjects, tagged results. |
| **[Performance Benchmarks & Tuning](benchmarks_and_tuning.md)** | Benchmarks, profiling and optimization knobs | Comparative benchmarks vs Stock Tcl/Tk 8.6, memory footprint, environment variables, diagnostic tools, conformance testing. |
| **[Windows Compatibility](platform/WindowsCompatibility.md)** | Windows platform specifications | Modern Windows (10/11) Direct3D 11 present, Win32 ANSI fallback, DWM display scaling. |
| **[Legal & Distribution Checklist](legal/DEVELOPMENT_AND_DISTRIBUTION.md)** | Licensing and distribution requirements | MIT license, third-party zlib attribution, Unicode Character Database notices. |

---

## Key Framework Characteristics

```
┌────────────────────────────────────────────────────────────────────────┐
│                        Application Layer                               │
│            (Desktop Applications, Python Tkinter App, C Host)          │
└────────────────────────────────────┬───────────────────────────────────┘
                                     │
         ┌───────────────────────────┴───────────────────────────┐
         ▼                                                       ▼
┌───────────────────────────────┐               ┌───────────────────────────────┐
│     TKGPU Python Binding      │               │       TKGPU C API / ABI       │
│  tkgpu.Host / tkinter_adapter │               │   TKGPUHost.H / TKGPUCompat.H │
└──────────────┬────────────────┘               └───────────────┬───────────────┘
               │                                                │
               └───────────────────────┬────────────────────────┘
                                       ▼
┌───────────────────────────────────────────────────────────────────────────────┐
│                           TKGPU Core Engine (C99)                             │
│  ┌───────────────────────┐ ┌───────────────────────┐ ┌──────────────────────┐ │
│  │ Streaming Tcl Parser  │ │ Object & Memory Pool  │ │ Variable & Callframe │ │
│  └───────────────────────┘ └───────────────────────┘ └──────────────────────┘ │
│  ┌───────────────────────┐ ┌───────────────────────┐ ┌──────────────────────┐ │
│  │ Retained Scene Graph  │ │ Geometry Managers     │ │ Monotonic Timer      │ │
│  │ & Widget Hierarchy    │ │ (pack, grid, place)   │ │ & Event Notifier     │ │
│  └───────────────────────┘ └───────────────────────┘ └──────────────────────┘ │
└──────────────────────────────────────┬────────────────────────────────────────┘
                                       │
         ┌─────────────────────────────┴─────────────────────────────┐
         ▼                                                           ▼
┌─────────────────────────────────────────┐         ┌───────────────────────────┐
│       Parallel Software Rasterizer      │         │   Hardware Presentation   │
│   TKGPUParallelPaint (Tile/Slices)      │         │   Direct3D 11 Swapchain   │
│   Damage Tracking & Dirty Rect Blit     │         │   X11 MIT-SHM Shared Mem  │
└─────────────────────────────────────────┘         └───────────────────────────┘
```

### Core Architectural Pillars

1. **Independent C99 Implementation:**
   TKGPU is written from scratch in ISO C99. It does **not** link against or depend on stock Tcl or Tk binaries at runtime. It has zero external library dependencies other than standard OS platform interfaces and a bundled, standalone subset of zlib 1.3.1 (`Z_SOLO`).

2. **Dual-Tier Interface:**
   - **Host ABI 1.x (`TKGPUHost.H`):** A modern, high-performance C ABI using opaque handles, UTF-8 strings, thread-safety boundaries, tagged return types, and explicit 64-bit integer / floating-point conversions.
   - **Tcl/Tk Compatibility Facade (`TKGPUCompat.H`):** A drop-in source and ABI compatible subset of Tcl/Tk 8.6 functions (`Tcl_CreateInterp`, `Tcl_Eval`, `Tk_Init`, `Tcl_Obj*`, etc.).

3. **Retained Scene Graph & Bounded Damage Tracking:**
   Unlike traditional immediate-mode X11/GDI widget drawing, TKGPU maintains a persistent scene graph. Redrawing is restricted strictly to unioned dirty bounding rectangles, minimizing memory bus traffic and CPU consumption.

4. **Multi-Threaded Parallel Painting:**
   The rasterizer divides dirty scene regions into independent horizontal tiles and dispatches them across worker threads (`TG_MAX_PAINT_THREADS`), enabling high frame rates even under complex Canvas loads.

5. **Cross-Platform Native Presentation:**
   - **Windows:** Hardware-accelerated Direct3D 11 presentation with automatic GDI/DIB fallback for legacy or virtualized environments.
   - **Linux / POSIX:** High-speed MIT-SHM shared memory XImage presentation with XPutImage fallback, full window embedding (`winfo id`), and subpixel text rendering.
   - **macOS:** Experimental Cocoa native window adapter.

---

## Platform Support Matrix

| Platform | Architecture | Windowing & Graphics Backend | Text Shaping Engine | Status |
| :--- | :--- | :--- | :--- | :--- |
| **Windows 11 / 10** | x86_64, ARM64 | Direct3D 11 (FL 10.0+), GDI Fallback | Uniscribe Native / Fallback Atlas | **Production Ready** |
| **Windows 7 / 8.1** | x86, x86_64 | Direct3D 11, GDI DIB Present | Uniscribe Native | **Supported** |
| **Windows XP / 2000** | x86 | Win32 GDI ANSI/Unicode Fallback | Legacy Bitmap Font Pack (`.tgf`) | **Compatible / Legacy** |
| **Ubuntu / Debian Linux**| x86_64, AArch64 | X11 (MIT-SHM Shared Memory) | Pango/Cairo or Built-in Atlas | **Production Ready** |
| **RHEL / Fedora Linux** | x86_64 | X11 (MIT-SHM Shared Memory) | Pango/Cairo or Built-in Atlas | **Production Ready** |
| **FreeBSD / OpenBSD** | x86_64 | X11 (XPutImage / SHM) | Built-in Atlas / Pango | **Supported** |
| **macOS (12+)** | Apple Silicon, x86_64 | Cocoa Metal / CoreGraphics | CoreText / Built-in Atlas | **Experimental** |

---

## Quick Start Guide

### 1. Building with CMake

```bash
# Clone the repository
git clone https://github.com/Kerbot-Microsystems/TKGPU.git
cd TKGPU

# Configure Release build
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release

# Build all libraries, tests, and shell
cmake --build build --config Release -j

# Run the test suite
ctest --test-dir build -C Release --output-on-failure
```

### 2. Running the Interactive Shell

The interactive C99 shell evaluates scripts and displays native windows:

```bash
# Windows
.\build\Release\tkgpu_shell.exe -c "button .b -text {Hello TKGPU} -command exit; pack .b; vwait forever"

# Linux
./build/tkgpu_shell -c "button .b -text {Hello TKGPU} -command exit; pack .b; vwait forever"
```

### 3. Using TKGPU as a Python Tkinter Replacement

```python
import sys
# Add TKGPU python binding path
sys.path.insert(0, "path/to/TKGPU/bindings/python")

import tkgpu.tkinter_adapter
# Install drop-in adapter before importing tkinter
tkgpu.tkinter_adapter.install()

import tkinter as tk
from tkinter import ttk

root = tk.Tk()
root.title("TKGPU Accelerated App")
root.geometry("400x300")

label = ttk.Label(root, text="Running on TKGPU Core!", font=("Segoe UI", 14))
label.pack(pady=20)

btn = ttk.Button(root, text="Click Me", command=lambda: label.config(text="Button Clicked!"))
btn.pack(pady=10)

root.mainloop()
```

### 4. Direct C Embedding

```c
#include <stdio.h>
#include "TKGPUHost.H"

int main(void) {
    TKGPUHost *host = TKGPU_HostCreate();
    if (!host) {
        fprintf(stderr, "Failed to create TKGPU host instance.\n");
        return 1;
    }

    /* Initialize with GUI subsystems active */
    if (TKGPU_HostInit(host, 1) != TKGPU_HOST_OK) {
        fprintf(stderr, "HostInit failed.\n");
        TKGPU_HostClose(host);
        return 1;
    }

    /* Evaluate commands */
    TKGPU_HostEval(host, "button .b -text {Exit} -command exit; pack .b");

    /* Process event loop */
    while (TKGPU_HostWindows() > 0) {
        TKGPU_HostEvent(TKGPU_HOST_WINDOW_EVENTS | TKGPU_HOST_TIMER_EVENTS);
    }

    TKGPU_HostClose(host);
    return 0;
}
```

---

## Getting Help & Support

- **Repository Issues:** [https://github.com/Kerbot-Microsystems/TKGPU/issues](https://github.com/Kerbot-Microsystems/TKGPU/issues)
- **Official Website:** [https://kerbotmicrosystems.com/](https://kerbotmicrosystems.com/)
- **Licensing:** Licensed under the permissive [MIT License](../LICENSE).
