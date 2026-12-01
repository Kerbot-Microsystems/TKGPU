# TKGPU Local Benchmarks & Tuning Guide

> **Evidence Category: 1. Local Benchmarks (Developer Workstation)**
> All performance measurements in this document were executed directly on a physical developer workstation (**AMD Ryzen 7 5700X**, 8 cores / 16 threads, 31.9 GiB RAM). They are **not** GitHub Actions CI measurements.
>
> For automated GitHub Actions verification, see **[CI Tests](ci_tests.md)**.
> For OS and architecture support status, see **[Platform Compatibility](platform_compatibility.md)**.

---

## 1. Local Testbed Protocol

Every benchmark run recorded below was executed on the exact workstation and build configuration listed here:

| Parameter | Verified Value |
| :--- | :--- |
| **Host Role** | Physical developer workstation (local benchmarks only; separate from GitHub Actions cloud VMs) |
| **CPU** | **AMD Ryzen 7 5700X 8-Core Processor** (8 physical cores / 16 logical threads) |
| **System Memory** | **31.9 GiB RAM** |
| **Operating System** | Windows 10 (`10.0.19045`), x86_64 (`AMD64`) |
| **Compiler & Build Flags** | MinGW-W64 GCC 16.2.0 (`x86_64-ucrt-posix-seh`), ISO C99, Release (`-O3 -DNDEBUG`) |
| **Python Runtime** | CPython 3.12.5 (64-bit) |
| **Measured Git Revision** | `c422f479ef98f9c06a346486e1ade95487a5600d` |

### Scope Separation Rules

To avoid conflating unrelated metrics, TKGPU local benchmarks strictly separate four scopes:

1. **Python Command Throughput (`tests/performance/TKGPUTkinterBenchmark.py`):** Compares widget creation, batch `configure`, property queries, and teardown against stock Tcl/Tk 8.6 on the same Python binary and display. It explicitly **does not measure FPS or completed-frame latency** because asynchronous presentation may publish after `update()` returns.
2. **Headless FFI Microbenchmark (`tests/performance/TKGPUHostFFIBenchmark.py`):** Compares legacy two-call `ctypes` FFI (`TKGPU_HostCall` + `TKGPU_HostResult`) against ABI 1.2+ single-call `TKGPU_HostCallResult` on the **same** TKGPU native binary.
3. **Retained Scene Parallel Rasterization (`tests/performance/TKGPUSceneBenchmark.C`):** Pure C99 measurement of `tg_ui_paint_parallel` across 4 worker threads on a 1280×720 framebuffer containing 900 placed `TG_LABEL` widgets, with deterministic pixel-hash verification.
4. **Binary & Process Memory Footprint:** Direct file size and Windows `WorkingSetSize` (`GetProcessMemoryInfo`) measurements on the same workstation.

---

## 2. Recorded Local Benchmark Results (AMD Ryzen 7 5700X)

### 2.1 Python Command Throughput vs. Stock Tcl/Tk 8.6 (`TKGPUTkinterBenchmark.py`)

Command executed:
```bash
python tests/performance/TKGPUTkinterBenchmark.py --candidate build/tkgpu-host --direct
```

| Workload | Stock Tcl/Tk 8.6 (CPython 3.12.5) | TKGPU Direct Host (`tkgpu-host`) | Speedup (`ref / tkgpu`) | Notes |
| :--- | :---: | :---: | :---: | :--- |
| **`create_and_place_200_ms`** (create & `place` 200 `ttk.Label`) | 52.68 ms | **7.09 ms** | **7.43x** | Retained widget tree avoids per-widget Win32 window creation |
| **`configure_200_ms`** (median batch `configure(text=...)` × 200) | 5.93 ms | **2.40 ms** | **2.47x** | $O(1)$ path index lookup + dirty-rect union |
| **`query_400_ms`** (median 200× `cget("text")` + 200× `winfo_exists()`) | **0.21 ms** | 2.95 ms | **0.07x** | Stock C `_tkinter` reads C structs directly; TKGPU adapter currently crosses Python `ctypes` FFI per call |
| **`destroy_200_ms`** (destroy 200 placed widgets) | 46.41 ms | **6.25 ms** | **7.43x** | Flat retained pool teardown |

> **Engineering Takeaway:** TKGPU is substantially faster on widget lifecycle and batch mutation (`2.47x–7.43x`), whereas tight Python read-only property polling (`query_400_ms`) is currently slower than CPython's compiled C `_tkinter` extension because of per-call `ctypes` marshaling overhead. Applications should cache state in Python models rather than polling `cget()` in tight loops.

---

### 2.2 Headless Host FFI Round Trip (`TKGPUHostFFIBenchmark.py`)

Command executed:
```bash
python tests/performance/TKGPUHostFFIBenchmark.py build/libTKGPUCompat.dll --iterations 10000
```

Observed output on AMD Ryzen 7 5700X (Windows 10 x64, CPython 3.12.5):
```text
scope: headless FFI set/get, same TKGPU native library
two round trips: 10.389 ms
one round trip: 10.669 ms
speedup: 0.974x
```

