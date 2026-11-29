# TKGPU Widget Catalog & Layout Reference

This document provides a comprehensive, option-by-option and command-by-command reference for all standard **Tk** and modern **Ttk** widgets supported by the **TKGPU** retained UI engine.

---

## 1. Widget Taxonomy & Support Overview

TKGPU implements both classic Tk widgets and modern themed Ttk (`ttk::*`) controls:

| Widget Class | Tcl Command | Python Class (`tkinter` / `ttk`) | Primary Role & Features |
| :--- | :--- | :--- | :--- |
| **Frame** | `frame` | `tk.Frame` | Rectangular container with border reliefs (`sunken`, `raised`, `groove`, `ridge`, `flat`). |
| **Label** | `label` | `tk.Label` | Read-only static text and image display with multiline wraplength and alignment. |
| **Button** | `button` | `tk.Button` | Push button with hover/active state shading, command invocation, and keyboard traversal. |
| **Checkbutton** | `checkbutton` | `tk.Checkbutton` | Two-state or tri-state toggle box bound to string or integer variables. |
| **Radiobutton** | `radiobutton` | `tk.Radiobutton` | Mutually exclusive selector group bound to a shared variable value. |
| **Entry** | `entry` | `tk.Entry` | Single-line editable text input with cursor positioning, selection, and scrolling. |
| **Canvas** | `canvas` | `tk.Canvas` | High-performance retained 2D scene graph engine (see [Canvas Reference](canvas_reference.md)). |
| **Listbox** | `listbox` | `tk.Listbox` | Scrollable single-column string item selector with multi-selection support. |
| **Text** | `text` | `tk.Text` | Multiline styled text editor with named tags, color ranges, marks, and line metrics. |
| **Scrollbar** | `scrollbar` | `tk.Scrollbar` | Proportional thumb scrollbar supporting bidirectional coupling with viewports. |
| **Toplevel** | `toplevel` | `tk.Toplevel` | Independent OS top-level window with native decorations, title, and minimization. |
| **Menu** | `menu` | `tk.Menu` | Dropdown, popup, and menubar containers with command and separator items. |
| **Scale** | `scale` | `tk.Scale` | Draggable numeric slider with configurable resolution and visual value readout. |
| **Spinbox** | `spinbox` | `tk.Spinbox` | Single-line numeric stepper with increment/decrement buttons and bounds. |
| **Ttk Frame** | `ttk::frame` | `ttk.Frame` | Themed container respecting system palette and padding. |
| **Ttk Label** | `ttk::label` | `ttk.Label` | Themed text/image label with compound positioning. |
| **Ttk Button** | `ttk::button` | `ttk.Button` | Themed push button with OS native state highlights. |
| **Ttk Entry** | `ttk::entry` | `ttk.Entry` | Themed single-line text input with native border styling. |
| **Ttk Combobox** | `ttk::combobox`| `ttk.Combobox` | Dropdown selection box with inline editable text or readonly popdown list. |
| **Ttk Notebook** | `ttk::notebook`| `ttk.Notebook` | Multi-tabbed pane container with dynamic tab switching and tab state management. |
| **Ttk Treeview** | `ttk::treeview`| `ttk.Treeview` | Hierarchical outline tree and multi-column tabular data grid. |
| **Ttk Progressbar**| `ttk::progressbar`| `ttk.Progressbar` | Determinate and indeterminate animated progress indicators. |
| **Ttk Separator**| `ttk::separator`| `ttk.Separator` | Horizontal or vertical divider rule. |
| **Ttk Sizegrip** | `ttk::sizegrip` | `ttk.Sizegrip` | Corner grip control for resizing parent top-level windows. |

---

## 2. Configuration Options Matrix

The table below lists standard configuration options and indicates support across core widget families:

