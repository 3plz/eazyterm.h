/*
 * eazyterm.h - Dead-simple single-header ANSI / VT100 terminal emulation backend in C.
 *
 * Designed in the spirit of STB libraries (Sean Barrett).
 *
 * FEATURES:
 *   - Zero dependencies (pure C99, standard libc only, overridable allocators).
 *   - Pure decoupled state engine: does not care about graphics (SDL, OpenGL, framebuffer)
 *     or I/O sources (PTY, socket, pipe, file).
 *   - Paul Williams DEC ANSI parser state machine (vt100.net).
 *   - Built-in lightweight streaming UTF-8 decoder.
 *   - Dual allocation model: static user-provided buffer or dynamic malloc/free.
 *   - 2D Grid with Primary & Alternate screen buffers (full vim / htop / less support).
 *   - Colors: Default, 16 standard/bright ANSI, 256-color palette, and 24-bit TrueColor.
 *   - Full SGR styling: bold, dim, italic, underline, blink, reverse, hidden, strike.
 *   - Scroll margins (DECSTBM), cursor save/restore, autowrap, cursor show/hide.
 *   - Terminal responses via callback: DSR (Cursor Position Report), DA (Device Attributes).
 *   - Per-row dirty tracking for optimal rendering performance.
 *
 * USAGE:
 *   In EXACTLY ONE C or C++ source file, define EAZYTERM_IMPLEMENTATION before including:
 *       #define EAZYTERM_IMPLEMENTATION
 *       #include "eazyterm.h"
 *
 *   In other files, simply include "eazyterm.h" as usual:
 *       #include "eazyterm.h"
 *
 * LICENSE:
 * MIT License
 *
 * Copyright (c) 2026 3plz
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#ifndef EAZYTERM_H
#define EAZYTERM_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* --------------------------------------------------------------------------
 * Color & Style Definitions
 * -------------------------------------------------------------------------- */

/* Cell text attributes (bitmask) */
typedef enum {
    EAZYTERM_ATTR_BOLD       = 1 << 0,
    EAZYTERM_ATTR_DIM        = 1 << 1,
    EAZYTERM_ATTR_ITALIC     = 1 << 2,
    EAZYTERM_ATTR_UNDERLINE  = 1 << 3,
    EAZYTERM_ATTR_BLINK      = 1 << 4,
    EAZYTERM_ATTR_REVERSE    = 1 << 5,
    EAZYTERM_ATTR_HIDDEN     = 1 << 6,
    EAZYTERM_ATTR_STRIKE     = 1 << 7,
    EAZYTERM_ATTR_WIDE       = 1 << 8, /* Leading cell of 2-cell wide character */
    EAZYTERM_ATTR_WIDE_TAIL  = 1 << 9  /* Trailing cell of 2-cell wide character */
} eazyterm_attr_t;

/* Cursor shapes (DECSCUSR \e[...q) */
typedef enum {
    EAZYTERM_CURSOR_BLOCK_BLINK      = 1,
    EAZYTERM_CURSOR_BLOCK_STEADY     = 2,
    EAZYTERM_CURSOR_UNDERLINE_BLINK  = 3,
    EAZYTERM_CURSOR_UNDERLINE_STEADY = 4,
    EAZYTERM_CURSOR_BAR_BLINK        = 5,
    EAZYTERM_CURSOR_BAR_STEADY       = 6
} eazyterm_cursor_shape_t;

/* Mouse tracking modes */
typedef enum {
    EAZYTERM_MOUSE_NONE   = 0,
    EAZYTERM_MOUSE_NORMAL = 1, /* Mode 1000: button press and release */
    EAZYTERM_MOUSE_DRAG   = 2, /* Mode 1002: button-event motion tracking */
    EAZYTERM_MOUSE_ANY    = 3, /* Mode 1003: all motion tracking */
    EAZYTERM_MOUSE_X10    = 4  /* Mode 9: X10 button press only */
} eazyterm_mouse_mode_t;

/*
 * Color packing format (uint32_t):
 *   0x00000000 - Default color (renderer decides how to draw default text/background)
 *   0x010000XX - 256 / ANSI palette index (XX = 0..255)
 *   0x02RRGGBB - 24-bit RGB TrueColor
 */
typedef uint32_t eazyterm_color_t;

#define EAZYTERM_COLOR_DEFAULT            ((eazyterm_color_t)0x00000000)
#define EAZYTERM_COLOR_PALETTE(idx)       ((eazyterm_color_t)(0x01000000 | ((uint32_t)(idx) & 0xFF)))
#define EAZYTERM_COLOR_RGB(r, g, b)       ((eazyterm_color_t)(0x02000000 | (((uint32_t)(r) & 0xFF) << 16) | (((uint32_t)(g) & 0xFF) << 8) | ((uint32_t)(b) & 0xFF)))

#define EAZYTERM_COLOR_IS_DEFAULT(c)      (((c) & 0xFF000000) == 0x00000000)
#define EAZYTERM_COLOR_IS_PALETTE(c)      (((c) & 0xFF000000) == 0x01000000)
#define EAZYTERM_COLOR_IS_RGB(c)          (((c) & 0xFF000000) == 0x02000000)

#define EAZYTERM_COLOR_GET_PALETTE(c)     ((uint8_t)((c) & 0xFF))
#define EAZYTERM_COLOR_GET_R(c)           ((uint8_t)(((c) >> 16) & 0xFF))
#define EAZYTERM_COLOR_GET_G(c)           ((uint8_t)(((c) >> 8) & 0xFF))
#define EAZYTERM_COLOR_GET_B(c)           ((uint8_t)((c) & 0xFF))

/* A single terminal cell */
typedef struct {
    uint32_t codepoint;       /* Unicode codepoint (UTF-32) */
    eazyterm_color_t fg;       /* Foreground color */
    eazyterm_color_t bg;       /* Background color */
    uint16_t attrs;           /* Bitmask of eazyterm_attr_t */
} eazyterm_cell_t;

/* Callback signature for terminal replies sent back to host/PTY (e.g. CPR or DA) */
typedef void (*eazyterm_write_fn)(const char *data, size_t len, void *user_data);

/* Terminal emulator state struct */
typedef struct eazyterm {
    int cols;
    int rows;

    /* Screen buffers */
    eazyterm_cell_t *primary_cells;
    eazyterm_cell_t *alt_cells;
    eazyterm_cell_t *active_cells;
    bool is_alt;

    /* Scrollback buffer (Primary screen only) */
    eazyterm_cell_t *scrollback_cells;
    int max_scrollback;
    int scrollback_count;
    int scrollback_head;
    int viewport_offset;

    /* Cursor */
    int cursor_x;
    int cursor_y;
    bool cursor_visible;
    bool autowrap;
    bool wrap_pending;
    bool origin_mode;
    bool insert_mode;

    /* Margins (0-indexed, inclusive) */
    int top_margin;
    int bottom_margin;

    /* Current pen / SGR state */
    eazyterm_color_t cur_fg;
    eazyterm_color_t cur_bg;
    uint16_t cur_attrs;

    /* Saved cursor (primary) */
    int saved_x;
    int saved_y;
    eazyterm_color_t saved_fg;
    eazyterm_color_t saved_bg;
    uint16_t saved_attrs;

    /* Saved cursor (alternate) */
    int alt_saved_x;
    int alt_saved_y;
    eazyterm_color_t alt_saved_fg;
    eazyterm_color_t alt_saved_bg;
    uint16_t alt_saved_attrs;

    /* Dirty tracking (one byte per row) */
    uint8_t *dirty;
    bool viewport_dirty;

    /* Tab stops (one byte per column) */
    uint8_t *tab_stops;

    /* Host response callback */
    eazyterm_write_fn write_cb;
    void *write_user_data;

    /* Window title (OSC 0/2) */
    char title[256];
    size_t title_len;

    /* UTF-8 decoder state */
    uint32_t utf8_codepoint;
    uint32_t utf8_min;
    int utf8_state;

    /* DEC ANSI FSM state */
    int fsm_state;
    int params[16];
    int num_params;
    uint16_t subparam_mask;
    bool param_overflow;
    bool has_param;
    char prefix;
    char intermediate;
    char osc_buf[256];
    size_t osc_len;

    /* Cursor shape & modes */
    eazyterm_cursor_shape_t cursor_shape;
    bool bracketed_paste;
    eazyterm_mouse_mode_t mouse_mode;
    uint8_t mouse_mode_mask;
    bool mouse_sgr;

    /* Allocation info */
    void *buffer;
    size_t buffer_size;
    bool allocated_internally;
} eazyterm_t;

/* --------------------------------------------------------------------------
 * Public API
 * -------------------------------------------------------------------------- */

/* Default scrollback capacity in lines */
#ifndef EAZYTERM_DEFAULT_SCROLLBACK
#define EAZYTERM_DEFAULT_SCROLLBACK 1000
#endif

/*
 * Returns the exact memory size in bytes required for eazyterm buffers
 * for the specified dimensions (cols x rows) with default scrollback.
 */
size_t eazyterm_buffer_size(int cols, int rows);

/*
 * Returns the exact memory size in bytes required for eazyterm buffers
 * for the specified dimensions (cols x rows) and explicit max_scrollback lines.
 */
size_t eazyterm_buffer_size_ex(int cols, int rows, int max_scrollback);

/*
 * Initializes an eazyterm instance using a caller-provided memory block
 * with default scrollback capacity (EAZYTERM_DEFAULT_SCROLLBACK).
 * 'memory' must point to at least eazyterm_buffer_size(cols, rows) bytes.
 * Returns true on success, false on invalid parameters or insufficient buffer.
 */
bool eazyterm_init(eazyterm_t *term, int cols, int rows, void *memory, size_t mem_size);

/*
 * Initializes an eazyterm instance using a caller-provided memory block
 * with explicit max_scrollback capacity in lines.
 * 'memory' must point to at least eazyterm_buffer_size_ex(cols, rows, max_scrollback) bytes.
 * Returns true on success, false on invalid parameters or insufficient buffer.
 */
bool eazyterm_init_ex(eazyterm_t *term, int cols, int rows, int max_scrollback, void *memory, size_t mem_size);

/*
 * Creates an eazyterm instance dynamically using EAZYTERM_MALLOC
 * with default scrollback capacity (EAZYTERM_DEFAULT_SCROLLBACK).
 * Returns NULL on allocation failure.
 */
eazyterm_t *eazyterm_create(int cols, int rows);

/*
 * Creates an eazyterm instance dynamically using EAZYTERM_MALLOC
 * with explicit max_scrollback capacity in lines.
 * Returns NULL on allocation failure.
 */
eazyterm_t *eazyterm_create_ex(int cols, int rows, int max_scrollback);

/*
 * Frees an eazyterm instance created with eazyterm_create() or eazyterm_create_ex().
 */
void eazyterm_destroy(eazyterm_t *term);

/*
 * Resizes the terminal grid to new dimensions (cols x rows).
 * Supported for instances created with eazyterm_create() or eazyterm_create_ex().
 * Returns true on success.
 */
bool eazyterm_resize(eazyterm_t *term, int new_cols, int new_rows);

/*
 * Resets the terminal state (cursor, colors, screen contents, margins, scrollback).
 */
void eazyterm_reset(eazyterm_t *term);

/*
 * Sets a callback to receive terminal replies (e.g. Cursor Position Report \e[6n).
 */
void eazyterm_set_write_fn(eazyterm_t *term, eazyterm_write_fn fn, void *user_data);

/*
 * Feeds a chunk of raw input bytes (from PTY, network, or pipe) into the terminal.
 */
void eazyterm_write(eazyterm_t *term, const void *data, size_t len);

/*
 * Terminal dimensions
 */
int eazyterm_cols(const eazyterm_t *term);
int eazyterm_rows(const eazyterm_t *term);

/*
 * Returns a pointer to the cell at (col, row) in the current viewport
 * (taking viewport_offset scrollback into account).
 * Returns NULL if coordinates are out of bounds.
 */
const eazyterm_cell_t *eazyterm_cell(const eazyterm_t *term, int col, int row);

/*
 * Returns a pointer to the cell at (col, row) on the active live screen,
 * ignoring viewport scrollback offset.
 * Returns NULL if coordinates are out of bounds.
 */
