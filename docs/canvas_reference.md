# TKGPU Canvas Engine & 2D Graphics Reference

This document provides a detailed reference for the **TKGPU Canvas** subsystem — an independent, retained 2D vector drawing engine capable of rendering interactive vector graphics, real-time instruments, engineering schematics, and UI overlays.

---

## 1. Retained Canvas Architecture

Traditional Tk Canvas operates via immediate-mode calls to OS drawing APIs (GDI or Xlib). In contrast, the **TKGPU Canvas** maintains a fully retained scene graph:

```
┌─────────────────────────────────────────────────────────────┐
│                    Retained Canvas Store                    │
│  - Item hierarchy: ID (1..N) and arbitrary string tags      │
│  - Spatial Bounding Boxes (AABB tree / spatial hash)        │
│  - Relative Z-order stack (lower, raise, above, below)      │
└──────────────────────────────┬──────────────────────────────┘
                               │
            ┌──────────────────┴──────────────────┐
            ▼                                     ▼
┌───────────────────────────────┐     ┌───────────────────────┐
│     Spatial Hit-Testing       │     │ Dirty Region Damage   │
│  - find overlapping / enclosed│     │ - Exact item bbox     │
│  - Point-in-polygon & stroke  │     │ - Union with viewport │
│  - Sub-pixel line distance    │     │ - Skip static items   │
└───────────────────────────────┘     └───────────┬───────────┘
                                                  ▼
                                      ┌───────────────────────┐
                                      │ Parallel Rasterizer   │
                                      │ (Tile / Strip Slices) │
                                      └───────────────────────┘
```

### Key Architectural Advantages
1. **Zero Redundancy Redraws:** Unmodified canvas items are not recomputed. Only the union of modified item bounding boxes is redrawn.
2. **Subpixel Antialiasing:** Vector lines and polygons use fractional coordinate math with smooth anti-aliased edge blending.
3. **Hardware Presentation Coupling:** Direct3D 11 and X11 MIT-SHM framebuffers receive blits restricted strictly to the modified Canvas viewport.

---

## 2. Canvas Item Types & Geometry Coordinates

| Item Type | Coordinate Syntax | Description |
| :--- | :--- | :--- |
| **`rectangle`** | `x1 y1 x2 y2` | Axis-aligned rectangular box with optional fill and outline border. |
| **`oval`** | `x1 y1 x2 y2` | Ellipse or circle inscribed within the bounding box `[x1, y1, x2, y2]`. |
| **`line`** | `x1 y1 x2 y2 ... xn yn` | Polyline or smooth curve with configurable arrowheads, caps, and joints. |
| **`polygon`** | `x1 y1 x2 y2 ... xn yn` | Closed polygon filled with solid color or stipple pattern. |
| **`arc`** | `x1 y1 x2 y2` | Elliptical arc segment (`-start`, `-extent`, `-style pieslice/chord/arc`). |
| **`text`** | `x y` | Multiline text anchored at `(x, y)` with font styling and justification. |
| **`image`** | `x y` | High-performance bitmap or raw RGBA photo image centered or anchored at `(x, y)`. |
| **`window`** | `x y` | Embedded native or child widget hosted directly inside the Canvas viewport. |

---

## 3. Item Configuration Attributes Matrix

