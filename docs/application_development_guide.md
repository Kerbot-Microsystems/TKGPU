# TKGPU Enterprise Application Development Guide

This guide establishes the architectural standards, design patterns, and engineering practices required to build mission-critical, enterprise-grade desktop software using the **TKGPU** platform.

---

## 1. Enterprise Software Architecture

Enterprise desktop applications require modularity, strict separation of concerns, testability, and determinism. TKGPU applications should follow the **Model-View-ViewModel (MVVM)** or **Clean Architecture** pattern:

```
┌────────────────────────────────────────────────────────────────────────┐
│                              VIEW LAYER                                │
│       TKGPU Retained Widgets / Canvas HUD / Custom Components          │
│       - Zero business logic                                            │
│       - Declarative layout (pack, grid, place)                         │
│       - Binds to ViewModel Observables                                 │
└───────────────────────────────────▲────────────────────────────────────┘
                                    │ Data Binding / Events
                                    ▼
┌────────────────────────────────────────────────────────────────────────┐
│                           VIEWMODEL LAYER                              │
│       Application State / Reactive Properties / Command Dispatch       │
│       - Tk Variables (StringVar, IntVar, DoubleVar) with traces        │
│       - Presentation logic & input validation                          │
│       - Marshals background data into the UI thread                    │
└───────────────────────────────────▲────────────────────────────────────┘
                                    │ Invokes Services
                                    ▼
┌────────────────────────────────────────────────────────────────────────┐
│                           DOMAIN & MODEL LAYER                         │
│       Business Logic / Telemetry Pipelines / Data Engines              │
│       - Hardware interfaces, database connections, flight math         │
│       - Thread-agnostic: runs in background worker pools               │
│       - Emits immutable data snapshots                                 │
└────────────────────────────────────────────────────────────────────────┘
```

---

## 2. Application Lifecycle & Process Bootstrap

A production application must handle startup arguments, environment qualification, graceful shutdowns, and fatal exception trapping:

```python
import sys
import os
import logging
from pathlib import Path

# 1. Qualified Logging Bootstrap
logging.basicConfig(
    level=logging.INFO,
    format="%(asctime)s [%(levelname)s] %(name)s (%(threadName)s): %(message)s",
    handlers=[logging.StreamHandler(sys.stdout)]
)
logger = logging.getLogger("EnterpriseApp")

# 2. Early TKGPU Runtime Installation
try:
    import tkgpu.tkinter_adapter
    tkgpu.tkinter_adapter.install()
    logger.info("TKGPU accelerated runtime installed successfully.")
except Exception as e:
    logger.critical(f"Failed to initialize TKGPU runtime: {e}")
    sys.exit(1)

import tkinter as tk
from tkinter import ttk, messagebox

class EnterpriseApplication(tk.Tk):
    """Production Application Root Window."""

    def __init__(self):
        super().__init__()
        self._is_terminating = False
        self._setup_window()
        self._setup_exception_handling()
        self._setup_protocol_handlers()

    def _setup_window(self):
        self.title("TKGPU Enterprise Control Center")
        self.geometry("1280x800")
        self.minsize(960, 600)

        # Center on primary monitor
        self.update_idletasks()
        w = self.winfo_width()
        h = self.winfo_height()
        x = (self.winfo_screenwidth() // 2) - (w // 2)
        y = (self.winfo_screenheight() // 2) - (h // 2)
        self.geometry(f"{w}x{h}+{x}+{y}")

    def _setup_protocol_handlers(self):
        # Graceful intercept of window close (Alt+F4 / Window 'X' button)
        self.protocol("WM_DELETE_WINDOW", self.on_close_requested)

    def _setup_exception_handling(self):
        # Route unhandled Tkinter callback exceptions to structured logger
        self.report_callback_exception = self._on_unhandled_exception

    def _on_unhandled_exception(self, exc_type, exc_value, exc_traceback):
        logger.error("Unhandled UI Exception occurred:",
                     exc_info=(exc_type, exc_value, exc_traceback))
        messagebox.showerror(
            "Application Error",
            f"An unexpected error occurred:\n\n{exc_value}\n\nPlease check system logs."
        )

    def on_close_requested(self):
        if self._is_terminating:
            return

        # Confirm termination if work is unsaved
        if messagebox.askokcancel("Exit Application", "Are you sure you want to exit?"):
            self._is_terminating = True
            logger.info("Application teardown initiated...")
            self._cleanup_resources()
            self.destroy()

    def _cleanup_resources(self):
        # Stop background worker threads, close databases, release sockets
        logger.info("Resources released cleanly.")
```

