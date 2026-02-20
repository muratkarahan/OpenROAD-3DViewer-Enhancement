# OpenROAD 3D Viewer Enhancement

Enhanced 3D Viewer for OpenROAD with single-die design support and TCL camera control API.

## Features

### 1. Single-Die 3D Rendering
The original 3D Viewer only supported multi-die (chiplet) designs. This enhancement adds full rendering for single-die designs including:
- **Substrate layer** (dark gray base)
- **Metal layers** (metal1 through metal10) with technology-accurate colors
- **Route segments** from actual design nets
- **Vias** connecting metal layers
- **DBU-to-micron** coordinate conversion for proper scaling

### 2. TCL Camera Control API
Control the 3D viewer programmatically from TCL scripts:

```tcl
# Camera preset views
gui::set_3d_view "iso"      ;# Isometric view (35° tilt + 45° rotation)
gui::set_3d_view "top"      ;# Top-down view
gui::set_3d_view "front"    ;# Front view
gui::set_3d_view "side"     ;# Side view
gui::set_3d_view "reset"    ;# Reset to default

# Zoom control (smaller = closer)
gui::set_3d_zoom 30.0       ;# Close-up stack view
gui::set_3d_zoom 80.0       ;# Medium distance
gui::set_3d_zoom 150.0      ;# Far view
```

### 3. Keyboard Shortcuts
| Key | Action |
|-----|--------|
| `R` | Reset to isometric view |
| `T` | Top-down view |
| `F` | Front view |
| `+` | Zoom in |
| `-` | Zoom out |

### 4. Visual Improvements
- Isometric default camera angle
- Darker background for better contrast
- Thicker route lines (2.5px)
- Increased layer transparency (alpha 0.12)
- Up to 2000 route segments per layer

## Usage Example

```bash
openroad -gui examples/3d_viewer/open_gcd_gui.tcl
```

## Modified Files

| File | Changes |
|------|---------|
| `src/gui/src/chiplet3DWidget.h` | New public API + keyboard events |
| `src/gui/src/chiplet3DWidget.cpp` | Single-die rendering + camera control |
| `src/gui/include/gui/gui.h` | 3D camera methods in Gui class |
| `src/gui/src/gui.cpp` | Gui-level 3D control implementations |
| `src/gui/src/gui.i` | SWIG TCL bindings |
| `src/gui/src/mainWindow.cpp` | Show 3D Viewer by default |

## Platform
- Tested with **Nangate45** (45nm) platform
- Design: **GCD** (Greatest Common Divisor)
- OpenROAD version: 26Q1
