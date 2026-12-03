# TKGPU Rendering Pipeline & Platform Backends

This document provides a deep technical reference for the graphics pipeline, rasterization engines, hardware presentation adapters, text shaping systems, and color pipelines implemented in **TKGPU**.

---

## 1. Graphics Pipeline Overview

The TKGPU rendering architecture decouples scene definition from presentation. Instead of drawing directly to screen contexts, the engine processes scenes through four distinct stages:

```
┌─────────────────────────────────────────────────────────────┐
│ 1. Retained Scene Definition                                │
│    - Widgets and Canvas construct scene nodes               │
│    - Coordinates normalized in window space                 │
└──────────────────────────────┬──────────────────────────────┘
                               │
                               ▼
┌─────────────────────────────────────────────────────────────┐
│ 2. Damage Evaluation & Clipping                             │
│    - Union of invalidated bounding rectangles               │
│    - Bounded Damage Rect = (DirtyRects ∩ Viewport)          │
│    - Early-out for unchanged regions                        │
└──────────────────────────────┬──────────────────────────────┘
                               │
                               ▼
┌─────────────────────────────────────────────────────────────┐
│ 3. Multi-Threaded Parallel Rasterization                    │
│    - Damage rect split into horizontal strips               │
│    - Worker threads render scanlines in parallel            │
│    - Anti-aliased vector paths and alpha blending           │
└──────────────────────────────┬──────────────────────────────┘
                               │
                               ▼
┌─────────────────────────────────────────────────────────────┐
│ 4. Platform Presentation Backend                            │
│    ├─ Windows: Direct3D 11 Hardware Swapchain (DXGI)        │
│    ├─ Windows: Win32 GDI DIB Section (Legacy / Fallback)    │
│    ├─ Linux:   X11 MIT-SHM Shared Memory XImage             │
│    ├─ Linux:   X11 XPutImage (Standard Network Protocol)   │
│    └─ macOS:   Cocoa CoreGraphics / Metal (Experimental)    │
└─────────────────────────────────────────────────────────────┘
```

---

## 2. Multi-Threaded Software Rasterizer

At the core of TKGPU is an ISO C99 software rasterizer designed for deterministic, high-throughput CPU rendering without external graphics dependencies.

### 2.1 Slice Partitioning Algorithm

When a damaged region has height $H_{\text{damage}}$, the engine partitions the region across $N$ worker threads:

$$H_{\text{slice}} = \left\lceil \frac{H_{\text{damage}}}{N} \right\rceil$$

$$\text{Thread } k \text{ renders rows: } \quad y \in \left[ y_0 + k \cdot H_{\text{slice}}, \; \min(y_0 + (k+1) \cdot H_{\text{slice}}, \; y_1) \right)$$

- **Thread Pool Size:** Configured via `TG_MAX_PAINT_THREADS` (clamped between 1 and 64; defaults to logical core count).
- **Zero-Allocation Operation:** Slices write directly into non-overlapping memory spans of the target RGBA8 canvas buffer. No thread synchronization or locks are required during pixel writing.

### 2.2 Vector Rasterization Math

- **Lines:** Bresenham and fractional subpixel DDA algorithms with half-open pixel coordinate boundaries.
- **Polygons:** Even-odd and non-zero winding rule edge-table scanline rasterization.
- **Ellipses:** Midpoint circle algorithm with bounding-box clipping and optional smooth antialiasing.

---

## 3. Windows Presentation Backend

The Windows backend (`src/platform/window/win32/`) provides dual-tier presentation: modern hardware acceleration via Direct3D 11, and a rock-solid GDI DIB fallback for older OS releases or virtualized environments.

```
┌──────────────────────────────────────────────────────────────┐
│                    TKGPU Windows Host                        │
│                   (TKGPUWinHost.C)                           │
└──────────────────────────────┬───────────────────────────────┘
                               │
            ┌──────────────────┴──────────────────┐
            ▼ (Supported GPU)                     ▼ (Device Loss / VM / XP)
┌───────────────────────────────┐     ┌───────────────────────┐
│     Direct3D 11 Present       │     │    Win32 GDI DIB      │
│   (TKGPUD3D11Present.C)       │     │   (SetDIBitsToDevice) │
│  - DXGI Swapchain             │     │  - BitBlt / SetDIBits │
│  - Dynamic 2D Texture Upload  │     │  - Fast CPU blit      │
│  - VSync / Present (FL 10.0+) │     │  - Legacy OS support  │
└───────────────────────────────┘     └───────────────────────┘
```

