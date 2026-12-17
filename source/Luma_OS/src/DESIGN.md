# Luma desktop design

The rising sun and two peaks in the Luma mark share the colors of Daybreak, the desktop's alpine scene. The sun, the lookout and the reflection in the lake leave the upper corners free for the clock and shortcuts. Moonrise and Glacier change the light across the same landscape. The dock stays in the shadow at the foot of the frame.

## Drawing

- `art/landscape.py` describes the mountains, water, trees, sky, tower and meteor. `art/icons.py` draws the mark, dial controls, pointer and application icons. `art/lettering.py` defines every printable ASCII glyph using paths. `art/ink.py` and `art/raster.c` turn these shapes into pixels and coverage masks at build time.
- `gfx.c` handles the frame, clipping, gradients, antialiased shapes, text and pixel transfers. Use `0xRRGGBB` colors. Pass the top of the line box as the text y coordinate. For vertical centering use `y + (height - size) / 2`.
- Use the shared colors from `ui.h`. Light apps pair `PAPER` and white with `INK`, `SUB` and a primary `BLUE` action. Dark apps use `NAVY` and `PANEL` with white type, `MUTED` labels and one or two brighter accents.
- The regular and bold faces cover 11–18, 20, 22, 24, 26, 28, 32, 36, 40, 48, 56, 64, 72, 80 and 96 px. Mono covers 11–18 px with integer cell width `(size * 3 + 2) / 5`. The light clock face covers 56, 64, 72, 80 and 96 px.
- At 1280 × 800 the menu bar is 36 px high. Each window has a shared 42 px title bar, an icon and name on the left, and minimize, zoom and close controls on the right. The window manager owns the rounded corners, active frame, shadow and title. The application receives a clipped drawing surface whose local origin is the top left of the client area.
- Keep controls legible at normal size and adapt to zoom. Typical insets are 20–24 px with 12–16 px gaps. Use the shared 32 px high buttons, 8 px corner radii, 1 px dividers and 14 px bold labels. The main text is generally 15–16 px. Use sentence case and give each control an unambiguous action.

## Application interface

Register the app in `windows.c` in dock order. Each module has draw, event and tick handlers declared in `ui.h`. Draw from state, fill the whole client and respect the clip. The shell repaints only damaged regions and restores the cursor separately.

| Event | Meaning |
| --- | --- |
| `APP_OPEN` | First creation of this app in the current session. Closing a window retains its app state in RAM. |
| `APP_FOCUS` and `APP_BLUR` | Keyboard focus changed. Release any held input on blur. |
| `APP_RESIZE` | Client bounds changed during zoom, restore or reopening. |
| `EV_KEY` and `EV_UP` | Set 1 key with extended codes mapped to the upper half of the byte. Printable input includes its ASCII character. |
| `APP_DOWN` and `APP_UP` | Left, right and middle buttons use 1, 2 and 4. Client drags stay captured until release. |
| `APP_MOVE` and `APP_SCROLL` | The client gets local coordinates, a button mask and wheel direction. Positive wheel values mean up. |

The shell reserves desktop shortcuts such as Alt+Tab and Ctrl+Space. Window events can request a repaint with `redraw()`. The tick callback receives elapsed milliseconds since startup and a foreground flag while the window is visible. Bound animation steps after a stall or focus change. Return to the desktop loop promptly so the other apps keep responding.
