# TKGPU Runtime Architecture & Internals

This document provides a comprehensive technical overview of the internal design, subsystem interactions, memory management, and execution model of the **TKGPU** engine.

---

## 1. Subsystem Architecture

The TKGPU framework is organized into decoupled layers written in pure ISO C99. Each layer operates through strict, well-defined C boundaries without cyclic dependencies.

```
┌─────────────────────────────────────────────────────────────────────────────────┐
│                               Application Layer                                 │
│          Desktop Applications / Python Tkinter Scripts / C Host Apps            │
└────────────────────────────────────────┬────────────────────────────────────────┘
                                         │
        ┌────────────────────────────────┴────────────────────────────────┐
        ▼                                                                 ▼
┌─────────────────────────────────┐             ┌─────────────────────────────────┐
│       Host ABI Layer            │             │    Tcl/Tk Compatibility Facade  │
│       (TKGPUHost.H)             │             │    (TKGPUCompat.H)              │
│  - Opaque TKGPUHost handle      │             │  - Tcl_Interp / Tcl_Obj APIs    │
│  - Tagged result contracts      │             │  - Tk_Window lifecycle          │
│  - Direct callback registry     │             │  - Variable tracing & traces    │
│  - Bulk RGBA photo transfer     │             │  - Reference stubs opt-in       │
└────────────────┬────────────────┘             └────────────────┬────────────────┘
                 │                                               │
                 └───────────────────────┬───────────────────────┘
                                         ▼
┌─────────────────────────────────────────────────────────────────────────────────┐
│                             Core Runtime Engine                                 │
│  ┌─────────────────────────┐ ┌─────────────────────────┐ ┌────────────────────┐ │
│  │   Streaming Parser      │ │  Command Dispatch Hash  │ │ Call Frame Stack   │ │
│  │   (TKGPUParser.C)       │ │  (Open-Addressed O(1))  │ │ (Scope & Variables)│ │
│  └─────────────────────────┘ └─────────────────────────┘ └────────────────────┘ │
│  ┌─────────────────────────┐ ┌─────────────────────────┐ ┌────────────────────┐ │
│  │ Object & Memory Arena   │ │ Monotonic Timer Engine  │ │ Event Notifier     │ │
│  │ (Slot-based recycling)  │ │ (Tcl_CreateTimerHandler)│ │ (File/Window events│ │
│  └─────────────────────────┘ └─────────────────────────┘ └────────────────────┘ │
└────────────────────────────────────────┬────────────────────────────────────────┘
                                         ▼
┌─────────────────────────────────────────────────────────────────────────────────┐
│                         Retained UI & Widget Subsystem                          │
│  ┌─────────────────────────┐ ┌─────────────────────────┐ ┌────────────────────┐ │
│  │ Retained Widget Tree    │ │ Geometry Managers       │ │ Canvas Subsystem   │ │
│  │ (tg_widget & 32KB index)│ │ (pack, grid, place)     │ │ (Retained 2D items)│ │
│  └─────────────────────────┘ └─────────────────────────┘ └────────────────────┘ │
│  ┌─────────────────────────┐ ┌─────────────────────────┐ ┌────────────────────┐ │
│  │ Text Document Engine    │ │ Style & Theme Engine    │ │ Focus & Selection  │ │
│  │ (Tags, marks, UTF-8)    │ │ (Tk & Ttk attributes)   │ │ (Clipboard, IME)   │ │
│  └─────────────────────────┘ └─────────────────────────┘ └────────────────────┘ │
└────────────────────────────────────────┬────────────────────────────────────────┘
                                         ▼
┌─────────────────────────────────────────────────────────────────────────────────┐
│                       Scene Graph & Damage Pipeline                             │
│  ┌─────────────────────────┐ ┌─────────────────────────┐ ┌────────────────────┐ │
│  │   Retained Scene Nodes  │ │ Bounded Damage Tracking │ │ Layer Compositor   │ │
│  │   (TKGPUScene.C)        │ │ (Union of dirty rects)  │ │ (Opacity, blend)   │ │
│  └─────────────────────────┘ └─────────────────────────┘ └────────────────────┘ │
└────────────────────────────────────────┬────────────────────────────────────────┘
                                         ▼
┌─────────────────────────────────────────────────────────────────────────────────┐
│                    Parallel Rasterizer & Platform Backends                      │
│  ┌───────────────────────────────────────────────────┐ ┌──────────────────────┐ │
│  │           Parallel Software Rasterizer            │ │ Hardware Presenter   │ │
│  │   TKGPUParallelPaint.C (Horizontal Slices)        │ │ Direct3D 11 (Win32)  │ │
│  │   TG_MAX_PAINT_THREADS (Worker Thread Pool)       │ │ X11 MIT-SHM (Linux)  │ │
│  └───────────────────────────────────────────────────┘ └──────────────────────┘ │
└─────────────────────────────────────────────────────────────────────────────────┘
```