const eazyterm_cell_t *eazyterm_screen_cell(const eazyterm_t *term, int col, int row);

/*
 * Returns a pointer to a cell in the scrollback history buffer.
 * scrollback_row ranges from 0 (oldest line) to eazyterm_scrollback_count(term) - 1 (newest line).
 * Returns NULL if coordinates or row are out of bounds.
 */
const eazyterm_cell_t *eazyterm_scrollback_cell(const eazyterm_t *term, int col, int scrollback_row);

/*
 * Queries cursor coordinates (0-indexed) and visibility in the current viewport.
 * If the live cursor is scrolled below the bottom of the viewport, out_visible will be false.
 */
void eazyterm_cursor(const eazyterm_t *term, int *out_col, int *out_row, bool *out_visible);

/*
 * Queries cursor coordinates (0-indexed) and visibility on the live screen directly.
 */
void eazyterm_screen_cursor(const eazyterm_t *term, int *out_col, int *out_row, bool *out_visible);

/*
 * Scrollback queries & navigation:
 */

/* Returns the number of lines currently stored in scrollback history */
int eazyterm_scrollback_count(const eazyterm_t *term);

/* Returns the maximum capacity of scrollback history lines */
int eazyterm_scrollback_max(const eazyterm_t *term);

/* Clears all scrollback history and resets viewport offset to 0 */
void eazyterm_scrollback_clear(eazyterm_t *term);

/* Current viewport offset: 0 = live screen, >0 = scrolled up into history */
int eazyterm_viewport_offset(const eazyterm_t *term);

/* Sets the viewport scroll offset (clamped to [0, eazyterm_scrollback_count(term)]) */
void eazyterm_set_viewport_offset(eazyterm_t *term, int offset);

/*
 * Adjusts the viewport offset by delta lines.
 * Positive delta scrolls up into history; negative delta scrolls down towards the live screen.
 */
void eazyterm_scroll_viewport(eazyterm_t *term, int delta);

/*
 * Damage tracking:
 * Query if a row has been modified since the last eazyterm_clear_dirty() call.
 */
bool eazyterm_row_is_dirty(const eazyterm_t *term, int row);
void eazyterm_clear_dirty(eazyterm_t *term);

/*
 * Returns the current window title (set via OSC 0 or 2), or an empty string.
 */
const char *eazyterm_title(const eazyterm_t *term);

/*
 * Returns the display column width of a Unicode codepoint (0, 1, or 2).
 */
int eazyterm_wcwidth(uint32_t codepoint);

/*
 * Returns the active cursor shape (DECSCUSR \e[...q).
 */
eazyterm_cursor_shape_t eazyterm_cursor_shape(const eazyterm_t *term);

/*
 * Returns true if bracketed paste mode is active (?2004h).
 */
bool eazyterm_bracketed_paste(const eazyterm_t *term);

/*
 * Mouse tracking queries (?9h, ?1000h, ?1002h, ?1003h, ?1006h).
 */
eazyterm_mouse_mode_t eazyterm_mouse_mode(const eazyterm_t *term);
bool eazyterm_mouse_sgr(const eazyterm_t *term);

/*
 * Formats a mouse event into out_buf (returns number of bytes written).
 */
int eazyterm_format_mouse(const eazyterm_t *term, int button, int col, int row, bool pressed, char *out_buf, size_t out_sz);

#ifdef __cplusplus
}
#endif

#endif /* EAZYTERM_H */

/* ==========================================================================
 * IMPLEMENTATION
 * ========================================================================== */
#ifdef EAZYTERM_IMPLEMENTATION

#if !defined(EAZYTERM_MALLOC) || !defined(EAZYTERM_FREE)
#include <stdlib.h>
#ifndef EAZYTERM_MALLOC
#define EAZYTERM_MALLOC(sz) malloc(sz)
#endif
#ifndef EAZYTERM_FREE
#define EAZYTERM_FREE(ptr)  free(ptr)
#endif
#endif

#include <string.h>

#ifndef EAZYTERM_MEMCPY
#define EAZYTERM_MEMCPY(dst, src, sz) memcpy(dst, src, sz)
#endif
#ifndef EAZYTERM_MEMSET
#define EAZYTERM_MEMSET(dst, val, sz) memset(dst, val, sz)
#endif
#ifndef EAZYTERM_MEMMOVE
#define EAZYTERM_MEMMOVE(dst, src, sz) memmove(dst, src, sz)
#endif

#include <limits.h>
#include <stdio.h>

/* Parser FSM States (Paul Williams DEC ANSI state machine) */
enum {
    EAZYTERM_STATE_GROUND = 0,
    EAZYTERM_STATE_ESCAPE,
    EAZYTERM_STATE_ESCAPE_INTERMEDIATE,
    EAZYTERM_STATE_CSI_ENTRY,
    EAZYTERM_STATE_CSI_PARAM,
    EAZYTERM_STATE_CSI_INTERMEDIATE,
    EAZYTERM_STATE_CSI_IGNORE,
    EAZYTERM_STATE_OSC_STRING,
    EAZYTERM_STATE_OSC_ESCAPE
};

/* --------------------------------------------------------------------------
 * Internal Helper Functions
 * -------------------------------------------------------------------------- */

#define EAZYTERM_ALIGN_PAD 64

struct eazyterm_cell_align_helper {
    char c;
    eazyterm_cell_t cell;
};

static bool eazyterm_mul_size(size_t a, size_t b, size_t *out) {
    const size_t size_max = ~(size_t)0;
    if (a != 0 && b > size_max / a) return false;
    *out = a * b;
    return true;
}

static bool eazyterm_add_size(size_t a, size_t b, size_t *out) {
    const size_t size_max = ~(size_t)0;
    if (a > size_max - b) return false;
    *out = a + b;
    return true;
}

static bool eazyterm_calc_layout(int cols, int rows, int max_scrollback,
                                 size_t *out_cells_sz, size_t *out_scroll_sz,
                                 size_t *out_dirty_sz, size_t *out_tabs_sz,
                                 size_t *out_total) {
    if (cols <= 0 || rows <= 0) return false;
    if (max_scrollback < 0) max_scrollback = 0;

    size_t grid_cells = 0;
    size_t cells_sz = 0;
    size_t both_cells_sz = 0;
    size_t scroll_cells = 0;
    size_t scroll_sz = 0;
    size_t dirty_sz = (size_t)rows * sizeof(uint8_t);
    size_t tabs_sz = (size_t)cols * sizeof(uint8_t);
    size_t total = 0;

    if (!eazyterm_mul_size((size_t)cols, (size_t)rows, &grid_cells)) return false;
    if (!eazyterm_mul_size(grid_cells, sizeof(eazyterm_cell_t), &cells_sz)) return false;
    if (!eazyterm_mul_size(cells_sz, 2, &both_cells_sz)) return false;
    if (!eazyterm_mul_size((size_t)cols, (size_t)max_scrollback, &scroll_cells)) return false;
    if (!eazyterm_mul_size(scroll_cells, sizeof(eazyterm_cell_t), &scroll_sz)) return false;
    if (!eazyterm_add_size(both_cells_sz, scroll_sz, &total)) return false;
    if (!eazyterm_add_size(total, dirty_sz, &total)) return false;
    if (!eazyterm_add_size(total, tabs_sz, &total)) return false;
    if (!eazyterm_add_size(total, EAZYTERM_ALIGN_PAD, &total)) return false;

    if (out_cells_sz)  *out_cells_sz = cells_sz;
    if (out_scroll_sz) *out_scroll_sz = scroll_sz;
    if (out_dirty_sz)  *out_dirty_sz = dirty_sz;
    if (out_tabs_sz)   *out_tabs_sz = tabs_sz;
    if (out_total)     *out_total = total;
    return true;
}

static uint8_t *eazyterm_align_ptr(void *memory) {
    size_t align = offsetof(struct eazyterm_cell_align_helper, cell);
    uintptr_t addr = (uintptr_t)memory;
    size_t pad = (align > 1) ? ((align - (size_t)(addr % align)) % align) : 0;
    return (uint8_t *)memory + pad;
}

static int eazyterm_sat_add(int a, int b) {
    if (b > 0 && a > INT_MAX - b) return INT_MAX;
    if (b < 0 && a < INT_MIN - b) return INT_MIN;
    return a + b;
}

static int eazyterm_sat_sub(int a, int b) {
    if (b > 0 && a < INT_MIN + b) return INT_MIN;
    if (b < 0 && a > INT_MAX + b) return INT_MAX;
    return a - b;
}

static int eazyterm_scrollback_slot(const eazyterm_t *term, int logical) {
    size_t cap = (size_t)term->max_scrollback;
    size_t base = ((size_t)term->scrollback_head + cap - (size_t)term->scrollback_count) % cap;
    return (int)((base + (size_t)logical) % cap);
}

static eazyterm_cell_t eazyterm_make_default_blank_cell(void) {
    eazyterm_cell_t cell;
    cell.codepoint = ' ';
    cell.fg = EAZYTERM_COLOR_DEFAULT;
    cell.bg = EAZYTERM_COLOR_DEFAULT;
    cell.attrs = 0;
    return cell;
}

static eazyterm_cell_t eazyterm_make_blank_cell(const eazyterm_t *term) {
    eazyterm_cell_t cell;
    cell.codepoint = ' ';
    cell.fg = term->cur_fg;
    cell.bg = term->cur_bg;
    cell.attrs = 0;
    return cell;
}

static void eazyterm_repair_wide_cell(eazyterm_cell_t *line, int cols, int col, eazyterm_cell_t blank) {
    if (col < 0 || col >= cols) return;
    if (line[col].attrs & EAZYTERM_ATTR_WIDE) {
        if (col + 1 < cols && (line[col + 1].attrs & EAZYTERM_ATTR_WIDE_TAIL)) {
            line[col + 1] = blank;
        }
        line[col] = blank;
    } else if (line[col].attrs & EAZYTERM_ATTR_WIDE_TAIL) {
        if (col > 0 && (line[col - 1].attrs & EAZYTERM_ATTR_WIDE)) {
            line[col - 1] = blank;
        }
        line[col] = blank;
    }
}

static void eazyterm_clear_line_range(eazyterm_t *term, int row, int start_col, int end_col) {
    if (row < 0 || row >= term->rows) return;
    if (start_col < 0) start_col = 0;
    if (end_col >= term->cols) end_col = term->cols - 1;
    if (start_col > end_col) return;

    eazyterm_cell_t blank = eazyterm_make_blank_cell(term);
    eazyterm_cell_t *line = &term->active_cells[(size_t)row * (size_t)term->cols];
    if (start_col > 0 && (line[start_col].attrs & EAZYTERM_ATTR_WIDE_TAIL)) {
        eazyterm_repair_wide_cell(line, term->cols, start_col, blank);
    }
    if (end_col + 1 < term->cols && (line[end_col].attrs & EAZYTERM_ATTR_WIDE)) {
        eazyterm_repair_wide_cell(line, term->cols, end_col, blank);
    }
    for (int x = start_col; x <= end_col; ++x) {
        line[x] = blank;
    }
    term->dirty[row] = 1;
}

static void eazyterm_push_scrollback(eazyterm_t *term, const eazyterm_cell_t *line) {
    if (!term || term->max_scrollback <= 0 || !term->scrollback_cells || !line) {
        return;
    }

    size_t line_sz = (size_t)term->cols * sizeof(eazyterm_cell_t);
    eazyterm_cell_t *dst = &term->scrollback_cells[(size_t)term->scrollback_head * (size_t)term->cols];
    EAZYTERM_MEMCPY(dst, line, line_sz);

    term->scrollback_head = (term->scrollback_head + 1) % term->max_scrollback;
    if (term->scrollback_count < term->max_scrollback) {
        term->scrollback_count++;
    }

    /* If user is scrolled back into history, keep the view pinned to the same content */
    if (term->viewport_offset > 0) {
        if (term->viewport_offset < term->max_scrollback) {
            term->viewport_offset++;
        } else {
            /* Ring buffer is full at the oldest line; displayed scrollback shifts up by 1 */
            term->viewport_dirty = true;
        }
    }
}