### 3.1 Direct3D 11 Hardware Presentation (`TKGPUD3D11Present.C`)

- **Minimum Feature Level:** Direct3D 11 with Feature Level 10.0 or higher.
- **Swapchain Configuration:** `DXGI_SWAP_CHAIN_DESC` configured with `DXGI_FORMAT_B8G8R8A8_UNORM`, `DXGI_USAGE_RENDER_TARGET_OUTPUT`, and 2 backbuffers (`DXGI_SWAP_EFFECT_DISCARD` or `DXGI_SWAP_EFFECT_FLIP_DISCARD`).
- **Texture Upload:** The rasterized CPU framebuffer is transferred to an internal staging texture or directly updated via `ID3D11DeviceContext::UpdateSubresource` restricted to the damaged subregion.
- **Device Loss Recovery:** If `Present` returns `DXGI_ERROR_DEVICE_REMOVED` or `DXGI_ERROR_DEVICE_RESET`, the presenter releases all DirectX resources, notifies the host, and falls back seamlessly to GDI without crashing the application.

### 3.2 Win32 GDI DIB Fallback

- Employs a 32-bpp top-down DIB Section (`BITMAPINFOHEADER` with negative height).
- Blits dirty rectangles directly to window `HDC` using `SetDIBitsToDevice` or `BitBlt`.
- Compatible with all Windows versions from Windows 2000 through modern Windows 11.

---

## 4. Linux / POSIX X11 Presentation Backend

The Linux backend (`src/platform/window/x11/`) interfaces directly with the X11 protocol via `Xlib` and the MIT-SHM extension.

### 4.1 MIT-SHM Shared Memory (`TKGPUX11Shm.C`)

On local X11 displays, sending pixel buffers over Unix domain sockets with standard `XPutImage` introduces memory copying overhead. TKGPU uses the **MIT-SHM extension** for zero-copy presentation:

1. **Shared Memory Segment:** Allocates shared POSIX/SysV memory via `shmget` and attaches it to both the client process and the X server via `shmat` and `XShmAttach`.
2. **XShmCreateImage:** Wraps the shared buffer in an `XImage` matching the root visual (TrueColor 24/32-bit).
3. **Partial Damage Presentation:**
   ```c
   XShmPutImage(display, window, gc, shm_image,
                damage_x, damage_y, damage_x, damage_y,
                damage_w, damage_h, False);
   XSync(display, False);
   ```
4. **Buffer Resizing:** If the window dimensions expand beyond the allocated segment capacity, the old SHM segment is detached and destroyed, and a new segment is allocated transparently.

### 4.2 Standard X11 Network Fallback

If running over remote SSH X11 forwarding or on displays lacking MIT-SHM support (or when disabled via `TKGPU_SHM_FORCE_DISABLE=1`), the backend automatically falls back to standard client-side `XCreateImage` and `XPutImage`.

### 4.3 Native Window Embedding (`winfo id`)

TKGPU windows provide fully compliant X11 Window IDs accessible via `winfo id`. Third-party applications or child processes can reparent windows via `XReparentWindow` or embed OpenGL/Vulkan contexts seamlessly.

---

## 5. Text Shaping & Typography Engine

TKGPU features a multi-tiered text engine capable of handling Unicode scripts, Latin ligatures, and bidirectional text:

```
┌─────────────────────────────────────────────────────────────┐
│                    Text Layout Engine                       │
│                     (TKGPUNativeText.C)                     │
└──────────────────────────────┬──────────────────────────────┘
                               │
            ┌──────────────────┴──────────────────┐
            ▼ (Windows)                           ▼ (POSIX / Linux)
┌───────────────────────────────┐     ┌───────────────────────┐
│       Uniscribe Native        │     │     Pango / Cairo     │
│   ScriptItemize / ScriptShape │     │ (TKGPU_NATIVE_TEXT=1) │
│  - OpenType ligatures         │     │ - Subpixel font cache │
│  - BiDi & complex scripts     │     │ - System font lookup  │
└───────────────┬───────────────┘     └───────────┬───────────┘
                │                                 │
                └────────────────┬────────────────┘
                                 ▼ (Fallback / Embedded)
┌─────────────────────────────────────────────────────────────┐
│                Built-in Glyph Atlas Cache                   │
│  - 8-bit alpha glyph textures with LRU eviction             │
│  - Optional .tgf Unicode font pack (TKGPUUnicodeFontPack.py)│
└─────────────────────────────────────────────────────────────┘
```