---

## 2. Core Execution Model

### 2.1 Streaming AST-less Interpreter

Traditional scripting engines compile scripts into an abstract syntax tree (AST) or intermediate bytecode VM. TKGPU uses a high-performance **zero-allocation streaming parser** optimized for UI command dispatch:

1. **Parser Buffer Slots:** The script parser operates on reusable 4096-byte evaluation frames. It starts with eight small slots and dynamically scales on demand, eliminating dynamic heap allocations for typical widget configuration calls.
2. **Word Segmentation & Substitution:** Words, variable references (`$var`), command substitutions (`[...]`), and backslash sequences are parsed and evaluated in a single forward pass with checked bounds.
3. **Command Dispatch:** Commands are resolved via an open-addressed hash table with quadratic probing for registries with 16 or more commands. This achieves an $O(1)$ amortized lookup time, dropping to linear search only when memory allocations fail.

```
Script Text ───► Streaming Parser ───► Open-Addressed Hash ───► Native Command C Proc
                    │                         ▲
                    ▼                         │
            Checked Substitution ─────────────┘
```

### 2.2 Call Frames and Scope Architecture

Variable storage uses structured call frames:
- **Global Frame (`call_frame[0]`):** Hosts persistent application variables, global traces, and widgets.
- **Local Frames (`call_frame[1..N]`):** Activated during procedure execution (`proc`). Variables are resolved locally before cascading to uplevel or global frames when specified via `global` or `upvar`.
- **Variable Storage (`tg_variable`):**
  - Scalar values store an inline UTF-8 buffer or a reference to a `TKGPUObject`.
  - Array variables store hash maps of key-value pairs.
  - Conflict detection prevents treating scalar variables as arrays or vice versa without re-scanning unchanged keys.

---

## 3. Memory Architecture & Object Recycling

TKGPU emphasizes deterministic memory consumption and minimal heap fragmentation.

### 3.1 Object Model (`TKGPUObject`)

Objects represent polymorphic values (strings, 64-bit integers, doubles, lists, and canvas items) and share a reference-counted header:

```c
typedef struct TKGPUObject {
    int ref_count;
    unsigned char type;       /* String, Int, Double, List, Bignum */
    unsigned char flags;
    size_t length;            /* Byte length for strings / item count for lists */
    union {
        int64_t int_val;
        double double_val;
        char *str_ptr;
        struct TKGPUObject **list_elements;
    } value;
} TKGPUObject;
```

### 3.2 Arena and Slot Allocation Strategy

| Component | Allocation Strategy | Recycling / Reclaim Rule |
| :--- | :--- | :--- |
| **Parser Buffers** | Fixed-size 4 KiB slots in an expanding pool | Reused across sequential evaluations; reclaimed on thread teardown. |
| **Widget Node Tree** | Embedded 32 KiB open-addressed index per UI | Index rebuilt only on subtree deletion or node compaction. |
| **Scene Nodes** | Retained contiguous buffer (`TKGPUScene.C`) | Kept alive across frames; mutated only when widgets invalidate bounds. |
| **Worker Framebuffers**| Statically allocated tile buffers | Shared across rendering workers; zero allocations during frame draw. |
| **String Results** | Borrowed UTF-8 pointers | Valid until next host call; caller must copy if persistence is needed. |

---

## 4. Retained Widget Tree & Layout Engine

### 4.1 Widget Hierarchy (`tg_widget`)

Every widget in TKGPU is represented by a `tg_widget` record identified by a 32-bit unique integer `tg_id` and a hierarchical path string (e.g. `.main.toolbar.btnSave`).

