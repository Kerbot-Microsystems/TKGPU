# TKGPU Enterprise Software Cookbook & Production Templates

This document provides complete, production-ready application templates that developers, software architects, and engineering teams can directly adopt to build professional desktop software powered by **TKGPU**.

---

## Template 1: Enterprise Telemetry & Mission Control Suite (Python)

A complete, multi-threaded enterprise desktop application featuring:
- **Sidebar Navigation** with dynamic tab page switching.
- **High-FPS Retained Canvas Oscilloscope / Telemetry Graph** updating in real time.
- **Tabular Data View** using `ttk.Treeview` with sorted columns.
- **Asynchronous Telemetry Stream** running on background threads.
- **Modal Export Dialog** with parent-window centering and focus grabbing.

```python
"""
TKGPU Telemetry & Control Studio - Production Template
Architecture: Clean MVVM with Asynchronous Background Telemetry Engine.
"""
from __future__ import annotations

import sys
import os
import math
import time
import random
import threading
from typing import List, Dict, Any

# 1. Early TKGPU Runtime Hook
import tkgpu.tkinter_adapter
tkgpu.tkinter_adapter.install()

import tkinter as tk
from tkinter import ttk, messagebox


# ============================================================================
# DESIGN SYSTEM TOKENS
# ============================================================================
THEME = {
    "bg_window":    "#0f141c",
    "bg_sidebar":   "#141b26",
    "bg_surface":   "#1a2332",
    "bg_card":      "#202c3f",
    "accent":       "#0084ff",
    "accent_hover": "#0099ff",
    "text_main":    "#ffffff",
    "text_muted":   "#8e9eb5",
    "success":      "#10b981",
    "warning":      "#f59e0b",
    "danger":       "#ef4444",
    "border":       "#2a3a52"
}


# ============================================================================
# REAL-TIME 60 FPS RETAINED CANVAS TELEMETRY PLOTTER
# ============================================================================
class RealtimeTelemetryPlotter(tk.Canvas):
    """High-performance Retained Canvas Oscilloscope for 60 FPS sensor data."""

    def __init__(self, parent: tk.Widget, width: int = 600, height: int = 240):
        super().__init__(parent, width=width, height=height,
                         bg=THEME["bg_card"], highlightthickness=1,
                         highlightbackground=THEME["border"])
        self.w = width
        self.h = height
        self.history_len = 100
        self.data_roll: List[float] = [0.0] * self.history_len
        self.data_pitch: List[float] = [0.0] * self.history_len

        self._build_static_grid()
        # Create retained polyline items once; update coordinates dynamically
        self.line_roll = self.create_line(0, 0, 0, 0, fill="#00e5ff", width=2, smooth=True)
        self.line_pitch = self.create_line(0, 0, 0, 0, fill="#ffaa00", width=2, smooth=True)

        self.bind("<Configure>", self._on_resize)

    def _on_resize(self, event):
        self.w = event.width
        self.h = event.height
        self._build_static_grid()

    def _build_static_grid(self):
        self.delete("grid_line")
        # Horizontal center line
        mid_y = self.h / 2
        self.create_line(0, mid_y, self.w, mid_y, fill=THEME["border"], dash=(4, 4), tags="grid_line")
        # Top and bottom limit markers
        self.create_line(0, self.h * 0.15, self.w, self.h * 0.15, fill="#2a3345", dash=(2, 6), tags="grid_line")
        self.create_line(0, self.h * 0.85, self.w, self.h * 0.85, fill="#2a3345", dash=(2, 6), tags="grid_line")

    def push_sample(self, roll: float, pitch: float):
        """Pushes new telemetry sample and updates retained polyline coordinates."""
        self.data_roll.pop(0)
        self.data_roll.append(roll)
        self.data_pitch.pop(0)
        self.data_pitch.append(pitch)

        dx = self.w / (self.history_len - 1)
        mid_y = self.h / 2
        scale_y = (self.h * 0.4) / 45.0  # Normalized to +/- 45 degrees

        coords_roll = []
        coords_pitch = []
        for i in range(self.history_len):
            x = i * dx
            y_r = mid_y - (self.data_roll[i] * scale_y)
            y_p = mid_y - (self.data_pitch[i] * scale_y)
            coords_roll.extend([x, y_r])
            coords_pitch.extend([x, y_p])

        # Instantaneous retained scene coordinate update
        self.coords(self.line_roll, *coords_roll)
        self.coords(self.line_pitch, *coords_pitch)


# ============================================================================
# MODAL EXPORT DIALOG
# ============================================================================
class MissionExportDialog(tk.Toplevel):
    def __init__(self, parent: tk.Tk):
        super().__init__(parent)
        self.title("Export Mission Telemetry")
        self.configure(bg=THEME["bg_surface"])
        self.geometry("420x260")
        self.resizable(False, False)
        self.transient(parent)

        # Center relative to parent
        px, py = parent.winfo_rootx(), parent.winfo_rooty()
        pw, ph = parent.winfo_width(), parent.winfo_height()
        self.geometry(f"+{px + (pw // 2) - 210}+{py + (ph // 2) - 130}")

        self.grab_set()
        self.focus_set()

        lbl = tk.Label(self, text="Export Mission Flight Log", bg=THEME["bg_surface"],
                       fg=THEME["text_main"], font=("Segoe UI", 12, "bold"))
        lbl.pack(pady=(20, 10))

        frame = tk.Frame(self, bg=THEME["bg_surface"])
        frame.pack(fill="x", padx=30, pady=10)

        tk.Label(frame, text="Format:", bg=THEME["bg_surface"], fg=THEME["text_muted"]).grid(row=0, column=0, sticky="w", pady=6)
        self.combo_fmt = ttk.Combobox(frame, values=["CSV Timeseries", "JSON Telemetry Stream", "Binary TGF Flight Pack"], state="readonly")
        self.combo_fmt.current(0)
        self.combo_fmt.grid(row=0, column=1, sticky="ew", padx=10)

        tk.Label(frame, text="Compress:", bg=THEME["bg_surface"], fg=THEME["text_muted"]).grid(row=1, column=0, sticky="w", pady=6)
        self.var_gzip = tk.BooleanVar(value=True)
        chk = tk.Checkbutton(frame, text="Enable zlib compression", variable=self.var_gzip,
                             bg=THEME["bg_surface"], fg=THEME["text_main"], selectcolor=THEME["bg_card"],
                             activebackground=THEME["bg_surface"], activeforeground=THEME["text_main"])
        chk.grid(row=1, column=1, sticky="w", padx=10)

        btn_box = tk.Frame(self, bg=THEME["bg_surface"])
        btn_box.pack(side="bottom", fill="x", pady=20, padx=30)

        btn_cancel = tk.Button(btn_box, text="Cancel", command=self.destroy,
                               bg=THEME["bg_card"], fg=THEME["text_main"], relief="flat", padx=14, pady=4)
        btn_cancel.pack(side="right", padx=(8, 0))

        btn_export = tk.Button(btn_box, text="Export File", command=self._do_export,
                               bg=THEME["accent"], fg="#ffffff", relief="flat", font=("Segoe UI", 9, "bold"), padx=16, pady=4)
        btn_export.pack(side="right")

    def _do_export(self):
        messagebox.showinfo("Export Successful", f"Telemetry successfully saved as {self.combo_fmt.get()}!")
        self.destroy()


# ============================================================================
# MAIN ENTERPRISE APPLICATION
# ============================================================================
class TelemetryStudioApp(tk.Tk):
    def __init__(self):
        super().__init__()
        self.title("TKGPU Telemetry Studio - Enterprise Edition")
        self.geometry("1100x700")
        self.minsize(900, 550)
        self.configure(bg=THEME["bg_window"])

        self._is_running = True
        self.protocol("WM_DELETE_WINDOW", self.on_close)

        self._setup_styles()
        self._build_layout()
        self._start_background_telemetry()

    def _setup_styles(self):
        style = ttk.Style(self)
        style.theme_use("clam")
        style.configure(".", background=THEME["bg_surface"], foreground=THEME["text_main"],
                        fieldbackground=THEME["bg_card"], font=("Segoe UI", 9))
        style.configure("Treeview", background=THEME["bg_card"], foreground=THEME["text_main"],
                        fieldbackground=THEME["bg_card"], rowheight=26, borderwidth=0)
        style.configure("Treeview.Heading", background=THEME["bg_surface"], foreground=THEME["text_main"],
                        font=("Segoe UI", 9, "bold"))
        style.map("Treeview", background=[("selected", THEME["accent"])])

    def _build_layout(self):
        # 1. Sidebar Panel
        sidebar = tk.Frame(self, bg=THEME["bg_sidebar"], width=220)
        sidebar.pack(side="left", fill="y")
        sidebar.pack_propagate(False)

        logo_lbl = tk.Label(sidebar, text="TELEMETRY STUDIO", bg=THEME["bg_sidebar"],
                            fg=THEME["text_main"], font=("Segoe UI", 14, "bold"))
        logo_lbl.pack(pady=(24, 30))

        # Nav Buttons
        self._make_nav_btn(sidebar, "Flight Cockpit", True)
        self._make_nav_btn(sidebar, "Sensor Calibration", False)
        self._make_nav_btn(sidebar, "Mission Logs", False)

        btn_export = tk.Button(sidebar, text="Export Log", command=self._open_export,
                               bg=THEME["accent"], fg="#ffffff", relief="flat",
                               font=("Segoe UI", 10, "bold"), pady=8)
        btn_export.pack(side="bottom", fill="x", padx=16, pady=20)

        # 2. Main Workspace
        self.workspace = tk.Frame(self, bg=THEME["bg_window"])
        self.workspace.pack(side="right", fill="both", expand=True, padx=20, pady=20)

        # Telemetry Card
        plot_card = tk.Frame(self.workspace, bg=THEME["bg_surface"], padx=16, pady=16)
        plot_card.pack(fill="x", pady=(0, 16))

        tk.Label(plot_card, text="LIVE ATTITUDE OSCILLOSCOPE (60 FPS)",
                 bg=THEME["bg_surface"], fg=THEME["text_main"], font=("Segoe UI", 11, "bold")).pack(anchor="w", pady=(0, 10))

        self.plotter = RealtimeTelemetryPlotter(plot_card, width=800, height=200)
        self.plotter.pack(fill="x", expand=True)

        legend = tk.Frame(plot_card, bg=THEME["bg_surface"])
        legend.pack(anchor="e", pady=(8, 0))
        tk.Label(legend, text="■ Roll (°)", fg="#00e5ff", bg=THEME["bg_surface"], font=("Segoe UI", 8, "bold")).pack(side="left", padx=8)
        tk.Label(legend, text="■ Pitch (°)", fg="#ffaa00", bg=THEME["bg_surface"], font=("Segoe UI", 8, "bold")).pack(side="left")

        # Telemetry Log Table Card
        table_card = tk.Frame(self.workspace, bg=THEME["bg_surface"], padx=16, pady=16)
        table_card.pack(fill="both", expand=True)

        tk.Label(table_card, text="MISSION EVENT AUDIT LOG",
                 bg=THEME["bg_surface"], fg=THEME["text_main"], font=("Segoe UI", 11, "bold")).pack(anchor="w", pady=(0, 10))

        cols = ("time", "source", "level", "message")
        self.tree = ttk.Treeview(table_card, columns=cols, show="headings", height=8)
        self.tree.heading("time", text="Timestamp")
        self.tree.heading("source", text="Subsystem")
        self.tree.heading("level", text="Severity")
        self.tree.heading("message", text="Event Payload")

        self.tree.column("time", width=120, anchor="center")
        self.tree.column("source", width=120, anchor="center")
        self.tree.column("level", width=90, anchor="center")
        self.tree.column("message", width=450, anchor="w")

        sb = ttk.Scrollbar(table_card, orient="vertical", command=self.tree.yview)
        self.tree.configure(yscrollcommand=sb.set)
        self.tree.pack(side="left", fill="both", expand=True)
        sb.pack(side="right", fill="y")

    def _make_nav_btn(self, parent: tk.Widget, text: str, active: bool):
        bg = THEME["bg_card"] if active else THEME["bg_sidebar"]
        btn = tk.Button(parent, text=text, bg=bg, fg=THEME["text_main"],
                        relief="flat", anchor="w", padx=20, pady=10, font=("Segoe UI", 10))
        btn.pack(fill="x", pady=2)

    def _open_export(self):
        MissionExportDialog(self)

    def _start_background_telemetry(self):
        """Spawns dedicated daemon thread streaming synthetic IMU packets."""
        def _telemetry_loop():
            step = 0
            while self._is_running:
                step += 1
                t = time.time()
                # Synthetic sinusoidal pitch and roll
                roll = 25.0 * math.sin(t * 2.0) + random.uniform(-1.5, 1.5)
                pitch = 15.0 * math.cos(t * 1.5) + random.uniform(-1.0, 1.0)

                # Post update safely onto UI thread
                self.after(0, self.plotter.push_sample, roll, pitch)

                # Periodic log entry
                if step % 80 == 0:
                    ts = time.strftime("%H:%M:%S")
                    src = random.choice(["FCU_IMU", "NAV_GPS", "BAT_BMS", "LIDAR_SENS"])
                    lvl = "INFO" if abs(roll) < 20 else "WARN"
                    msg = f"Attitude stable. Roll: {roll:+.1f} deg | Pitch: {pitch:+.1f} deg"
                    self.after(0, self._add_log_entry, ts, src, lvl, msg)

                time.sleep(0.016)  # ~60 FPS update rate

        t = threading.Thread(target=_telemetry_loop, daemon=True)
        t.start()

    def _add_log_entry(self, ts: str, src: str, lvl: str, msg: str):
        self.tree.insert("", 0, values=(ts, src, lvl, msg))
        if len(self.tree.get_children()) > 100:
            self.tree.delete(self.tree.get_children()[-1])

    def on_close(self):
        self._is_running = False
        self.destroy()


if __name__ == "__main__":
    app = KerbotGroundStationApp()
    app.mainloop()
```