---

## 3. Design System & Theme Engineering

TKGPU features a styling engine (`ttk::style`) that supports dark/light themes, state mapping (active, pressed, disabled), and design tokens.

### 3.1 Enterprise Design Tokens (Color Palette)

| Design Token | Hex Code | Purpose |
| :--- | :--- | :--- |
| `COLOR_BG_PRIMARY` | `#12161f` | Dark background for main window |
| `COLOR_BG_SURFACE` | `#1c2331` | Cards, sidebars, panel containers |
| `COLOR_BG_HOVER` | `#283246` | Button hover and list item highlights |
| `COLOR_ACCENT` | `#007acc` | Primary brand call-to-action buttons |
| `COLOR_ACCENT_HOVER`| `#0098ff` | Accent hover state |
| `COLOR_TEXT_PRIMARY`| `#ffffff` | High-contrast body text |
| `COLOR_TEXT_MUTED` | `#8b9cb5` | Secondary labels, captions, metadata |
| `COLOR_SUCCESS` | `#22c55e` | Health indicators, successful states |
| `COLOR_DANGER` | `#ef4444` | Warnings, errors, abort buttons |

### 3.2 Implementing Design System Themes in Python

```python
def apply_enterprise_theme(root: tk.Tk):
    style = ttk.Style(root)
    # Use standard Ttk clam base for predictable platform styling
    style.theme_use("clam")

    # Global widget defaults
    style.configure(".",
        background="#12161f",
        foreground="#ffffff",
        font=("Segoe UI", 10),
        bordercolor="#283246",
        darkcolor="#12161f",
        lightcolor="#283246"
    )

    # Frame styles
    style.configure("Surface.TFrame", background="#1c2331")
    style.configure("Sidebar.TFrame", background="#0e1117")

    # Button styles & state mapping
    style.configure("TButton",
        background="#283246",
        foreground="#ffffff",
        padding=(14, 6),
        relief="flat"
    )
    style.map("TButton",
        background=[("pressed", "#005a9e"), ("active", "#3a4760"), ("disabled", "#181d27")],
        foreground=[("disabled", "#556275")]
    )

    # Primary Action (Accent) Button
    style.configure("Accent.TButton",
        background="#007acc",
        foreground="#ffffff",
        font=("Segoe UI", 10, "bold"),
        padding=(16, 7)
    )
    style.map("Accent.TButton",
        background=[("pressed", "#005a9e"), ("active", "#0098ff"), ("disabled", "#1c2331")],
        foreground=[("disabled", "#556275")]
    )

    # Treeview Dark Styling
    style.configure("Treeview",
        background="#1c2331",
        foreground="#ffffff",
        fieldbackground="#1c2331",
        rowheight=28
    )
    style.map("Treeview",
        background=[("selected", "#007acc")],
        foreground=[("selected", "#ffffff")]
    )
    style.configure("Treeview.Heading",
        background="#283246",
        foreground="#ffffff",
        font=("Segoe UI", 9, "bold"),
        padding=(8, 4)
    )
```

---

## 4. Multi-Threading & Asynchronous Processing

Enterprise applications must **never freeze the user interface** during computations, database queries, or network requests.