static void eazyterm_scroll_up(eazyterm_t *term, int count, bool to_scrollback) {
    if (count <= 0) return;
    int top = term->top_margin;
    int bot = term->bottom_margin;
    if (top > bot) return;

    int total_lines = bot - top + 1;
    if (count > total_lines) count = total_lines;

    /* Push lines scrolling off the top into scrollback */
    if (to_scrollback && !term->is_alt && top == 0 && bot == term->rows - 1 &&
        term->max_scrollback > 0 && term->scrollback_cells) {
        for (int i = 0; i < count; ++i) {
            eazyterm_push_scrollback(term, &term->active_cells[(size_t)i * (size_t)term->cols]);
        }
    }

    int lines_to_move = total_lines - count;

    eazyterm_cell_t *grid = term->active_cells;
    if (lines_to_move > 0) {
        EAZYTERM_MEMMOVE(&grid[(size_t)top * (size_t)term->cols],
                        &grid[(size_t)(top + count) * (size_t)term->cols],
                        (size_t)lines_to_move * (size_t)term->cols * sizeof(eazyterm_cell_t));
    }

    for (int y = bot - count + 1; y <= bot; ++y) {
        eazyterm_clear_line_range(term, y, 0, term->cols - 1);
    }
    for (int y = top; y <= bot; ++y) {
        term->dirty[y] = 1;
    }
}

static void eazyterm_scroll_down(eazyterm_t *term, int count) {
    if (count <= 0) return;
    int top = term->top_margin;
    int bot = term->bottom_margin;
    if (top > bot) return;

    int total_lines = bot - top + 1;
    if (count > total_lines) count = total_lines;
    int lines_to_move = total_lines - count;

    eazyterm_cell_t *grid = term->active_cells;
    if (lines_to_move > 0) {
        EAZYTERM_MEMMOVE(&grid[(size_t)(top + count) * (size_t)term->cols],
                        &grid[(size_t)top * (size_t)term->cols],
                        (size_t)lines_to_move * (size_t)term->cols * sizeof(eazyterm_cell_t));
    }

    for (int y = top; y < top + count; ++y) {
        eazyterm_clear_line_range(term, y, 0, term->cols - 1);
    }
    for (int y = top; y <= bot; ++y) {
        term->dirty[y] = 1;
    }
}

static void eazyterm_clamp_cursor(eazyterm_t *term) {
    if (term->cursor_x < 0) term->cursor_x = 0;
    if (term->cursor_x >= term->cols) term->cursor_x = term->cols - 1;

    if (term->origin_mode) {
        if (term->cursor_y < term->top_margin) term->cursor_y = term->top_margin;
        if (term->cursor_y > term->bottom_margin) term->cursor_y = term->bottom_margin;
    } else {
        if (term->cursor_y < 0) term->cursor_y = 0;
        if (term->cursor_y >= term->rows) term->cursor_y = term->rows - 1;
    }
}

static void eazyterm_save_cursor(eazyterm_t *term) {
    if (term->is_alt) {
        term->alt_saved_x = term->cursor_x;
        term->alt_saved_y = term->cursor_y;
        term->alt_saved_fg = term->cur_fg;
        term->alt_saved_bg = term->cur_bg;
        term->alt_saved_attrs = term->cur_attrs;
    } else {
        term->saved_x = term->cursor_x;
        term->saved_y = term->cursor_y;
        term->saved_fg = term->cur_fg;
        term->saved_bg = term->cur_bg;
        term->saved_attrs = term->cur_attrs;
    }
}

static void eazyterm_restore_cursor(eazyterm_t *term) {
    if (term->is_alt) {
        term->cursor_x = term->alt_saved_x;
        term->cursor_y = term->alt_saved_y;
        term->cur_fg = term->alt_saved_fg;
        term->cur_bg = term->alt_saved_bg;
        term->cur_attrs = term->alt_saved_attrs;
    } else {
        term->cursor_x = term->saved_x;
        term->cursor_y = term->saved_y;
        term->cur_fg = term->saved_fg;
        term->cur_bg = term->saved_bg;
        term->cur_attrs = term->saved_attrs;
    }
    term->wrap_pending = false;
    eazyterm_clamp_cursor(term);
}

static void eazyterm_switch_screen(eazyterm_t *term, bool alt, bool save_cursor, bool clear_on_enter) {
    if (term->is_alt == alt) return;

    if (alt) {
        if (save_cursor) {
            eazyterm_save_cursor(term);
        }

        term->is_alt = true;
        term->active_cells = term->alt_cells;
        term->viewport_offset = 0;
        term->viewport_dirty = false;

        if (clear_on_enter) {
            eazyterm_cell_t blank = eazyterm_make_default_blank_cell();
            size_t total = (size_t)term->cols * (size_t)term->rows;
            for (size_t i = 0; i < total; ++i) {
                term->alt_cells[i] = blank;
            }
        }
        if (save_cursor) {
            term->cursor_x = 0;
            term->cursor_y = term->origin_mode ? term->top_margin : 0;
        }
        term->wrap_pending = false;
        eazyterm_clamp_cursor(term);
    } else {
        term->is_alt = false;
        term->active_cells = term->primary_cells;
        term->viewport_offset = 0;
        term->viewport_dirty = false;

        if (save_cursor) {
            eazyterm_restore_cursor(term);
        } else {
            term->wrap_pending = false;
            eazyterm_clamp_cursor(term);
        }
    }

    for (int y = 0; y < term->rows; ++y) {
        term->dirty[y] = 1;
    }
}

/* --------------------------------------------------------------------------
 * Unicode Character Width (Markus Kuhn / Unicode ranges)
 * -------------------------------------------------------------------------- */

struct eazyterm_interval {
    uint32_t first;
    uint32_t last;
};

static int eazyterm_in_interval(uint32_t ucs, const struct eazyterm_interval *table, size_t max_idx) {
    size_t min_idx = 0;
    if (ucs < table[0].first || ucs > table[max_idx].last) return 0;
    while (max_idx >= min_idx) {
        size_t mid = (min_idx + max_idx) / 2;
        if (ucs > table[mid].last) {
            min_idx = mid + 1;
        } else if (ucs < table[mid].first) {
            if (mid == 0) return 0;
            max_idx = mid - 1;
        } else {
            return 1;
        }
    }
    return 0;
}

int eazyterm_wcwidth(uint32_t ucs) {
    /* Sorted list of non-overlapping intervals of zero-width / combining characters */
    static const struct eazyterm_interval combining[] = {
        { 0x0300, 0x036F }, { 0x0483, 0x0489 }, { 0x0591, 0x05BD }, { 0x05BF, 0x05BF },
        { 0x05C1, 0x05C2 }, { 0x05C4, 0x05C5 }, { 0x05C7, 0x05C7 }, { 0x0610, 0x061A },
        { 0x064B, 0x065F }, { 0x0670, 0x0670 }, { 0x06D6, 0x06DC }, { 0x06DF, 0x06E4 },
        { 0x06E7, 0x06E8 }, { 0x06EA, 0x06ED }, { 0x0711, 0x0711 }, { 0x0730, 0x074A },
        { 0x07A6, 0x07B0 }, { 0x07EB, 0x07F3 }, { 0x0901, 0x0902 }, { 0x093C, 0x093C },
        { 0x0941, 0x0948 }, { 0x094D, 0x094D }, { 0x0951, 0x0954 }, { 0x0962, 0x0963 },
        { 0x0981, 0x0981 }, { 0x09BC, 0x09BC }, { 0x09C1, 0x09C4 }, { 0x09CD, 0x09CD },
        { 0x09E2, 0x09E3 }, { 0x0A01, 0x0A02 }, { 0x0A3C, 0x0A3C }, { 0x0A41, 0x0A42 },
        { 0x0A47, 0x0A48 }, { 0x0A4B, 0x0A4D }, { 0x0A70, 0x0A71 }, { 0x0A81, 0x0A82 },
        { 0x0ABC, 0x0ABC }, { 0x0AC1, 0x0AC5 }, { 0x0AC7, 0x0AC8 }, { 0x0ACD, 0x0ACD },
        { 0x0AE2, 0x0AE3 }, { 0x0B01, 0x0B01 }, { 0x0B3C, 0x0B3C }, { 0x0B3F, 0x0B3F },
        { 0x0B41, 0x0B44 }, { 0x0B4D, 0x0B4D }, { 0x0B56, 0x0B56 }, { 0x0B62, 0x0B63 },
        { 0x0B82, 0x0B82 }, { 0x0BC0, 0x0BC0 }, { 0x0BCD, 0x0BCD }, { 0x0C3E, 0x0C40 },
        { 0x0C46, 0x0C48 }, { 0x0C4A, 0x0C4D }, { 0x0C55, 0x0C56 }, { 0x0CBC, 0x0CBC },
        { 0x0CBF, 0x0CBF }, { 0x0CC6, 0x0CC6 }, { 0x0CCC, 0x0CCD }, { 0x0CE2, 0x0CE3 },
        { 0x0D41, 0x0D44 }, { 0x0D4D, 0x0D4D }, { 0x0D62, 0x0D63 }, { 0x0DCA, 0x0DCA },
        { 0x0DD2, 0x0DD4 }, { 0x0DD6, 0x0DD6 }, { 0x0E31, 0x0E31 }, { 0x0E34, 0x0E3A },
        { 0x0E47, 0x0E4E }, { 0x0EB1, 0x0EB1 }, { 0x0EB4, 0x0EB9 }, { 0x0EBB, 0x0EBC },
        { 0x0EC8, 0x0ECD }, { 0x0F18, 0x0F19 }, { 0x0F35, 0x0F35 }, { 0x0F37, 0x0F37 },
        { 0x0F39, 0x0F39 }, { 0x0F71, 0x0F7E }, { 0x0F80, 0x0F84 }, { 0x0F86, 0x0F87 },
        { 0x0F90, 0x0FBC }, { 0x0FC6, 0x0FC6 }, { 0x102D, 0x1030 }, { 0x1032, 0x1032 },
        { 0x1036, 0x1037 }, { 0x1039, 0x1039 }, { 0x1058, 0x1059 }, { 0x1160, 0x11FF },
        { 0x1712, 0x1714 }, { 0x1732, 0x1734 }, { 0x1752, 0x1753 }, { 0x1772, 0x1773 },
        { 0x17B4, 0x17B5 }, { 0x17B7, 0x17BD }, { 0x17C6, 0x17C6 }, { 0x17C9, 0x17D3 },
        { 0x17DD, 0x17DD }, { 0x180B, 0x180D }, { 0x18A9, 0x18A9 }, { 0x1920, 0x1922 },
        { 0x1927, 0x1928 }, { 0x1932, 0x1932 }, { 0x1939, 0x193B }, { 0x1A17, 0x1A18 },
        { 0x1B00, 0x1B03 }, { 0x1B34, 0x1B34 }, { 0x1B36, 0x1B3A }, { 0x1B3C, 0x1B3C },
        { 0x1B42, 0x1B42 }, { 0x1B6B, 0x1B73 }, { 0x1DC0, 0x1DCA }, { 0x1DFE, 0x1DFF },
        { 0x200B, 0x200F }, { 0x202A, 0x202E }, { 0x2060, 0x206F }, { 0x20D0, 0x20EF },
        { 0x302A, 0x302F }, { 0x3099, 0x309A }, { 0xFE00, 0xFE0F }, { 0xFE20, 0xFE23 },
        { 0xE0100, 0xE01EF }
    };

    /* Sorted list of intervals of East Asian Wide / Fullwidth characters (width = 2) */
    static const struct eazyterm_interval wide[] = {
        { 0x1100, 0x115F }, { 0x231A, 0x231B }, { 0x2329, 0x232A }, { 0x23E9, 0x23EC },
        { 0x23F0, 0x23F0 }, { 0x23F3, 0x23F3 }, { 0x25FD, 0x25FE }, { 0x2614, 0x2615 },
        { 0x2648, 0x2653 }, { 0x267F, 0x267F }, { 0x2693, 0x2693 }, { 0x26A1, 0x26A1 },
        { 0x26AA, 0x26AB }, { 0x26BD, 0x26BE }, { 0x26C4, 0x26C5 }, { 0x26CE, 0x26CE },
        { 0x26D4, 0x26D4 }, { 0x26EA, 0x26EA }, { 0x26F2, 0x26F3 }, { 0x26F5, 0x26F5 },
        { 0x26FA, 0x26FA }, { 0x26FD, 0x26FD }, { 0x2705, 0x2705 }, { 0x270A, 0x270B },
        { 0x2728, 0x2728 }, { 0x274C, 0x274C }, { 0x274E, 0x274E }, { 0x2753, 0x2755 },
        { 0x2757, 0x2757 }, { 0x2795, 0x2797 }, { 0x27B0, 0x27B0 }, { 0x27BF, 0x27BF },
        { 0x2B1B, 0x2B1C }, { 0x2B50, 0x2B50 }, { 0x2B55, 0x2B55 }, { 0x2E80, 0x2FFF },
        { 0x3000, 0x4DBF }, { 0x4E00, 0xA4C6 }, { 0xA960, 0xA97C }, { 0xAC00, 0xD7A3 },
        { 0xF900, 0xFAFF }, { 0xFE10, 0xFE19 }, { 0xFE30, 0xFE6F }, { 0xFF01, 0xFF60 },
        { 0xFFE0, 0xFFE6 }, { 0x1F000, 0x1F0FF }, { 0x1F100, 0x1F1FF }, { 0x1F200, 0x1F2FF },
        { 0x1F300, 0x1F64F }, { 0x1F680, 0x1F6FF }, { 0x1F700, 0x1F77F }, { 0x1F780, 0x1F7FF },
        { 0x1F800, 0x1F8FF }, { 0x1F900, 0x1F9FF }, { 0x1FA00, 0x1FA6F }, { 0x1FA70, 0x1FAFF },
        { 0x20000, 0x2FFFD }, { 0x30000, 0x3FFFD }
    };

    if (ucs < 32 || (ucs >= 0x7F && ucs < 0xA0)) {
        return 0;
    }

    if (eazyterm_in_interval(ucs, combining, sizeof(combining)/sizeof(combining[0]) - 1)) {
        return 0;
    }

    if (eazyterm_in_interval(ucs, wide, sizeof(wide)/sizeof(wide[0]) - 1)) {
        return 2;
    }

    return 1;
}