| Attribute Flag | Type | Supported Items | Description |
| :--- | :--- | :--- | :--- |
| `-fill` | Color | `rectangle`, `oval`, `polygon`, `arc`, `text` | Interior fill color (or text color). Set to `""` for transparent interior. |
| `-outline` | Color | `rectangle`, `oval`, `polygon`, `arc` | Border/stroke color. Set to `""` for borderless items. |
| `-width` | Float/Int | `rectangle`, `oval`, `line`, `polygon`, `arc` | Stroke thickness in pixels (supports fractional values). |
| `-dash` | Pattern | `rectangle`, `oval`, `line`, `polygon`, `arc` | Dash sequence (e.g. `.` or `-` or `{4 2}`). |
| `-arrow` | Enum | `line` | Arrowhead placement: `none`, `first`, `last`, `both`. |
| `-arrowshape` | List | `line` | 3-element list `{dist1 dist2 dist3}` defining arrowhead geometry. |
| `-smooth` | Bool/Enum| `line`, `polygon` | Enables Catmull-Rom or Bezier spline interpolation. |
| `-splinesteps` | Int | `line`, `polygon` | Number of line segments per curve segment (default: 12). |
| `-capstyle` | Enum | `line` | End cap style: `butt`, `projecting`, `round`. |
| `-joinstyle` | Enum | `line`, `polygon` | Vertex joint style: `miter`, `bevel`, `round`. |
| `-tags` | List | All items | List of user-defined tag strings assigned to item. |
| `-state` | Enum | All items | Visibility/interaction: `normal`, `disabled`, `hidden`. |
| `-anchor` | Enum | `text`, `image`, `window` | Anchor point alignment (`nw`, `n`, `ne`, `w`, `center`, `e`, `sw`, `s`, `se`). |
| `-font` | FontSpec| `text` | Font family, point size, and weight for text item. |
| `-justify` | Enum | `text` | Multiline alignment: `left`, `center`, `right`. |
| `-image` | String | `image` | Name of registered `photo` or `bitmap` object. |
| `-window` | Path | `window` | Widget path of child widget embedded at coordinates. |

---

## 4. Canvas Methods & Subcommands

| Subcommand | Syntax | Description |
| :--- | :--- | :--- |
| **`create`** | `.c create type coords ?options?` | Instantiates a new item; returns unique integer ID. |
| **`coords`** | `.c coords tagOrId ?newCoords?` | Queries or replaces coordinate list of matching items. |
| **`move`** | `.c move tagOrId dx dy` | Translates matching items by `(dx, dy)` pixel offset. |
| **`scale`** | `.c scale tagOrId x0 y0 sx sy` | Scales item coordinates relative to `(x0, y0)` origin. |
| **`delete`** | `.c delete ?tagOrId ...?` | Removes matching items from canvas scene graph. |
| **`itemcget`** | `.c itemcget tagOrId -option` | Queries current value of item attribute. |
| **`itemconfigure`**| `.c itemconfigure tagOrId ?-opt val?`| Modifies attributes of matching items. |
| **`find`** | `.c find searchSpec ?args?` | Searches items (see search types table below). |
| **`type`** | `.c type tagOrId` | Returns item type name (`rectangle`, `line`, etc.). |
| **`bbox`** | `.c bbox ?tagOrId ...?` | Computes aggregate bounding box `[x1 y1 x2 y2]` in canvas space. |
| **`canvasx`** | `.c canvasx screenX ?grid?` | Converts screen/window X coordinate to Canvas space. |
| **`canvasy`** | `.c canvasy screenY ?grid?` | Converts screen/window Y coordinate to Canvas space. |
| **`xview`** | `.c xview ?moveto/scroll ...?` | Queries or sets horizontal scroll offset. |
| **`yview`** | `.c yview ?moveto/scroll ...?` | Queries or sets vertical scroll offset. |
| **`scan`** | `.c scan mark/dragto x y ?gain?` | Fast interactive mouse panning of canvas viewport. |
| **`lower`** | `.c lower tagOrId ?belowThis?` | Lowers item in Z-order stack. |
| **`raise`** | `.c raise tagOrId ?aboveThis?` | Raises item in Z-order stack. |
| **`bind`** | `.c bind tagOrId <Event> {script}`| Attaches event handler script to matching items. |

### 4.1 Canvas Find Search Types

