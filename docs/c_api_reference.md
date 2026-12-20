# TKGPU C API & Host ABI Reference

[TKGPU 0.40.0 — native tables, Windows builds and compatibility tests](abi-0.40.0.md)

This document provides a comprehensive C API reference for the **TKGPU** framework. It covers the modern **Native Host ABI (ABI 1.x)**, the **Tcl/Tk Compatibility Facade**, and the **Low-Level Retained UI & Rasterizer C API**.

---

## 1. Overview of C Interfaces

TKGPU exposes two tiers of public C interfaces:

1. **Native Host ABI (`include/TKGPUHost.H`):**
   The primary, versioned C ABI developed by Kerbot Microsystems. It provides opaque handles, UTF-8 command vector evaluation, owner-thread validation, tagged return types, thread-safe asynchronous dispatch, and zero-copy photo transfers without relying on external Tcl headers.
2. **Compatibility Facade (`include/TKGPUCompat.H`):**
   An ISO C99 source- and binary-compatible subset of Tcl/Tk 8.6 functions (`Tcl_CreateInterp`, `Tcl_Eval`, `Tk_Init`, `Tcl_Obj*`, etc.) for embedding into legacy C applications or CPython `_tkinter`.
3. **Core Retained UI Engine (`include/TKGPUUi.H` & `include/TKGPURaster.H`):**
   The low-level C API for direct retained widget tree construction, damage tracking, and parallel software rasterization.

---

## 2. Native Host ABI 1.x (`TKGPUHost.H`)

The current host specification is **ABI 1**, **Revision 4**.

### 2.1 ABI Function Reference Table