| Option Flag | Type | Description | Supported Widgets |
| :--- | :--- | :--- | :--- |
| `-text` | String | Display text string | `label`, `button`, `checkbutton`, `radiobutton`, `ttk::*` |
| `-textvariable`| String | Name of variable synced to text content | `label`, `entry`, `checkbutton`, `radiobutton`, `ttk::*` |
| `-command` | String | Command script executed on activation | `button`, `checkbutton`, `radiobutton`, `scale` |
| `-variable` | String | Variable tracking checked/selected state | `checkbutton`, `radiobutton`, `ttk::checkbutton` |
| `-image` | String | Name of a registered photo/bitmap image | `label`, `button`, `canvas` items |
| `-compound` | Enum | Image placement relative to text (`none`, `top`, `bottom`, `left`, `right`, `center`) | `label`, `button`, `ttk::label`, `ttk::button` |
| `-font` | FontSpec| Font name, size, and styling string | `label`, `button`, `entry`, `text`, `listbox` |
| `-bg` / `-background`| Color | Primary background color (`#RRGGBB` or name)| All classic Tk widgets |
| `-fg` / `-foreground`| Color | Primary text/fill color (`#RRGGBB` or name) | All classic Tk widgets |
| `-activebackground`| Color | Background color during hover or click | `button`, `checkbutton`, `radiobutton` |
| `-activeforeground`| Color | Foreground color during hover or click | `button`, `checkbutton`, `radiobutton` |
| `-relief` | Enum | 3D Border style (`flat`, `sunken`, `raised`, `groove`, `ridge`, `solid`) | `frame`, `label`, `button`, `canvas` |
| `-bd` / `-borderwidth`| Int | Border thickness in pixels | All classic Tk widgets |
| `-width` | Int | Preferred width in characters (or pixels) | All widgets |
| `-height` | Int | Preferred height in lines (or pixels) | All widgets |
| `-state` | Enum | Interactive state (`normal`, `disabled`, `readonly`) | `button`, `entry`, `checkbutton`, `radiobutton`, `ttk::*` |
| `-cursor` | String | Mouse cursor shape (`arrow`, `hand2`, `xterm`, `watch`, `crosshair`) | All widgets |
| `-takefocus` | Bool/Int| Whether widget accepts keyboard focus | All interactive widgets |
| `-show` | Char | Echo character for password entries (e.g. `*`)| `entry`, `ttk::entry` |
| `-wraplength` | Int | Maximum line length in pixels before word wrap | `label`, `message` |
| `-justify` | Enum | Text justification (`left`, `center`, `right`) | `label`, `button`, `message` |
| `-anchor` | Enum | Alignment within bounds (`nw`, `n`, `ne`, `w`, `center`, `e`, `sw`, `s`, `se`) | `label`, `button`, `canvas` |
| `-xscrollcommand`| String | Callback invoked when horizontal viewport changes | `canvas`, `entry`, `listbox`, `text`, `treeview`|
| `-yscrollcommand`| String | Callback invoked when vertical viewport changes | `canvas`, `listbox`, `text`, `treeview` |

---

## 3. Widget Methods & Subcommands Matrix

| Widget | Subcommand | Arguments | Description |
| :--- | :--- | :--- | :--- |
| **All Widgets** | `cget` | `-option` | Queries current value of a configuration option. |
| **All Widgets** | `configure` | `?-option value ...?` | Modifies one or more configuration options. |
| **Entry** | `insert` | `index string` | Inserts characters at the specified position. |
| **Entry** | `delete` | `first ?last?` | Deletes characters within index range. |
| **Entry** | `get` | *(none)* | Returns the current text string. |
| **Entry** | `icursor` | `index` | Positions the text insertion cursor. |
| **Entry** | `xview` | `?args?` | Queries or modifies horizontal scroll offset. |
| **Listbox** | `insert` | `index ?element ...?` | Adds items to the list. |
| **Listbox** | `delete` | `first ?last?` | Removes items within index range. |
| **Listbox** | `get` | `first ?last?` | Returns list item text. |
| **Listbox** | `curselection`| *(none)* | Returns list of currently selected indices. |
| **Listbox** | `selection` | `set/clear first ?last?`| Selects or deselects items. |
| **Listbox** | `see` | `index` | Scrolls viewport so item is visible. |
| **Text** | `insert` | `index string ?tagList ...?` | Inserts text with optional styling tags. |
| **Text** | `delete` | `index1 ?index2?` | Deletes characters between text indices. |
| **Text** | `get` | `index1 ?index2?` | Retrieves text slice. |
| **Text** | `tag add` | `tagName index1 ?index2?`| Applies tag to character range. |
| **Text** | `tag configure`| `tagName ?-option value ...?` | Configures colors and font attributes for tag. |
| **Text** | `tag delete` | `tagName` | Removes named tag. |
| **Text** | `mark set` | `markName index` | Creates or updates named mark position. |
| **Text** | `see` | `index` | Adjusts scrollbar so index is visible. |
| **Scrollbar** | `set` | `firstFraction lastFraction` | Updates thumb position and length. |
| **Scrollbar** | `get` | *(none)* | Returns current `(first, last)` fraction pair. |
| **Ttk Notebook**| `add` | `child ?options?` | Appends a child widget as a new tab. |
| **Ttk Notebook**| `select` | `?tabId?` | Selects or queries currently visible tab. |
| **Ttk Notebook**| `tab` | `tabId ?-option value ...?`| Modifies tab title, image, or state. |
| **Ttk Notebook**| `tabs` | *(none)* | Returns list of all managed tab widget IDs. |
| **Ttk Notebook**| `forget` | `tabId` | Removes tab from notebook without destroying child. |
| **Ttk Treeview**| `insert` | `parent index ?options?` | Inserts node into tree hierarchy. |
| **Ttk Treeview**| `delete` | `item ...` | Removes items and their children. |
| **Ttk Treeview**| `children` | `?item?` | Returns list of child item IDs. |
| **Ttk Treeview**| `item` | `item ?-option value ...?` | Queries or updates text, image, values, or open state. |
| **Ttk Treeview**| `selection` | `set/add/remove item ...`| Manipulates row selection set. |
| **Ttk Treeview**| `see` | `item` | Ensures item row is scrolled into view. |
| **Ttk Treeview**| `bbox` | `item ?column?` | Returns `[x y w h]` bounding box of cell. |
| **Ttk Treeview**| `identify` | `row/column x y` | Performs hit-test identification. |

