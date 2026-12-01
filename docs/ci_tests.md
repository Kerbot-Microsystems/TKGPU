# TKGPU Continuous Integration (CI Tests)

> **Evidence Category: 2. CI Tests (GitHub Actions Cloud Infrastructure)**
> This document describes the automated builds and test suites executed on **GitHub Actions cloud virtual machines** (`windows-latest`, `ubuntu-latest`).
>
> **Important Distinction:** GitHub Actions runners are shared cloud virtual machines operated by GitHub — they are **not** the developer's physical workstation (AMD Ryzen 7 5700X). Performance numbers are never attributed to CI runners; local workstation measurements are documented separately in **[Local Benchmarks](benchmarks_and_tuning.md)**.
> For OS/architecture compatibility contracts, see **[Platform Compatibility](platform_compatibility.md)**.

---

## 1. Workflow Overview

Automated CI is defined in [`.github/workflows/ci.yml`](../.github/workflows/ci.yml) and triggers automatically on every `push` to `main`, every `pull_request` targeting `main`, and manual `workflow_dispatch`.

| CI Job | GitHub Actions Runner | Toolchain | Windowing / Text Stack | Qualification Artifact |
| :--- | :--- | :--- | :--- | :--- |
| **`windows-build-and-test`** | `windows-latest` (x64 cloud VM) | MSVC (CMake `-A x64`, `Release`), Python 3.12 | Win32 / Direct3D 11 / GDI / Uniscribe | `tkgpu-windows-qualification` (`qualification-report.json`) |
| **`linux-build-and-test`** | `ubuntu-latest` (x86_64 cloud VM) | GCC (`build-essential`, CMake `Release`), Python 3.12 | X11 / MIT-SHM / Pango+Cairo under `Xvfb` | `tkgpu-linux-qualification` (`qualification-report.json`) |

---

## 2. Automated Verification Pipeline

Both CI jobs execute the following deterministic gates in order:

### 2.1 Windows CI (`windows-latest`, x64, MSVC)
1. **Configure & Build:**
   ```powershell
   cmake -S . -B build -A x64 -DCMAKE_BUILD_TYPE=Release -DPython3_EXECUTABLE="${{ env.pythonLocation }}/python.exe"
   cmake --build build --config Release --parallel 2
   ```
2. **CTest Unit, ABI & Widget Suite:**
   ```powershell
   ctest --test-dir build -C Release --output-on-failure --timeout 120
   ```
   Verifies C99 interpreter core, expressions, lists, objects, variables, timers, threads, notifier events, ABI struct layouts, retained Canvas items, RGBA photos, parallel rasterization, Uniscribe international text, Tk/Ttk widgets, and Windows native icon/tree integration tests.
3. **Standalone Host Bundle & Python Qualification:**
   ```powershell
   python -m pip install Pillow
   cmake --build build --config Release --target tkgpu_host_bundle
   python tools/TKGPUQualifyHost.py --build build --bundle build/tkgpu-host --config Release --require-pillow --output qualification-report.json
   ```
   Verifies the packaged `build/tkgpu-host` bundle, Host ABI 1.4 exported symbols (`TKGPUAbiAudit.py`), `tkgpu.Host` Python bindings (`TKGPUHostPythonTests.py`), `tkgpu.tkinter_adapter` compatibility (`TKGPUHostTkinterTests.py`), and Pillow RGBA image transfer (`--require-pillow`).

### 2.2 Linux CI (`ubuntu-latest`, x86_64, GCC)
1. **System Dependencies:** `build-essential`, `cmake`, `libx11-dev`, `libxext-dev`, `libxrandr-dev`, `libpango1.0-dev`, `libcairo2-dev`, `fonts-noto-core`, `fonts-noto-cjk`, `xvfb`, `xauth`.
2. **Configure & Build:**
   ```bash
   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DTKGPU_NATIVE_TEXT=ON -DPython3_EXECUTABLE="$(command -v python)"
   cmake --build build --config Release --parallel 2
   ```
3. **CTest Suite under Xvfb:**
   ```bash
   xvfb-run -a ctest --test-dir build -C Release --output-on-failure --timeout 120
   ```
   Includes X11 lifecycle (`x11_lifecycle`) and async X11 presentation (`x11_async`) tests in addition to all core, ABI, widget, Canvas, and Pango/Cairo international text suites.
4. **Standalone Host Bundle & Python Qualification under Xvfb:**
   ```bash
   python -m pip install Pillow
   cmake --build build --config Release --target tkgpu_host_bundle
   xvfb-run -a python tools/TKGPUQualifyHost.py --build build --bundle build/tkgpu-host --config Release --require-pillow --output qualification-report.json
   ```

---

## 3. What CI Proves — and What It Does Not Prove

| Scope | Covered by GitHub Actions CI? | Explanation |
| :--- | :---: | :--- |
| Clean C99 compilation on MSVC x64 & GCC x86_64 | **Yes** | Catches compiler-specific issues (e.g., MSVC macros, POSIX feature macros, linker visibility) on every commit. |
| Core CTest suite, ABI layout & Python Host qualification | **Yes** | Runs full `ctest` + `TKGPUQualifyHost.py --require-pillow` and uploads `qualification-report.json`. |
| X11 window lifecycle & async framebuffer readback | **Yes (Xvfb)** | Executed inside virtual X11 framebuffer (`xvfb-run`). |
| Real hardware GPU performance & frame pacing | **No** | Cloud CI runners have virtualized display adapters and variable CPU contention; measure locally on physical hardware (see [Local Benchmarks](benchmarks_and_tuning.md)). |
| Physical monitor / multi-DPI compositor behavior | **No** | Requires manual inspection on physical Windows/Linux desktop sessions. |
| Legacy Windows (95 / 98 / XP / Vista / 7 / 8.1) compatibility | **No** | A modern `windows-latest` runner does not validate legacy PE/CRT imports or historical OS APIs (see [Windows Compatibility Contract](platform/WindowsCompatibility.md)). |
