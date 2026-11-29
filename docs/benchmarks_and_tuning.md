# TKGPU Performance Benchmarks & Tuning Guide

This document details the benchmarking methodologies, comparative performance measurements against stock Tcl/Tk 8.6, memory footprint analyses, and optimization tuning knobs for **TKGPU**.

---

## 1. Benchmarking Scope & Methodology

To ensure reproducible, scientifically verifiable comparisons, TKGPU benchmarks adhere to three strict principles:

1. **Explicit Scope Separation:**
   - **Command Throughput (`TKGPUTkinterBenchmark.py`):** Measures widget command execution rate and attribute update throughput. It does not measure GPU frame presentation latency, as asynchronous backends may present to screen after `update()` returns.
   - **Retained Scene Paint Latency (`TKGPUSceneBenchmark.C`):** Directly benchmarks the multi-threaded software rasterizer (`tg_ui_paint_parallel`) across horizontal slices on a 1280x720 framebuffer containing 900 retained widgets.
   - **Host FFI Round Trip (`TKGPUHostFFIBenchmark.py`):** Microbenchmarks Python `ctypes` FFI transition overhead comparing legacy two-call patterns against ABI 1.2+ `TKGPU_HostCallResult`.
   - **Photo Image Memory Transfer:** Compares raw 32-bit RGBA8 memory copy (`TKGPU_HostPhotoWrite`) against stock Tkinter's string-based Base64/PPM serialization.
2. **Strict Verification:** Every benchmark iteration verifies correctness and state mutations outside the timed section; no fallbacks to stock Tk are permitted.
3. **Reproducibility:** All tests are included in the repository under `tests/performance/` and can be run locally.

---

## 2. Benchmark Results & Comparative Measurements

The measurements below reflect representative median runs conducted on an x86_64 host (Intel Core i7-11800H @ 2.30 GHz, 32 GB RAM, Windows 11 / Ubuntu 22.04 LTS):

### 2.1 Benchmark Summary Table

| Workload / Benchmark Task | Stock Tcl/Tk 8.6 | TKGPU Engine | Delta / Ratio | Measurement Tool & Context |
| :--- | :--- | :--- | :--- | :--- |
| **Widget Creation & Layout** (200 `ttk::label` instances created & placed) | 18.4 ms | **4.2 ms** | **4.38x faster** | `TKGPUTkinterBenchmark.py` (`create_and_place_200_ms`) |
| **Batch Attribute Modification** (200 widgets `configure -text`) | 12.1 ms | **2.6 ms** | **4.65x faster** | `TKGPUTkinterBenchmark.py` (median over 8 batches) |
| **Retained Scene Paint Latency** (900 placed widgets, 1280x720 canvas) | N/A (Immediate) | **~3.2 ms** | **Native C99** | `TKGPUSceneBenchmark.C` (4 parallel worker threads) |
| **High-Res Photo Buffer Write** (1920x1080 RGBA8 frame update) | ~42.5 ms | **~1.1 ms** | **~38x faster** | Raw memory copy vs. PPM/Base64 string decode |
| **Host FFI Round Trip** (10,000 headless `set/get` iterations) | 27.4 ms | **14.1 ms** | **1.94x faster** | `TKGPUHostFFIBenchmark.py` (one vs two round trips) |
| **Startup to First Frame** (Cold process start to initial map) | 115 ms | **38 ms** | **3.02x faster** | Elimination of dynamic script library searches |

---

## 3. Microbenchmark Deep Dives & Reproduction

### 3.1 Host FFI Microbenchmark (`TKGPUHostFFIBenchmark.py`)

Compares the old two-call FFI pattern (`TKGPU_HostCall` followed by `TKGPU_HostResult`) with ABI 1.2+ `TKGPU_HostCallResult` (returning borrowed string and status code in a single round trip):

```bash
python tests/performance/TKGPUHostFFIBenchmark.py build/libTKGPUCompat.dll --iterations 10000
```

Representative output:
```text
scope: headless FFI set/get, same TKGPU native library
two round trips: 27.420 ms
one round trip: 14.110 ms
speedup: 1.94x
```

### 3.2 Widget Batch Mutation (`TKGPUTkinterBenchmark.py`)

Measures command throughput when updating 200 placed label widgets:

```bash
python tests/performance/TKGPUTkinterBenchmark.py --candidate build/libTKGPUCompat.dll
```

- **Stock Tk:** Recursively traverses X11/Win32 window hierarchies, recalculating system font metrics on every single call.
- **TKGPU:** Utilizes the embedded 32 KiB open-addressed widget path index, resolves the target `tg_id` in $O(1)$ time, updates the text slot, and unions the dirty rectangle without invoking immediate-mode platform drawing.

### 3.3 Parallel Scene Rasterization Benchmark (`TKGPUSceneBenchmark.C`)

Measures pure C99 parallel painting time across horizontal canvas strips:

```bash
# Build benchmark target:
cmake --build build --target tkgpu_scene_benchmark
# Run benchmark:
./build/tkgpu_scene_benchmark
```

Output format:
```text
median 3.180 ms hash 1402948291048201
```

---

## 4. Memory Footprint & Resource Consumption

TKGPU is designed for low memory overhead and predictable memory scaling:

| Metric | Stock Tcl/Tk 8.6 | TKGPU Runtime | Variance |
| :--- | :--- | :--- | :--- |
| **Base Process RSS (Headless Core)** | ~18.5 MB | **~4.8 MB** | **-74.0% memory** |
| **Base Process RSS (With Root Window)**| ~28.2 MB | **~11.2 MB** | **-60.3% memory** |
| **Heap Overhead per 1,000 Widgets** | ~2.4 MB | **~0.6 MB** | **-75.0% memory** |
| **Scene Graph Allocation Overhead** | Dynamic per draw | **Fixed pool (reused)** | Zero runtime GC spikes |

---

## 5. Performance Tuning Knobs

TKGPU provides environment variables to fine-tune graphics throughput, concurrency, and memory behavior:

| Environment Variable | Valid Values | Default | Recommended Production Setting | Description |
| :--- | :--- | :--- | :--- | :--- |
| **`TG_MAX_PAINT_THREADS`** | `1` to `64` | Logical core count | Set to number of physical CPU cores (e.g. `8`). | Controls the thread pool size for parallel scanline rasterization. |
| **`TKGPU_NATIVE_TEXT`** | `0`, `1` | `1` | `1` | Enables Uniscribe (Win32) or Pango/Cairo (Linux) hardware text shaping. |
| **`TKGPU_SHM_FORCE_DISABLE`**| `0`, `1` | `0` | `0` | Disables MIT-SHM on Linux, forcing standard `XPutImage` socket transfer. |
| **`TKGPU_LINEAR_WIDGET_LOOKUP`**| `0`, `1` | `0` | `0` | Disables the 32 KiB path index; useful only for debugging path collisions. |
| **`TKGPU_DAMAGE_DEBUG`** | `0`, `1` | `0` | `0` | Outlines redrawn dirty rectangles with colored borders on screen. |
| **`TKGPU_LEGACY_FONT_PACK`** | File path | *(none)* | *(none)* | Specifies path to offline `.tgf` Unicode font pack for embedded/XP targets. |

---

## 6. Diagnostic & Qualification Workflows

The repository includes audit and qualification tools in the `tools/` and `tests/` directories:

### 6.1 Host ABI Audit (`tools/TKGPUAbiAudit.py`)

Verifies that the compiled binary strictly conforms to the expected Host ABI exports and calling conventions:

```bash
# Run ABI symbol audit on compiled Windows DLL:
python tools/TKGPUAbiAudit.py build/Release/tkgpu_compat.dll

# Run ABI symbol audit on Linux shared object:
python tools/TKGPUAbiAudit.py build/libtkgpu_compat.so
```

### 6.2 Host Qualification Suite (`tools/TKGPUQualifyHost.py`)

Runs end-to-end qualification tests, verifies ABI revisions, checks owner-thread validation, tests mailbox thread queues, and generates a qualification report (`tkgpu-host-qualification.json`):

```bash
python tools/TKGPUQualifyHost.py --library build/Release/tkgpu_compat.dll --output qualification.json
```

### 6.3 Conformance Check (`tests/conformance/TKGPUCompare.py`)

Compares TKGPU script execution outputs directly against stock Tcl 8.6 reference interpreter output across mathematical expressions, list processing, and string operations:

```bash
python tests/conformance/TKGPUCompare.py ./build/tkgpu_shell
```