---

## 4. Layout Geometry Managers Reference

TKGPU features exact implementations of the three standard Tk geometry managers:

### 4.1 The `pack` Geometry Manager

The `pack` manager arranges slave widgets along the four sides of a master cavity:

```
┌────────────────────────────────────────────────────────┐
│ master container                                       │
│ ┌────────────────────────────────────────────────────┐ │
│ │ -side top                                          │ │
│ └────────────────────────────────────────────────────┘ │
│ ┌──────────────┐ ┌───────────────────────────────────┐ │
│ │ -side left   │ │ remaining cavity (expands)        │ │
│ └──────────────┘ └───────────────────────────────────┘ │
└────────────────────────────────────────────────────────┘
```

#### Pack Configuration Options Table

| Option | Values | Default | Effect |
| :--- | :--- | :--- | :--- |
| `-side` | `top`, `bottom`, `left`, `right` | `top` | Edge of cavity against which widget is packed. |
| `-fill` | `none`, `x`, `y`, `both` | `none` | Whether widget expands to fill allocated slice. |
| `-expand` | `0` (false), `1` (true) | `0` | Allocates extra space when container window resizes. |
| `-padx` | Integer (or pair `{l r}`) | `0` | External horizontal margin in pixels. |
| `-pady` | Integer (or pair `{t b}`) | `0` | External vertical margin in pixels. |
| `-ipadx` | Integer | `0` | Internal horizontal padding in pixels. |
| `-ipady` | Integer | `0` | Internal vertical padding in pixels. |
| `-anchor` | `nw`, `n`, `ne`, `w`, `center`, `e`, `sw`, `s`, `se` | `center` | Alignment within the allocated parcel. |

#### Pack Commands
- `pack .widget ?-option value ...?`: Places widget into container.
- `pack forget .widget`: Removes widget from layout without destroying it.
- `pack info .widget`: Returns current pack configuration dictionary.
- `pack propagate .master ?0/1?`: Controls whether master resizes automatically to fit children.

---

### 4.2 The `grid` Geometry Manager

The `grid` manager arranges widgets in a two-dimensional grid of rows and columns:

| Option | Values | Default | Effect |
| :--- | :--- | :--- | :--- |
| `-row` | Non-negative integer | `0` | Row index in grid. |
| `-column` | Non-negative integer | `0` | Column index in grid. |
| `-rowspan` | Positive integer | `1` | Number of rows the widget spans. |
| `-columnspan`| Positive integer | `1` | Number of columns the widget spans. |
| `-sticky` | Combination of `n`, `s`, `e`, `w` | `""` | Cell edge alignment and stretching behavior. |
| `-padx` | Integer | `0` | External horizontal padding around cell. |
| `-pady` | Integer | `0` | External vertical padding around cell. |
| `-ipadx` | Integer | `0` | Internal horizontal padding. |
| `-ipady` | Integer | `0` | Internal vertical padding. |