/* --------------------------------------------------------------------------
 * Printing Codepoints
 * -------------------------------------------------------------------------- */

static void eazyterm_print_char(eazyterm_t *term, uint32_t codepoint) {
    int w = eazyterm_wcwidth(codepoint);
    if (w == 0) {
        return; /* Zero-width combining mark: keep cell layout intact */
    }
    if (term->cols <= 0 || term->rows <= 0) {
        return;
    }

    /* Handle deferred autowrap from previous character before wide-char edge check */
    if (term->wrap_pending && term->autowrap) {
        term->cursor_x = 0;
        if (term->cursor_y == term->bottom_margin) {
            eazyterm_scroll_up(term, 1, true);
        } else if (term->cursor_y < term->rows - 1) {
            term->cursor_y++;
        }
        term->wrap_pending = false;
    }

    eazyterm_clamp_cursor(term);

    /* If a 2-cell wide character cannot fit at the last column, wrap early when autowrap is on */
    bool can_fit_wide = (w == 2 && term->cols >= 2);
    eazyterm_cell_t blank = eazyterm_make_blank_cell(term);
    if (can_fit_wide && term->cursor_x == term->cols - 1) {
        if (term->autowrap) {
            eazyterm_cell_t *cur_line = &term->active_cells[(size_t)term->cursor_y * (size_t)term->cols];
            eazyterm_repair_wide_cell(cur_line, term->cols, term->cursor_x, blank);
            cur_line[term->cursor_x] = blank;
            term->dirty[term->cursor_y] = 1;

            term->cursor_x = 0;
            if (term->cursor_y == term->bottom_margin) {
                eazyterm_scroll_up(term, 1, true);
            } else if (term->cursor_y < term->rows - 1) {
                term->cursor_y++;
            }
            term->wrap_pending = false;
        } else {
            can_fit_wide = false;
        }
    }

    eazyterm_clamp_cursor(term);

    int cell_w = can_fit_wide ? 2 : 1;
    eazyterm_cell_t *line = &term->active_cells[(size_t)term->cursor_y * (size_t)term->cols];

    /* Insert mode (IRM, CSI 4 h): shift existing cells right before writing */
    if (term->insert_mode) {
        int avail = term->cols - term->cursor_x;
        int shift = (cell_w < avail) ? cell_w : avail;
        int count = avail - shift;
        eazyterm_repair_wide_cell(line, term->cols, term->cursor_x, blank);
        if (count > 0 && (line[term->cols - shift - 1].attrs & EAZYTERM_ATTR_WIDE)) {
            line[term->cols - shift - 1] = blank;
        }
        if (count > 0) {
            EAZYTERM_MEMMOVE(&line[term->cursor_x + shift],
                             &line[term->cursor_x],
                             (size_t)count * sizeof(eazyterm_cell_t));
        }
    }

    /* Clear paired halves of any wide character being overwritten */
    eazyterm_repair_wide_cell(line, term->cols, term->cursor_x, blank);
    if (cell_w == 2) {
        eazyterm_repair_wide_cell(line, term->cols, term->cursor_x + 1, blank);
    }

    if (cell_w == 2) {
        /* Lead cell */
        line[term->cursor_x].codepoint = codepoint;
        line[term->cursor_x].fg = term->cur_fg;
        line[term->cursor_x].bg = term->cur_bg;
        line[term->cursor_x].attrs = term->cur_attrs | EAZYTERM_ATTR_WIDE;

        /* Tail continuation cell */
        line[term->cursor_x + 1].codepoint = 0;
        line[term->cursor_x + 1].fg = term->cur_fg;
        line[term->cursor_x + 1].bg = term->cur_bg;
        line[term->cursor_x + 1].attrs = term->cur_attrs | EAZYTERM_ATTR_WIDE_TAIL;

        term->dirty[term->cursor_y] = 1;

        if (term->cursor_x + 2 >= term->cols) {
            term->cursor_x = term->cols - 1;
            if (term->autowrap) {
                term->wrap_pending = true;
            }
        } else {
            term->cursor_x += 2;
        }
    } else {
        /* Normal 1-cell character (or wide char degraded to 1 cell when it cannot fit) */
        line[term->cursor_x].codepoint = codepoint;
        line[term->cursor_x].fg = term->cur_fg;
        line[term->cursor_x].bg = term->cur_bg;
        line[term->cursor_x].attrs = term->cur_attrs;
        term->dirty[term->cursor_y] = 1;

        if (term->cursor_x + 1 >= term->cols) {
            if (term->autowrap) {
                term->wrap_pending = true;
            }
        } else {
            term->cursor_x++;
        }
    }
}

/* --------------------------------------------------------------------------
 * C0 / C1 Control Handlers
 * -------------------------------------------------------------------------- */

static void eazyterm_execute_c0(eazyterm_t *term, uint8_t byte) {
    switch (byte) {
        case 0x07: /* BEL (Bell) */
            break;
        case 0x08: /* BS (Backspace) */
            if (term->cursor_x > 0) {
                term->cursor_x--;
            }
            term->wrap_pending = false;
            break;
        case 0x09: /* TAB (Horizontal Tab) */
            while (term->cursor_x < term->cols - 1) {
                term->cursor_x++;
                if (term->tab_stops[term->cursor_x]) break;
            }
            term->wrap_pending = false;
            break;
        case 0x0A: /* LF (Line Feed) */
        case 0x0B: /* VT (Vertical Tab) */
        case 0x0C: /* FF (Form Feed) */
            if (term->cursor_y == term->bottom_margin) {
                eazyterm_scroll_up(term, 1, true);
            } else if (term->cursor_y < term->rows - 1) {
                term->cursor_y++;
            }
            term->wrap_pending = false;
            break;
        case 0x0D: /* CR (Carriage Return) */
            term->cursor_x = 0;
            term->wrap_pending = false;
            break;
        default:
            break;
    }
}

/* --------------------------------------------------------------------------
 * SGR Dispatcher (\e[...m)
 * -------------------------------------------------------------------------- */

static void eazyterm_apply_extended_color(eazyterm_color_t *target, const int *params, int count, bool colon_form, int *io_index, int num_params) {
    if (colon_form) {
        if (count >= 2 && params[1] == 5) {
            int idx = params[2];
            if (idx >= 0 && idx <= 255) {
                *target = EAZYTERM_COLOR_PALETTE(idx);
            }
        } else if (count == 4 && params[1] == 2) {
            int r = params[2], g = params[3], b = params[4];
            if (r >= 0 && r <= 255 && g >= 0 && g <= 255 && b >= 0 && b <= 255) {
                *target = EAZYTERM_COLOR_RGB(r, g, b);
            }
        } else if (count >= 5 && params[1] == 2) {
            /* ITU T.416: 38:2:<colorspace>:R:G:B[:...] */
            int r = params[3], g = params[4], b = params[5];
            if (r >= 0 && r <= 255 && g >= 0 && g <= 255 && b >= 0 && b <= 255) {
                *target = EAZYTERM_COLOR_RGB(r, g, b);
            }
        }
        return;
    }

    int i = *io_index;
    if (i + 1 >= num_params) return;

    if (params[1] == 5) {
        if (i + 2 < num_params) {
            int idx = params[2];
            if (idx >= 0 && idx <= 255) {
                *target = EAZYTERM_COLOR_PALETTE(idx);
            }
            *io_index = i + 2;
        } else {
            /* Consume trailing '5' so truncated 38;5 / 48;5 does not leak as blink */
            *io_index = num_params - 1;
        }
    } else if (params[1] == 2) {
        if (i + 4 < num_params) {
            int r = params[2], g = params[3], b = params[4];
            if (r >= 0 && r <= 255 && g >= 0 && g <= 255 && b >= 0 && b <= 255) {
                *target = EAZYTERM_COLOR_RGB(r, g, b);
            }
            *io_index = i + 4;
        } else {
            /* Consume truncated 38;2;... / 48;2;... args so they do not leak as SGR attrs */
            *io_index = num_params - 1;
        }
    }
}