### 5.1 Windows Uniscribe
- Invokes `ScriptItemize`, `ScriptShape`, and `ScriptTextOut` for complex script analysis (Arabic, Devanagari, Hebrew).
- Uses system font linking to resolve missing Unicode glyphs automatically.

### 5.2 Linux Pango / Cairo (`TKGPU_NATIVE_TEXT=1`)
- Utilizes FreeType and HarfBuzz via Pango/Cairo to perform full font metric evaluation and subpixel antialiasing.
- Caches rendered glyph masks in an internal LRU texture atlas to avoid recurring rasterization costs.

### 5.3 Offline Unicode Font Pack (`.tgf`)
For air-gapped, embedded, or legacy OS environments lacking modern font engines, TKGPU can load a pre-indexed binary glyph pack created with `tools/TKGPUUnicodeFontPack.py`:

```bash
# Generate binary font pack from unifont or hex font:
python tools/TKGPUUnicodeFontPack.py unifont.hex unicode.tgf

# Run application using font pack:
export TKGPU_LEGACY_FONT_PACK=unicode.tgf
export TKGPU_NATIVE_TEXT=1
```

---

## 6. Color Pipeline & Alpha Blending

### 6.1 Pixel Format Specifications

All internal framebuffers and canvas contexts standardize on tightly packed **RGBA8 / BGRA8** (32 bits per pixel):

| Channel | Bit Depth | Little-Endian Byte Offset | Description |
| :--- | :--- | :--- | :--- |
| **Red (R)** | 8 bits | Byte 0 (or Byte 2 in BGRA) | Red color component ($0 \dots 255$) |
| **Green (G)**| 8 bits | Byte 1 | Green color component ($0 \dots 255$) |
| **Blue (B)** | 8 bits | Byte 2 (or Byte 0 in BGRA) | Blue color component ($0 \dots 255$) |
| **Alpha (A)**| 8 bits | Byte 3 | Opacity ($0 = \text{transparent}, 255 = \text{opaque}$) |

### 6.2 Alpha Blending Equation

Source pixels with alpha are blended over opaque destination pixels using integer fixed-point arithmetic (`tg_pixel_blend`):

$$C_{\text{out}} = \frac{C_{\text{src}} \cdot A_{\text{src}} + C_{\text{dst}} \cdot (255 - A_{\text{src}})}{255}$$

In optimized C99 fixed-point integer math:

```c
uint32_t tg_pixel_blend(uint32_t dst_rgb, uint32_t src_rgba) {
    uint32_t a = src_rgba & 0xFFu;
    if (a == 255u) return (src_rgba >> 8);
    if (a == 0u)   return dst_rgb;

    uint32_t inv_a = 255u - a;
    uint32_t sr = (src_rgba >> 24) & 0xFFu;
    uint32_t sg = (src_rgba >> 16) & 0xFFu;
    uint32_t sb = (src_rgba >> 8)  & 0xFFu;

    uint32_t dr = (dst_rgb >> 16) & 0xFFu;
    uint32_t dg = (dst_rgb >> 8)  & 0xFFu;
    uint32_t db = (dst_rgb)       & 0xFFu;

    uint32_t r = (sr * a + dr * inv_a + 127u) / 255u;
    uint32_t g = (sg * a + dg * inv_a + 127u) / 255u;
    uint32_t b = (sb * a + db * inv_a + 127u) / 255u;

    return (r << 16) | (g << 8) | b;
}
```

---

## 7. Platform Backend Feature Comparison