| Search Specifier | Arguments | Return Value |
| :--- | :--- | :--- |
| `all` | *(none)* | List of all item IDs currently in Canvas. |
| `withtag` | `tagName` | List of items matching tag name or integer ID. |
| `closest` | `x y ?halo? ?start?` | ID of the item closest to point `(x, y)`. |
| `overlapping` | `x1 y1 x2 y2` | IDs of items intersecting rectangular boundary. |
| `enclosed` | `x1 y1 x2 y2` | IDs of items completely contained within rectangle. |
| `above` | `tagOrId` | ID of item immediately above specified item in Z-stack. |
| `below` | `tagOrId` | ID of item immediately below specified item in Z-stack. |

---

## 5. Coordinate Space & Viewport Transformations

```
  Screen Viewport (0, 0) ─────── Window Width (W)
          │
          ▼
    ┌───────────┐
    │  Visible  │ (canvasx, canvasy) = (screenX + scrollX, screenY + scrollY)
    │  Window   │
    └───────────┘
          │
          ▼
┌─────────────────────────────────────────────────────────────┐
│ Complete Canvas ScrollRegion (e.g. -2000 -2000 2000 2000)   │
│                                                             │
│         • (x_item, y_item) in World Canvas Space            │
│                                                             │
└─────────────────────────────────────────────────────────────┘
```

1. **Scrollregion:** Defined via `.c configure -scrollregion {x1 y1 x2 y2}`.
2. **Coordinate Transformation:**
   $$\text{canvasX} = \text{screenX} + \Delta X_{\text{scroll}}$$
   $$\text{canvasY} = \text{screenY} + \Delta Y_{\text{scroll}}$$
3. **Smooth Interactive Drag-Panning:**
   - On `<ButtonPress-2>` or `<ButtonPress-3>`: `.c scan mark %x %y`
   - On `<B2-Motion>`: `.c scan dragto %x %y 1`

---

## 6. Comprehensive Code Examples

### Example 1: Real-Time Drone Flight HUD Overlay (Python)

