# TKGPU Migration & Enterprise Parity Guide

This document provides migration pathways from **Stock Tkinter**, **PyQt / PySide**, **wxPython**, and **Electron** to **TKGPU**, alongside an enterprise troubleshooting decision tree.

---

## 1. Migration from Stock Tkinter (Tcl/Tk 8.6)

For teams maintaining existing Tkinter applications, migrating to TKGPU is designed to be frictionless.

### 1.1 The One-Line Migration Pattern

Add the adapter installation at the very top of your application entry point before any other imports:

```python
# Insert before any "import tkinter"
import tkgpu.tkinter_adapter
tkgpu.tkinter_adapter.install()

# Your existing, unmodified codebase executes identically with TKGPU acceleration:
import tkinter as tk
from tkinter import ttk
```

### 1.2 Tkinter Compatibility Matrix

| Tkinter Component / Feature | Stock Tk 8.6 | TKGPU Engine | Migration Guidance |
| :--- | :--- | :--- | :--- |
| **Core Tk & Ttk Widget Families** | Supported | **High Parity Subset** | Drop-in compatible for standard UI applications. Advanced or platform-specific niche options return explicit defaults or errors. |
| **Geometry Managers (`pack`, `grid`, `place`)** | Supported | **High Parity** | Standard layout options, propagation, and weights supported. |
| **Canvas 2D Shapes & Splines** | Supported | **High Parity** | Retained scene items (rectangles, lines, ovals, text, images, splines) render with smooth antialiasing. |
| **Event Loop & Timers (`after`, `bind`)**| Supported | **High Parity** | Monotonic timer priority queue; standard mouse, keyboard, and virtual event bindings. |
| **Multi-Threaded UI Updates** | Crashes / Deadlocks | **Thread-Safe Mailbox** | Background threads can queue calls safely via `Host.submit_call` or `root.after`. |
| **PIL / Pillow Image Display** | Slow Base64 PPM | **Fast Zero-Copy RGBA** | Direct bulk memory copy through ABI 1.2+ photo write interface. |
| **External Tcl C Extensions (raw `Tcl_Interp*`)**| Supported | **Not Drop-in** | Opaque host ABI does not expose raw internal C pointers unless configured via `TKGPU_EnableReferenceStubs`. |

---

## 2. Competitive Framework Comparison

Why enterprises migrate from heavy GUI frameworks to TKGPU:

| Metric / Dimension | TKGPU (Measured on Ryzen 7 5700X Win10 x64) | PyQt6 / PySide6 | wxPython | Electron / Web |
| :--- | :--- | :--- | :--- | :--- |
| **License** | **Permissive MIT** | GPL / LGPL (Complex) | LGPL-like | MIT / Chromium |
| **Runtime Binary Footprint** | **~1.48 MiB (`libTKGPUCompat.dll`)** | Typically >100 MB | Typically >50 MB | Typically >150 MB |
| **Standalone C CLI Eval** | **5.49 ms (`tkgpu_shell.exe`)** | N/A (C++ / Python runtime) | N/A | N/A |
| **Python GUI WorkingSet Delta** | **+6.45 MiB over base CPython 3.12** | Significantly higher (Qt libs) | Higher (wxWidgets) | Separate Chromium processes |
| **C99 Embedded Host Support** | **Yes (Pure C99)** | C++ only | C++ only | Node.js / V8 |
| **Presentation Backends** | **D3D11 / GDI / X11-SHM** | OpenGL / Vulkan / RHI | Platform Native | Chromium GPU WebGL |
| **Commercial Distribution Risk** | **MIT core (see `THIRD_PARTY_NOTICES.md`)** | LGPL/GPL relinking rules | wxWindows license | Chromium bundle size |

> Exact local workstation methodology and full benchmark outputs are recorded in [Local Benchmarks & Tuning](benchmarks_and_tuning.md).

---

## 3. Enterprise Troubleshooting Decision Tree

Use this diagnostic flowchart and decision table when encountering unexpected behavior:

```
                          [ Issue Encountered ]
                                    │
       ┌────────────────────────────┼────────────────────────────┐
       ▼                            ▼                            ▼
[ Threading Exception ]     [ Blurry / Missing Text ]   [ Graphical Artifacts ]
       │                            │                            │
       ▼                            ▼                            ▼
 Check caller thread        Verify TKGPU_NATIVE_TEXT     Inspect dirty rects
 Foreign thread mutating?   Is Pango/Uniscribe loaded?   TKGPU_DAMAGE_DEBUG=1
       │                            │                            │
       ▼                            ▼                            ▼
 Use root.after() or         Set TKGPU_NATIVE_TEXT=1      Check z-order bias
 Host.submit_call()          or load .tgf font pack       or disable MIT-SHM
```

### 3.1 Troubleshooting Lookup Table

| Symptom | Probable Cause | Corrective Action |
| :--- | :--- | :--- |
| `RuntimeError: foreign thread call rejected` | A background worker thread attempted to invoke widget methods directly. | Wrap the update in `root.after(0, callback, *args)` or use `host.submit_call()`. |
| **Text renders as empty boxes / missing glyphs** | System lacks Unicode fonts for requested language or running on legacy OS without Pango. | Ensure `TKGPU_NATIVE_TEXT=1` is active, or bundle an offline glyph pack via `TKGPU_LEGACY_FONT_PACK=unicode.tgf`. |
| **Window black or flickering on Linux VM** | VirtualBox or VMware graphics driver has buggy MIT-SHM shared memory integration. | Run with `TKGPU_SHM_FORCE_DISABLE=1` to force socket-based standard `XPutImage`. |
| **High CPU usage during Canvas animations** | Redrawing entire Canvas from scratch instead of mutating existing item coordinates. | Use `.coords(item_id, *new_coords)` or `.move(tag, dx, dy)` instead of deleting and recreating items. |
| **Direct3D 11 device lost on hybrid laptop** | OS switched from integrated GPU to dedicated GPU under load. | TKGPU automatically falls back to Win32 GDI presentation without crashing. |
| **PyInstaller executable fails to start** | `tkgpu_compat.dll` was not collected in the root output folder. | Ensure `binaries=[('path/to/tkgpu_compat.dll', '.')]` is declared in your `.spec` file. |