```
┌────────────────────────────────────────────────────────┐
│                   UI Main Thread (TKGPU)               │
│  - Renders Canvas @ 60 FPS                             │
│  - Dispatches user click events                        │
│  - Receives progress notifications via root.after      │
└───────────────────────────▲────────────────────────────┘
                            │
            ┌───────────────┴───────────────┐
            │ thread_safe_dispatch(fn, *a)  │
            └───────────────▲───────────────┘
                            │
┌───────────────────────────┴────────────────────────────┐
│              Background Worker Thread Pool             │
│  - Flight telemetry calculation                        │
│  - Heavy image decoding / LiDAR point clouds           │
│  - REST API / Database persistence                     │
└────────────────────────────────────────────────────────┘
```

### Production Asynchronous Worker Pattern

```python
import threading
import queue
import time
from typing import Callable, Any

class AsyncServiceManager:
    """Enterprise Asynchronous Task Orchestrator."""

    def __init__(self, root: tk.Tk):
        self.root = root
        self._task_queue = queue.Queue()
        self._is_active = True

    def run_async(self, worker_fn: Callable[[], Any],
                  on_success: Callable[[Any], None] = None,
                  on_error: Callable[[Exception], None] = None,
                  on_progress: Callable[[float, str], None] = None):
        """Dispatches worker_fn to a background daemon thread."""

        def _target():
            try:
                def report_progress(fraction: float, message: str = ""):
                    if on_progress and self._is_active:
                        self.root.after(0, on_progress, fraction, message)

                # Execute computation
                result = worker_fn(report_progress) if "report_progress" in worker_fn.__code__.co_varnames else worker_fn()

                if on_success and self._is_active:
                    self.root.after(0, on_success, result)
            except Exception as exc:
                if on_error and self._is_active:
                    self.root.after(0, on_error, exc)

        t = threading.Thread(target=_target, daemon=True)
        t.start()

    def shutdown(self):
        self._is_active = False
```

---

## 5. Modal Dialogs & Window Management

Enterprise applications rely on clean, robust dialogs with focus trapping and parent window centering:

```python
class BaseEnterpriseDialog(tk.Toplevel):
    """Modal Dialog Base Class with Parent Centering and Focus Grab."""

    def __init__(self, parent: tk.Widget, title: str, width: int = 480, height: int = 320):
        super().__init__(parent)
        self.parent = parent
        self.result = None

        self.title(title)
        self.resizable(False, False)
        self.transient(parent)   # Keep on top of parent window

        # Center relative to parent
        parent_x = parent.winfo_rootx()
        parent_y = parent.winfo_rooty()
        parent_w = parent.winfo_width()
        parent_h = parent.winfo_height()

        pos_x = parent_x + (parent_w // 2) - (width // 2)
        pos_y = parent_y + (parent_h // 2) - (height // 2)
        self.geometry(f"{width}x{height}+{pos_x}+{pos_y}")

        # Modal focus grab
        self.grab_set()
        self.focus_set()
        self.protocol("WM_DELETE_WINDOW", self.on_cancel)

    def on_confirm(self, result_value=True):
        self.result = result_value
        self.grab_release()
        self.destroy()

    def on_cancel(self):
        self.result = None
        self.grab_release()
        self.destroy()

    def show(self):
        """Blocks until the dialog is closed, returning self.result."""
        self.wait_window(self)
        return self.result
```

---

## 6. Enterprise Quality Checklist

Before releasing software built on TKGPU into enterprise production, ensure all gates pass:

1. [ ] **Zero Thread Violations:** No background thread directly mutates Tk widgets; all cross-thread operations route through `root.after()` or `Host.submit_call()`.
2. [ ] **Exception Interception:** `report_callback_exception` is overridden to log tracebacks into rotating disk logs rather than dumping to stdout.
3. [ ] **Bounded Memory Growth:** Retained scene graphs and canvas objects are tagged and pruned with `.delete(tag)` on tab closure or document unload.
4. [ ] **Clean DPI & Resolution:** Application manifest configures appropriate DPI awareness; font metrics and canvas layouts render cleanly under OS display scaling.
5. [ ] **Deterministic Shutdown:** Window close protocol (`WM_DELETE_WINDOW`) cancels active timers (`after_cancel`) and terminates background threads cleanly.