| Capability | Windows Direct3D 11 | Windows GDI DIB | Linux Wayland (`wl_shm`) | Linux X11 MIT-SHM | macOS Cocoa |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **Hardware Acceleration** | Yes (Direct3D 11) | No (CPU DIB) | Compositor SHM scanout | Yes (Shared Mem Bus) | CoreGraphics / Metal |
| **Zero-Copy Presentation** | Direct Subresource | Direct DIB blit | Double-buffered `wl_shm` | Yes (MIT-SHM) | Direct Layer Blit |
| **Damage Clipping** | Sub-rect upload | Bounded blit | `wl_surface_damage_buffer` | Sub-rect PutImage | Dirty rect draw |
| **OS Support** | Win 7 / 8 / 10 / 11 | Win 95 / XP through 11 | Modern Linux (`xdg-shell`) | Any X11 Display | macOS 12+ (Exp.) |
| **Display & DPI Scaling** | Per-Monitor DPI v2 | Per-Monitor DPI v2 / Legacy GDI | Fractional (`wp_fractional_scale_v1` + `wp_viewporter`) & Integer Scale | `XRandR` + `Xft.dpi` | Retina 2x Point Scaling |
| **Dynamic Multi-Monitor DPI** | Yes (`WM_DPICHANGED`) | Yes (`WM_DPICHANGED`) | Yes (Output & Fractional Scale) | Yes (`RRScreenChangeNotify`) | Planned |
| **Device Loss Recovery** | Automatic GDI switch | N/A | N/A | N/A | N/A |

### 7.1 Display Resolution & DPI Scaling Architecture

TKGPU provides modular per-window DPI management (`src/platform/display/TKGPUDisplayScale.C`) across all native window backends:
- **Windows (`src/platform/window/win32/TKGPUWinDpi.C`):** Runtime-resolves `SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)`, `GetDpiForWindow`, `AdjustWindowRectExForDpi`, and `GetSystemMetricsForDpi` without adding static imports (preserving Windows 95/98/XP/ReactOS compatibility). Handles `WM_DPICHANGED` dynamically, rescales window geometry and icons, isolates native Uniscribe glyph caches per DPI, and emits `<<DPIChanged>>`.
- **Linux Wayland (`src/platform/window/wayland/`):** Native `xdg-shell` + double-buffered `wl_shm` + `xkbcommon` backend with automatic Wayland -> X11 runtime dispatch (`src/platform/window/linux/TKGPULinuxHost.C`). Renders crisp 1:1 physical pixel buffers using `wp_fractional_scale_v1` + `wp_viewporter` (for 125%/150%/175% fractional scales) or `wl_surface_set_buffer_scale` (for 2x/3x integer scales), updating `tkgpu::dpi` and emitting `<<DPIChanged>>` when windows move across outputs.
- **Linux X11 (`src/platform/window/x11/TKGPUX11Dpi.C`):** Tracks per-monitor DPI via `XRandR` (`RRScreenChangeNotify` + output physical metrics) alongside `Xft.dpi` and desktop scale environment variables.
- **Scripting API:** Supports standard `tk scaling`, `winfo fpixels`, `winfo pixels`, `winfo screenmmwidth`/`screenmmheight`, `<<DPIChanged>>`, plus `tkgpu::dpi`, `tkgpu::scale`, `tkgpu::window_backend`, and `tkgpu::dpi_awareness`.

---

## 8. Rendering Environment Variables Reference

| Environment Variable | Allowed Values | Default | Effect |
| :--- | :--- | :--- | :--- |
| `TG_MAX_PAINT_THREADS` | Integer ($1 \dots 64$) | Logical Cores | Configures worker threads in parallel software rasterizer. |
| `TKGPU_NATIVE_TEXT` | `0` or `1` | `1` | Enables Uniscribe (Windows) or Pango/Cairo (Linux) text shaping. |
| `TKGPU_WINDOW_BACKEND` | `auto`, `wayland`, `x11` | `auto` | Selects Linux windowing backend (`auto` prefers native Wayland when `WAYLAND_DISPLAY` is set, falling back to X11). |
| `TKGPU_DPI_AWARENESS` | `auto`, `system`, `0` | `auto` | Controls Windows process DPI awareness (`auto` enables Per-Monitor DPI v2; `0` opts out to OS DWM virtualization). |
| `TKGPU_DPI` | Integer ($48 \dots 768$) | *(auto)* | Overrides automatic X11 DPI detection on Linux. |
| `TKGPU_SHM_FORCE_DISABLE` | `0` or `1` | `0` | Forces Linux X11 backend to use standard `XPutImage` instead of MIT-SHM. |
| `TKGPU_DAMAGE_DEBUG` | `0` or `1` | `0` | Outlines redrawn dirty rectangles with colored borders for visual debugging. |
| `TKGPU_LEGACY_FONT_PACK` | Path to `.tgf` file | *(none)* | Path to offline Unicode indexed glyph pack. |
| `TKGPU_LINEAR_WIDGET_LOOKUP`| `0` or `1` | `0` | Disables 32 KiB open-addressed widget path index, forcing linear search. |
