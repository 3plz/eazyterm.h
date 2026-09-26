# omaterm.h

**omaterm.h** is a lightweight, dead-simple, single-header ANSI / VT100 terminal emulation backend in C, designed in the spirit of STB libraries (Sean Barrett).

The library is a pure state engine and is completely decoupled from:
- **Rendering / Graphics:** It does not care how characters are drawn (SDL2, OpenGL, Raylib, QML, Linux framebuffer, or ASCII-art).
- **Data Source / I/O:** It does not care where bytes originate (PTY, network socket, serial port, pipe, or file).

---

## Features

- **Zero Dependencies:** Pure C99 / C89 and C++ compatible, standard libc only, overridable allocators (`OMATERM_MALLOC` / `OMATERM_FREE`).
- **Paul Williams DEC ANSI Parser:** Robust, standards-compliant state machine from vt100.net (Ground, Escape, CSI, OSC).
- **Streaming UTF-8 Decoder & Wide Character Support:**
  - Built-in `omaterm_wcwidth()` (zero locale dependencies).
  - Proper 2-cell wide character handling (CJK ideographs, Emojis, fullwidth forms) with `OMATERM_ATTR_WIDE` and `OMATERM_ATTR_WIDE_TAIL`.
  - Boundary autowrap when a 2-cell character reaches the last column.
  - Zero-width combining mark handling.
- **Scrollback History & Viewport Scrolling:**
  - Integrated ring buffer (default 1000 lines, configurable via `omaterm_create_ex` / `omaterm_init_ex` or `#define OMATERM_DEFAULT_SCROLLBACK`).
  - Screen isolation: Alternate screen buffers (`vim`, `htop`, `less`) never push to or pollute scrollback history.
  - Viewport navigation: `omaterm_scroll_viewport(term, delta)` and `omaterm_set_viewport_offset(term, offset)`.
  - Seamless rendering: `omaterm_cell(term, x, y)` automatically renders viewport lines without custom slicing in render loops. Direct inspection via `omaterm_screen_cell()` and `omaterm_scrollback_cell()`.
  - Cursor tracking: cursor shifts down or becomes invisible when scrolled off-screen; live cursor accessible via `omaterm_screen_cursor()`.
  - Resizing preservation: history lines are linearized, re-dimensioned, and preserved on `omaterm_resize()`.
  - Reset & Clear: `CSI 3 J` (`\e[3J`) and `omaterm_scrollback_clear()` purge history.
- **Dual Memory Model (STB-style):**
  - Dynamic: `omaterm_create(cols, rows)` / `omaterm_create_ex(cols, rows, max_scrollback)` / `omaterm_destroy(term)` (contiguous memory allocation, zero fragmentation).
  - Static / Arena: `omaterm_buffer_size(cols, rows)` / `omaterm_buffer_size_ex(cols, rows, max_scrollback)` and `omaterm_init(term, cols, rows, mem, size)` / `omaterm_init_ex(term, cols, rows, max_scrollback, mem, size)` (zero runtime allocations).
- **Dynamic Resizing:** `omaterm_resize(term, new_cols, new_rows)` smoothly resizes screen grids, preserves scrollback history, clamps cursors, and preserves active text.
- **Dual Screen Buffers:** Primary and Alternate Screen Buffer (`\e[?1049h` / `\e[?1049l`) with proper cursor save/restore for full `vim`, `htop`, `less`, and `nano` compatibility.
- **Comprehensive Color Model:**
  - Default terminal colors (renderer chooses host theme foreground/background).
  - 16 standard and bright ANSI colors.
  - 256-color palette (`\e[38;5;Nm` / `\e[48;5;Nm`).
  - 24-bit TrueColor RGB (`\e[38;2;R;G;Bm` / `\e[48;2;R;G;Bm`).
- **SGR Text Styling:** Bold, Dim, Italic, Underline, Blink, Reverse / Inverse, Hidden, Strikethrough.
- **Cursor Shapes (DECSCUSR):** Queryable active cursor shape (`\e[...q`) supporting blinking/steady block, underline, and bar (I-beam) for Vim/Neovim modes.
- **Mouse Tracking Protocols:** Supports X10, normal (1000), drag (1002), any-event (1003), and SGR extended coordinates (1006) with helper `omaterm_format_mouse()`.
- **Bracketed Paste Mode:** Full support for mode `?2004h` / `?2004l`.
- **DEC Modes & Controls:**
  - Cursor navigation: `CUP`, `CUU`, `CUD`, `CUF`, `CUB`, `CNL`, `CPL`, `CHA`, `VPA`.
  - Screen & Line Erasing: `ED` (display + `\e[3J` scrollback clear), `EL` (line), `ECH` (characters).
  - Scrolling: Scroll up / down (`SU` / `SD`), top/bottom scroll margins (`DECSTBM`).
  - Cursor Save / Restore (`DECSC` / `DECRC`, `\e7` / `\e8`, `CSI s` / `CSI u`, `CSI ? 1048 h/l`).
  - Autowrap delay mode (`DECAWM`) and cursor visibility toggle (`\e[?25h` / `\e[?25l`).
- **Response Channel:** Callback for terminal replies back to PTY/host: DSR (`\e[6n` -> CPR `\e[row;colR`) and DA (`\e[0c` -> `\e[?6c`).
- **Damage Tracking:** Per-row dirty flags (`omaterm_row_is_dirty(term, row)`) for optimal incremental rendering performance.

---

## Quickstart

In **exactly one** C or C++ source file, define `OMATERM_IMPLEMENTATION` before including `omaterm.h`:

```c
#define OMATERM_IMPLEMENTATION
#include "omaterm.h"
```

In all other source files, simply include the header normally:

```c
#include "omaterm.h"
```

### Usage Example

```c
#include <stdio.h>
#include <string.h>

#define OMATERM_IMPLEMENTATION
#include "omaterm.h"

int main(void) {
    /* 1. Create a 80x25 terminal instance */
    omaterm_t *term = omaterm_create(80, 25);

    /* 2. Feed raw input bytes (ANSI escape sequence stream) */
    const char *stream = "\033[1;32mHello, omaterm!\033[0m\n\033[38;2;255;100;50mTrueColor text\033[0m";
    omaterm_write(term, stream, strlen(stream));

    /* 3. Render loop with damage tracking */
    for (int y = 0; y < omaterm_rows(term); ++y) {
        if (!omaterm_row_is_dirty(term, y)) continue;

        for (int x = 0; x < omaterm_cols(term); ++x) {
            const omaterm_cell_t *cell = omaterm_cell(term, x, y);
            if (cell->codepoint == ' ') continue;

            /* Render cell->codepoint with colors cell->fg / cell->bg and style cell->attrs */
        }
    }
    omaterm_clear_dirty(term);

    /* 4. Cleanup */
    omaterm_destroy(term);
    return 0;
}
```

---

## Integration

Since `omaterm.h` is a self-contained single-header library, no build systems or separate compilation steps are needed. Simply copy `omaterm.h` into your project tree:

```bash
gcc -Wall -Wextra -pedantic -std=c99 main.c -o my_terminal
```

## License

GNU General Public License v2.0 (GPL-2.0). The full license text is included directly in the header comment of `omaterm.h` and in the accompanying `LICENSE` file.