#### Row & Column Weights
Master grid containers redistribute spare space using row and column weights:

```tcl
# Allow column 1 and row 0 to expand when window is resized
grid columnconfigure . 1 -weight 1
grid rowconfigure . 0 -weight 1
```

---

### 4.3 The `place` Geometry Manager

The `place` manager positions widgets at absolute pixel offsets or relative fractional positions:

| Option | Values | Description |
| :--- | :--- | :--- |
| `-x` | Integer | Absolute X offset in pixels. |
| `-y` | Integer | Absolute Y offset in pixels. |
| `-relx` | Float ($0.0 \dots 1.0$) | Relative X coordinate proportional to master width. |
| `-rely` | Float ($0.0 \dots 1.0$) | Relative Y coordinate proportional to master height. |
| `-width` | Integer | Absolute width in pixels. |
| `-height` | Integer | Absolute height in pixels. |
| `-relwidth` | Float ($0.0 \dots 1.0$) | Relative width proportional to master width. |
| `-relheight`| Float ($0.0 \dots 1.0$) | Relative height proportional to master height. |
| `-anchor` | `nw`, `n`, `ne`, `w`, `center`, `e`, `sw`, `s`, `se` | Anchor point of placed widget. |

---

## 5. Event Binding System

Widgets dispatch events to script handlers registered via `bind`:

```tcl
bind .widget <EventDescriptor> { script }
```

### 5.1 Physical Mouse & Keyboard Events

| Event Descriptor | Trigger Condition |
| :--- | :--- |
| `<Button-1>`, `<Button-2>`, `<Button-3>` | Primary, middle, or secondary mouse button pressed down. |
| `<ButtonRelease-1>` | Primary mouse button released. |
| `<Double-Button-1>` | Double click with primary mouse button. |
| `<B1-Motion>` | Mouse moved while primary button is held down (drag). |
| `<Motion>` | Mouse moved across widget without buttons pressed. |
| `<Enter>` | Mouse pointer enters widget boundary. |
| `<Leave>` | Mouse pointer leaves widget boundary. |
| `<MouseWheel>` | Mouse wheel rotated (`%D` contains delta). |
| `<Key>` / `<KeyPress>` | Any keyboard key pressed. |
| `<KeyRelease>` | Keyboard key released. |
| `<Return>`, `<Escape>`, `<Tab>`, `<BackSpace>` | Specific special keys pressed. |
| `<Configure>` | Widget position or dimensions changed (`%w`, `%h`). |
| `<FocusIn>`, `<FocusOut>` | Widget gained or lost keyboard focus. |
| `<Destroy>` | Widget destroyed. |

### 5.2 Virtual Events

Virtual events encapsulate high-level user interface actions:

| Virtual Event | Originating Widget | Semantic Action |
| :--- | :--- | :--- |
| `<<NotebookTabChanged>>`| `ttk::notebook` | Active tab was switched. |
| `<<TreeviewSelect>>` | `ttk::treeview` | Row selection set was modified. |
| `<<TreeviewOpen>>` | `ttk::treeview` | Node hierarchy branch expanded. |
| `<<TreeviewClose>>` | `ttk::treeview` | Node hierarchy branch collapsed. |
| `<<ComboboxSelected>>`| `ttk::combobox` | User selected an item from dropdown. |
| `<<ListboxSelect>>` | `listbox` | Selection in listbox was modified. |

---

## 6. Comprehensive Code Examples

### Example 1: Multi-Tab Engineering Workspace with Notebook & Treeview (Python)

