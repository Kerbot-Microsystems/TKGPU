# Release gates

For current project identity, Kerbot Drone integration and platform scope, see
[About TKGPU](docs/PROJECT.md). The dated preview plans below are historical
qualification notes, not a current statement that Kerbot Drone does not use
TKGPU, nor a guarantee of complete Tcl/Tk or cross-platform compatibility.

## December 1, 2026: experimental developer preview target

The preview is a standalone C runtime, not a replacement DLL for Tcl/Tk or a production Kerbot Drone GUI. Do not modify or enable the main application's existing Tcl/Tk integration.

Required before publishing:
- Clean Release build using the C compiler (uppercase .C explicitly treated as C).
- All core, expression, list, widget, control, object, native command and compatibility facade tests pass.
- Run the optional Tcl 8.6 differential suite and publish exact results, not a coverage percentage.
- On Windows, build and manually exercise the native demo (startup, resize, click, close).
- Record compiler, OS, architecture, exact commit and results.
- Package only the independently built preview; no Tcl/Tk or other third-party runtime bundled.
- Document known gaps: Tcl ABI, Python _tkinter integration, real widget behavior, ttk, Unicode, native Linux/macOS windows and GPU acceleration.

## January 1, 2027: next integration milestone target

Aim for an opt-in compatibility prototype with a separately tested host interface, expanded Tcl semantics, widget commands and event handling. Full Tcl/Tk 8.6 compatibility is a goal, not a date-based guarantee. Block any default switch until the original application's regression suite, native platforms, ABI checks and benchmark criteria pass.

## Reproducible local build

    cmake -P TKGPU/tools/BuildRelease.cmake

CMake and compiler are build tools only. Optional reference Python/Tcl are development test tools only. A successful compile does not establish compatibility or performance.

## Evidence

Verification evidence is strictly separated into three independent categories so cloud CI runners, physical developer hardware, and OS compatibility targets are never conflated:

### 1. Local Benchmarks (Developer Workstation)
- **Host:** Physical PC — **AMD Ryzen 7 5700X** (8 cores / 16 threads), **31.9 GiB RAM**, Windows 10 (`10.0.19045`, x86_64), MinGW-W64 GCC 16.2.0 (`-O3 -DNDEBUG`), CPython 3.12.5, revision `c422f47`.
- **Recorded Measurements:** See [Local Benchmarks & Tuning](docs/benchmarks_and_tuning.md) for reproducible outputs of `TKGPUTkinterBenchmark.py`, `TKGPUHostFFIBenchmark.py`, `TKGPUSceneBenchmark.C`, binary sizes, and `WorkingSetSize` memory footprint.

### 2. CI Tests (GitHub Actions Cloud Infrastructure)
- **Runners:** GitHub-hosted cloud VMs (`windows-latest` x64 MSVC Release, `ubuntu-latest` x86_64 GCC Release under `Xvfb`), defined in [`.github/workflows/ci.yml`](.github/workflows/ci.yml).
- **Automated Gates:** Clean C99 CMake Release build, full `ctest` suite (unit, ABI, widget, Canvas, Unicode, and platform tests), `tkgpu_host_bundle` build, and `TKGPUQualifyHost.py --require-pillow` uploading `qualification-report.json` on both Windows and Linux. See [CI Tests](docs/ci_tests.md).

### 3. Platform Compatibility
- **Verified Targets:** Windows 10/11 `x86_64` (CI + local workstation), Ubuntu Linux `x86_64` (CI under `Xvfb`), Windows XP SP3 `x86` (Local VM Verified: PE32 OS 5.1 / MSVCRT audit, `72/72` CTest, live Kerbot Drone GUI in VirtualBox VM), and ReactOS `0.4.16-x86` (Local VM Verified: XP PE32 / MSVCRT build running live interactive Kerbot Drone GUI in VirtualBox VM).
- **Unverified / Experimental / Contract Targets:** Windows `x86` (10/11) / `ARM64`, legacy Windows 95/98/Vista/7/8/8.1, non-Ubuntu Linux distros / `AArch64`, BSD, and macOS Cocoa have **not** yet completed runtime qualification. See [Platform Compatibility](docs/platform_compatibility.md) and [Windows Compatibility Contract](docs/platform/WindowsCompatibility.md).

## Required Windows target matrix

Windows 98/98 SE, XP, Vista, 7, 8 and 8.1 are explicit targets, in addition to current Windows. See [Windows compatibility contract](docs/platform/WindowsCompatibility.md). The matrix does not imply that these targets already work. Require target-specific PE/CRT audit and actual runtime evidence. Legacy OS support must not be dropped silently.

## ABI 1.4 maintenance regression rule

Before switching Kerbot to the direct host by default, require a successful native build and complete existing test suite, both direct-host GUI smoke modes (indexed and linear), and a comparison against the last manually verified Kerbot build. Record the exact known-good commit rather than assuming an untested branch head is stable. Manually exercise startup, switching tabs rapidly, moving and resizing dialogs, opening images and the terminal, editing text, and closing windows. Check CPU usage, presented frame timing and memory under the same workload. Do not infer application speed or parity from a lookup microbenchmark. Keep the existing staged bridge available until these checks pass. `TKGPU_LINEAR_WIDGET_LOOKUP=1` is a diagnostic switch for widget path lookup only; it does not restore a previous application build.