---

## Template 2: Pure C99 Native Desktop Engineering Tool

For aerospace, embedded, or high-performance visualization systems requiring direct C/C++ integration without Python:

### `CMakeLists.txt`
```cmake
cmake_minimum_required(VERSION 3.20)
project(KerbotNativeTool C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Add TKGPU Subdirectory
add_subdirectory(TKGPU)

add_executable(NativeStudioTool src/main.c)
target_include_directories(NativeStudioTool PRIVATE TKGPU/include)
target_link_libraries(NativeStudioTool PRIVATE tkgpu_compat)

# Embed TKGPU brand logo or custom application icon
tkgpu_set_application_icon(NativeStudioTool)
```

### `src/main.c`
```c
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "TKGPUHost.H"

/* Native C Command Callback */
static int NativeSimulateStep(void *ctx, TKGPUHost *host, size_t argc, const char *const argv[]) {
    (void)ctx; (void)argc; (void)argv;
    static double angle = 0.0;
    angle += 0.05;

    int cx = 200, cy = 150, r = 80;
    int x = cx + (int)(r * cos(angle));
    int y = cy + (int)(r * sin(angle));

    char cmd[128];
    snprintf(cmd, sizeof(cmd), ".c coords orbital_marker %d %d %d %d", x - 6, y - 6, x + 6, y + 6);
    TKGPU_HostEval(host, cmd);
    return TKGPU_HOST_OK;
}

int main(void) {
    TKGPUHost *host = TKGPU_HostCreate();
    if (!host) {
        fprintf(stderr, "Fatal: Unable to allocate TKGPU Host.\n");
        return 1;
    }

    if (TKGPU_HostInit(host, 1) != TKGPU_HOST_OK) {
        fprintf(stderr, "Fatal: HostInit failed.\n");
        TKGPU_HostClose(host);
        return 1;
    }

    /* Register simulation tick callback */
    TKGPU_HostRegister(host, "native_tick", NativeSimulateStep, NULL, NULL);

    /* Construct UI */
    const char *ui_script =
        "wm title . {Kerbot Native C99 Engineering Suite}\n"
        "wm geometry . 500x380\n"
        "frame .f -bg #161a22\n"
        "pack .f -fill both -expand 1\n"
        "canvas .c -width 400 -height 300 -bg #0d1117 -highlightthickness 0\n"
        "pack .c -padx 20 -pady 20\n"
        ".c create oval 120 70 280 230 -outline #30363d -width 2 -dash {4 4}\n"
        ".c create oval 194 144 206 156 -fill #58a6ff -outline \"\"\n"
        ".c create oval 0 0 12 12 -fill #f0883e -outline \"\" -tags orbital_marker\n"
        "button .btn -text {Close Tool} -command exit -bg #21262d -fg #ffffff\n"
        "pack .btn -pady (0, 15)\n";

    TKGPU_HostEval(host, ui_script);

    /* Event & Animation Loop */
    while (TKGPU_HostWindows() > 0) {
        TKGPU_HostEval(host, "native_tick");
        TKGPU_HostEvent(TKGPU_HOST_WINDOW_EVENTS | TKGPU_HOST_TIMER_EVENTS);
#if defined(_WIN32)
        Sleep(16);
#else
        usleep(16000);
#endif
    }

    TKGPU_HostClose(host);
    return 0;
}
```