static void eazyterm_dispatch_sgr(eazyterm_t *term) {
    if (term->num_params == 0) {
        /* Default \e[m resets everything */
        term->cur_fg = EAZYTERM_COLOR_DEFAULT;
        term->cur_bg = EAZYTERM_COLOR_DEFAULT;
        term->cur_attrs = 0;
        return;
    }

    for (int i = 0; i < term->num_params; ++i) {
        int group_end = i + 1;
        while (group_end < term->num_params && (term->subparam_mask & (1u << group_end))) {
            group_end++;
        }
        int sub_count = group_end - i - 1;
        int p = term->params[i];

        if (sub_count > 0) {
            if (p == 4) {
                int style = term->params[i + 1];
                if (style == 0) {
                    term->cur_attrs &= (uint16_t)~EAZYTERM_ATTR_UNDERLINE;
                } else if (style >= 1 && style <= 5) {
                    term->cur_attrs |= EAZYTERM_ATTR_UNDERLINE;
                }
            } else if (p == 38) {
                eazyterm_apply_extended_color(&term->cur_fg, &term->params[i], sub_count, true, &i, term->num_params);
            } else if (p == 48) {
                eazyterm_apply_extended_color(&term->cur_bg, &term->params[i], sub_count, true, &i, term->num_params);
            }
            /* Skip the rest of the colon-separated subparameter group */
            i = group_end - 1;
            continue;
        }

        switch (p) {
            case 0:
                term->cur_fg = EAZYTERM_COLOR_DEFAULT;
                term->cur_bg = EAZYTERM_COLOR_DEFAULT;
                term->cur_attrs = 0;
                break;
            case 1: term->cur_attrs |= EAZYTERM_ATTR_BOLD; break;
            case 2: term->cur_attrs |= EAZYTERM_ATTR_DIM; break;
            case 3: term->cur_attrs |= EAZYTERM_ATTR_ITALIC; break;
            case 4: term->cur_attrs |= EAZYTERM_ATTR_UNDERLINE; break;
            case 5: term->cur_attrs |= EAZYTERM_ATTR_BLINK; break;
            case 7: term->cur_attrs |= EAZYTERM_ATTR_REVERSE; break;
            case 8: term->cur_attrs |= EAZYTERM_ATTR_HIDDEN; break;
            case 9: term->cur_attrs |= EAZYTERM_ATTR_STRIKE; break;

            case 21: /* Fallthrough: double underline / normal bold */
            case 22: term->cur_attrs &= (uint16_t)~(EAZYTERM_ATTR_BOLD | EAZYTERM_ATTR_DIM); break;
            case 23: term->cur_attrs &= (uint16_t)~EAZYTERM_ATTR_ITALIC; break;
            case 24: term->cur_attrs &= (uint16_t)~EAZYTERM_ATTR_UNDERLINE; break;
            case 25: term->cur_attrs &= (uint16_t)~EAZYTERM_ATTR_BLINK; break;
            case 27: term->cur_attrs &= (uint16_t)~EAZYTERM_ATTR_REVERSE; break;
            case 28: term->cur_attrs &= (uint16_t)~EAZYTERM_ATTR_HIDDEN; break;
            case 29: term->cur_attrs &= (uint16_t)~EAZYTERM_ATTR_STRIKE; break;

            /* 16 Standard Foreground Colors */
            case 30: case 31: case 32: case 33:
            case 34: case 35: case 36: case 37:
                term->cur_fg = EAZYTERM_COLOR_PALETTE(p - 30);
                break;
            case 38: /* Extended FG (256 or TrueColor) */
                eazyterm_apply_extended_color(&term->cur_fg, &term->params[i], 0, false, &i, term->num_params);
                break;
            case 39:
                term->cur_fg = EAZYTERM_COLOR_DEFAULT;
                break;

            /* 16 Standard Background Colors */
            case 40: case 41: case 42: case 43:
            case 44: case 45: case 46: case 47:
                term->cur_bg = EAZYTERM_COLOR_PALETTE(p - 40);
                break;
            case 48: /* Extended BG (256 or TrueColor) */
                eazyterm_apply_extended_color(&term->cur_bg, &term->params[i], 0, false, &i, term->num_params);
                break;
            case 49:
                term->cur_bg = EAZYTERM_COLOR_DEFAULT;
                break;

            /* Bright / High-Intensity Foreground (8..15) */
            case 90: case 91: case 92: case 93:
            case 94: case 95: case 96: case 97:
                term->cur_fg = EAZYTERM_COLOR_PALETTE(p - 90 + 8);
                break;

            /* Bright / High-Intensity Background (8..15) */
            case 100: case 101: case 102: case 103:
            case 104: case 105: case 106: case 107:
                term->cur_bg = EAZYTERM_COLOR_PALETTE(p - 100 + 8);
                break;

            default:
                break;
        }
    }
}

/* --------------------------------------------------------------------------
 * CSI Dispatcher (\e[...)
 * -------------------------------------------------------------------------- */

static int eazyterm_get_param(const eazyterm_t *term, int index, int def_val) {
    if (index >= term->num_params || term->params[index] <= 0) {
        return def_val;
    }
    return term->params[index];
}

static void eazyterm_dispatch_csi(eazyterm_t *term, char final_char) {
    term->wrap_pending = false;

    if (term->prefix == '?') {
        if (term->intermediate != 0) return;
        /* DEC Private Modes */
        for (int i = 0; i < term->num_params; ++i) {
            int mode = term->params[i];
            bool enable = (final_char == 'h');
            if (final_char != 'h' && final_char != 'l') continue;

            switch (mode) {
                case 1: /* Application Cursor Keys (DECCKM) - ignore or future */
                    break;
                case 6: /* Origin Mode (DECOM) */
                    term->origin_mode = enable;
                    term->cursor_x = 0;
                    term->cursor_y = enable ? term->top_margin : 0;
                    break;
                case 7: /* Auto-wrap Mode (DECAWM) */
                    term->autowrap = enable;
                    term->wrap_pending = false;
                    break;
                case 25: /* Cursor Visibility (DECTCEM) */
                    term->cursor_visible = enable;
                    break;
                case 47: /* Alternate Screen Buffer (no cursor save/restore, no clear) */
                    eazyterm_switch_screen(term, enable, false, false);
                    break;
                case 1047: /* Alternate Screen Buffer (clear on enter, no cursor save/restore) */
                    eazyterm_switch_screen(term, enable, false, true);
                    break;
                case 1049: /* Alternate Screen Buffer (save/restore cursor, clear on enter) */
                    eazyterm_switch_screen(term, enable, true, true);
                    break;
                case 1048: /* Save / Restore Cursor */
                    if (enable) {
                        eazyterm_save_cursor(term);
                    } else {
                        eazyterm_restore_cursor(term);
                    }
                    break;
                case 9:    /* X10 Mouse Tracking */
                case 1000: /* Normal Mouse Tracking */
                case 1002: /* Button-Event Motion Tracking */
                case 1003: { /* All Motion Tracking */
                    uint8_t bit = (mode == 9) ? (1u << 0) :
                                  (mode == 1000) ? (1u << 1) :
                                  (mode == 1002) ? (1u << 2) : (1u << 3);
                    if (enable) {
                        term->mouse_mode_mask |= bit;
                    } else {
                        term->mouse_mode_mask &= (uint8_t)~bit;
                    }
                    if (term->mouse_mode_mask & (1u << 3)) {
                        term->mouse_mode = EAZYTERM_MOUSE_ANY;
                    } else if (term->mouse_mode_mask & (1u << 2)) {
                        term->mouse_mode = EAZYTERM_MOUSE_DRAG;
                    } else if (term->mouse_mode_mask & (1u << 1)) {
                        term->mouse_mode = EAZYTERM_MOUSE_NORMAL;
                    } else if (term->mouse_mode_mask & (1u << 0)) {
                        term->mouse_mode = EAZYTERM_MOUSE_X10;
                    } else {
                        term->mouse_mode = EAZYTERM_MOUSE_NONE;
                    }
                    break;
                }
                case 1006: /* SGR Extended Coordinates */
                    term->mouse_sgr = enable;
                    break;
                case 2004: /* Bracketed Paste Mode */
                    term->bracketed_paste = enable;
                    break;
                default:
                    break;
            }
        }
        return;
    }

    /* Ignore unsupported private prefixes ('>', '=', '<') */
    if (term->prefix != 0) {
        return;
    }

    /* Only DECSCUSR (CSI Ps SP q) uses an intermediate byte */
    if (term->intermediate != 0) {
        if (term->intermediate == ' ' && final_char == 'q') {
            int style = (term->num_params > 0) ? term->params[0] : 1;
            if (style >= 1 && style <= 6) {
                term->cursor_shape = (eazyterm_cursor_shape_t)style;
            } else if (style == 0) {
                term->cursor_shape = EAZYTERM_CURSOR_BLOCK_BLINK;
            }
        }
        return;
    }

    switch (final_char) {
        case 'A': { /* CUU: Cursor Up */
            int n = eazyterm_get_param(term, 0, 1);
            term->cursor_y = eazyterm_sat_sub(term->cursor_y, n);
            eazyterm_clamp_cursor(term);
            break;
        }
        case 'B': { /* CUD: Cursor Down */
            int n = eazyterm_get_param(term, 0, 1);
            term->cursor_y = eazyterm_sat_add(term->cursor_y, n);
            eazyterm_clamp_cursor(term);
            break;
        }
        case 'C': { /* CUF: Cursor Forward */
            int n = eazyterm_get_param(term, 0, 1);
            term->cursor_x = eazyterm_sat_add(term->cursor_x, n);
            eazyterm_clamp_cursor(term);
            break;
        }
        case 'D': { /* CUB: Cursor Back */
            int n = eazyterm_get_param(term, 0, 1);
            term->cursor_x = eazyterm_sat_sub(term->cursor_x, n);
            eazyterm_clamp_cursor(term);
            break;
        }
        case 'E': { /* CNL: Cursor Next Line */
            int n = eazyterm_get_param(term, 0, 1);
            term->cursor_x = 0;
            term->cursor_y = eazyterm_sat_add(term->cursor_y, n);
            eazyterm_clamp_cursor(term);
            break;
        }
        case 'F': { /* CPL: Cursor Previous Line */
            int n = eazyterm_get_param(term, 0, 1);
            term->cursor_x = 0;
            term->cursor_y = eazyterm_sat_sub(term->cursor_y, n);
            eazyterm_clamp_cursor(term);
            break;
        }
        case 'G':
        case '`': { /* CHA / HPA: Cursor Character Absolute */
            int col = eazyterm_get_param(term, 0, 1) - 1;
            term->cursor_x = col;
            eazyterm_clamp_cursor(term);
            break;
        }
        case 'H':
        case 'f': { /* CUP / HVP: Cursor Position */
            int r = eazyterm_get_param(term, 0, 1) - 1;
            int c = eazyterm_get_param(term, 1, 1) - 1;
            if (term->origin_mode) {
                term->cursor_y = eazyterm_sat_add(term->top_margin, r);
            } else {
                term->cursor_y = r;
            }
            term->cursor_x = c;
            eazyterm_clamp_cursor(term);
            break;
        }
        case 'J': { /* ED: Erase in Display */
            int mode = (term->num_params > 0) ? term->params[0] : 0;
            if (mode == 0) {
                /* Cursor to end of screen */
                eazyterm_clear_line_range(term, term->cursor_y, term->cursor_x, term->cols - 1);
                for (int y = term->cursor_y + 1; y < term->rows; ++y) {
                    eazyterm_clear_line_range(term, y, 0, term->cols - 1);
                }
            } else if (mode == 1) {
                /* Start of screen to cursor */
                for (int y = 0; y < term->cursor_y; ++y) {
                    eazyterm_clear_line_range(term, y, 0, term->cols - 1);
                }
                eazyterm_clear_line_range(term, term->cursor_y, 0, term->cursor_x);
            } else if (mode == 2) {
                /* Entire screen */
                for (int y = 0; y < term->rows; ++y) {
                    eazyterm_clear_line_range(term, y, 0, term->cols - 1);
                }
            } else if (mode == 3) {
                /* Scrollback buffer only (xterm extension) */
                eazyterm_scrollback_clear(term);
            }
            break;
        }
        case 'K': { /* EL: Erase in Line */
            int mode = (term->num_params > 0) ? term->params[0] : 0;
            if (mode == 0) {
                eazyterm_clear_line_range(term, term->cursor_y, term->cursor_x, term->cols - 1);
            } else if (mode == 1) {
                eazyterm_clear_line_range(term, term->cursor_y, 0, term->cursor_x);
            } else if (mode == 2) {
                eazyterm_clear_line_range(term, term->cursor_y, 0, term->cols - 1);
            }
            break;
        }
        case 'L': { /* IL: Insert Lines */
            if (term->cursor_y >= term->top_margin && term->cursor_y <= term->bottom_margin) {
                int old_top = term->top_margin;
                term->top_margin = term->cursor_y;
                int n = eazyterm_get_param(term, 0, 1);
                eazyterm_scroll_down(term, n);
                term->top_margin = old_top;
            }
            break;
        }
        case 'M': { /* DL: Delete Lines */
            if (term->cursor_y >= term->top_margin && term->cursor_y <= term->bottom_margin) {
                int old_top = term->top_margin;
                term->top_margin = term->cursor_y;
                int n = eazyterm_get_param(term, 0, 1);
                eazyterm_scroll_up(term, n, false);
                term->top_margin = old_top;
            }
            break;
        }
        case 'P': { /* DCH: Delete Characters */
            int n = eazyterm_get_param(term, 0, 1);
            int avail = term->cols - term->cursor_x;
            if (n > avail) n = avail;
            int count = avail - n;
            eazyterm_cell_t *line = &term->active_cells[(size_t)term->cursor_y * (size_t)term->cols];
            eazyterm_cell_t blank = eazyterm_make_blank_cell(term);
            eazyterm_repair_wide_cell(line, term->cols, term->cursor_x, blank);
            eazyterm_repair_wide_cell(line, term->cols, term->cursor_x + n - 1, blank);
            if (count > 0) {
                EAZYTERM_MEMMOVE(&line[term->cursor_x], &line[term->cursor_x + n], (size_t)count * sizeof(eazyterm_cell_t));
            }
            eazyterm_clear_line_range(term, term->cursor_y, term->cols - n, term->cols - 1);
            break;
        }
        case '@': { /* ICH: Insert Characters */
            int n = eazyterm_get_param(term, 0, 1);
            int avail = term->cols - term->cursor_x;
            if (n > avail) n = avail;
            int count = avail - n;
            eazyterm_cell_t *line = &term->active_cells[(size_t)term->cursor_y * (size_t)term->cols];
            eazyterm_cell_t blank = eazyterm_make_blank_cell(term);
            eazyterm_repair_wide_cell(line, term->cols, term->cursor_x, blank);
            if (count > 0 && (line[term->cols - n - 1].attrs & EAZYTERM_ATTR_WIDE)) {
                line[term->cols - n - 1] = blank;
            }
            if (count > 0) {
                EAZYTERM_MEMMOVE(&line[term->cursor_x + n], &line[term->cursor_x], (size_t)count * sizeof(eazyterm_cell_t));
            }
            eazyterm_clear_line_range(term, term->cursor_y, term->cursor_x, term->cursor_x + n - 1);
            break;
        }
        case 'X': { /* ECH: Erase Characters */
            int n = eazyterm_get_param(term, 0, 1);
            int avail = term->cols - term->cursor_x;
            if (n > avail) n = avail;
            eazyterm_clear_line_range(term, term->cursor_y, term->cursor_x, term->cursor_x + n - 1);
            break;
        }
        case 'S': { /* SU: Scroll Up */
            int n = eazyterm_get_param(term, 0, 1);
            eazyterm_scroll_up(term, n, true);
            break;
        }
        case 'T': { /* SD: Scroll Down */
            int n = eazyterm_get_param(term, 0, 1);
            eazyterm_scroll_down(term, n);
            break;
        }
        case 'd': { /* VPA: Line Position Absolute */
            int row = eazyterm_get_param(term, 0, 1) - 1;
            term->cursor_y = term->origin_mode ? eazyterm_sat_add(term->top_margin, row) : row;
            eazyterm_clamp_cursor(term);
            break;
        }
        case 'm': { /* SGR: Select Graphic Rendition */
            eazyterm_dispatch_sgr(term);
            break;
        }
        case 'r': { /* DECSTBM: Set Top and Bottom Margins */
            int top = (term->num_params > 0 && term->params[0] > 0) ? term->params[0] - 1 : 0;
            int bot = (term->num_params > 1 && term->params[1] > 0) ? term->params[1] - 1 : term->rows - 1;
            if (top < 0) top = 0;
            if (bot >= term->rows) bot = term->rows - 1;
            if (top >= bot) break;
            term->top_margin = top;
            term->bottom_margin = bot;
            term->cursor_x = 0;
            term->cursor_y = term->origin_mode ? term->top_margin : 0;
            break;
        }
        case 's': { /* Save Cursor */
            eazyterm_save_cursor(term);
            break;
        }
        case 'u': { /* Restore Cursor */
            eazyterm_restore_cursor(term);
            break;
        }
        case 'n': { /* DSR: Device Status Report */
            int cmd = (term->num_params > 0) ? term->params[0] : 0;
            if (cmd == 6 && term->write_cb) {
                /* Cursor Position Report (CPR): \e[row;colR */
                char reply[32];
                int report_row = term->origin_mode ? (term->cursor_y - term->top_margin + 1) : (term->cursor_y + 1);
                int n = snprintf(reply, sizeof(reply), "\033[%d;%dR", report_row, term->cursor_x + 1);
                if (n > 0 && (size_t)n < sizeof(reply)) {
                    term->write_cb(reply, (size_t)n, term->write_user_data);
                }
            }
            break;
        }
        case 'c': { /* DA: Device Attributes */
            if (term->write_cb) {
                /* Respond as standard VT102: \e[?6c */
                const char *reply = "\033[?6c";
                term->write_cb(reply, 5, term->write_user_data);
            }
            break;
        }
        case 'h': { /* SM: Set Mode */
            for (int i = 0; i < term->num_params; ++i) {
                if (term->params[i] == 4) term->insert_mode = true;
            }
            break;
        }
        case 'l': { /* RM: Reset Mode */
            for (int i = 0; i < term->num_params; ++i) {
                if (term->params[i] == 4) term->insert_mode = false;
            }
            break;
        }
        default:
            break;
    }
}