- **Path Lookup Index:** An embedded 32 KiB open-addressed hash index maps path strings to `tg_id` in $O(1)$ time for trees containing 16 or more widgets. Linear lookup can be forced via the diagnostic environment variable `TKGPU_LINEAR_WIDGET_LOOKUP=1`.
- **Tree Relations:** Each node stores its `parent` ID, `child_count`, and sibling link offsets, ensuring parent-to-child geometry propagation without pointer chasing.

### 4.2 Geometry Managers

TKGPU implements the three standard Tk geometry managers with exact layout semantics:

#### 1. The `pack` Engine
- **Packing Slices:** Allocates remaining rectangular space from the master widget across four edges: `top`, `bottom`, `left`, `right`.
- **Options Handled:** `-fill` (`x`, `y`, `both`, `none`), `-expand` (proportional redistribution of unused cavity space), `-padx`/`-pady`, `-ipadx`/`-ipady`, and `-anchor` (9 compass points).
- **Propagation:** Respects `pack propagate` settings (`no_pack_propagate`), preventing child size mutations from resizing fixed-size top-level windows.

#### 2. The `grid` Engine
- **Row and Column Matrices:** Maintains cell rows and columns with configurable minsize, weight, uniform groups, and pad settings.
- **Cell Allocation:** Resolves row/column spans (`-rowspan`, `-columnspan`), sticky alignment (`-sticky` n/s/e/w), and dynamic weight redistribution when master containers expand.

#### 3. The `place` Engine
- **Absolute & Relative Positioning:** Supports absolute coordinates (`-x`, `-y`, `-width`, `-height`) and relative fractions (`-relx`, `-rely`, `-relwidth`, `-relheight`) relative to the master's bounding box.
- **Anchor Control:** Resolves relative offset calculations based on compass anchors (`nw`, `n`, `ne`, `w`, `center`, `e`, `sw`, `s`, `se`).

---

## 5. Event Loop & Monotonic Notifier

The event subsystem (`src/events/`) provides an unified event pumping mechanism compatible with `Tcl_DoOneEvent`:

```
┌─────────────────────────────────────────────────────────────┐
│                     Event Loop Pump                         │
│               Tcl_DoOneEvent(flags)                         │
└──────────────────────────────┬──────────────────────────────┘
                               │
       ┌───────────────────────┼───────────────────────┐
       ▼                       ▼                       ▼
┌──────────────┐       ┌──────────────┐       ┌──────────────┐
│ Window Event │       │ Timer Event  │       │ Idle Handler │
│ Dispatcher   │       │ Priority Min-│       │ (Deferred    │
│ (Win32/X11)  │       │ Heap Notifier│       │ Redraws)     │
└──────────────┘       └──────────────┘       └──────────────┘
```

1. **Window Messages:** Translates OS window messages (`WM_PAINT`, `WM_MOUSEMOVE`, `ClientMessage`, `Expose`) into normalized `tg_event` records.
2. **Monotonic Timers:** Implements a priority min-heap using the OS monotonic clock (`GetTickCount64` on Windows, `clock_gettime(CLOCK_MONOTONIC)` on POSIX) guaranteeing timer accuracy immune to system wall-clock time shifts.
3. **Idle Tasks (`after idle`):** Defers layout re-computation and visual scene rendering until all pending user input events have been processed, eliminating redundant repaints during burst input.

---

## 6. Retained Scene Graph & Damage Pipeline

Unlike stock Tk, which draws directly to the window HDC or X11 Drawable on each expose event, TKGPU uses a **Retained Scene Graph**:

### 6.1 Bounded Damage Tracking

1. **Dirty Rectangles:** When a widget moves, changes text, or updates its state, its bounding box is marked dirty:
   $$\text{Damage} = \bigcup_{i} \text{Rect}_i$$
2. **Clipping Intersection:** The damage region is clipped against the visible viewport of the containing window:
   $$\text{RenderRect} = \text{Damage} \cap \text{WindowRect}$$
3. **Damage Bounding Box:** Redraw operations are constrained strictly to the bounding box of `RenderRect`, skipping all unchanged widgets outside the damage boundary.

### 6.2 Retained Scene Nodes

The scene contains pre-calculated draw records:
- **Solid Rectangles:** Backgrounds, borders, highlights.
- **Text Glyphs:** Position, glyph atlas index, color, clipping bounds.
- **Images:** Decoded RGBA source buffer, coordinate offset, destination rect.
- **Layers & Transparency:** Group opacity layers rendered into temporary buffers and composited back using inverse alpha math.