| Function Prototype | Description | Return Value | Thread Affinity |
| :--- | :--- | :--- | :--- |
| `unsigned TKGPU_HostABI(void)` | Returns major ABI version (`1`). | `1u` | Any thread |
| `unsigned TKGPU_HostABIRevision(void)` | Returns minor ABI revision (`4`). | `4u` | Any thread |
| `const char *TKGPU_HostVersion(void)` | Returns framework version string (e.g. `"0.40.0"`). | Static UTF-8 string | Any thread |
| `TKGPUHost *TKGPU_HostCreate(void)` | Allocates and initializes an opaque host instance. | Pointer to `TKGPUHost` or `NULL` on OOM | Calling thread becomes Owner |
| `int TKGPU_HostInit(TKGPUHost *host, int with_gui)` | Initializes core runtime; creates root window when `with_gui=1`. | `TKGPU_HOST_OK` (0) or `TKGPU_HOST_ERROR` (1) | Owner thread |
| `int TKGPU_HostIsOwner(const TKGPUHost *host)` | Checks if calling thread is the owner of the host instance. | `1` if owner thread, `0` otherwise | Any thread |
| `int TKGPU_HostClose(TKGPUHost *host)` | Destroys the host instance and reclaims all resources. | `TKGPU_HOST_OK` (0) or `TKGPU_HOST_ERROR` (1) | Owner thread only |
| `int TKGPU_HostCall(TKGPUHost *host, size_t argc, const char *const argv[])` | Invokes a command vector via UTF-8 argument pointers. | `TKGPU_HOST_OK` (0) or `TKGPU_HOST_ERROR` (1) | Owner thread |
| `const char *TKGPU_HostCallResult(TKGPUHost *host, size_t argc, const char *const argv[], int *status)` | Executes command and returns borrowed result string in one call. | Borrowed UTF-8 string, or `NULL` | Owner thread |
| `const char *TKGPU_HostCallTagged(TKGPUHost *host, size_t argc, const char *const argv[], int *status, int *kind)` | Executes command and returns type tag and borrowed result string. | Borrowed UTF-8 string, or `NULL` | Owner thread |
| `int TKGPU_HostEval(TKGPUHost *host, const char *script)` | Evaluates a UTF-8 script string. | `TKGPU_HOST_OK` (0) or `TKGPU_HOST_ERROR` (1) | Owner thread |
| `int TKGPU_HostEvalFile(TKGPUHost *host, const char *path)` | Reads and evaluates a script file from disk. | `TKGPU_HOST_OK` (0) or `TKGPU_HOST_ERROR` (1) | Owner thread |
| `const char *TKGPU_HostResult(const TKGPUHost *host)` | Returns the borrowed result string of the last operation. | Borrowed UTF-8 string | Owner thread |
| `int TKGPU_HostSetResult(TKGPUHost *host, const char *str)` | Sets the result string for the current host state. | `TKGPU_HOST_OK` (0) | Owner thread |
| `int TKGPU_HostRegister(TKGPUHost *host, const char *name, TKGPUHostCommand cmd, void *ctx, TKGPUHostDispose dtor)` | Registers a custom native C command callback. | `TKGPU_HOST_OK` (0) or `TKGPU_HOST_ERROR` (1) | Owner thread |
| `int TKGPU_HostUnregister(TKGPUHost *host, const char *name)` | Removes a registered native command callback. | `TKGPU_HOST_OK` (0) or `TKGPU_HOST_ERROR` (1) | Owner thread |
| `int TKGPU_HostPhotoWrite(TKGPUHost *host, const char *name, int w, int h, const void *rgba, size_t len)` | Writes raw tightly-packed RGBA8 pixel bytes into photo image. | `TKGPU_HOST_OK` (0) or `TKGPU_HOST_ERROR` (1) | Owner thread |
| `int TKGPU_HostPhotoRead(TKGPUHost *host, const char *name, int w, int h, void *rgba, size_t len)` | Reads raw RGBA8 pixels from photo image into caller's buffer. | `TKGPU_HOST_OK` (0) or `TKGPU_HOST_ERROR` (1) | Owner thread |
| `int TKGPU_HostEvent(int flags)` | Processes pending OS window, timer, or file events. | Number of processed events, or 0 | Owner thread |
| `int TKGPU_HostWindows(void)` | Returns the number of currently open top-level windows. | Number of active windows | Owner thread |
| `int TKGPU_HostInteger(const char *str, int64_t *out)` | Explicit signed 64-bit integer conversion. | `0` on success, nonzero on error | Any thread |
| `int TKGPU_HostDouble(const char *str, double *out)` | Explicit double-precision float conversion. | `0` on success, nonzero on error | Any thread |
| `int TKGPU_HostBoolean(const char *str, int *out)` | Explicit boolean conversion (`1/0`, `true/false`, `yes/no`). | `0` on success, nonzero on error | Any thread |
| `int TKGPU_HostJoin(size_t argc, const char *const argv[], char **out)` | Joins literal items into a Tcl list without evaluation. | `0` on success. Free with `TKGPU_HostFree`. | Any thread |
| `int TKGPU_HostSplit(TKGPUHost *host, const char *list, int *argc, const char ***argv)` | Splits a Tcl list string into argument vector. | `0` on success. Free with `TKGPU_HostFree`. | Owner thread |
| `void TKGPU_HostFree(void *ptr)` | Frees memory allocated by `TKGPU_HostJoin` or `TKGPU_HostSplit`. | `void` | Any thread |

### 2.2 Event Flags (`TKGPU_HostEvent`)

```c
enum {
    TKGPU_HOST_OK             = 0,
    TKGPU_HOST_ERROR          = 1,
    TKGPU_HOST_DONT_WAIT      = 2,   /* Non-blocking: process pending then return */
    TKGPU_HOST_WINDOW_EVENTS  = 4,   /* Process native OS window and input events */
    TKGPU_HOST_FILE_EVENTS    = 8,   /* Process socket and file channel events */
    TKGPU_HOST_TIMER_EVENTS   = 16,  /* Process monotonic timers and timeouts */
    TKGPU_HOST_IDLE_EVENTS    = 32   /* Process deferred layout and render tasks */
};
```

### 2.3 Tagged Result Kinds (`TKGPU_HostCallTagged`)

