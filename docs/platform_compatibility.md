# TKGPU Platform Compatibility Matrix

> **Evidence Category: 3. Platform Compatibility (OS, Architecture & Display Backends)**
> This document records the verified compatibility status of TKGPU across operating systems, CPU architectures, windowing backends, and DPI/text stacks. Every status label below strictly reflects **recorded evidence** — targets without recorded build and runtime evidence are explicitly marked as unverified or experimental.
>
> - For local workstation performance measurements (AMD Ryzen 7 5700X), see **[Local Benchmarks](benchmarks_and_tuning.md)**.
> - For automated GitHub Actions verification (`windows-latest`, `ubuntu-latest`), see **[CI Tests](ci_tests.md)**.
> - For legacy Windows acceptance gates, see **[Windows Compatibility Contract](platform/WindowsCompatibility.md)**.

---

## 1. Evidence Tier Definitions

| Tier | Meaning |
| :--- | :--- |
| **CI + Local Verified** | Automated GitHub Actions CI passes AND real interactive GUI/benchmark execution has been recorded on physical hardware. |
| **CI Verified (Headless / Xvfb)** | Automated GitHub Actions CI builds and passes CTest + Python Host qualification under virtual display (`Xvfb`), without separate physical-hardware benchmark records in this repo. |
| **Local VM Verified** | Target-specific PE/CRT build passed static import audit, automated tests passed, AND real interactive application GUI execution (Kerbot Drone on standalone TKGPU, zero stock Tcl/Tk) has been recorded in a live OS VM. |
| **Source-Implemented / Unverified** | Backend or portable C99 code exists in the repository, but no automated CI job or recorded runtime evidence exists for this OS/architecture combination yet. |
| **Contract Target (Unverified)** | Explicitly tracked architectural target requiring target-specific toolchain, PE/CRT audit, and real OS/VM runtime verification before support is claimed. |

---

## 2. Operating System & Architecture Matrix

| Platform | Architecture | Windowing & Graphics Backend | Text Shaping Engine | Current Evidence Status | Verification Source |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **Windows 10 / 11** | `x86_64` (`AMD64`) | Win32 + Direct3D 11 (optional) / GDI DIB fallback | Uniscribe (`TKGPU_NATIVE_TEXT=1`) / Bitmap fallback | **CI + Local Verified** | GitHub Actions (`windows-latest`, MSVC) + Local PC (Windows 10 `10.0.19045`, AMD Ryzen 7 5700X, MinGW GCC 16.2.0) |
| **Windows 10 / 11** | `x86`, `ARM64` | Win32 + GDI / D3D11 | Uniscribe / Bitmap fallback | **Source-Implemented / Unverified** | No `x86` or `ARM64` CI runner or runtime evidence recorded |
| **Ubuntu Linux** | `x86_64` | X11 (MIT-SHM shared memory + `XPutImage` fallback) | Pango/Cairo (`TKGPU_NATIVE_TEXT=1`) / Bitmap fallback | **CI Verified (Xvfb)** | GitHub Actions (`ubuntu-latest`, GCC, `xvfb-run` CTest + `TKGPUQualifyHost.py`) |
| **Debian / RHEL / Fedora Linux** | `x86_64`, `AArch64` | X11 (MIT-SHM / `XPutImage`) | Pango/Cairo / Bitmap fallback | **Source-Implemented / Unverified** | Portable POSIX/X11 code; no dedicated CI runner or runtime record in repo |
| **FreeBSD / OpenBSD** | `x86_64` | X11 (`XPutImage` / MIT-SHM) | Pango/Cairo / Bitmap fallback | **Source-Implemented / Unverified** | Portable POSIX/X11 code; no BSD CI or runtime evidence recorded |
| **macOS (12+)** | `arm64`, `x86_64` | Experimental Cocoa (`TKGPUCocoaHost.m`) | Built-in bitmap fallback | **Experimental / Unverified** | Source adapter only; no macOS CI runner or runtime qualification recorded |
| **Windows 7 / 8 / 8.1** | `x86`, `x86_64` | Win32 + GDI / D3D11 | Uniscribe / Bitmap fallback | **Contract Target (Unverified)** | See [Windows Compatibility Contract](platform/WindowsCompatibility.md) |
| **Windows Vista** | `x86`, `x86_64` | Win32 + GDI | Uniscribe / Bitmap fallback | **Contract Target (Unverified)** | See [Windows Compatibility Contract](platform/WindowsCompatibility.md) |
| **Windows XP (SP3)** | `x86` | Legacy Win32 GDI (`-DTKGPU_LEGACY_WINDOWS=ON -DTKGPU_LEGACY_WINDOWS_TARGET=xp`) | Uniscribe (`TKGPU_NATIVE_TEXT=1`, `Tahoma` / `Lucida Console`) / Bitmap fallback | **Local VM Verified** | PE32 OS 5.1 / MSVCRT (`llvm-mingw` `i686-w64-mingw32-gcc`, 7 base XP DLLs), `72/72` CTest + Python 3.8 x86 host tests, live Kerbot Drone GUI launch in Windows XP Pro SP3 (`5.1.2600`) VirtualBox VM (zero stock Tcl/Tk) |
| **ReactOS 0.4.16** | `x86` | Legacy Win32 GDI (`-DTKGPU_LEGACY_WINDOWS=ON -DTKGPU_LEGACY_WINDOWS_TARGET=xp`) | Uniscribe (`TKGPU_NATIVE_TEXT=1`, `Tahoma` / `Lucida Console`) / Bitmap fallback | **Local VM Verified** | Same audited XP PE32 / MSVCRT build; live interactive Kerbot Drone GUI (main workspace, Canvas grid/rulers, Combobox, Listbox, Text, Scrollbar, modal dialogs, Ukrainian Uniscribe text) in ReactOS `0.4.16-x86` (`NT 5.2 Build 3790 SP3`) VirtualBox VM (zero stock Tcl/Tk) |
| **Windows 95 / 98 / 98 SE** | `x86` | Legacy Win32 GDI ANSI (`-DTKGPU_LEGACY_WINDOWS=ON`) | Built-in bitmap / `.tgf` font pack | **Contract Target (Unverified)** | Experimental build profile; requires Win9x-safe CRT, PE audit & VM run |