/* --------------------------------------------------------------------------
 * OSC Dispatcher (\e]...BEL or \e]...ST)
 * -------------------------------------------------------------------------- */

static void eazyterm_dispatch_osc(eazyterm_t *term) {
    term->osc_buf[term->osc_len] = '\0';

    /* Format is typically: <num>;<text> */
    char *semicolon = strchr(term->osc_buf, ';');
    if (semicolon) {
        if (semicolon == term->osc_buf) return;
        int cmd = 0;
        for (const char *p = term->osc_buf; p < semicolon; ++p) {
            if (*p < '0' || *p > '9') {
                return;
            }
            int digit = *p - '0';
            if (cmd > (INT_MAX - digit) / 10) {
                cmd = INT_MAX;
            } else {
                cmd = cmd * 10 + digit;
            }
        }
        const char *text = semicolon + 1;
        if (cmd == 0 || cmd == 2) {
            /* Set window title */
            size_t len = strlen(text);
            if (len >= sizeof(term->title)) len = sizeof(term->title) - 1;
            EAZYTERM_MEMCPY(term->title, text, len);
            term->title[len] = '\0';
            term->title_len = len;
        }
    }
}

/* --------------------------------------------------------------------------
 * DEC ANSI Parser FSM
 * -------------------------------------------------------------------------- */

static void eazyterm_reset_utf8(eazyterm_t *term) {
    term->utf8_codepoint = 0;
    term->utf8_min = 0;
    term->utf8_state = 0;
}

static void eazyterm_decode_utf8(eazyterm_t *term, uint8_t b) {
    if (term->utf8_state != 0) {
        if ((b & 0xC0) == 0x80) {
            term->utf8_codepoint = (term->utf8_codepoint << 6) | (uint32_t)(b & 0x3F);
            term->utf8_state--;
            if (term->utf8_state == 0) {
                uint32_t cp = term->utf8_codepoint;
                /* Reject overlong encodings, UTF-16 surrogates, and > U+10FFFF */
                if (cp >= term->utf8_min && cp <= 0x10FFFF && !(cp >= 0xD800 && cp <= 0xDFFF)) {
                    eazyterm_print_char(term, cp);
                }
                eazyterm_reset_utf8(term);
            }
            return;
        }
        /* Malformed continuation: abort sequence and re-evaluate b as a new lead byte */
        eazyterm_reset_utf8(term);
    }

    if (b < 0x80) {
        eazyterm_print_char(term, (uint32_t)b);
    } else if (b >= 0xC2 && b <= 0xDF) {
        term->utf8_codepoint = (uint32_t)(b & 0x1F);
        term->utf8_state = 1;
        term->utf8_min = 0x80;
    } else if (b >= 0xE0 && b <= 0xEF) {
        term->utf8_codepoint = (uint32_t)(b & 0x0F);
        term->utf8_state = 2;
        term->utf8_min = 0x800;
    } else if (b >= 0xF0 && b <= 0xF4) {
        term->utf8_codepoint = (uint32_t)(b & 0x07);
        term->utf8_state = 3;
        term->utf8_min = 0x10000;
    } else {
        /* Invalid lead byte (0x80..0xC1, 0xF5..0xFF), ignore */
    }
}

static void eazyterm_feed_byte(eazyterm_t *term, uint8_t b) {
    /* 1. Global state transitions (CAN, SUB, ESC) */
    if (b == 0x18 || b == 0x1A) { /* CAN / SUB aborts current sequence */
        eazyterm_reset_utf8(term);
        term->fsm_state = EAZYTERM_STATE_GROUND;
        return;
    }
    if (b == 0x1B) { /* ESC enters ESCAPE (or OSC_ESCAPE to recognize ST = ESC \) */
        eazyterm_reset_utf8(term);
        if (term->fsm_state == EAZYTERM_STATE_OSC_STRING) {
            term->fsm_state = EAZYTERM_STATE_OSC_ESCAPE;
        } else {
            term->fsm_state = EAZYTERM_STATE_ESCAPE;
        }
        return;
    }

    /* 2. C0 Control characters (0x00 - 0x1F) executed in place without exiting state,
     * except inside OSC where BEL (0x07) acts as string terminator (ST).
     */
    if (term->fsm_state == EAZYTERM_STATE_OSC_STRING) {
        if (b == 0x07) { /* BEL terminates OSC */
            eazyterm_dispatch_osc(term);
            term->fsm_state = EAZYTERM_STATE_GROUND;
            return;
        }
    } else if (b < 0x20) {
        if (term->fsm_state == EAZYTERM_STATE_GROUND) {
            eazyterm_reset_utf8(term);
        }
        eazyterm_execute_c0(term, b);
        return;
    }

    /* Handle second byte after ESC inside an OSC string */
    if (term->fsm_state == EAZYTERM_STATE_OSC_ESCAPE) {
        if (b == '\\') {
            /* ESC \ (ST) terminates OSC */
            eazyterm_dispatch_osc(term);
            term->fsm_state = EAZYTERM_STATE_GROUND;
            return;
        }
        /* Not ST: abort OSC and re-interpret byte in ESCAPE state */
        term->fsm_state = EAZYTERM_STATE_ESCAPE;
    }

    /* 3. State machine */
    switch (term->fsm_state) {
        case EAZYTERM_STATE_GROUND: {
            eazyterm_decode_utf8(term, b);
            break;
        }

        case EAZYTERM_STATE_ESCAPE: {
            term->prefix = 0;
            term->intermediate = 0;
            term->num_params = 0;
            term->subparam_mask = 0;
            term->param_overflow = false;
            term->has_param = false;

            if (b == '[') {
                term->fsm_state = EAZYTERM_STATE_CSI_ENTRY;
            } else if (b == ']') {
                term->osc_len = 0;
                term->fsm_state = EAZYTERM_STATE_OSC_STRING;
            } else if (b == '7') { /* DECSC: Save Cursor */
                eazyterm_save_cursor(term);
                term->fsm_state = EAZYTERM_STATE_GROUND;
            } else if (b == '8') { /* DECRC: Restore Cursor */
                eazyterm_restore_cursor(term);
                term->fsm_state = EAZYTERM_STATE_GROUND;
            } else if (b == 'M') { /* RI: Reverse Index */
                if (term->cursor_y == term->top_margin) {
                    eazyterm_scroll_down(term, 1);
                } else if (term->cursor_y > 0) {
                    term->cursor_y--;
                }
                term->wrap_pending = false;
                term->fsm_state = EAZYTERM_STATE_GROUND;
            } else if (b == 'E') { /* NEL: Next Line */
                term->cursor_x = 0;
                if (term->cursor_y == term->bottom_margin) {
                    eazyterm_scroll_up(term, 1, true);
                } else if (term->cursor_y < term->rows - 1) {
                    term->cursor_y++;
                }
                term->wrap_pending = false;
                term->fsm_state = EAZYTERM_STATE_GROUND;
            } else if (b == 'c') { /* RIS: Full Reset */
                eazyterm_reset(term);
                term->fsm_state = EAZYTERM_STATE_GROUND;
            } else if (b >= 0x20 && b <= 0x2F) {
                term->intermediate = (char)b;
                term->fsm_state = EAZYTERM_STATE_ESCAPE_INTERMEDIATE;
            } else {
                /* Unrecognized escape sequence, return to ground */
                term->fsm_state = EAZYTERM_STATE_GROUND;
            }
            break;
        }

        case EAZYTERM_STATE_ESCAPE_INTERMEDIATE: {
            if (b >= 0x30 && b <= 0x7E) {
                /* Intermediate dispatch complete (e.g. charset selection), return to ground */
                term->fsm_state = EAZYTERM_STATE_GROUND;
            }
            break;
        }

        case EAZYTERM_STATE_CSI_ENTRY: {
            if (b >= '0' && b <= '9') {
                term->params[0] = b - '0';
                term->num_params = 1;
                term->subparam_mask = 0;
                term->param_overflow = false;
                term->has_param = true;
                term->fsm_state = EAZYTERM_STATE_CSI_PARAM;
            } else if (b == ';' || b == ':') {
                term->params[0] = 0;
                term->params[1] = 0;
                term->num_params = 2;
                term->subparam_mask = (b == ':') ? (uint16_t)(1u << 1) : 0;
                term->param_overflow = false;
                term->has_param = true;
                term->fsm_state = EAZYTERM_STATE_CSI_PARAM;
            } else if (b >= 0x3C && b <= 0x3F) { /* '?', '>', '=', '<' */
                if (term->prefix == 0) {
                    term->prefix = (char)b;
                } else {
                    term->fsm_state = EAZYTERM_STATE_CSI_IGNORE;
                }
            } else if (b >= 0x20 && b <= 0x2F) {
                term->intermediate = (char)b;
                term->fsm_state = EAZYTERM_STATE_CSI_INTERMEDIATE;
            } else if (b >= 0x40 && b <= 0x7E) {
                eazyterm_dispatch_csi(term, (char)b);
                term->fsm_state = EAZYTERM_STATE_GROUND;
            } else {
                term->fsm_state = EAZYTERM_STATE_CSI_IGNORE;
            }
            break;
        }

        case EAZYTERM_STATE_CSI_PARAM: {
            if (b >= '0' && b <= '9') {
                if (term->param_overflow) {
                    /* Ignore digits of parameters beyond the 16-param limit */
                } else {
                    if (term->num_params == 0) {
                        term->num_params = 1;
                        term->params[0] = 0;
                    }
                    int cur = term->params[term->num_params - 1];
                    int digit = b - '0';
                    if (cur > (INT_MAX - digit) / 10) {
                        term->params[term->num_params - 1] = INT_MAX;
                    } else {
                        term->params[term->num_params - 1] = cur * 10 + digit;
                    }
                    term->has_param = true;
                }
            } else if (b == ';' || b == ':') {
                if (term->num_params < 16) {
                    term->params[term->num_params] = 0;
                    if (b == ':') {
                        term->subparam_mask |= (uint16_t)(1u << term->num_params);
                    }
                    term->num_params++;
                    term->param_overflow = false;
                } else {
                    term->param_overflow = true;
                }
            } else if (b >= 0x20 && b <= 0x2F) {
                term->intermediate = (char)b;
                term->fsm_state = EAZYTERM_STATE_CSI_INTERMEDIATE;
            } else if (b >= 0x40 && b <= 0x7E) {
                eazyterm_dispatch_csi(term, (char)b);
                term->fsm_state = EAZYTERM_STATE_GROUND;
            } else {
                term->fsm_state = EAZYTERM_STATE_CSI_IGNORE;
            }
            break;
        }

        case EAZYTERM_STATE_CSI_INTERMEDIATE: {
            if (b >= 0x20 && b <= 0x2F) {
                term->fsm_state = EAZYTERM_STATE_CSI_IGNORE;
            } else if (b >= 0x40 && b <= 0x7E) {
                eazyterm_dispatch_csi(term, (char)b);
                term->fsm_state = EAZYTERM_STATE_GROUND;
            } else {
                term->fsm_state = EAZYTERM_STATE_CSI_IGNORE;
            }
            break;
        }

        case EAZYTERM_STATE_CSI_IGNORE: {
            if (b >= 0x40 && b <= 0x7E) {
                term->fsm_state = EAZYTERM_STATE_GROUND;
            }
            break;
        }

        case EAZYTERM_STATE_OSC_STRING: {
            if (term->osc_len < sizeof(term->osc_buf) - 1) {
                term->osc_buf[term->osc_len++] = (char)b;
            }
            break;
        }

        default:
            term->fsm_state = EAZYTERM_STATE_GROUND;
            break;
    }
}