---

## 7. Multi-Threading & Concurrency Architecture

TKGPU enforces a clear separation between the UI owner thread and background worker threads:

```
┌─────────────────────────────────────────────────────────────┐
│                     UI Owner Thread                         │
│  - Owns TKGPUHost handle and widget state                   │
│  - Runs main event loop (Tcl_DoOneEvent)                    │
│  - Dispatches callbacks and mutates Scene Graph             │
│  - Receives queued commands from Mailbox                    │
└──────────────────────────────┬──────────────────────────────┘
                               │
            ┌──────────────────┴──────────────────┐
            ▼                                     ▼
┌───────────────────────────────┐     ┌───────────────────────┐
│       Thread Mailbox          │     │  Parallel Paint Pool  │
│  submit_call() / Future queue │     │  TG_MAX_PAINT_THREADS │
│  - Bounded FIFO queue         │     │  - Read-only Scene    │
│  - Thread-safe SRW / Pthread  │     │  - Independent slices │
│  - Drained on mainloop pump   │     │  - Zero heap alloc    │
└───────────────────────────────┘     └───────────────────────┘
```

### 7.1 Owner Thread Affinity

- A `TKGPUHost` instance is bound to the thread that invoked `TKGPU_HostCreate()`.
- Direct native API calls from a foreign thread are detected and rejected (`TKGPU_HostIsOwner(host) == 0`).
- Background worker threads submit calls safely via the thread mailbox queue using `host.submit_call(*args)`, which returns an asynchronous Future.
- The UI owner thread pumps the queue during its normal event loop or through an explicit call to `host.drain_calls()`.

### 7.2 Multi-Threaded Parallel Painting

When repainting large dirty regions or complex Canvas layouts, TKGPU splits the dirty region into horizontal strips:

$$H_{\text{slice}} = \left\lceil \frac{H_{\text{damage}}}{N_{\text{threads}}} \right\rceil$$

- **Worker Allocation:** Controlled by the `TG_MAX_PAINT_THREADS` configuration (default: number of logical CPU cores, clamped to 1..64).
- **Concurrency Safety:** Scene nodes are immutable during the paint phase. Each thread writes to its dedicated memory strip in the shared target framebuffer with no lock contention.
- **Synchronization:** Workers synchronize using lightweight native primitives (`SRWLock` / Condition Variables on Windows, `pthread_barrier` / Futex on Linux).

---

## 8. Subsystem Responsibility Matrix

| Subsystem | Source Directory | Primary Headers | Key Responsibilities |
| :--- | :--- | :--- | :--- |
| **Core Parser** | `src/core/` | `TKGPUCommand.H`, `TKGPUUtf8.H` | Tokenization, variable expansion, expression evaluation, call frames. |
| **Memory** | `src/memory/` | `TKGPUBuffer.H`, `TKGPUObject.H` | Slot management, reference counting, object allocation, safe cleanup. |
| **Host Bridge** | `src/host/` | `TKGPUHost.H` | ABI 1.x versioning, typed conversions, mailbox queues, photo IO. |
| **Compat Layer**| `src/compat/` | `TKGPUCompat.H` | Tcl/Tk 8.6 C ABI symbols, stubs table, legacy CPython integration. |
| **Widget Engine**| `src/widgets/` | `TKGPUUi.H`, `TKGPUWidgetInternal.H`| Retained widget tree, event dispatch, focus, selection, ttk styles. |
| **Geometry** | `src/layout/` | `TKGPUUi.H` | `pack`, `grid`, and `place` geometry calculations and propagation. |
| **Events** | `src/events/` | `TKGPUTimer.H`, `TKGPUAsync.H` | Monotonic timers, idle queue, event pump, virtual event dispatch. |
| **Scene Graph** | `src/render/` | `TKGPUScene.C`, `TKGPURaster.H` | Retained display list, dirty rectangle union, layer compositing. |
| **Rasterizer** | `src/render/raster/`| `TKGPURaster.H`, `TKGPUParallelPaint.H`| Scanline rasterization, clipping, strokes, parallel slice workers. |
| **Platform** | `src/platform/` | `TKGPUWinHost.C`, `TKGPUX11Host.C` | Win32 / Direct3D 11 / X11 MIT-SHM windows, inputs, font shaping. |