---

## 3. Display Scaling (DPI) & Windowing Scope

| Capability | Windows (`TKGPUWinHost.C` + `TKGPUWinDpi.C`) | Linux (`TKGPULinuxHost.C` + Wayland / X11) |
| :--- | :--- | :--- |
| **Display Scaling Architecture** | Per-Monitor DPI v2 (`SetProcessDpiAwarenessContext` / `GetDpiForWindow` / `AdjustWindowRectExForDpi` / `GetSystemMetricsForDpi`), opt-out via `TKGPU_DPI_AWARENESS=0` | Unified runtime dispatcher (`TKGPU_WINDOW_BACKEND=auto\|wayland\|x11`) with automatic Wayland -> X11 fallback |
| **Dynamic Per-Monitor DPI (`WM_DPICHANGED` / `<<DPIChanged>>`)** | **Implemented & Tested** (`WM_DPICHANGED`, per-window DPI text cache isolation, `tk scaling`, `winfo fpixels`/`pixels`, `tkgpu::dpi`, `tkgpu::scale`) | **Implemented** (`wl_output` scale, `wl_surface.preferred_buffer_scale`, `wp_fractional_scale_v1` + `wp_viewporter`, and X11 `XRandR` + `Xft.dpi`) |
| **Wayland Native Protocol** | N/A | **Implemented** (`xdg-shell`, `wl_shm` double-buffering, `wp_viewporter`, `wp_fractional_scale_v1`, `zxdg_decoration_manager_v1`, `xkbcommon` keyboard, `wayland-cursor`) |
| **Legacy Windows (Win9x / XP / ReactOS)** | Zero new static DLL imports (`GetProcAddress` runtime resolution; XP/Win9x keeps 96 DPI / GDI fallback cleanly) | N/A |
| **Custom Window Embedding (`winfo id`)** | Supported (`HWND`) | Supported (`Window` XID on X11, `wl_surface` object ID on Wayland) |

---

## 4. Compatibility Scope vs. Stock Tcl/Tk 8.6

TKGPU implements a **High-Parity Subset** of Tcl/Tk 8.6 and Python `tkinter`, **not** a 100% drop-in replacement for arbitrary legacy Tcl/Tk applications or binary Tcl C extensions.

- **Supported without modification:** Standard Tk/Ttk widget trees, `pack`/`grid`/`place` layout, retained Canvas vector/image/text/window items, `after` timers, virtual/pointer/keyboard event bindings, `ttk::style` themes, `tk scaling` / `winfo fpixels` / `<<DPIChanged>>`, and Python `tkgpu.Host` / `tkgpu.tkinter_adapter`.
- **Out of scope / Not drop-in:** Arbitrary third-party binary Tcl C extensions expecting raw internal `Tcl_Interp` / `Tk_Window` layouts (unless explicitly bridged via optional reference stubs), and unverified historical OS targets listed in Section 2.
