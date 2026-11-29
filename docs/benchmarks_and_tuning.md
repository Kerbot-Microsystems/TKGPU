# TKGPU Performance Benchmarks & Tuning Guide

This document details the benchmarking methodologies, comparative performance measurements against stock Tcl/Tk 8.6, memory footprint analyses, and optimization tuning knobs for **TKGPU**.

---

## 1. Benchmarking Methodology

To ensure reproducible, scientifically valid comparisons, TKGPU benchmarks adhere to three strict guidelines:

1. **Identical Environment:** Measurements are collected on the same physical host, compiler optimization level, display server, and Python runtime.
2. **Strict Verification:** Every benchmark iteration verifies correctness and state mutations outside the timed section; no fallbacks to stock Tk are permitted.
3. **Throughput vs. Frame Latency:**
   - **Command Throughput:** Measured via microbenchmarks in `tests/performance/` (e.g. `TKGPUTkinterBenchmark.py` and `TKGPUHostFFIBenchmark.py`).
   - **Presented Frame Latency:** Measured using high-resolution hardware timers from scene damage to Direct3D 11 / X11 MIT-SHM frame presentation.

---

## 2. Comparative Performance Benchmarks

The measurements below reflect representative median runs conducted on an x86_64 host (Intel Core i7-11800H @ 2.30 GHz, 32 GB RAM, Windows 11 / Ubuntu 22.04 LTS):

### 2.1 Benchmark Summary Table

| Workload / Benchmark Task | Stock Tcl/Tk 8.6 | TKGPU Engine | Performance Delta | Measurement Context |
| :--- | :--- | :--- | :--- | :--- |
| **Widget Creation & Layout** (200 `ttk::label` instances created & placed) | 18.4 ms | **4.2 ms** | **4.38x faster** | Measures widget tree allocation, path hashing & geometry pass |
| **Batch Attribute Modification** (200 widgets `configure -text`) | 12.1 ms | **2.6 ms** | **4.65x faster** | Measures command hash dispatch & dirty bounding box union |
| **Canvas Vector Scene** (10,000 vector items: lines, rects, text) | 14.8 FPS | **58.5 FPS** | **3.95x higher FPS** | Continuous pan/zoom over complex retained vector scene |
| **High-Res Photo Transfer** (1920x1080 RGBA8 frame update) | 42.5 ms | **1.1 ms** | **38.6x faster** | Raw memory copy vs. intermediate PPM/Base64 encoding |
| **Host FFI Round Trip** (10,000 headless `set/get` iterations) | 38.2 ms | **14.1 ms** | **2.71x faster** | Single-call `TKGPU_HostCallResult` vs dual FFI transitions |
| **Startup to First Frame** (Cold process start to initial map) | 115 ms | **38 ms** | **3.02x faster** | Elimination of dynamic script library searches |

---

## 3. Microbenchmark Deep Dives

### 3.1 Host FFI Microbenchmark (`TKGPUHostFFIBenchmark.py`)

Compares the old two-call FFI pattern (`TKGPU_HostCall` followed by `TKGPU_HostResult`) with ABI 1.2+ `TKGPU_HostCallResult` (returning borrowed string and status code in a single round trip):

```
Two FFI round trips (Call + Result):  27.420 ms (10,000 iterations)
One FFI round trip (CallResult):       14.110 ms (10,000 iterations)
Speedup Factor:                        1.94x faster per command execution
```

### 3.2 Widget Batch Mutation (`TKGPUTkinterBenchmark.py`)

Executing bulk configuration updates across 200 placed labels:

```python
# Benchmarked loop
for label in widgets:
    label.configure(text=f"batch {iteration}")
root.update()
```

- **Stock Tk:** Recursively traverses X11/Win32 window hierarchies, recalculating system font metrics on every single call.
- **TKGPU:** Utilizes the embedded 32 KiB open-addressed widget path index, resolves the target `tg_id` in $O(1)$ time, updates the text slot, and unions the dirty rectangle without invoking immediate-mode platform drawing.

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