```python
import sys
sys.path.insert(0, "path/to/TKGPU/bindings/python")
import tkgpu.tkinter_adapter
tkgpu.tkinter_adapter.install()

import tkinter as tk
from tkinter import ttk

class DroneTelemetryApp:
    def __init__(self, root):
        self.root = root
        self.root.title("Telemetry Engineering Console - TKGPU")
        self.root.geometry("640x480")

        # 1. Create Themed Notebook
        self.notebook = ttk.Notebook(self.root)
        self.notebook.pack(fill="both", expand=True, padx=8, pady=8)

        # Tab 1: Motors & ESCs
        self.tab_motors = ttk.Frame(self.notebook, padding=10)
        self.notebook.add(self.tab_motors, text="Motors & ESC")
        self._build_motors_table(self.tab_motors)

        # Tab 2: Sensors & Flight Controller
        self.tab_sensors = ttk.Frame(self.notebook, padding=10)
        self.notebook.add(self.tab_sensors, text="Sensors & Nav")
        self._build_sensors_form(self.tab_sensors)

        # Listen to tab change events
        self.notebook.bind("<<NotebookTabChanged>>", self._on_tab_changed)

    def _build_motors_table(self, parent):
        # Treeview with columns
        columns = ("id", "rpm", "temp", "status")
        self.tree = ttk.Treeview(parent, columns=columns, show="headings", height=8)
        self.tree.heading("id", text="Motor ID")
        self.tree.heading("rpm", text="RPM")
        self.tree.heading("temp", text="Temp (°C)")
        self.tree.heading("status", text="Health")

        self.tree.column("id", width=80, anchor="center")
        self.tree.column("rpm", width=120, anchor="e")
        self.tree.column("temp", width=100, anchor="e")
        self.tree.column("status", width=120, anchor="center")

        # Insert sample rows
        self.tree.insert("", "end", values=("Motor #1 (FL)", "8,450", "42.1", "OK"))
        self.tree.insert("", "end", values=("Motor #2 (FR)", "8,430", "43.5", "OK"))
        self.tree.insert("", "end", values=("Motor #3 (RL)", "8,470", "41.8", "OK"))
        self.tree.insert("", "end", values=("Motor #4 (RR)", "8,460", "44.0", "OK"))

        # Scrollbar coupling
        sb = ttk.Scrollbar(parent, orient="vertical", command=self.tree.yview)
        self.tree.configure(yscrollcommand=sb.set)

        self.tree.pack(side="left", fill="both", expand=True)
        sb.pack(side="right", fill="y")

    def _build_sensors_form(self, parent):
        form_frame = ttk.Frame(parent)
        form_frame.pack(fill="x", pady=10)

        ttk.Label(form_frame, text="IMU Sampling Rate:").grid(row=0, column=0, sticky="w", pady=4)
        rate_combo = ttk.Combobox(form_frame, values=["200 Hz", "400 Hz", "1000 Hz"], state="readonly")
        rate_combo.current(1)
        rate_combo.grid(row=0, column=1, sticky="ew", padx=10, pady=4)

        ttk.Label(form_frame, text="GPS Fix Status:").grid(row=1, column=0, sticky="w", pady=4)
        ttk.Label(form_frame, text="3D DGPS (18 Satellites)", foreground="#00aa00").grid(row=1, column=1, sticky="w", padx=10, pady=4)

        form_frame.columnconfigure(1, weight=1)

    def _on_tab_changed(self, event):
        tab_id = self.notebook.select()
        tab_text = self.notebook.tab(tab_id, "text")
        print(f"[UI] Active tab changed to: {tab_text}")

if __name__ == "__main__":
    root = tk.Tk()
    app = DroneTelemetryApp(root)
    root.mainloop()
```

### Example 2: Styled Multiline Text Editor with Custom Tags (Tcl)

```tcl
wm title . "TKGPU Styled Document Editor"
wm geometry . 500x350

# Create frame with scrollbar and text widget
frame .f
pack .f -fill both -expand 1 -padx 10 -pady 10

scrollbar .f.sb -command {.f.t yview}
text .f.t -yscrollcommand {.f.sb set} -font {Courier 11} -wrap word -bd 2 -relief sunken

pack .f.sb -side right -fill y
pack .f.t -side left -fill both -expand 1

# Configure custom text styling tags
.f.t tag configure heading -font {Helvetica 14 bold} -foreground #0055aa
.f.t tag configure warning -background #fff3cd -foreground #856404
.f.t tag configure code    -background #f1f1f1 -font {Courier 10 bold}

# Insert formatted content
.f.t insert end "System Diagnostic Report\n" heading
.f.t insert end "Timestamp: 2026-11-29 13:00:00 UTC\n\n"
.f.t insert end "WARNING: Battery cell #3 voltage deviation exceeds 0.05V threshold!\n\n" warning
.f.t insert end "Recommended CLI action: "
.f.t insert end "kerbot-cli balance --pack 1\n" code
```