```python
import sys
sys.path.insert(0, "path/to/TKGPU/bindings/python")
import tkgpu.tkinter_adapter
tkgpu.tkinter_adapter.install()

import tkinter as tk
import math

class FlightHudCanvas(tk.Canvas):
    def __init__(self, master, width=600, height=450):
        super().__init__(master, width=width, height=height, bg="#111822", highlightthickness=0)
        self.cx = width // 2
        self.cy = height // 2
        self.pack(fill="both", expand=True)

        self.pitch = 0.0      # Degrees
        self.roll = 0.0       # Degrees
        self.altitude = 120.5 # Meters
        self.airspeed = 45.2  # km/h

        self._build_hud_elements()
        self._animate_hud()

    def _build_hud_elements(self):
        # 1. Pitch Ladder group (tagged "pitch_ladder")
        for p in range(-40, 50, 10):
            if p == 0:
                # Artificial horizon line
                self.create_line(self.cx - 140, self.cy, self.cx + 140, self.cy,
                                 fill="#00ff66", width=2, tags=("horizon", "dynamic"))
            else:
                y = self.cy - p * 4
                w = 60 if abs(p) % 20 == 0 else 35
                # Left bar
                self.create_line(self.cx - w, y, self.cx - 15, y, fill="#00ff66", width=1.5, tags="dynamic")
                # Right bar
                self.create_line(self.cx + 15, y, self.cx + w, y, fill="#00ff66", width=1.5, tags="dynamic")
                # Pitch angle text
                self.create_text(self.cx - w - 12, y, text=str(abs(p)), fill="#00ff66",
                                 font=("Consolas", 8), tags="dynamic")

        # 2. Fixed Aircraft Boresight Crosshair
        self.create_line(self.cx - 20, self.cy, self.cx - 6, self.cy, fill="#ffff00", width=2)
        self.create_line(self.cx + 6, self.cy, self.cx + 20, self.cy, fill="#ffff00", width=2)
        self.create_line(self.cx, self.cy - 12, self.cx, self.cy - 4, fill="#ffff00", width=2)
        self.create_oval(self.cx - 3, self.cy - 3, self.cx + 3, self.cy + 3, outline="#ffff00", width=1.5)

        # 3. Airspeed Tape (Left)
        self.create_rectangle(20, 50, 80, 400, outline="#00aa44", width=1, fill="#081018")
        self.spd_text = self.create_text(50, 225, text="45.2", fill="#ffffff", font=("Consolas", 14, "bold"))
        self.create_text(50, 65, text="SPD km/h", fill="#00ff66", font=("Consolas", 8))

        # 4. Altitude Tape (Right)
        self.create_rectangle(520, 50, 580, 400, outline="#00aa44", width=1, fill="#081018")
        self.alt_text = self.create_text(550, 225, text="120.5", fill="#ffffff", font=("Consolas", 14, "bold"))
        self.create_text(550, 65, text="ALT m", fill="#00ff66", font=("Consolas", 8))

    def update_telemetry(self, pitch, roll, altitude, airspeed):
        self.pitch = pitch
        self.roll = roll
        self.altitude = altitude
        self.airspeed = airspeed

        # Update HUD readouts
        self.itemconfigure(self.spd_text, text=f"{airspeed:.1f}")
        self.itemconfigure(self.alt_text, text=f"{altitude:.1f}")

        # Rotate and translate artificial horizon
        rad = math.radians(roll)
        dx = 140 * math.cos(rad)
        dy = 140 * math.sin(rad)
        pitch_offset = pitch * 4
        self.coords("horizon", self.cx - dx, self.cy + pitch_offset - dy,
                               self.cx + dx, self.cy + pitch_offset + dy)

    def _animate_hud(self):
        # Simulated gentle roll and pitch motion
        import time
        t = time.time()
        p = 5.0 * math.sin(t * 1.5)
        r = 12.0 * math.cos(t * 0.8)
        self.update_telemetry(p, r, 120.0 + 5 * math.sin(t), 48.0 + 2 * math.cos(t))
        self.after(20, self._animate_hud)

if __name__ == "__main__":
    root = tk.Tk()
    root.title("TKGPU Drone HUD Canvas Demo")
    hud = FlightHudCanvas(root)
    root.mainloop()
```

### Example 2: Interactive Vector Schematic with Draggable Nodes (Tcl)

```tcl
wm title . "TKGPU Interactive Canvas Nodes"
wm geometry . 600x400

canvas .c -bg #1a1a24 -highlightthickness 0
pack .c -fill both -expand 1

# Procedure to create a draggable node
proc make_node {id x y label} {
    # Background card
    .c create rectangle [expr {$x-45}] [expr {$y-25}] [expr {$x+45}] [expr {$y+25}] \
        -fill #2a2d3d -outline #4e5579 -width 2 -tags [list node $id]
    # Header bar
    .c create rectangle [expr {$x-45}] [expr {$y-25}] [expr {$x+45}] [expr {$y-5}] \
        -fill #007acc -outline "" -tags [list node $id]
    # Label text
    .c create text $x [expr {$y+8}] -text $label -fill #ffffff \
        -font {SegoeUI 9 bold} -tags [list node $id]
}

# Create sample nodes
make_node node1 120 100 "Flight Core"
make_node node2 380 100 "GPS / IMU"
make_node node3 250 260 "ESC Telemetry"

# Create connecting spline wires
.c create line 165 100 250 100 250 235 -fill #00ffaa -width 2 -smooth 1 -tags wire1
.c create line 335 100 250 100 250 235 -fill #00ffaa -width 2 -smooth 1 -tags wire2

# Drag event bindings
.c bind node <ButtonPress-1> {
    set drag_x %x
    set drag_y %y
}

.c bind node <B1-Motion> {
    set dx [expr {%x - $drag_x}]
    set dy [expr {%y - $drag_y}]
    .c move current $dx $dy
    set drag_x %x
    set drag_y %y
}
```