| Metric | Measured Time (10,000 iterations) | Per-Call Average |
| :--- | :---: | :---: |
| `TKGPU_HostCall` + `TKGPU_HostResult` (two `ctypes` calls) | 10.389 ms | ~1.04 µs |
| `TKGPU_HostCallResult` (single `ctypes` call with `byref(status)`) | 10.669 ms | ~1.07 µs |

> On CPython 3.12 Windows x64, constructing and passing `ctypes.byref(status)` costs roughly as much as a trivial second `ctypes` call; the primary benefit of `TKGPU_HostCallResult` is atomic status+result retrieval in C/C++ hosts and reduced ABI chatter on heavier calls.

---

### 2.3 Parallel Software Scene Rasterization (`TKGPUSceneBenchmark.C`)

Measures 5 trials × 25 iterations of `tg_ui_paint_parallel(u, c, 4, NULL)` over 900 placed `TG_LABEL` widgets on a 1280×720 framebuffer.

Build & run on Windows (MinGW GCC):
```bash
gcc -O3 -DNDEBUG -std=c99 -Iinclude -x c tests/performance/TKGPUSceneBenchmark.C \
  -x none build/libtkgpu_core.a build/libtkgpu_zlib.a -lusp10 -lgdi32 -lm \
  -o build/tkgpu_scene_benchmark.exe
./build/tkgpu_scene_benchmark.exe
```

On Linux / POSIX (CMake target):
```bash
cmake --build build --target tkgpu_scene_benchmark
./build/tkgpu_scene_benchmark
```

Observed output on AMD Ryzen 7 5700X (Windows 10 x64, MinGW GCC 16.2.0 `-O3`):
```text
median 15.983 ms – 17.283 ms   hash 6383196401117840416
```

- Every parallel run verifies deterministic pixel equivalence (`hash 6383196401117840416`).
- This benchmark measures pure CPU framebuffer rasterization of 900 widgets (`tg_ui_paint_parallel`), **not** a 10,000-item Canvas FPS test and **not** GPU presentation time.

---

### 2.4 Binary Footprint, CLI Startup & Process Working Set (RSS)

Measured directly on the AMD Ryzen 7 5700X workstation (Windows 10 x64, MinGW GCC 16.2.0 Release, CPython 3.12.5, Windows `GetProcessMemoryInfo` `WorkingSetSize`):

| Artifact / Process Configuration | Measured Value | Delta vs. Base Python |
| :--- | :---: | :---: |
| **`tkgpu_shell.exe`** binary size | **1,048.6 KiB** (~1.02 MiB) | Standalone C99 executable |
| **`libTKGPUCompat.dll`** binary size | **1,515.5 KiB** (~1.48 MiB) | Standalone C99 shared library |
| **`tkgpu_shell.exe -c "set x 40; incr x 2"`** median execution (6 runs after warmup) | **5.49 ms** | Cold CLI process spawn + eval + exit |
| **CPython 3.12.5 baseline** (empty interpreter WorkingSet) | 13.76 MiB | baseline |
| **CPython + TKGPU headless `Host`** (`gui=False`) | **16.07 MiB** | **+2.31 MiB** |
| **CPython + TKGPU root window** (`gui=True`, after `update`) | **20.21 MiB** | **+6.45 MiB** |
| **CPython + Stock Tkinter root window** (`tk.Tk()`, after `update`) | 23.84 MiB | +10.08 MiB |

---

## 3. Performance Tuning Knobs

TKGPU provides environment variables to tune graphics throughput, concurrency, and diagnostics:

| Environment Variable | Valid Values | Default | Description |
| :--- | :--- | :--- | :--- |
| **`TG_MAX_PAINT_THREADS`** | `1` to `64` | Logical core count | Limits worker threads used by parallel scanline rasterization (`tg_ui_paint_parallel`). Setting to physical core count (e.g. `8` on Ryzen 7 5700X) avoids SMT oversubscription. |
| **`TKGPU_NATIVE_TEXT`** | `0`, `1` | `0` (core) / `1` (host) | Enables Uniscribe (Windows) or Pango/Cairo (Linux) native text shaping instead of the built-in bitmap glyph renderer. |
| **`TKGPU_SHM_FORCE_DISABLE`** | `0`, `1` | `0` | Disables X11 MIT-SHM on Linux, forcing standard `XPutImage` socket transfer. |
| **`TKGPU_LINEAR_WIDGET_LOOKUP`** | `0`, `1` | `0` | Disables the 32 KiB open-addressed widget path index (diagnostic switch only). |
| **`TKGPU_DAMAGE_DEBUG`** | `0`, `1` | `0` | Highlights repainted dirty bounding rectangles for visual profiling. |
| **`TKGPU_LEGACY_FONT_PACK`** | File path | *(none)* | Loads an offline `.tgf` Unicode bitmap glyph pack for legacy/embedded builds. |

---

## 4. Local Diagnostic & Qualification Tools

```bash
# 1. Host ABI Symbol Audit
python tools/TKGPUAbiAudit.py build/libTKGPUCompat.dll

# 2. Full Host Qualification Suite (generates JSON report)
python tools/TKGPUQualifyHost.py --build build --bundle build/tkgpu-host --config Release --output qualification.json

# 3. Optional Tcl 8.6 Conformance Comparison (requires local tclsh8.6)
python tests/conformance/TKGPUCompare.py ./build/tkgpu_shell
```
