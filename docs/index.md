# TKGPU Framework Documentation

[TKGPU 0.40.0 — native tables, Windows builds and compatibility tests](abi-0.40.0.md)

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
| **[Python Integration & Tkinter Guide](python_binding.md)** | Python adapter and high-parity Tkinter bridge | `tkgpu.Host`, `tkinter_adapter`, thread-safe mailbox dispatch, zero-copy Pillow image transfer, wantobjects, tagged results. |
| **[1. Local Benchmarks & Tuning](benchmarks_and_tuning.md)** | Real measurements on developer workstation (AMD Ryzen 7 5700X) | `TKGPUTkinterBenchmark.py`, `TKGPUHostFFIBenchmark.py`, `TKGPUSceneBenchmark.C`, binary/RSS footprint, tuning environment variables. |
| **[2. CI Tests (GitHub Actions)](ci_tests.md)** | Automated cloud CI verification (`windows-latest`, `ubuntu-latest`) | `.github/workflows/ci.yml` jobs, CTest suite, `tkgpu_host_bundle`, `TKGPUQualifyHost.py --require-pillow`, qualification artifacts. |
| **[3. Platform Compatibility](platform_compatibility.md)** | OS, architecture & DPI verification matrix | Evidence tiers separating CI-verified, locally verified, experimental, and unverified contract targets. |
| **[Windows Compatibility Contract](platform/WindowsCompatibility.md)** | Windows platform specifications & legacy gates | Modern Windows (10/11) x64 evidence, legacy Windows 95/98/XP/7 acceptance gates, PE/CRT audit rules. |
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

5. **Cross-Platform Native Presentation & Modular Subsystems:**
   - **Windows:** Per-Monitor DPI v2 (`WM_DPICHANGED`), Direct3D 11 + GDI fallback, Win11 Mica/Acrylic/Dark Mode (`dwmapi`), COM `IFileDialog`, Drag-and-Drop (`WM_DROPFILES`), System Tray & Notifications, Rich Clipboard (`CF_DIB`/HTML/Files), Windows UI Automation (`WM_GETOBJECT`), and dynamic WebView2 child host.
   - **Linux / POSIX:** Native Wayland (`xdg-shell`, double-buffered `wl_shm`, `wp_fractional_scale_v1` + `wp_viewporter`, `zxdg_decoration_manager_v1`, `xkbcommon`) with automatic X11 + MIT-SHM + `XRandR` DPI fallback, Pango/Cairo native text, and desktop notifications.
   - **macOS:** Cocoa window adapter with Retina `backingScaleFactor` DPI tracking and native Apple CoreText (`TKGPUCoreText.C`) text shaping.
   - **3D, Effects & FPV Video:** Modular Z-buffered 3D viewport (`tkgpu::scene3d` — OBJ meshes, Blinn-Phong/Lambert/Textured/Wireframe/Depth shaders, LiDAR point clouds), SDF anti-aliased `-radius`/`-shadow`/`-gradient`/blur effects, and direct BGRA/NV12 FPV video frame ingestion (`TKGPU_HostPhotoBlitBGRA` / `TKGPU_HostPhotoBlitNV12`).

---

## Platform Support Matrix

> See **[Platform Compatibility](platform_compatibility.md)** for full evidence tier definitions, DPI scope, and verification sources.

| Platform | Architecture | Windowing & Graphics Backend | Text Shaping Engine | Current Evidence Status |
| :--- | :--- | :--- | :--- | :--- |
| **Windows 10 / 11** | `x86_64` | Win32 Per-Monitor DPI v2 + Direct3D 11 / GDI Fallback | Uniscribe Native / Bitmap Fallback | **CI + Local Verified** (`windows-latest` MSVC & local MinGW, `84/84` CTest) |
| **Windows 10 / 11** | `x86`, `ARM64` | Win32 + GDI / D3D11 | Uniscribe Native / Bitmap Fallback | **Source-Implemented / Unverified** |
| **Ubuntu Linux** | `x86_64` | Native Wayland (`xdg-shell` / `wl_shm` / HiDPI) + X11 (MIT-SHM / `XRandR`) | Pango/Cairo / Bitmap Fallback | **CI Verified (Xvfb + Headless Weston 2x HiDPI)** (`ubuntu-latest` GCC) |
| **Debian / RHEL / Fedora Linux** | `x86_64`, `AArch64` | Native Wayland + X11 (MIT-SHM / `XRandR`) | Pango/Cairo / Bitmap Fallback | **Source-Implemented / Unverified** |
| **FreeBSD / OpenBSD** | `x86_64` | X11 (`XPutImage` / MIT-SHM) / Wayland | Pango/Cairo / Bitmap Fallback | **Source-Implemented / Unverified** |
| **macOS (12+)** | `arm64`, `x86_64` | Cocoa (`TKGPUCocoaHost.m` + Retina DPI) | CoreText Native (`TKGPUCoreText.C`) / Bitmap Fallback | **Source-Implemented / Unverified** |
| **Windows XP (SP3)** | `x86` | Legacy Win32 GDI (`-DTKGPU_LEGACY_WINDOWS_TARGET=xp`) | Uniscribe (`Tahoma` / `Lucida Console`) / Bitmap Fallback | **Local VM Verified** (PE32 OS 5.1 / MSVCRT, `72/72` CTest, live Kerbot Drone GUI in XP SP3 VM) |
| **ReactOS 0.4.16** | `x86` | Legacy Win32 GDI (`-DTKGPU_LEGACY_WINDOWS_TARGET=xp`) | Uniscribe (`Tahoma` / `Lucida Console`) / Bitmap Fallback | **Local VM Verified** (XP PE32 / MSVCRT, live interactive Kerbot Drone GUI in ReactOS 0.4.16 VM) |
| **Windows 95 / 98 / Vista / 7 / 8.1** | `x86`, `x86_64` | Win32 GDI (legacy options for 95/98) | Uniscribe / `.tgf` Font Pack | **Contract Target (Unverified)** |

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