/* --------------------------------------------------------------------------
 * Public API Implementation
 * -------------------------------------------------------------------------- */

size_t eazyterm_buffer_size_ex(int cols, int rows, int max_scrollback) {
    size_t total = 0;
    if (!eazyterm_calc_layout(cols, rows, max_scrollback, NULL, NULL, NULL, NULL, &total)) {
        return 0;
    }
    return total;
}

size_t eazyterm_buffer_size(int cols, int rows) {
    return eazyterm_buffer_size_ex(cols, rows, EAZYTERM_DEFAULT_SCROLLBACK);
}

void eazyterm_reset(eazyterm_t *term) {
    if (!term) return;

    term->is_alt = false;
    term->active_cells = term->primary_cells;

    term->cursor_x = 0;
    term->cursor_y = 0;
    term->cursor_visible = true;
    term->autowrap = true;
    term->wrap_pending = false;
    term->origin_mode = false;
    term->insert_mode = false;

    term->top_margin = 0;
    term->bottom_margin = term->rows - 1;

    term->cur_fg = EAZYTERM_COLOR_DEFAULT;
    term->cur_bg = EAZYTERM_COLOR_DEFAULT;
    term->cur_attrs = 0;

    term->saved_x = 0;
    term->saved_y = 0;
    term->saved_fg = EAZYTERM_COLOR_DEFAULT;
    term->saved_bg = EAZYTERM_COLOR_DEFAULT;
    term->saved_attrs = 0;

    term->alt_saved_x = 0;
    term->alt_saved_y = 0;
    term->alt_saved_fg = EAZYTERM_COLOR_DEFAULT;
    term->alt_saved_bg = EAZYTERM_COLOR_DEFAULT;
    term->alt_saved_attrs = 0;
    term->cursor_shape = EAZYTERM_CURSOR_BLOCK_BLINK;
    term->bracketed_paste = false;
    term->mouse_mode = EAZYTERM_MOUSE_NONE;
    term->mouse_mode_mask = 0;
    term->mouse_sgr = false;

    term->title[0] = '\0';
    term->title_len = 0;

    eazyterm_reset_utf8(term);

    term->fsm_state = EAZYTERM_STATE_GROUND;
    term->num_params = 0;
    term->subparam_mask = 0;
    term->param_overflow = false;
    term->has_param = false;
    term->prefix = 0;
    term->intermediate = 0;
    term->osc_len = 0;

    term->scrollback_count = 0;
    term->scrollback_head = 0;
    term->viewport_offset = 0;

    /* Fill default tab stops (every 8 columns) */
    for (int c = 0; c < term->cols; ++c) {
        term->tab_stops[c] = (c % 8 == 0) ? 1 : 0;
    }

    /* Initialize blank cells in all buffers */
    eazyterm_cell_t blank = eazyterm_make_blank_cell(term);
    size_t total_cells = (size_t)term->cols * (size_t)term->rows;
    for (size_t i = 0; i < total_cells; ++i) {
        term->primary_cells[i] = blank;
        term->alt_cells[i] = blank;
    }

    if (term->max_scrollback > 0 && term->scrollback_cells) {
        size_t total_scroll_cells = (size_t)term->cols * (size_t)term->max_scrollback;
        for (size_t i = 0; i < total_scroll_cells; ++i) {
            term->scrollback_cells[i] = blank;
        }
    }

    /* Mark all rows dirty initially */
    for (int r = 0; r < term->rows; ++r) {
        term->dirty[r] = 1;
    }
    term->viewport_dirty = false;
}

bool eazyterm_init_ex(eazyterm_t *term, int cols, int rows, int max_scrollback, void *memory, size_t mem_size) {
    if (!term || cols <= 0 || rows <= 0 || !memory) return false;
    if (max_scrollback < 0) max_scrollback = 0;

    size_t cells_sz = 0;
    size_t scroll_sz = 0;
    size_t dirty_sz = 0;
    size_t tabs_sz = 0;
    size_t req_sz = 0;
    if (!eazyterm_calc_layout(cols, rows, max_scrollback, &cells_sz, &scroll_sz, &dirty_sz, &tabs_sz, &req_sz)) {
        return false;
    }
    if (mem_size < req_sz) return false;

    term->cols = cols;
    term->rows = rows;
    term->max_scrollback = max_scrollback;
    term->scrollback_count = 0;
    term->scrollback_head = 0;
    term->viewport_offset = 0;
    term->buffer = NULL;
    term->buffer_size = 0;
    term->allocated_internally = false;
    term->write_cb = NULL;
    term->write_user_data = NULL;

    uint8_t *ptr = eazyterm_align_ptr(memory);

    term->primary_cells = (eazyterm_cell_t *)ptr;
    ptr += cells_sz;

    term->alt_cells = (eazyterm_cell_t *)ptr;
    ptr += cells_sz;

    if (max_scrollback > 0) {
        term->scrollback_cells = (eazyterm_cell_t *)ptr;
        ptr += scroll_sz;
    } else {
        term->scrollback_cells = NULL;
    }

    term->dirty = ptr;
    ptr += dirty_sz;

    term->tab_stops = ptr;
    ptr += tabs_sz;

    eazyterm_reset(term);
    return true;
}

bool eazyterm_init(eazyterm_t *term, int cols, int rows, void *memory, size_t mem_size) {
    return eazyterm_init_ex(term, cols, rows, EAZYTERM_DEFAULT_SCROLLBACK, memory, mem_size);
}

eazyterm_t *eazyterm_create_ex(int cols, int rows, int max_scrollback) {
    if (cols <= 0 || rows <= 0) return NULL;
    if (max_scrollback < 0) max_scrollback = 0;

    size_t buf_sz = eazyterm_buffer_size_ex(cols, rows, max_scrollback);
    if (buf_sz == 0) return NULL;

    eazyterm_t *term = (eazyterm_t *)EAZYTERM_MALLOC(sizeof(eazyterm_t));
    if (!term) return NULL;

    void *buf = EAZYTERM_MALLOC(buf_sz);
    if (!buf) {
        EAZYTERM_FREE(term);
        return NULL;
    }

    if (!eazyterm_init_ex(term, cols, rows, max_scrollback, buf, buf_sz)) {
        EAZYTERM_FREE(buf);
        EAZYTERM_FREE(term);
        return NULL;
    }

    term->buffer = buf;
    term->buffer_size = buf_sz;
    term->allocated_internally = true;
    return term;
}

eazyterm_t *eazyterm_create(int cols, int rows) {
    return eazyterm_create_ex(cols, rows, EAZYTERM_DEFAULT_SCROLLBACK);
}

void eazyterm_destroy(eazyterm_t *term) {
    if (term && term->allocated_internally) {
        if (term->buffer) {
            EAZYTERM_FREE(term->buffer);
            term->buffer = NULL;
        }
        EAZYTERM_FREE(term);
    }
}

