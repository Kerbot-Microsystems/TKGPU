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
| **Windows 10 / 11** | `x86_64` (`AMD64`) | Win32 + Direct3D 11 (UI + HLSL 3D/LiDAR GPU) / GDI DIB fallback | Uniscribe (`TKGPU_NATIVE_TEXT=1`) / Bitmap fallback | **CI + Local Verified** | GitHub Actions (`windows-latest`, MSVC + `pip install` wheel) + Local PC (Windows 10 `10.0.19045`, MinGW GCC 16.2.0, `85/85` CTest, `d3d11-hardware`, `win32-uia-fragment-tree`) |
| **Windows 10 / 11** | `x86`, `ARM64` | Win32 + GDI / D3D11 | Uniscribe / Bitmap fallback | **Source-Implemented / Unverified** | No `x86` or `ARM64` CI runner or runtime evidence recorded |
| **Ubuntu Linux** | `x86_64` | Native Wayland (`xdg-shell`, `wl_shm`, `wl_data_device` clipboard+DnD, `text-input-v3` IME, CSD, optional EGL/GLES2) + X11 (MIT-SHM / XRandR) | Pango/Cairo (`TKGPU_NATIVE_TEXT=1`) / Bitmap fallback | **CI Verified (Wayland Weston 2x + Xvfb)** | GitHub Actions (`ubuntu-latest`, GCC, Xvfb CTest, headless Weston 2x HiDPI, AT-SPI2 dynamic D-Bus, `pip install` wheel) |
| **Linux ARM64 (Raspberry Pi / Jetson Orin)** | `aarch64` | Wayland / X11 (`cmake/platform/LinuxARM64.cmake`) | Pango/Cairo / Bitmap fallback | **Toolchain-Ready** | Dedicated CMake ARM64 cross-compilation toolchain included |
| **macOS (12+)** | `arm64`, `x86_64` | Native Cocoa Retina HiDPI (`TKGPUCocoaHost.m`) | Apple CoreText (`TKGPUCoreText.C`) / Bitmap fallback | **CI Verified (macOS ARM64)** | GitHub Actions (`macos-latest`, Clang, CoreText + Cocoa Retina, `pip install` wheel) |
| **Android (API 24+)** | `arm64-v8a`, `armeabi-v7a`, `x86_64` | Android NDK `ANativeWindow` + JNI `TKGPUAndroidView` (`cmake/platform/AndroidNDK.cmake`) | Built-in bitmap / native hook | **CI Cross-Compile Verified** | GitHub Actions Android NDK `arm64-v8a` cross-build (`libTKGPUCompat.so`) |
| **iOS (14+)** | `arm64` (Device & Simulator) | Apple UIKit `TKGPUiOSView` + Retina `CALayer` + `UIKeyInput` (`cmake/platform/iOS.cmake`) | Apple CoreText (`TKGPUCoreText.C`) | **CI Cross-Compile Verified** | GitHub Actions `macos-latest` Xcode iOS `arm64` cross-build (`libTKGPUCompat.dylib`) |
| **FreeBSD / OpenBSD** | `x86_64` | X11 (`XPutImage` / MIT-SHM) | Pango/Cairo / Bitmap fallback | **Source-Implemented / Unverified** | Portable POSIX/X11 code; no BSD CI or runtime evidence recorded |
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
| **Wayland Native Protocol** | N/A | **Implemented** (`xdg-shell`, `wl_shm` double-buffering, `wl_data_device` clipboard & DnD, `zwp_text_input_v3` IME, GNOME/Mutter CSD, optional hardware `wayland-egl`/GLES2, `wp_viewporter`, `wp_fractional_scale_v1`, `zxdg_decoration_manager_v1`, `xkbcommon`, `wayland-cursor`) |
| **Accessibility & Screen Readers** | Win32 UI Automation Fragment Tree (`IRawElementProviderFragmentRoot`, `IRawElementProviderFragment`, `IInvokeProvider`, `IValueProvider`, dynamic `uiautomationcore.dll`) | Dynamic AT-SPI2 D-Bus bridge (`dlopen("libdbus-1.so.3")`, zero static deps) + `tkgpu::a11y tree` |
| **Python Distribution** | `pip install tkgpu` PEP 517/518 wheels (`pyproject.toml` + `setup.py`, bundles `tkgp.dll` + `_accelerator`) | `pip install tkgpu` PEP 517/518 wheels (bundles `libTKGPUCompat.so` / `.dylib` + `_accelerator`) |
| **Legacy Windows (Win9x / XP / ReactOS)** | Zero new static DLL imports (`GetProcAddress` runtime resolution; XP/Win9x keeps 96 DPI / GDI fallback cleanly) | N/A |
| **Custom Window Embedding (`winfo id`)** | Supported (`HWND`) | Supported (`Window` XID on X11, `wl_surface` object ID on Wayland) |

---

## 4. Compatibility Scope vs. Stock Tcl/Tk 8.6

TKGPU implements a **High-Parity Subset** of Tcl/Tk 8.6 and Python `tkinter`, **not** a 100% drop-in replacement for arbitrary legacy Tcl/Tk applications or binary Tcl C extensions.

- **Supported without modification:** Standard Tk/Ttk widget trees, `pack`/`grid`/`place` layout, retained Canvas vector/image/text/window items, `after` timers, virtual/pointer/keyboard event bindings, `ttk::style` themes, `tk scaling` / `winfo fpixels` / `<<DPIChanged>>`, and Python `tkgpu.Host` / `tkgpu.tkinter_adapter`.
- **Out of scope / Not drop-in:** Arbitrary third-party binary Tcl C extensions expecting raw internal `Tcl_Interp` / `Tk_Window` layouts (unless explicitly bridged via optional reference stubs), and unverified historical OS targets listed in Section 2.