To eliminate expensive string parsing in high-level bindings (such as Python's `wantobjects`), `TKGPU_HostCallTagged` tags results with explicit metadata:

| Constant | Value | Description | Example Commands |
| :--- | :--- | :--- | :--- |
| `TKGPU_HOST_STRING` | `0` | Standard UTF-8 text string | `entry get`, `text get` |
| `TKGPU_HOST_INTEGER`| `1` | 64-bit signed integer | `expr {40 + 2}`, `llength $list`, `info exists var` |
| `TKGPU_HOST_BOOLEAN`| `2` | Boolean flag (0 or 1) | `winfo ismapped .`, `ttk::style lookup ...` |
| `TKGPU_HOST_LIST` | `3` | Well-formed list structure | `split $str`, `winfo children .` |
| `TKGPU_HOST_DOUBLE` | `4` | IEEE-754 double precision float | `expr {3.14159 * 2.0}`, `scale get` |
| `TKGPU_HOST_INT_LIST` | `5` | Homogeneous integer array | `winfo geometry .`, `canvas bbox all` |
| `TKGPU_HOST_DOUBLE_LIST` | `6`| Homogeneous double array | `canvas coords item` |

---

## 3. Tcl/Tk Compatibility Facade (`TKGPUCompat.H`)

The compatibility layer exposes standard Tcl 8.6 symbols for seamless interoperability with CPython `_tkinter` and legacy C codebases.

### 3.1 Interpreter Lifecycle & Evaluation

```c
TKGPU_COMPAT_API Tcl_Interp *Tcl_CreateInterp(void);
TKGPU_COMPAT_API void        Tcl_DeleteInterp(Tcl_Interp *interp);
TKGPU_COMPAT_API int         Tcl_Init(Tcl_Interp *interp);
TKGPU_COMPAT_API int         Tcl_Eval(Tcl_Interp *interp, const char *script);
TKGPU_COMPAT_API int         Tcl_EvalObjv(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int flags);
TKGPU_COMPAT_API const char *Tcl_GetStringResult(Tcl_Interp *interp);
TKGPU_COMPAT_API Tcl_Obj    *Tcl_GetObjResult(Tcl_Interp *interp);
TKGPU_COMPAT_API void        Tcl_SetObjResult(Tcl_Interp *interp, Tcl_Obj *objPtr);
TKGPU_COMPAT_API void        Tcl_ResetResult(Tcl_Interp *interp);
```

### 3.2 Polymorphic Object API (`Tcl_Obj`)

TKGPU implements standard reference-counted objects with automatic type conversion:

| Function Prototype | Description | Return Value |
| :--- | :--- | :--- |
| `Tcl_Obj *Tcl_NewObj(void)` | Allocates an empty `Tcl_Obj`. | Pointer to new object (`refCount = 0`) |
| `Tcl_Obj *Tcl_NewStringObj(const char *bytes, int length)` | Creates string object. If `length < 0`, measures with `strlen`. | Pointer to new object |
| `Tcl_Obj *Tcl_NewIntObj(int value)` | Creates 32-bit integer object. | Pointer to new object |
| `Tcl_Obj *Tcl_NewWideIntObj(int64_t value)` | Creates 64-bit integer object. | Pointer to new object |
| `Tcl_Obj *Tcl_NewDoubleObj(double value)` | Creates double precision float object. | Pointer to new object |
| `Tcl_Obj *Tcl_NewListObj(int objc, Tcl_Obj *const objv[])` | Creates list object initialized with elements. | Pointer to new object |
| `void Tcl_IncrRefCount(Tcl_Obj *objPtr)` | Increments reference count. | `void` |
| `void Tcl_DecrRefCount(Tcl_Obj *objPtr)` | Decrements ref count; frees when `refCount <= 0`. | `void` |
| `char *Tcl_GetString(Tcl_Obj *objPtr)` | Obtains borrowed UTF-8 string representation. | Pointer to string buffer |
| `int Tcl_GetIntFromObj(Tcl_Interp *interp, Tcl_Obj *objPtr, int *out)` | Coerces object to signed integer. | `TCL_OK` (0) or `TCL_ERROR` (1) |
| `int Tcl_GetDoubleFromObj(Tcl_Interp *interp, Tcl_Obj *objPtr, double *out)` | Coerces object to double. | `TCL_OK` (0) or `TCL_ERROR` (1) |
| `int Tcl_GetBooleanFromObj(Tcl_Interp *interp, Tcl_Obj *objPtr, int *out)` | Coerces object to boolean flag. | `TCL_OK` (0) or `TCL_ERROR` (1) |
| `int Tcl_ListObjGetElements(Tcl_Interp *, Tcl_Obj *, int *objc, Tcl_Obj ***objv)` | Extracts element array from list object. | `TCL_OK` (0) or `TCL_ERROR` (1) |

### 3.3 Variable Management & Tracing

```c
TKGPU_COMPAT_API const char *Tcl_GetVar2(Tcl_Interp *interp, const char *part1, const char *part2, int flags);
TKGPU_COMPAT_API const char *Tcl_SetVar2(Tcl_Interp *interp, const char *part1, const char *part2, const char *newValue, int flags);
TKGPU_COMPAT_API int         Tcl_UnsetVar2(Tcl_Interp *interp, const char *part1, const char *part2, int flags);
TKGPU_COMPAT_API int         Tcl_TraceVar2(Tcl_Interp *interp, const char *part1, const char *part2, int flags, Tcl_VarTraceProc *proc, void *clientData);
TKGPU_COMPAT_API void        Tcl_UntraceVar2(Tcl_Interp *interp, const char *part1, const char *part2, int flags, Tcl_VarTraceProc *proc, void *clientData);
```

### 3.4 Monotonic Timers & Event Pumping

```c
typedef void (Tcl_TimerProc)(void *clientData);
TKGPU_COMPAT_API Tcl_TimerToken Tcl_CreateTimerHandler(int milliseconds, Tcl_TimerProc *proc, void *clientData);
TKGPU_COMPAT_API void           Tcl_DeleteTimerHandler(Tcl_TimerToken token);
TKGPU_COMPAT_API int            Tcl_DoOneEvent(int flags);
TKGPU_COMPAT_API void           Tcl_DoWhenIdle(Tcl_IdleProc *proc, void *clientData);
TKGPU_COMPAT_API void           Tcl_CancelIdleCall(Tcl_IdleProc *proc, void *clientData);
```

---

## 4. Retained UI & Low-Level Rasterizer C API

The retained UI engine is defined in `include/TKGPUUi.H` and `include/TKGPURaster.H`.

### 4.1 Retained UI Lifecycle

```c
/* Create and destroy retained UI instance */
tg_ui *tg_ui_create(void);
void   tg_ui_destroy(tg_ui *u);

/* Add a new widget to the retained tree */
tg_id  tg_ui_add(tg_ui *u, const char *path, tg_kind kind, const char *text);

/* Remove widget and its descendants */
int    tg_ui_remove(tg_ui *u, tg_id id);

/* Query widget by hierarchical path */
tg_id  tg_ui_find(const tg_ui *u, const char *path);

/* Configure widget layout geometry */
int    tg_ui_geometry(tg_ui *u, tg_id id, tg_layout layout, tg_rect request);

/* Execute layout calculations for a root viewport */
int    tg_ui_arrange(tg_ui *u, int width, int height);

/* Multi-threaded parallel rasterization into target canvas */
int    tg_ui_paint_parallel(const tg_ui *u, tg_canvas *c, unsigned requested_threads, unsigned *used_threads);
```

### 4.2 Software Rasterization Primitives (`TKGPURaster.H`)

```c
/* Solid filled rectangle clipped by bounds */
void tg_raster_fill(tg_canvas *c, tg_rect clip, tg_rect rect, uint32_t rgb);

/* Single-pixel or wide line drawing using Bresenham algorithm */
void tg_raster_line(tg_canvas *c, tg_rect clip, int x0, int y0, int x1, int y1, uint32_t rgb);

/* Outlined rectangular border */
void tg_raster_outline(tg_canvas *c, tg_rect clip, tg_rect rect, uint32_t rgb);

/* Filled or stroked anti-aliased ellipse */
void tg_raster_ellipse(tg_canvas *c, tg_rect clip, tg_rect rect, uint32_t rgb, int filled);

/* Fast 32-bit RGBA source blit with damage clipping */
int  tg_raster_blit_rgba(tg_canvas *c, tg_rect clip, int x, int y, int w, int h,
                         const unsigned char *source, size_t stride, size_t length);

/* Alpha blend math: 0xRRGGBBAA source over 0x00RRGGBB destination */
uint32_t tg_pixel_blend(uint32_t rgb, uint32_t rgba);
```

---

## 5. Concrete C Programming Examples

### Example 1: Standalone C Application with Native Window

```c
#include <stdio.h>
#include <stdlib.h>
#include "TKGPUHost.H"

static int OnQuitClicked(void *ctx, TKGPUHost *host, size_t argc, const char *const argv[]) {
    (void)ctx; (void)argc; (void)argv;
    printf("[App] Quit button was clicked. Closing host...\n");
    TKGPU_HostEval(host, "destroy .");
    return TKGPU_HOST_OK;
}

int main(void) {
    printf("[App] Initializing TKGPU Host (ABI %u, Rev %u)\n",
           TKGPU_HostABI(), TKGPU_HostABIRevision());

    /* 1. Create the host instance */
    TKGPUHost *host = TKGPU_HostCreate();
    if (!host) {
        fprintf(stderr, "Failed to create TKGPU host.\n");
        return 1;
    }

    /* 2. Initialize GUI system and root window */
    if (TKGPU_HostInit(host, 1) != TKGPU_HOST_OK) {
        fprintf(stderr, "Failed to initialize GUI.\n");
        TKGPU_HostClose(host);
        return 1;
    }

    /* 3. Register custom native command callback */
    TKGPU_HostRegister(host, "app_quit", OnQuitClicked, NULL, NULL);

    /* 4. Construct UI hierarchy using standard commands */
    const char *script =
        "wm title . {TKGPU Standalone C Demo}\n"
        "wm geometry . 400x250\n"
        "label .lbl -text {Hello from Pure C99!} -font {Helvetica 14 bold}\n"
        "pack .lbl -pady 20\n"
        "button .btn -text {Exit Application} -command app_quit -bg #ff4444 -fg #ffffff\n"
        "pack .btn -pady 10 -ipadx 10 -ipady 4\n";

    if (TKGPU_HostEval(host, script) != TKGPU_HOST_OK) {
        fprintf(stderr, "Script evaluation error: %s\n", TKGPU_HostResult(host));
    }

    /* 5. Main event pump loop */
    while (TKGPU_HostWindows() > 0) {
        TKGPU_HostEvent(TKGPU_HOST_WINDOW_EVENTS |
                        TKGPU_HOST_TIMER_EVENTS  |
                        TKGPU_HOST_IDLE_EVENTS);
    }

    /* 6. Graceful cleanup on owner thread */
    TKGPU_HostClose(host);
    printf("[App] Shutdown cleanly.\n");
    return 0;
}
```

### Example 2: Zero-Copy Raw RGBA Photo Image Transfer

```c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "TKGPUHost.H"

void GenerateTestPattern(uint32_t *pixels, int w, int h) {
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            uint8_t r = (uint8_t)((x * 255) / w);
            uint8_t g = (uint8_t)((y * 255) / h);
            uint8_t b = 128;
            uint8_t a = 255;
            /* RGBA8 packed format: 0xAABBGGRR in little-endian */
            pixels[y * w + x] = (uint32_t)(r | (g << 8) | (b << 16) | (a << 24));
        }
    }
}

int main(void) {
    TKGPUHost *host = TKGPU_HostCreate();
    TKGPU_HostInit(host, 1);

    int img_w = 256;
    int img_h = 256;
    size_t byte_len = (size_t)img_w * (size_t)img_h * 4;
    uint32_t *raw_rgba = (uint32_t *)malloc(byte_len);
    GenerateTestPattern(raw_rgba, img_w, img_h);

    /* Create photo widget image in runtime */
    TKGPU_HostEval(host, "image create photo imgTest -width 256 -height 256");

    /* Transfer raw RGBA8 pixels directly without string encoding */
    int status = TKGPU_HostPhotoWrite(host, "imgTest", img_w, img_h, raw_rgba, byte_len);
    if (status == TKGPU_HOST_OK) {
        printf("[Photo] Successfully transferred %zu RGBA bytes to imgTest.\n", byte_len);
    }

    /* Display image on Canvas */
    TKGPU_HostEval(host,
        "canvas .c -width 300 -height 300 -bg #222222\n"
        "pack .c -fill both -expand 1\n"
        ".c create image 150 150 -image imgTest\n"
    );

    /* Pump for 5 seconds */
    for (int i = 0; i < 500 && TKGPU_HostWindows() > 0; ++i) {
        TKGPU_HostEvent(TKGPU_HOST_WINDOW_EVENTS | TKGPU_HOST_DONT_WAIT);
#if defined(_WIN32)
        Sleep(10);
#else
        usleep(10000);
#endif
    }

    free(raw_rgba);
    TKGPU_HostClose(host);
    return 0;
}
```