bool eazyterm_resize(eazyterm_t *term, int new_cols, int new_rows) {
    if (!term || new_cols <= 0 || new_rows <= 0) return false;
    if (term->cols == new_cols && term->rows == new_rows) return true;
    if (!term->allocated_internally) return false;

    int max_scrollback = term->max_scrollback;
    size_t new_cells_sz = 0;
    size_t new_scroll_sz = 0;
    size_t new_dirty_sz = 0;
    size_t new_tabs_sz = 0;
    size_t new_buf_sz = 0;
    if (!eazyterm_calc_layout(new_cols, new_rows, max_scrollback,
                              &new_cells_sz, &new_scroll_sz, &new_dirty_sz, &new_tabs_sz, &new_buf_sz)) {
        return false;
    }

    uint8_t *new_buf = (uint8_t *)EAZYTERM_MALLOC(new_buf_sz);
    if (!new_buf) return false;

    uint8_t *ptr = eazyterm_align_ptr(new_buf);
    eazyterm_cell_t *new_primary = (eazyterm_cell_t *)ptr; ptr += new_cells_sz;
    eazyterm_cell_t *new_alt     = (eazyterm_cell_t *)ptr; ptr += new_cells_sz;
    eazyterm_cell_t *new_scroll  = (max_scrollback > 0) ? (eazyterm_cell_t *)ptr : NULL;
    if (max_scrollback > 0) ptr += new_scroll_sz;
    uint8_t *new_dirty           = ptr;                    ptr += new_dirty_sz;
    uint8_t *new_tabs            = ptr;                    ptr += new_tabs_sz;

    /* Fill new buffers with default-colored blank cells */
    eazyterm_cell_t blank = eazyterm_make_default_blank_cell();
    size_t total_cells = (size_t)new_cols * (size_t)new_rows;
    for (size_t i = 0; i < total_cells; ++i) {
        new_primary[i] = blank;
        new_alt[i] = blank;
    }

    /* Copy overlapping region of screen cells */
    int min_cols = (term->cols < new_cols) ? term->cols : new_cols;
    int min_rows = (term->rows < new_rows) ? term->rows : new_rows;
    size_t copy_sz = (size_t)min_cols * sizeof(eazyterm_cell_t);
    for (int y = 0; y < min_rows; ++y) {
        eazyterm_cell_t *dst_pri = &new_primary[(size_t)y * (size_t)new_cols];
        eazyterm_cell_t *dst_alt = &new_alt[(size_t)y * (size_t)new_cols];
        EAZYTERM_MEMCPY(dst_pri, &term->primary_cells[(size_t)y * (size_t)term->cols], copy_sz);
        EAZYTERM_MEMCPY(dst_alt, &term->alt_cells[(size_t)y * (size_t)term->cols],     copy_sz);
        if (new_cols < term->cols && min_cols > 0) {
            if (dst_pri[min_cols - 1].attrs & EAZYTERM_ATTR_WIDE) dst_pri[min_cols - 1] = blank;
            if (dst_alt[min_cols - 1].attrs & EAZYTERM_ATTR_WIDE) dst_alt[min_cols - 1] = blank;
        }
    }

    /* Copy existing scrollback lines (linearized in chronological order) */
    int new_scrollback_count = 0;
    int new_scrollback_head = 0;
    if (max_scrollback > 0 && new_scroll && term->scrollback_count > 0 && term->scrollback_cells) {
        size_t total_scroll_cells = (size_t)new_cols * (size_t)max_scrollback;
        for (size_t i = 0; i < total_scroll_cells; ++i) {
            new_scroll[i] = blank;
        }

        int count = term->scrollback_count;
        if (count > max_scrollback) count = max_scrollback;
        for (int i = 0; i < count; ++i) {
            int old_slot = eazyterm_scrollback_slot(term, i);
            const eazyterm_cell_t *old_line = &term->scrollback_cells[(size_t)old_slot * (size_t)term->cols];
            eazyterm_cell_t *dst_line = &new_scroll[(size_t)i * (size_t)new_cols];
            EAZYTERM_MEMCPY(dst_line, old_line, copy_sz);
            if (new_cols < term->cols && min_cols > 0) {
                if (dst_line[min_cols - 1].attrs & EAZYTERM_ATTR_WIDE) dst_line[min_cols - 1] = blank;
            }
        }
        new_scrollback_count = count;
        new_scrollback_head = count % max_scrollback;
    }

    /* Fill tab stops */
    for (int c = 0; c < new_cols; ++c) {
        new_tabs[c] = (c % 8 == 0) ? 1 : 0;
    }

    /* Mark all dirty */
    for (int r = 0; r < new_rows; ++r) {
        new_dirty[r] = 1;
    }

    /* Free old buffer */
    EAZYTERM_FREE(term->buffer);

    /* Handle deferred wrap when horizontal width changes */
    if (term->wrap_pending && new_cols > term->cols && term->cursor_x == term->cols - 1) {
        term->cursor_x++;
        term->wrap_pending = false;
    } else if (new_cols != term->cols) {
        term->wrap_pending = false;
    }

    /* Update term */
    term->buffer = new_buf;
    term->buffer_size = new_buf_sz;
    term->cols = new_cols;
    term->rows = new_rows;
    term->primary_cells = new_primary;
    term->alt_cells = new_alt;
    term->active_cells = term->is_alt ? new_alt : new_primary;
    term->scrollback_cells = new_scroll;
    term->scrollback_count = new_scrollback_count;
    term->scrollback_head = new_scrollback_head;
    if (term->viewport_offset > new_scrollback_count) {
        term->viewport_offset = new_scrollback_count;
    }
    term->dirty = new_dirty;
    term->viewport_dirty = true;
    term->tab_stops = new_tabs;

    term->top_margin = 0;
    term->bottom_margin = new_rows - 1;

    eazyterm_clamp_cursor(term);
    return true;
}

void eazyterm_set_write_fn(eazyterm_t *term, eazyterm_write_fn fn, void *user_data) {
    if (term) {
        term->write_cb = fn;
        term->write_user_data = user_data;
    }
}

void eazyterm_write(eazyterm_t *term, const void *data, size_t len) {
    if (!term || !data || len == 0) return;

    const uint8_t *bytes = (const uint8_t *)data;
    for (size_t i = 0; i < len; ++i) {
        eazyterm_feed_byte(term, bytes[i]);
    }
}

int eazyterm_cols(const eazyterm_t *term) {
    return term ? term->cols : 0;
}

int eazyterm_rows(const eazyterm_t *term) {
    return term ? term->rows : 0;
}

const eazyterm_cell_t *eazyterm_cell(const eazyterm_t *term, int col, int row) {
    if (!term || col < 0 || col >= term->cols || row < 0 || row >= term->rows) {
        return NULL;
    }

    if (term->viewport_offset > 0 && !term->is_alt && term->scrollback_count > 0) {
        int logical = (term->scrollback_count - term->viewport_offset) + row;
        if (logical < term->scrollback_count) {
            int slot = eazyterm_scrollback_slot(term, logical);
            return &term->scrollback_cells[(size_t)slot * (size_t)term->cols + (size_t)col];
        } else {
            int live_row = logical - term->scrollback_count;
            return &term->active_cells[(size_t)live_row * (size_t)term->cols + (size_t)col];
        }
    }

    return &term->active_cells[(size_t)row * (size_t)term->cols + (size_t)col];
}

const eazyterm_cell_t *eazyterm_screen_cell(const eazyterm_t *term, int col, int row) {
    if (!term || col < 0 || col >= term->cols || row < 0 || row >= term->rows) {
        return NULL;
    }
    return &term->active_cells[(size_t)row * (size_t)term->cols + (size_t)col];
}

const eazyterm_cell_t *eazyterm_scrollback_cell(const eazyterm_t *term, int col, int scrollback_row) {
    if (!term || col < 0 || col >= term->cols ||
        scrollback_row < 0 || scrollback_row >= term->scrollback_count ||
        !term->scrollback_cells || term->max_scrollback <= 0) {
        return NULL;
    }
    int slot = eazyterm_scrollback_slot(term, scrollback_row);
    return &term->scrollback_cells[(size_t)slot * (size_t)term->cols + (size_t)col];
}

void eazyterm_cursor(const eazyterm_t *term, int *out_col, int *out_row, bool *out_visible) {
    if (!term) return;
    if (out_col) *out_col = term->cursor_x;

    if (term->viewport_offset > 0 && !term->is_alt) {
        int vrow = term->cursor_y + term->viewport_offset;
        if (out_row) *out_row = vrow;
        if (out_visible) {
            *out_visible = term->cursor_visible && (vrow >= 0 && vrow < term->rows);
        }
    } else {
        if (out_row) *out_row = term->cursor_y;
        if (out_visible) *out_visible = term->cursor_visible;
    }
}

void eazyterm_screen_cursor(const eazyterm_t *term, int *out_col, int *out_row, bool *out_visible) {
    if (!term) return;
    if (out_col) *out_col = term->cursor_x;
    if (out_row) *out_row = term->cursor_y;
    if (out_visible) *out_visible = term->cursor_visible;
}

int eazyterm_scrollback_count(const eazyterm_t *term) {
    return term ? term->scrollback_count : 0;
}

int eazyterm_scrollback_max(const eazyterm_t *term) {
    return term ? term->max_scrollback : 0;
}

void eazyterm_scrollback_clear(eazyterm_t *term) {
    if (!term) return;
    term->scrollback_count = 0;
    term->scrollback_head = 0;
    term->viewport_dirty = false;
    if (term->viewport_offset > 0) {
        term->viewport_offset = 0;
        for (int r = 0; r < term->rows; ++r) {
            term->dirty[r] = 1;
        }
    }
}

int eazyterm_viewport_offset(const eazyterm_t *term) {
    return (term && !term->is_alt) ? term->viewport_offset : 0;
}

void eazyterm_set_viewport_offset(eazyterm_t *term, int offset) {
    if (!term) return;
    if (term->is_alt || term->scrollback_count <= 0) {
        offset = 0;
    } else {
        if (offset < 0) offset = 0;
        if (offset > term->scrollback_count) offset = term->scrollback_count;
    }

    if (term->viewport_offset != offset) {
        term->viewport_offset = offset;
        term->viewport_dirty = (offset > 0);
        for (int r = 0; r < term->rows; ++r) {
            term->dirty[r] = 1;
        }
    }
}

void eazyterm_scroll_viewport(eazyterm_t *term, int delta) {
    if (!term) return;
    eazyterm_set_viewport_offset(term, eazyterm_sat_add(term->viewport_offset, delta));
}

bool eazyterm_row_is_dirty(const eazyterm_t *term, int row) {
    if (!term || row < 0 || row >= term->rows) return false;
    if (term->viewport_offset > 0 && !term->is_alt) {
        int logical = (term->scrollback_count - term->viewport_offset) + row;
        if (logical >= term->scrollback_count) {
            int live_row = logical - term->scrollback_count;
            if (live_row >= 0 && live_row < term->rows) {
                return term->dirty[live_row] != 0;
            }
            return false;
        }
        return term->viewport_dirty;
    }
    return term->dirty[row] != 0;
}

void eazyterm_clear_dirty(eazyterm_t *term) {
    if (!term) return;
    EAZYTERM_MEMSET(term->dirty, 0, (size_t)term->rows * sizeof(uint8_t));
    term->viewport_dirty = false;
}

const char *eazyterm_title(const eazyterm_t *term) {
    return term ? term->title : "";
}

eazyterm_cursor_shape_t eazyterm_cursor_shape(const eazyterm_t *term) {
    return term ? term->cursor_shape : EAZYTERM_CURSOR_BLOCK_BLINK;
}

bool eazyterm_bracketed_paste(const eazyterm_t *term) {
    return term ? term->bracketed_paste : false;
}

eazyterm_mouse_mode_t eazyterm_mouse_mode(const eazyterm_t *term) {
    return term ? term->mouse_mode : EAZYTERM_MOUSE_NONE;
}

bool eazyterm_mouse_sgr(const eazyterm_t *term) {
    return term ? term->mouse_sgr : false;
}

int eazyterm_format_mouse(const eazyterm_t *term, int button, int col, int row, bool pressed, char *out_buf, size_t out_sz) {
    if (!term || !out_buf || out_sz == 0) return 0;
    if (term->mouse_mode == EAZYTERM_MOUSE_NONE) return 0;

    if (button < 0) button = 0;
    if (col < 0) col = 0;
    if (row < 0) row = 0;

    if (term->mouse_mode == EAZYTERM_MOUSE_X10) {
        /* X10 (mode 9) reports button press only, without modifiers or SGR encoding */
        if (!pressed || out_sz < 7) return 0;
        int cb_code = button & 3;
        int cx = (col < 223) ? col + 1 + 32 : 255;
        int cy = (row < 223) ? row + 1 + 32 : 255;
        int n = snprintf(out_buf, out_sz, "\033[M%c%c%c", (char)(cb_code + 32), (char)cx, (char)cy);
        if (n < 0 || (size_t)n >= out_sz) {
            out_buf[0] = '\0';
            return 0;
        }
        return n;
    }

    if (term->mouse_sgr) {
        int col1 = (col < INT_MAX) ? col + 1 : INT_MAX;
        int row1 = (row < INT_MAX) ? row + 1 : INT_MAX;
        int n = snprintf(out_buf, out_sz, "\033[<%d;%d;%d%c",
                         button, col1, row1, pressed ? 'M' : 'm');
        if (n < 0 || (size_t)n >= out_sz) {
            out_buf[0] = '\0';
            return 0;
        }
        return n;
    } else {
        if (out_sz < 7) return 0;
        int cb_code = button;
        if (!pressed && (button & 0x40) == 0) {
            /* Legacy X10/normal release encodes button bits as 3 while preserving modifiers */
            cb_code = (button & ~3) | 3;
        }
        if (cb_code > 223) cb_code = 223;
        int cx = (col < 223) ? col + 1 + 32 : 255;
        int cy = (row < 223) ? row + 1 + 32 : 255;
        int n = snprintf(out_buf, out_sz, "\033[M%c%c%c", (char)(cb_code + 32), (char)cx, (char)cy);
        if (n < 0 || (size_t)n >= out_sz) {
            out_buf[0] = '\0';
            return 0;
        }
        return n;
    }
}

#endif /* EAZYTERM_IMPLEMENTATION */
