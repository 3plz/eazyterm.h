/*
 * omaterm.h - Dead-simple single-header ANSI / VT100 terminal emulation backend in C.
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
 *   In EXACTLY ONE C or C++ source file, define OMATERM_IMPLEMENTATION before including:
 *       #define OMATERM_IMPLEMENTATION
 *       #include "omaterm.h"
 *
 *   In other files, simply include "omaterm.h" as usual:
 *       #include "omaterm.h"
 *
 * LICENSE:
 * GNU GENERAL PUBLIC LICENSE
 *                        Version 2, June 1991
 *
 *  Copyright (C) 1989, 1991 Free Software Foundation, Inc.,
 *  51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA
 *  Everyone is permitted to copy and distribute verbatim copies
 *  of this license document, but changing it is not allowed.
 *
 *                             Preamble
 *
 *   The licenses for most software are designed to take away your
 * freedom to share and change it.  By contrast, the GNU General Public
 * License is intended to guarantee your freedom to share and change free
 * software--to make sure the software is free for all its users.  This
 * General Public License applies to most of the Free Software
 * Foundation's software and to any other program whose authors commit to
 * using it.  (Some other Free Software Foundation software is covered by
 * the GNU Lesser General Public License instead.)  You can apply it to
 * your programs, too.
 *
 *   When we speak of free software, we are referring to freedom, not
 * price.  Our General Public Licenses are designed to make sure that you
 * have the freedom to distribute copies of free software (and charge for
 * this service if you wish), that you receive source code or can get it
 * if you want it, that you can change the software or use pieces of it
 * in new free programs; and that you know you can do these things.
 *
 *   To protect your rights, we need to make restrictions that forbid
 * anyone to deny you these rights or to ask you to surrender the rights.
 * These restrictions translate to certain responsibilities for you if you
 * distribute copies of the software, or if you modify it.
 *
 *   For example, if you distribute copies of such a program, whether
 * gratis or for a fee, you must give the recipients all the rights that
 * you have.  You must make sure that they, too, receive or can get the
 * source code.  And you must show them these terms so they know their
 * rights.
 *
 *   We protect your rights with two steps: (1) copyright the software, and
 * (2) offer you this license which gives you legal permission to copy,
 * distribute and/or modify the software.
 *
 *   Also, for each author's protection and ours, we want to make certain
 * that everyone understands that there is no warranty for this free
 * software.  If the software is modified by someone else and passed on, we
 * want its recipients to know that what they have is not the original, so
 * that any problems introduced by others will not reflect on the original
 * authors' reputations.
 *
 *   Finally, any free program is threatened constantly by software
 * patents.  We wish to avoid the danger that redistributors of a free
 * program will individually obtain patent licenses, in effect making the
 * program proprietary.  To prevent this, we have made it clear that any
 * patent must be licensed for everyone's free use or not licensed at all.
 *
 *   The precise terms and conditions for copying, distribution and
 * modification follow.
 *
 *                     GNU GENERAL PUBLIC LICENSE
 *    TERMS AND CONDITIONS FOR COPYING, DISTRIBUTION AND MODIFICATION
 *
 *   0. This License applies to any program or other work which contains
 * a notice placed by the copyright holder saying it may be distributed
 * under the terms of this General Public License.  The "Program", below,
 * refers to any such program or work, and a "work based on the Program"
 * means either the Program or any derivative work under copyright law:
 * that is to say, a work containing the Program or a portion of it,
 * either verbatim or with modifications and/or translated into another
 * language.  (Hereinafter, translation is included without limitation in
 * the term "modification".)  Each licensee is addressed as "you".
 *
 * Activities other than copying, distribution and modification are not
 * covered by this License; they are outside its scope.  The act of
 * running the Program is not restricted, and the output from the Program
 * is covered only if its contents constitute a work based on the
 * Program (independent of having been made by running the Program).
 * Whether that is true depends on what the Program does.
 *
 *   1. You may copy and distribute verbatim copies of the Program's
 * source code as you receive it, in any medium, provided that you
 * conspicuously and appropriately publish on each copy an appropriate
 * copyright notice and disclaimer of warranty; keep intact all the
 * notices that refer to this License and to the absence of any warranty;
 * and give any other recipients of the Program a copy of this License
 * along with the Program.
 *
 * You may charge a fee for the physical act of transferring a copy, and
 * you may at your option offer warranty protection in exchange for a fee.
 *
 *   2. You may modify your copy or copies of the Program or any portion
 * of it, thus forming a work based on the Program, and copy and
 * distribute such modifications or work under the terms of Section 1
 * above, provided that you also meet all of these conditions:
 *
 *     a) You must cause the modified files to carry prominent notices
 *     stating that you changed the files and the date of any change.
 *
 *     b) You must cause any work that you distribute or publish, that in
 *     whole or in part contains or is derived from the Program or any
 *     part thereof, to be licensed as a whole at no charge to all third
 *     parties under the terms of this License.
 *
 *     c) If the modified program normally reads commands interactively
 *     when run, you must cause it, when started running for such
 *     interactive use in the most ordinary way, to print or display an
 *     announcement including an appropriate copyright notice and a
 *     notice that there is no warranty (or else, saying that you provide
 *     a warranty) and that users may redistribute the program under
 *     these conditions, and telling the user how to view a copy of this
 *     License.  (Exception: if the Program itself is interactive but
 *     does not normally print such an announcement, your work based on
 *     the Program is not required to print an announcement.)
 *
 * These requirements apply to the modified work as a whole.  If
 * identifiable sections of that work are not derived from the Program,
 * and can be reasonably considered independent and separate works in
 * themselves, then this License, and its terms, do not apply to those
 * sections when you distribute them as separate works.  But when you
 * distribute the same sections as part of a whole which is a work based
 * on the Program, the distribution of the whole must be on the terms of
 * this License, whose permissions for other licensees extend to the
 * entire whole, and thus to each and every part regardless of who wrote it.
 *
 * Thus, it is not the intent of this section to claim rights or contest
 * your rights to work written entirely by you; rather, the intent is to
 * exercise the right to control the distribution of derivative or
 * collective works based on the Program.
 *
 * In addition, mere aggregation of another work not based on the Program
 * with the Program (or with a work based on the Program) on a volume of
 * a storage or distribution medium does not bring the other work under
 * the scope of this License.
 *
 *   3. You may copy and distribute the Program (or a work based on it,
 * under Section 2) in object code or executable form under the terms of
 * Sections 1 and 2 above provided that you also do one of the following:
 *
 *     a) Accompany it with the complete corresponding machine-readable
 *     source code, which must be distributed under the terms of Sections
 *     1 and 2 above on a medium customarily used for software interchange; or,
 *
 *     b) Accompany it with a written offer, valid for at least three
 *     years, to give any third party, for a charge no more than your
 *     cost of physically performing source distribution, a complete
 *     machine-readable copy of the corresponding source code, to be
 *     distributed under the terms of Sections 1 and 2 above on a medium
 *     customarily used for software interchange; or,
 *
 *     c) Accompany it with the information you received as to the offer
 *     to distribute corresponding source code.  (This alternative is
 *     allowed only for noncommercial distribution and only if you
 *     received the program in object code or executable form with such
 *     an offer, in accord with Subsection b above.)
 *
 * The source code for a work means the preferred form of the work for
 * making modifications to it.  For an executable work, complete source
 * code means all the source code for all modules it contains, plus any
 * associated interface definition files, plus the scripts used to
 * control compilation and installation of the executable.  However, as a
 * special exception, the source code distributed need not include
 * anything that is normally distributed (in either source or binary
 * form) with the major components (compiler, kernel, and so on) of the
 * operating system on which the executable runs, unless that component
 * itself accompanies the executable.
 *
 * If distribution of executable or object code is made by offering
 * access to copy from a designated place, then offering equivalent
 * access to copy the source code from the same place counts as
 * distribution of the source code, even though third parties are not
 * compelled to copy the source along with the object code.
 *
 *   4. You may not copy, modify, sublicense, or distribute the Program
 * except as expressly provided under this License.  Any attempt
 * otherwise to copy, modify, sublicense or distribute the Program is
 * void, and will automatically terminate your rights under this License.
 * However, parties who have received copies, or rights, from you under
 * this License will not have their licenses terminated so long as such
 * parties remain in full compliance.
 *
 *   5. You are not required to accept this License, since you have not
 * signed it.  However, nothing else grants you permission to modify or
 * distribute the Program or its derivative works.  These actions are
 * prohibited by law if you do not accept this License.  Therefore, by
 * modifying or distributing the Program (or any work based on the
 * Program), you indicate your acceptance of this License to do so, and
 * all its terms and conditions for copying, distributing or modifying
 * the Program or works based on it.
 *
 *   6. Each time you redistribute the Program (or any work based on the
 * Program), the recipient automatically receives a license from the
 * original licensor to copy, distribute or modify the Program subject to
 * these terms and conditions.  You may not impose any further
 * restrictions on the recipients' exercise of the rights granted herein.
 * You are not responsible for enforcing compliance by third parties to
 * this License.
 *
 *   7. If, as a consequence of a court judgment or allegation of patent
 * infringement or for any other reason (not limited to patent issues),
 * conditions are imposed on you (whether by court order, agreement or
 * otherwise) that contradict the conditions of this License, they do not
 * excuse you from the conditions of this License.  If you cannot
 * distribute so as to satisfy simultaneously your obligations under this
 * License and any other pertinent obligations, then as a consequence you
 * may not distribute the Program at all.  For example, if a patent
 * license would not permit royalty-free redistribution of the Program by
 * all those who receive copies directly or indirectly through you, then
 * the only way you could satisfy both it and this License would be to
 * refrain entirely from distribution of the Program.
 *
 * If any portion of this section is held invalid or unenforceable under
 * any particular circumstance, the balance of the section is intended to
 * apply and the section as a whole is intended to apply in other
 * circumstances.
 *
 * It is not the purpose of this section to induce you to infringe any
 * patents or other property right claims or to contest validity of any
 * such claims; this section has the sole purpose of protecting the
 * integrity of the free software distribution system, which is
 * implemented by public license practices.  Many people have made
 * generous contributions to the wide range of software distributed
 * through that system in reliance on consistent application of that
 * system; it is up to the author/donor to decide if he or she is willing
 * to distribute software through any other system and a licensee cannot
 * impose that choice.
 *
 * This section is intended to make thoroughly clear what is believed to
 * be a consequence of the rest of this License.
 *
 *   8. If the distribution and/or use of the Program is restricted in
 * certain countries either by patents or by copyrighted interfaces, the
 * original copyright holder who places the Program under this License
 * may add an explicit geographical distribution limitation excluding
 * those countries, so that distribution is permitted only in or among
 * countries not thus excluded.  In such case, this License incorporates
 * the limitation as if written in the body of this License.
 *
 *   9. The Free Software Foundation may publish revised and/or new versions
 * of the General Public License from time to time.  Such new versions will
 * be similar in spirit to the present version, but may differ in detail to
 * address new problems or concerns.
 *
 * Each version is given a distinguishing version number.  If the Program
 * specifies a version number of this License which applies to it and "any
 * later version", you have the option of following the terms and conditions
 * either of that version or of any later version published by the Free
 * Software Foundation.  If the Program does not specify a version number of
 * this License, you may choose any version ever published by the Free Software
 * Foundation.
 *
 *   10. If you wish to incorporate parts of the Program into other free
 * programs whose distribution conditions are different, write to the author
 * to ask for permission.  For software which is copyrighted by the Free
 * Software Foundation, write to the Free Software Foundation; we sometimes
 * make exceptions for this.  Our decision will be guided by the two goals
 * of preserving the free status of all derivatives of our free software and
 * of promoting the sharing and reuse of software generally.
 *
 *                             NO WARRANTY
 *
 *   11. BECAUSE THE PROGRAM IS LICENSED FREE OF CHARGE, THERE IS NO WARRANTY
 * FOR THE PROGRAM, TO THE EXTENT PERMITTED BY APPLICABLE LAW.  EXCEPT WHEN
 * OTHERWISE STATED IN WRITING THE COPYRIGHT HOLDERS AND/OR OTHER PARTIES
 * PROVIDE THE PROGRAM "AS IS" WITHOUT WARRANTY OF ANY KIND, EITHER EXPRESSED
 * OR IMPLIED, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE.  THE ENTIRE RISK AS
 * TO THE QUALITY AND PERFORMANCE OF THE PROGRAM IS WITH YOU.  SHOULD THE
 * PROGRAM PROVE DEFECTIVE, YOU ASSUME THE COST OF ALL NECESSARY SERVICING,
 * REPAIR OR CORRECTION.
 *
 *   12. IN NO EVENT UNLESS REQUIRED BY APPLICABLE LAW OR AGREED TO IN WRITING
 * WILL ANY COPYRIGHT HOLDER, OR ANY OTHER PARTY WHO MAY MODIFY AND/OR
 * REDISTRIBUTE THE PROGRAM AS PERMITTED ABOVE, BE LIABLE TO YOU FOR DAMAGES,
 * INCLUDING ANY GENERAL, SPECIAL, INCIDENTAL OR CONSEQUENTIAL DAMAGES ARISING
 * OUT OF THE USE OR INABILITY TO USE THE PROGRAM (INCLUDING BUT NOT LIMITED
 * TO LOSS OF DATA OR DATA BEING RENDERED INACCURATE OR LOSSES SUSTAINED BY
 * YOU OR THIRD PARTIES OR A FAILURE OF THE PROGRAM TO OPERATE WITH ANY OTHER
 * PROGRAMS), EVEN IF SUCH HOLDER OR OTHER PARTY HAS BEEN ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGES.
 *
 *                      END OF TERMS AND CONDITIONS
 *
 *             How to Apply These Terms to Your New Programs
 *
 *   If you develop a new program, and you want it to be of the greatest
 * possible use to the public, the best way to achieve this is to make it
 * free software which everyone can redistribute and change under these terms.
 *
 *   To do so, attach the following notices to the program.  It is safest
 * to attach them to the start of each source file to most effectively
 * convey the exclusion of warranty; and each file should have at least
 * the "copyright" line and a pointer to where the full notice is found.
 *
 *     <one line to give the program's name and a brief idea of what it does.>
 *     Copyright (C) <year>  <name of author>
 *
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 *
 *     This program is distributed in the hope that it will be useful,
 *     but WITHOUT ANY WARRANTY; without even the implied warranty of
 *     MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *     GNU General Public License for more details.
 *
 *     You should have received a copy of the GNU General Public License along
 *     with this program; if not, write to the Free Software Foundation, Inc.,
 *     51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
 *
 * Also add information on how to contact you by electronic and paper mail.
 *
 * If the program is interactive, make it output a short notice like this
 * when it starts in an interactive mode:
 *
 *     Gnomovision version 69, Copyright (C) year name of author
 *     Gnomovision comes with ABSOLUTELY NO WARRANTY; for details type `show w'.
 *     This is free software, and you are welcome to redistribute it
 *     under certain conditions; type `show c' for details.
 *
 * The hypothetical commands `show w' and `show c' should show the appropriate
 * parts of the General Public License.  Of course, the commands you use may
 * be called something other than `show w' and `show c'; they could even be
 * mouse-clicks or menu items--whatever suits your program.
 *
 * You should also get your employer (if you work as a programmer) or your
 * school, if any, to sign a "copyright disclaimer" for the program, if
 * necessary.  Here is a sample; alter the names:
 *
 *   Yoyodyne, Inc., hereby disclaims all copyright interest in the program
 *   `Gnomovision' (which makes passes at compilers) written by James Hacker.
 *
 *   <signature of Ty Coon>, 1 April 1989
 *   Ty Coon, President of Vice
 *
 * This General Public License does not permit incorporating your program into
 * proprietary programs.  If your program is a subroutine library, you may
 * consider it more useful to permit linking proprietary applications with the
 * library.  If this is what you want to do, use the GNU Lesser General
 * Public License instead of this License.
 */

#ifndef OMATERM_H
#define OMATERM_H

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
    OMATERM_ATTR_BOLD       = 1 << 0,
    OMATERM_ATTR_DIM        = 1 << 1,
    OMATERM_ATTR_ITALIC     = 1 << 2,
    OMATERM_ATTR_UNDERLINE  = 1 << 3,
    OMATERM_ATTR_BLINK      = 1 << 4,
    OMATERM_ATTR_REVERSE    = 1 << 5,
    OMATERM_ATTR_HIDDEN     = 1 << 6,
    OMATERM_ATTR_STRIKE     = 1 << 7,
    OMATERM_ATTR_WIDE       = 1 << 8, /* Leading cell of 2-cell wide character */
    OMATERM_ATTR_WIDE_TAIL  = 1 << 9  /* Trailing cell of 2-cell wide character */
} omaterm_attr_t;

/* Cursor shapes (DECSCUSR \e[...q) */
typedef enum {
    OMATERM_CURSOR_BLOCK_BLINK      = 1,
    OMATERM_CURSOR_BLOCK_STEADY     = 2,
    OMATERM_CURSOR_UNDERLINE_BLINK  = 3,
    OMATERM_CURSOR_UNDERLINE_STEADY = 4,
    OMATERM_CURSOR_BAR_BLINK        = 5,
    OMATERM_CURSOR_BAR_STEADY       = 6
} omaterm_cursor_shape_t;

/* Mouse tracking modes */
typedef enum {
    OMATERM_MOUSE_NONE   = 0,
    OMATERM_MOUSE_NORMAL = 1, /* Mode 1000: button press and release */
    OMATERM_MOUSE_DRAG   = 2, /* Mode 1002: button-event motion tracking */
    OMATERM_MOUSE_ANY    = 3  /* Mode 1003: all motion tracking */
} omaterm_mouse_mode_t;

/*
 * Color packing format (uint32_t):
 *   0x00000000 - Default color (renderer decides how to draw default text/background)
 *   0x010000XX - 256 / ANSI palette index (XX = 0..255)
 *   0x02RRGGBB - 24-bit RGB TrueColor
 */
typedef uint32_t omaterm_color_t;

#define OMATERM_COLOR_DEFAULT            ((omaterm_color_t)0x00000000)
#define OMATERM_COLOR_PALETTE(idx)       ((omaterm_color_t)(0x01000000 | ((uint32_t)(idx) & 0xFF)))
#define OMATERM_COLOR_RGB(r, g, b)       ((omaterm_color_t)(0x02000000 | (((uint32_t)(r) & 0xFF) << 16) | (((uint32_t)(g) & 0xFF) << 8) | ((uint32_t)(b) & 0xFF)))

#define OMATERM_COLOR_IS_DEFAULT(c)      (((c) & 0xFF000000) == 0x00000000)
#define OMATERM_COLOR_IS_PALETTE(c)      (((c) & 0xFF000000) == 0x01000000)
#define OMATERM_COLOR_IS_RGB(c)          (((c) & 0xFF000000) == 0x02000000)

#define OMATERM_COLOR_GET_PALETTE(c)     ((uint8_t)((c) & 0xFF))
#define OMATERM_COLOR_GET_R(c)           ((uint8_t)(((c) >> 16) & 0xFF))
#define OMATERM_COLOR_GET_G(c)           ((uint8_t)(((c) >> 8) & 0xFF))
#define OMATERM_COLOR_GET_B(c)           ((uint8_t)((c) & 0xFF))

/* A single terminal cell */
typedef struct {
    uint32_t codepoint;       /* Unicode codepoint (UTF-32) */
    omaterm_color_t fg;       /* Foreground color */
    omaterm_color_t bg;       /* Background color */
    uint16_t attrs;           /* Bitmask of omaterm_attr_t */
} omaterm_cell_t;

/* Callback signature for terminal replies sent back to host/PTY (e.g. CPR or DA) */
typedef void (*omaterm_write_fn)(const char *data, size_t len, void *user_data);

/* Terminal emulator state struct */
typedef struct omaterm {
    int cols;
    int rows;

    /* Screen buffers */
    omaterm_cell_t *primary_cells;
    omaterm_cell_t *alt_cells;
    omaterm_cell_t *active_cells;
    bool is_alt;

    /* Scrollback buffer (Primary screen only) */
    omaterm_cell_t *scrollback_cells;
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
    omaterm_color_t cur_fg;
    omaterm_color_t cur_bg;
    uint16_t cur_attrs;

    /* Saved cursor (primary) */
    int saved_x;
    int saved_y;
    omaterm_color_t saved_fg;
    omaterm_color_t saved_bg;
    uint16_t saved_attrs;

    /* Saved cursor (alternate) */
    int alt_saved_x;
    int alt_saved_y;
    omaterm_color_t alt_saved_fg;
    omaterm_color_t alt_saved_bg;
    uint16_t alt_saved_attrs;

    /* Dirty tracking (one byte per row) */
    uint8_t *dirty;

    /* Tab stops (one byte per column) */
    uint8_t *tab_stops;

    /* Host response callback */
    omaterm_write_fn write_cb;
    void *write_user_data;

    /* Window title (OSC 0/2) */
    char title[256];
    size_t title_len;

    /* UTF-8 decoder state */
    uint32_t utf8_codepoint;
    int utf8_state;

    /* DEC ANSI FSM state */
    int fsm_state;
    int params[16];
    int num_params;
    bool has_param;
    char prefix;
    char intermediate;
    char osc_buf[256];
    size_t osc_len;

    /* Cursor shape & modes */
    omaterm_cursor_shape_t cursor_shape;
    bool bracketed_paste;
    omaterm_mouse_mode_t mouse_mode;
    bool mouse_sgr;

    /* Allocation info */
    void *buffer;
    size_t buffer_size;
    bool allocated_internally;
} omaterm_t;

/* --------------------------------------------------------------------------
 * Public API
 * -------------------------------------------------------------------------- */

/* Default scrollback capacity in lines */
#ifndef OMATERM_DEFAULT_SCROLLBACK
#define OMATERM_DEFAULT_SCROLLBACK 1000
#endif

/*
 * Returns the exact memory size in bytes required for omaterm buffers
 * for the specified dimensions (cols x rows) with default scrollback.
 */
size_t omaterm_buffer_size(int cols, int rows);

/*
 * Returns the exact memory size in bytes required for omaterm buffers
 * for the specified dimensions (cols x rows) and explicit max_scrollback lines.
 */
size_t omaterm_buffer_size_ex(int cols, int rows, int max_scrollback);

/*
 * Initializes an omaterm instance using a caller-provided memory block
 * with default scrollback capacity (OMATERM_DEFAULT_SCROLLBACK).
 * 'memory' must point to at least omaterm_buffer_size(cols, rows) bytes.
 * Returns true on success, false on invalid parameters or insufficient buffer.
 */
bool omaterm_init(omaterm_t *term, int cols, int rows, void *memory, size_t mem_size);

/*
 * Initializes an omaterm instance using a caller-provided memory block
 * with explicit max_scrollback capacity in lines.
 * 'memory' must point to at least omaterm_buffer_size_ex(cols, rows, max_scrollback) bytes.
 * Returns true on success, false on invalid parameters or insufficient buffer.
 */
bool omaterm_init_ex(omaterm_t *term, int cols, int rows, int max_scrollback, void *memory, size_t mem_size);

/*
 * Creates an omaterm instance dynamically using OMATERM_MALLOC
 * with default scrollback capacity (OMATERM_DEFAULT_SCROLLBACK).
 * Returns NULL on allocation failure.
 */
omaterm_t *omaterm_create(int cols, int rows);

/*
 * Creates an omaterm instance dynamically using OMATERM_MALLOC
 * with explicit max_scrollback capacity in lines.
 * Returns NULL on allocation failure.
 */
omaterm_t *omaterm_create_ex(int cols, int rows, int max_scrollback);

/*
 * Frees an omaterm instance created with omaterm_create() or omaterm_create_ex().
 */
void omaterm_destroy(omaterm_t *term);

/*
 * Resizes the terminal grid to new dimensions (cols x rows).
 * Supported for instances created with omaterm_create() or omaterm_create_ex().
 * Returns true on success.
 */
bool omaterm_resize(omaterm_t *term, int new_cols, int new_rows);

/*
 * Resets the terminal state (cursor, colors, screen contents, margins, scrollback).
 */
void omaterm_reset(omaterm_t *term);

/*
 * Sets a callback to receive terminal replies (e.g. Cursor Position Report \e[6n).
 */
void omaterm_set_write_fn(omaterm_t *term, omaterm_write_fn fn, void *user_data);

/*
 * Feeds a chunk of raw input bytes (from PTY, network, or pipe) into the terminal.
 */
void omaterm_write(omaterm_t *term, const void *data, size_t len);

/*
 * Terminal dimensions
 */
int omaterm_cols(const omaterm_t *term);
int omaterm_rows(const omaterm_t *term);

/*
 * Returns a pointer to the cell at (col, row) in the current viewport
 * (taking viewport_offset scrollback into account).
 * Returns NULL if coordinates are out of bounds.
 */
const omaterm_cell_t *omaterm_cell(const omaterm_t *term, int col, int row);

/*
 * Returns a pointer to the cell at (col, row) on the active live screen,
 * ignoring viewport scrollback offset.
 * Returns NULL if coordinates are out of bounds.
 */
const omaterm_cell_t *omaterm_screen_cell(const omaterm_t *term, int col, int row);

/*
 * Returns a pointer to a cell in the scrollback history buffer.
 * scrollback_row ranges from 0 (oldest line) to omaterm_scrollback_count(term) - 1 (newest line).
 * Returns NULL if coordinates or row are out of bounds.
 */
const omaterm_cell_t *omaterm_scrollback_cell(const omaterm_t *term, int col, int scrollback_row);

/*
 * Queries cursor coordinates (0-indexed) and visibility in the current viewport.
 * If the live cursor is scrolled below the bottom of the viewport, out_visible will be false.
 */
void omaterm_cursor(const omaterm_t *term, int *out_col, int *out_row, bool *out_visible);

/*
 * Queries cursor coordinates (0-indexed) and visibility on the live screen directly.
 */
void omaterm_screen_cursor(const omaterm_t *term, int *out_col, int *out_row, bool *out_visible);

/*
 * Scrollback queries & navigation:
 */

/* Returns the number of lines currently stored in scrollback history */
int omaterm_scrollback_count(const omaterm_t *term);

/* Returns the maximum capacity of scrollback history lines */
int omaterm_scrollback_max(const omaterm_t *term);

/* Clears all scrollback history and resets viewport offset to 0 */
void omaterm_scrollback_clear(omaterm_t *term);

/* Current viewport offset: 0 = live screen, >0 = scrolled up into history */
int omaterm_viewport_offset(const omaterm_t *term);

/* Sets the viewport scroll offset (clamped to [0, omaterm_scrollback_count(term)]) */
void omaterm_set_viewport_offset(omaterm_t *term, int offset);

/*
 * Adjusts the viewport offset by delta lines.
 * Positive delta scrolls up into history; negative delta scrolls down towards the live screen.
 */
void omaterm_scroll_viewport(omaterm_t *term, int delta);

/*
 * Damage tracking:
 * Query if a row has been modified since the last omaterm_clear_dirty() call.
 */
bool omaterm_row_is_dirty(const omaterm_t *term, int row);
void omaterm_clear_dirty(omaterm_t *term);

/*
 * Returns the current window title (set via OSC 0 or 2), or an empty string.
 */
const char *omaterm_title(const omaterm_t *term);

/*
 * Returns the display column width of a Unicode codepoint (0, 1, or 2).
 */
int omaterm_wcwidth(uint32_t codepoint);

/*
 * Returns the active cursor shape (DECSCUSR \e[...q).
 */
omaterm_cursor_shape_t omaterm_cursor_shape(const omaterm_t *term);

/*
 * Returns true if bracketed paste mode is active (?2004h).
 */
bool omaterm_bracketed_paste(const omaterm_t *term);

/*
 * Mouse tracking queries (?1000h, ?1002h, ?1003h, ?1006h).
 */
omaterm_mouse_mode_t omaterm_mouse_mode(const omaterm_t *term);
bool omaterm_mouse_sgr(const omaterm_t *term);

/*
 * Formats a mouse event into out_buf (returns number of bytes written).
 */
int omaterm_format_mouse(const omaterm_t *term, int button, int col, int row, bool pressed, char *out_buf, size_t out_sz);

#ifdef __cplusplus
}
#endif

#endif /* OMATERM_H */

/* ==========================================================================
 * IMPLEMENTATION
 * ========================================================================== */
#ifdef OMATERM_IMPLEMENTATION

#ifndef OMATERM_MALLOC
#include <stdlib.h>
#define OMATERM_MALLOC(sz) malloc(sz)
#define OMATERM_FREE(ptr)  free(ptr)
#endif

#ifndef OMATERM_MEMCPY
#include <string.h>
#define OMATERM_MEMCPY(dst, src, sz) memcpy(dst, src, sz)
#define OMATERM_MEMSET(dst, val, sz) memset(dst, val, sz)
#define OMATERM_MEMMOVE(dst, src, sz) memmove(dst, src, sz)
#endif

#include <stdio.h>

/* Parser FSM States (Paul Williams DEC ANSI state machine) */
enum {
    OMATERM_STATE_GROUND = 0,
    OMATERM_STATE_ESCAPE,
    OMATERM_STATE_ESCAPE_INTERMEDIATE,
    OMATERM_STATE_CSI_ENTRY,
    OMATERM_STATE_CSI_PARAM,
    OMATERM_STATE_CSI_INTERMEDIATE,
    OMATERM_STATE_CSI_IGNORE,
    OMATERM_STATE_OSC_STRING
};

/* --------------------------------------------------------------------------
 * Internal Helper Functions
 * -------------------------------------------------------------------------- */

static omaterm_cell_t omaterm_make_blank_cell(const omaterm_t *term) {
    omaterm_cell_t cell;
    cell.codepoint = ' ';
    cell.fg = term->cur_fg;
    cell.bg = term->cur_bg;
    cell.attrs = 0;
    return cell;
}

static void omaterm_clear_line_range(omaterm_t *term, int row, int start_col, int end_col) {
    if (row < 0 || row >= term->rows) return;
    if (start_col < 0) start_col = 0;
    if (end_col >= term->cols) end_col = term->cols - 1;
    if (start_col > end_col) return;

    omaterm_cell_t blank = omaterm_make_blank_cell(term);
    omaterm_cell_t *line = &term->active_cells[row * term->cols];
    for (int x = start_col; x <= end_col; ++x) {
        line[x] = blank;
    }
    term->dirty[row] = 1;
}

static void omaterm_push_scrollback(omaterm_t *term, const omaterm_cell_t *line) {
    if (!term || term->max_scrollback <= 0 || !term->scrollback_cells || !line) {
        return;
    }

    size_t line_sz = (size_t)term->cols * sizeof(omaterm_cell_t);
    omaterm_cell_t *dst = &term->scrollback_cells[(size_t)term->scrollback_head * (size_t)term->cols];
    OMATERM_MEMCPY(dst, line, line_sz);

    term->scrollback_head = (term->scrollback_head + 1) % term->max_scrollback;
    if (term->scrollback_count < term->max_scrollback) {
        term->scrollback_count++;
    }

    /* If user is scrolled back into history, keep the view pinned to the same content */
    if (term->viewport_offset > 0 && term->viewport_offset < term->max_scrollback) {
        term->viewport_offset++;
    }
}

static void omaterm_scroll_up(omaterm_t *term, int count, bool to_scrollback) {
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
            omaterm_push_scrollback(term, &term->active_cells[(size_t)i * (size_t)term->cols]);
        }
    }

    int lines_to_move = total_lines - count;

    omaterm_cell_t *grid = term->active_cells;
    if (lines_to_move > 0) {
        OMATERM_MEMMOVE(&grid[top * term->cols],
                        &grid[(top + count) * term->cols],
                        (size_t)lines_to_move * (size_t)term->cols * sizeof(omaterm_cell_t));
    }

    for (int y = bot - count + 1; y <= bot; ++y) {
        omaterm_clear_line_range(term, y, 0, term->cols - 1);
    }
    for (int y = top; y <= bot; ++y) {
        term->dirty[y] = 1;
    }
}

static void omaterm_scroll_down(omaterm_t *term, int count) {
    if (count <= 0) return;
    int top = term->top_margin;
    int bot = term->bottom_margin;
    if (top > bot) return;

    int total_lines = bot - top + 1;
    if (count > total_lines) count = total_lines;
    int lines_to_move = total_lines - count;

    omaterm_cell_t *grid = term->active_cells;
    if (lines_to_move > 0) {
        OMATERM_MEMMOVE(&grid[(top + count) * term->cols],
                        &grid[top * term->cols],
                        (size_t)lines_to_move * (size_t)term->cols * sizeof(omaterm_cell_t));
    }

    for (int y = top; y < top + count; ++y) {
        omaterm_clear_line_range(term, y, 0, term->cols - 1);
    }
    for (int y = top; y <= bot; ++y) {
        term->dirty[y] = 1;
    }
}

static void omaterm_clamp_cursor(omaterm_t *term) {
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

static void omaterm_save_cursor(omaterm_t *term) {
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

static void omaterm_restore_cursor(omaterm_t *term) {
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
    omaterm_clamp_cursor(term);
}

static void omaterm_switch_screen(omaterm_t *term, bool alt) {
    if (term->is_alt == alt) return;

    if (alt) {
        /* Save cursor on primary screen before switching */
        omaterm_save_cursor(term);

        term->is_alt = true;
        term->active_cells = term->alt_cells;
        term->viewport_offset = 0;

        /* Clear alternate buffer on switch */
        omaterm_cell_t blank = omaterm_make_blank_cell(term);
        size_t total = (size_t)term->cols * (size_t)term->rows;
        for (size_t i = 0; i < total; ++i) {
            term->alt_cells[i] = blank;
        }
        term->cursor_x = 0;
        term->cursor_y = 0;
        term->wrap_pending = false;
    } else {
        term->is_alt = false;
        term->active_cells = term->primary_cells;
        term->viewport_offset = 0;

        /* Restore cursor on primary screen */
        omaterm_restore_cursor(term);
    }

    for (int y = 0; y < term->rows; ++y) {
        term->dirty[y] = 1;
    }
}

/* --------------------------------------------------------------------------
 * Unicode Character Width (Markus Kuhn / Unicode ranges)
 * -------------------------------------------------------------------------- */

struct omaterm_interval {
    uint32_t first;
    uint32_t last;
};

static int omaterm_in_interval(uint32_t ucs, const struct omaterm_interval *table, size_t max_idx) {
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

int omaterm_wcwidth(uint32_t ucs) {
    /* Sorted list of non-overlapping intervals of zero-width / combining characters */
    static const struct omaterm_interval combining[] = {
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
    static const struct omaterm_interval wide[] = {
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

    if (omaterm_in_interval(ucs, combining, sizeof(combining)/sizeof(combining[0]) - 1)) {
        return 0;
    }

    if (omaterm_in_interval(ucs, wide, sizeof(wide)/sizeof(wide[0]) - 1)) {
        return 2;
    }

    return 1;
}

/* --------------------------------------------------------------------------
 * Printing Codepoints
 * -------------------------------------------------------------------------- */

static void omaterm_print_char(omaterm_t *term, uint32_t codepoint) {
    int w = omaterm_wcwidth(codepoint);
    if (w == 0) {
        return; /* Zero-width combining mark: keep cell layout intact */
    }

    /* If 2-cell wide character lands on last column, wrap early because it cannot fit */
    if (w == 2 && term->cursor_x == term->cols - 1) {
        int idx = term->cursor_y * term->cols + term->cursor_x;
        term->active_cells[idx] = omaterm_make_blank_cell(term);
        term->dirty[term->cursor_y] = 1;

        term->cursor_x = 0;
        if (term->cursor_y == term->bottom_margin) {
            omaterm_scroll_up(term, 1, true);
        } else if (term->cursor_y < term->rows - 1) {
            term->cursor_y++;
        }
        term->wrap_pending = false;
    }

    if (term->wrap_pending && term->autowrap) {
        term->cursor_x = 0;
        if (term->cursor_y == term->bottom_margin) {
            omaterm_scroll_up(term, 1, true);
        } else if (term->cursor_y < term->rows - 1) {
            term->cursor_y++;
        }
        term->wrap_pending = false;
    }

    omaterm_clamp_cursor(term);

    int idx = term->cursor_y * term->cols + term->cursor_x;

    if (w == 2) {
        /* Lead cell */
        term->active_cells[idx].codepoint = codepoint;
        term->active_cells[idx].fg = term->cur_fg;
        term->active_cells[idx].bg = term->cur_bg;
        term->active_cells[idx].attrs = term->cur_attrs | OMATERM_ATTR_WIDE;

        /* Tail continuation cell */
        if (term->cursor_x + 1 < term->cols) {
            term->active_cells[idx + 1].codepoint = 0;
            term->active_cells[idx + 1].fg = term->cur_fg;
            term->active_cells[idx + 1].bg = term->cur_bg;
            term->active_cells[idx + 1].attrs = term->cur_attrs | OMATERM_ATTR_WIDE_TAIL;
        }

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
        /* Normal 1-cell character */
        term->active_cells[idx].codepoint = codepoint;
        term->active_cells[idx].fg = term->cur_fg;
        term->active_cells[idx].bg = term->cur_bg;
        term->active_cells[idx].attrs = term->cur_attrs;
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

static void omaterm_execute_c0(omaterm_t *term, uint8_t byte) {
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
                omaterm_scroll_up(term, 1, true);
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

static void omaterm_dispatch_sgr(omaterm_t *term) {
    if (term->num_params == 0) {
        /* Default \e[m resets everything */
        term->cur_fg = OMATERM_COLOR_DEFAULT;
        term->cur_bg = OMATERM_COLOR_DEFAULT;
        term->cur_attrs = 0;
        return;
    }

    for (int i = 0; i < term->num_params; ++i) {
        int p = term->params[i];
        switch (p) {
            case 0:
                term->cur_fg = OMATERM_COLOR_DEFAULT;
                term->cur_bg = OMATERM_COLOR_DEFAULT;
                term->cur_attrs = 0;
                break;
            case 1: term->cur_attrs |= OMATERM_ATTR_BOLD; break;
            case 2: term->cur_attrs |= OMATERM_ATTR_DIM; break;
            case 3: term->cur_attrs |= OMATERM_ATTR_ITALIC; break;
            case 4: term->cur_attrs |= OMATERM_ATTR_UNDERLINE; break;
            case 5: term->cur_attrs |= OMATERM_ATTR_BLINK; break;
            case 7: term->cur_attrs |= OMATERM_ATTR_REVERSE; break;
            case 8: term->cur_attrs |= OMATERM_ATTR_HIDDEN; break;
            case 9: term->cur_attrs |= OMATERM_ATTR_STRIKE; break;

            case 21: /* Fallthrough: double underline / normal bold */
            case 22: term->cur_attrs &= (uint16_t)~(OMATERM_ATTR_BOLD | OMATERM_ATTR_DIM); break;
            case 23: term->cur_attrs &= (uint16_t)~OMATERM_ATTR_ITALIC; break;
            case 24: term->cur_attrs &= (uint16_t)~OMATERM_ATTR_UNDERLINE; break;
            case 25: term->cur_attrs &= (uint16_t)~OMATERM_ATTR_BLINK; break;
            case 27: term->cur_attrs &= (uint16_t)~OMATERM_ATTR_REVERSE; break;
            case 28: term->cur_attrs &= (uint16_t)~OMATERM_ATTR_HIDDEN; break;
            case 29: term->cur_attrs &= (uint16_t)~OMATERM_ATTR_STRIKE; break;

            /* 16 Standard Foreground Colors */
            case 30: case 31: case 32: case 33:
            case 34: case 35: case 36: case 37:
                term->cur_fg = OMATERM_COLOR_PALETTE(p - 30);
                break;
            case 38: /* Extended FG (256 or TrueColor) */
                if (i + 2 < term->num_params && term->params[i + 1] == 5) {
                    /* 38;5;idx */
                    term->cur_fg = OMATERM_COLOR_PALETTE(term->params[i + 2]);
                    i += 2;
                } else if (i + 4 < term->num_params && term->params[i + 1] == 2) {
                    /* 38;2;r;g;b */
                    term->cur_fg = OMATERM_COLOR_RGB(term->params[i + 2], term->params[i + 3], term->params[i + 4]);
                    i += 4;
                }
                break;
            case 39:
                term->cur_fg = OMATERM_COLOR_DEFAULT;
                break;

            /* 16 Standard Background Colors */
            case 40: case 41: case 42: case 43:
            case 44: case 45: case 46: case 47:
                term->cur_bg = OMATERM_COLOR_PALETTE(p - 40);
                break;
            case 48: /* Extended BG (256 or TrueColor) */
                if (i + 2 < term->num_params && term->params[i + 1] == 5) {
                    /* 48;5;idx */
                    term->cur_bg = OMATERM_COLOR_PALETTE(term->params[i + 2]);
                    i += 2;
                } else if (i + 4 < term->num_params && term->params[i + 1] == 2) {
                    /* 48;2;r;g;b */
                    term->cur_bg = OMATERM_COLOR_RGB(term->params[i + 2], term->params[i + 3], term->params[i + 4]);
                    i += 4;
                }
                break;
            case 49:
                term->cur_bg = OMATERM_COLOR_DEFAULT;
                break;

            /* Bright / High-Intensity Foreground (8..15) */
            case 90: case 91: case 92: case 93:
            case 94: case 95: case 96: case 97:
                term->cur_fg = OMATERM_COLOR_PALETTE(p - 90 + 8);
                break;

            /* Bright / High-Intensity Background (8..15) */
            case 100: case 101: case 102: case 103:
            case 104: case 105: case 106: case 107:
                term->cur_bg = OMATERM_COLOR_PALETTE(p - 100 + 8);
                break;

            default:
                break;
        }
    }
}

/* --------------------------------------------------------------------------
 * CSI Dispatcher (\e[...)
 * -------------------------------------------------------------------------- */

static int omaterm_get_param(const omaterm_t *term, int index, int def_val) {
    if (index >= term->num_params || term->params[index] <= 0) {
        return def_val;
    }
    return term->params[index];
}

static void omaterm_dispatch_csi(omaterm_t *term, char final_char) {
    term->wrap_pending = false;

    if (term->prefix == '?') {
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
                case 47:
                case 1047:
                case 1049: /* Alternate Screen Buffer */
                    omaterm_switch_screen(term, enable);
                    break;
                case 1048: /* Save / Restore Cursor */
                    if (enable) {
                        omaterm_save_cursor(term);
                    } else {
                        omaterm_restore_cursor(term);
                    }
                    break;
                case 1000: /* Normal Mouse Tracking */
                    term->mouse_mode = enable ? OMATERM_MOUSE_NORMAL : OMATERM_MOUSE_NONE;
                    break;
                case 1002: /* Button-Event Motion Tracking */
                    term->mouse_mode = enable ? OMATERM_MOUSE_DRAG : OMATERM_MOUSE_NONE;
                    break;
                case 1003: /* All Motion Tracking */
                    term->mouse_mode = enable ? OMATERM_MOUSE_ANY : OMATERM_MOUSE_NONE;
                    break;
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

    switch (final_char) {
        case 'A': { /* CUU: Cursor Up */
            int n = omaterm_get_param(term, 0, 1);
            term->cursor_y -= n;
            omaterm_clamp_cursor(term);
            break;
        }
        case 'B': { /* CUD: Cursor Down */
            int n = omaterm_get_param(term, 0, 1);
            term->cursor_y += n;
            omaterm_clamp_cursor(term);
            break;
        }
        case 'C': { /* CUF: Cursor Forward */
            int n = omaterm_get_param(term, 0, 1);
            term->cursor_x += n;
            omaterm_clamp_cursor(term);
            break;
        }
        case 'D': { /* CUB: Cursor Back */
            int n = omaterm_get_param(term, 0, 1);
            term->cursor_x -= n;
            omaterm_clamp_cursor(term);
            break;
        }
        case 'E': { /* CNL: Cursor Next Line */
            int n = omaterm_get_param(term, 0, 1);
            term->cursor_x = 0;
            term->cursor_y += n;
            omaterm_clamp_cursor(term);
            break;
        }
        case 'F': { /* CPL: Cursor Previous Line */
            int n = omaterm_get_param(term, 0, 1);
            term->cursor_x = 0;
            term->cursor_y -= n;
            omaterm_clamp_cursor(term);
            break;
        }
        case 'G':
        case '`': { /* CHA / HPA: Cursor Character Absolute */
            int col = omaterm_get_param(term, 0, 1) - 1;
            term->cursor_x = col;
            omaterm_clamp_cursor(term);
            break;
        }
        case 'H':
        case 'f': { /* CUP / HVP: Cursor Position */
            int r = omaterm_get_param(term, 0, 1) - 1;
            int c = omaterm_get_param(term, 1, 1) - 1;
            if (term->origin_mode) {
                term->cursor_y = term->top_margin + r;
            } else {
                term->cursor_y = r;
            }
            term->cursor_x = c;
            omaterm_clamp_cursor(term);
            break;
        }
        case 'J': { /* ED: Erase in Display */
            int mode = (term->num_params > 0) ? term->params[0] : 0;
            if (mode == 0) {
                /* Cursor to end of screen */
                omaterm_clear_line_range(term, term->cursor_y, term->cursor_x, term->cols - 1);
                for (int y = term->cursor_y + 1; y < term->rows; ++y) {
                    omaterm_clear_line_range(term, y, 0, term->cols - 1);
                }
            } else if (mode == 1) {
                /* Start of screen to cursor */
                for (int y = 0; y < term->cursor_y; ++y) {
                    omaterm_clear_line_range(term, y, 0, term->cols - 1);
                }
                omaterm_clear_line_range(term, term->cursor_y, 0, term->cursor_x);
            } else if (mode == 2) {
                /* Entire screen */
                for (int y = 0; y < term->rows; ++y) {
                    omaterm_clear_line_range(term, y, 0, term->cols - 1);
                }
            } else if (mode == 3) {
                /* Entire screen + scrollback buffer (xterm extension) */
                for (int y = 0; y < term->rows; ++y) {
                    omaterm_clear_line_range(term, y, 0, term->cols - 1);
                }
                omaterm_scrollback_clear(term);
            }
            break;
        }
        case 'K': { /* EL: Erase in Line */
            int mode = (term->num_params > 0) ? term->params[0] : 0;
            if (mode == 0) {
                omaterm_clear_line_range(term, term->cursor_y, term->cursor_x, term->cols - 1);
            } else if (mode == 1) {
                omaterm_clear_line_range(term, term->cursor_y, 0, term->cursor_x);
            } else if (mode == 2) {
                omaterm_clear_line_range(term, term->cursor_y, 0, term->cols - 1);
            }
            break;
        }
        case 'L': { /* IL: Insert Lines */
            if (term->cursor_y >= term->top_margin && term->cursor_y <= term->bottom_margin) {
                int old_top = term->top_margin;
                term->top_margin = term->cursor_y;
                int n = omaterm_get_param(term, 0, 1);
                omaterm_scroll_down(term, n);
                term->top_margin = old_top;
            }
            break;
        }
        case 'M': { /* DL: Delete Lines */
            if (term->cursor_y >= term->top_margin && term->cursor_y <= term->bottom_margin) {
                int old_top = term->top_margin;
                term->top_margin = term->cursor_y;
                int n = omaterm_get_param(term, 0, 1);
                omaterm_scroll_up(term, n, false);
                term->top_margin = old_top;
            }
            break;
        }
        case 'P': { /* DCH: Delete Characters */
            int n = omaterm_get_param(term, 0, 1);
            if (n > term->cols - term->cursor_x) n = term->cols - term->cursor_x;
            int count = term->cols - term->cursor_x - n;
            omaterm_cell_t *line = &term->active_cells[term->cursor_y * term->cols];
            if (count > 0) {
                OMATERM_MEMMOVE(&line[term->cursor_x], &line[term->cursor_x + n], (size_t)count * sizeof(omaterm_cell_t));
            }
            omaterm_clear_line_range(term, term->cursor_y, term->cols - n, term->cols - 1);
            break;
        }
        case '@': { /* ICH: Insert Characters */
            int n = omaterm_get_param(term, 0, 1);
            if (n > term->cols - term->cursor_x) n = term->cols - term->cursor_x;
            int count = term->cols - term->cursor_x - n;
            omaterm_cell_t *line = &term->active_cells[term->cursor_y * term->cols];
            if (count > 0) {
                OMATERM_MEMMOVE(&line[term->cursor_x + n], &line[term->cursor_x], (size_t)count * sizeof(omaterm_cell_t));
            }
            omaterm_clear_line_range(term, term->cursor_y, term->cursor_x, term->cursor_x + n - 1);
            break;
        }
        case 'X': { /* ECH: Erase Characters */
            int n = omaterm_get_param(term, 0, 1);
            omaterm_clear_line_range(term, term->cursor_y, term->cursor_x, term->cursor_x + n - 1);
            break;
        }
        case 'S': { /* SU: Scroll Up */
            int n = omaterm_get_param(term, 0, 1);
            omaterm_scroll_up(term, n, true);
            break;
        }
        case 'T': { /* SD: Scroll Down */
            int n = omaterm_get_param(term, 0, 1);
            omaterm_scroll_down(term, n);
            break;
        }
        case 'd': { /* VPA: Line Position Absolute */
            int row = omaterm_get_param(term, 0, 1) - 1;
            term->cursor_y = row;
            omaterm_clamp_cursor(term);
            break;
        }
        case 'm': { /* SGR: Select Graphic Rendition */
            omaterm_dispatch_sgr(term);
            break;
        }
        case 'r': { /* DECSTBM: Set Top and Bottom Margins */
            int top = (term->num_params > 0 && term->params[0] > 0) ? term->params[0] - 1 : 0;
            int bot = (term->num_params > 1 && term->params[1] > 0) ? term->params[1] - 1 : term->rows - 1;
            if (top < 0) top = 0;
            if (bot >= term->rows) bot = term->rows - 1;
            if (top < bot) {
                term->top_margin = top;
                term->bottom_margin = bot;
            } else {
                term->top_margin = 0;
                term->bottom_margin = term->rows - 1;
            }
            term->cursor_x = 0;
            term->cursor_y = term->origin_mode ? term->top_margin : 0;
            break;
        }
        case 's': { /* Save Cursor */
            omaterm_save_cursor(term);
            break;
        }
        case 'u': { /* Restore Cursor */
            omaterm_restore_cursor(term);
            break;
        }
        case 'n': { /* DSR: Device Status Report */
            int cmd = (term->num_params > 0) ? term->params[0] : 0;
            if (cmd == 6 && term->write_cb) {
                /* Cursor Position Report (CPR): \e[row;colR */
                char reply[32];
                int n = snprintf(reply, sizeof(reply), "\033[%d;%dR", term->cursor_y + 1, term->cursor_x + 1);
                if (n > 0) {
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
        case 'q': { /* DECSCUSR: Set Cursor Style */
            int style = (term->num_params > 0) ? term->params[0] : 1;
            if (style >= 1 && style <= 6) {
                term->cursor_shape = (omaterm_cursor_shape_t)style;
            } else if (style == 0) {
                term->cursor_shape = OMATERM_CURSOR_BLOCK_BLINK;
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

static void omaterm_dispatch_osc(omaterm_t *term) {
    term->osc_buf[term->osc_len] = '\0';

    /* Format is typically: <num>;<text> */
    char *semicolon = strchr(term->osc_buf, ';');
    if (semicolon) {
        int cmd = 0;
        for (const char *p = term->osc_buf; p < semicolon; ++p) {
            if (*p >= '0' && *p <= '9') {
                cmd = cmd * 10 + (*p - '0');
            }
        }
        const char *text = semicolon + 1;
        if (cmd == 0 || cmd == 2) {
            /* Set window title */
            size_t len = strlen(text);
            if (len >= sizeof(term->title)) len = sizeof(term->title) - 1;
            OMATERM_MEMCPY(term->title, text, len);
            term->title[len] = '\0';
            term->title_len = len;
        }
    }
}

/* --------------------------------------------------------------------------
 * DEC ANSI Parser FSM
 * -------------------------------------------------------------------------- */

static void omaterm_feed_byte(omaterm_t *term, uint8_t b) {
    /* 1. Global state transitions (CAN, SUB, ESC) */
    if (b == 0x18 || b == 0x1A) { /* CAN / SUB aborts current sequence */
        term->fsm_state = OMATERM_STATE_GROUND;
        return;
    }
    if (b == 0x1B) { /* ESC enters ESCAPE state from anywhere */
        term->fsm_state = OMATERM_STATE_ESCAPE;
        return;
    }

    /* 2. C0 Control characters (0x00 - 0x1F) executed in place without exiting state,
     * except inside OSC where BEL (0x07) acts as string terminator (ST).
     */
    if (term->fsm_state == OMATERM_STATE_OSC_STRING) {
        if (b == 0x07) { /* BEL terminates OSC */
            omaterm_dispatch_osc(term);
            term->fsm_state = OMATERM_STATE_GROUND;
            return;
        }
    } else if (b < 0x20) {
        omaterm_execute_c0(term, b);
        return;
    }

    /* 3. State machine */
    switch (term->fsm_state) {
        case OMATERM_STATE_GROUND: {
            /* Streaming UTF-8 Decoder */
            if (term->utf8_state == 0) {
                if (b < 0x80) {
                    omaterm_print_char(term, (uint32_t)b);
                } else if ((b & 0xE0) == 0xC0) {
                    term->utf8_codepoint = (uint32_t)(b & 0x1F);
                    term->utf8_state = 1;
                } else if ((b & 0xF0) == 0xE0) {
                    term->utf8_codepoint = (uint32_t)(b & 0x0F);
                    term->utf8_state = 2;
                } else if ((b & 0xF8) == 0xF0) {
                    term->utf8_codepoint = (uint32_t)(b & 0x07);
                    term->utf8_state = 3;
                } else {
                    /* Invalid lead byte, ignore */
                    term->utf8_state = 0;
                }
            } else {
                if ((b & 0xC0) == 0x80) {
                    term->utf8_codepoint = (term->utf8_codepoint << 6) | (uint32_t)(b & 0x3F);
                    term->utf8_state--;
                    if (term->utf8_state == 0) {
                        omaterm_print_char(term, term->utf8_codepoint);
                    }
                } else {
                    /* Malformed UTF-8, abort and re-evaluate byte */
                    term->utf8_state = 0;
                    if (b < 0x80) {
                        omaterm_print_char(term, (uint32_t)b);
                    }
                }
            }
            break;
        }

        case OMATERM_STATE_ESCAPE: {
            term->prefix = 0;
            term->intermediate = 0;
            term->num_params = 0;
            term->has_param = false;

            if (b == '[') {
                term->fsm_state = OMATERM_STATE_CSI_ENTRY;
            } else if (b == ']') {
                term->osc_len = 0;
                term->fsm_state = OMATERM_STATE_OSC_STRING;
            } else if (b == '7') { /* DECSC: Save Cursor */
                omaterm_save_cursor(term);
                term->fsm_state = OMATERM_STATE_GROUND;
            } else if (b == '8') { /* DECRC: Restore Cursor */
                omaterm_restore_cursor(term);
                term->fsm_state = OMATERM_STATE_GROUND;
            } else if (b == 'M') { /* RI: Reverse Index */
                if (term->cursor_y == term->top_margin) {
                    omaterm_scroll_down(term, 1);
                } else if (term->cursor_y > 0) {
                    term->cursor_y--;
                }
                term->wrap_pending = false;
                term->fsm_state = OMATERM_STATE_GROUND;
            } else if (b == 'E') { /* NEL: Next Line */
                term->cursor_x = 0;
                if (term->cursor_y == term->bottom_margin) {
                    omaterm_scroll_up(term, 1, true);
                } else if (term->cursor_y < term->rows - 1) {
                    term->cursor_y++;
                }
                term->wrap_pending = false;
                term->fsm_state = OMATERM_STATE_GROUND;
            } else if (b == 'c') { /* RIS: Full Reset */
                omaterm_reset(term);
                term->fsm_state = OMATERM_STATE_GROUND;
            } else if (b >= 0x20 && b <= 0x2F) {
                term->intermediate = (char)b;
                term->fsm_state = OMATERM_STATE_ESCAPE_INTERMEDIATE;
            } else {
                /* Unrecognized escape sequence, return to ground */
                term->fsm_state = OMATERM_STATE_GROUND;
            }
            break;
        }

        case OMATERM_STATE_ESCAPE_INTERMEDIATE: {
            if (b >= 0x30 && b <= 0x7E) {
                /* Intermediate dispatch complete (e.g. charset selection), return to ground */
                term->fsm_state = OMATERM_STATE_GROUND;
            }
            break;
        }

        case OMATERM_STATE_CSI_ENTRY: {
            if (b >= '0' && b <= '9') {
                term->params[0] = b - '0';
                term->num_params = 1;
                term->has_param = true;
                term->fsm_state = OMATERM_STATE_CSI_PARAM;
            } else if (b == ';' || b == ':') {
                term->params[0] = 0;
                term->params[1] = 0;
                term->num_params = 2;
                term->has_param = true;
                term->fsm_state = OMATERM_STATE_CSI_PARAM;
            } else if (b >= 0x3C && b <= 0x3F) { /* '?', '>', '=', '<' */
                term->prefix = (char)b;
            } else if (b >= 0x20 && b <= 0x2F) {
                term->intermediate = (char)b;
                term->fsm_state = OMATERM_STATE_CSI_INTERMEDIATE;
            } else if (b >= 0x40 && b <= 0x7E) {
                omaterm_dispatch_csi(term, (char)b);
                term->fsm_state = OMATERM_STATE_GROUND;
            } else {
                term->fsm_state = OMATERM_STATE_CSI_IGNORE;
            }
            break;
        }

        case OMATERM_STATE_CSI_PARAM: {
            if (b >= '0' && b <= '9') {
                if (term->num_params == 0) {
                    term->num_params = 1;
                    term->params[0] = 0;
                }
                term->params[term->num_params - 1] = term->params[term->num_params - 1] * 10 + (b - '0');
                term->has_param = true;
            } else if (b == ';' || b == ':') {
                if (term->num_params < 16) {
                    term->params[term->num_params] = 0;
                    term->num_params++;
                }
            } else if (b >= 0x20 && b <= 0x2F) {
                term->intermediate = (char)b;
                term->fsm_state = OMATERM_STATE_CSI_INTERMEDIATE;
            } else if (b >= 0x40 && b <= 0x7E) {
                omaterm_dispatch_csi(term, (char)b);
                term->fsm_state = OMATERM_STATE_GROUND;
            } else {
                term->fsm_state = OMATERM_STATE_CSI_IGNORE;
            }
            break;
        }

        case OMATERM_STATE_CSI_INTERMEDIATE: {
            if (b >= 0x20 && b <= 0x2F) {
                term->intermediate = (char)b;
            } else if (b >= 0x40 && b <= 0x7E) {
                omaterm_dispatch_csi(term, (char)b);
                term->fsm_state = OMATERM_STATE_GROUND;
            } else {
                term->fsm_state = OMATERM_STATE_CSI_IGNORE;
            }
            break;
        }

        case OMATERM_STATE_CSI_IGNORE: {
            if (b >= 0x40 && b <= 0x7E) {
                term->fsm_state = OMATERM_STATE_GROUND;
            }
            break;
        }

        case OMATERM_STATE_OSC_STRING: {
            if (b == '\\' && term->osc_len > 0 && term->osc_buf[term->osc_len - 1] == 0x1B) {
                /* ESC \ (ST) terminates OSC */
                term->osc_len--; /* remove ESC */
                omaterm_dispatch_osc(term);
                term->fsm_state = OMATERM_STATE_GROUND;
            } else {
                if (term->osc_len < sizeof(term->osc_buf) - 1) {
                    term->osc_buf[term->osc_len++] = (char)b;
                }
            }
            break;
        }

        default:
            term->fsm_state = OMATERM_STATE_GROUND;
            break;
    }
}

/* --------------------------------------------------------------------------
 * Public API Implementation
 * -------------------------------------------------------------------------- */

size_t omaterm_buffer_size_ex(int cols, int rows, int max_scrollback) {
    if (cols <= 0 || rows <= 0) return 0;
    if (max_scrollback < 0) max_scrollback = 0;

    size_t cells_sz  = (size_t)cols * (size_t)rows * sizeof(omaterm_cell_t);
    size_t scroll_sz = (size_t)cols * (size_t)max_scrollback * sizeof(omaterm_cell_t);
    size_t dirty_sz  = (size_t)rows * sizeof(uint8_t);
    size_t tabs_sz   = (size_t)cols * sizeof(uint8_t);

    /* 64 bytes padding for alignment */
    return (cells_sz * 2) + scroll_sz + dirty_sz + tabs_sz + 64;
}

size_t omaterm_buffer_size(int cols, int rows) {
    return omaterm_buffer_size_ex(cols, rows, OMATERM_DEFAULT_SCROLLBACK);
}

void omaterm_reset(omaterm_t *term) {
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

    term->cur_fg = OMATERM_COLOR_DEFAULT;
    term->cur_bg = OMATERM_COLOR_DEFAULT;
    term->cur_attrs = 0;

    term->saved_x = 0;
    term->saved_y = 0;
    term->saved_fg = OMATERM_COLOR_DEFAULT;
    term->saved_bg = OMATERM_COLOR_DEFAULT;
    term->saved_attrs = 0;

    term->alt_saved_x = 0;
    term->alt_saved_y = 0;
    term->alt_saved_fg = OMATERM_COLOR_DEFAULT;
    term->alt_saved_bg = OMATERM_COLOR_DEFAULT;
    term->alt_saved_attrs = 0;
    term->cursor_shape = OMATERM_CURSOR_BLOCK_BLINK;
    term->bracketed_paste = false;
    term->mouse_mode = OMATERM_MOUSE_NONE;
    term->mouse_sgr = false;

    term->title[0] = '\0';
    term->title_len = 0;

    term->utf8_codepoint = 0;
    term->utf8_state = 0;

    term->fsm_state = OMATERM_STATE_GROUND;
    term->num_params = 0;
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
    omaterm_cell_t blank = omaterm_make_blank_cell(term);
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
}

bool omaterm_init_ex(omaterm_t *term, int cols, int rows, int max_scrollback, void *memory, size_t mem_size) {
    if (!term || cols <= 0 || rows <= 0 || !memory) return false;
    if (max_scrollback < 0) max_scrollback = 0;

    size_t req_sz = omaterm_buffer_size_ex(cols, rows, max_scrollback);
    if (mem_size < req_sz) return false;

    term->cols = cols;
    term->rows = rows;
    term->max_scrollback = max_scrollback;
    term->scrollback_count = 0;
    term->scrollback_head = 0;
    term->viewport_offset = 0;
    term->allocated_internally = false;
    term->write_cb = NULL;
    term->write_user_data = NULL;

    size_t cells_sz  = (size_t)cols * (size_t)rows * sizeof(omaterm_cell_t);
    size_t scroll_sz = (size_t)cols * (size_t)max_scrollback * sizeof(omaterm_cell_t);
    size_t dirty_sz  = (size_t)rows * sizeof(uint8_t);
    size_t tabs_sz   = (size_t)cols * sizeof(uint8_t);

    uint8_t *ptr = (uint8_t *)memory;

    term->primary_cells = (omaterm_cell_t *)ptr;
    ptr += cells_sz;

    term->alt_cells = (omaterm_cell_t *)ptr;
    ptr += cells_sz;

    if (max_scrollback > 0) {
        term->scrollback_cells = (omaterm_cell_t *)ptr;
        ptr += scroll_sz;
    } else {
        term->scrollback_cells = NULL;
    }

    term->dirty = ptr;
    ptr += dirty_sz;

    term->tab_stops = ptr;
    ptr += tabs_sz;

    omaterm_reset(term);
    return true;
}

bool omaterm_init(omaterm_t *term, int cols, int rows, void *memory, size_t mem_size) {
    return omaterm_init_ex(term, cols, rows, OMATERM_DEFAULT_SCROLLBACK, memory, mem_size);
}

omaterm_t *omaterm_create_ex(int cols, int rows, int max_scrollback) {
    if (cols <= 0 || rows <= 0) return NULL;
    if (max_scrollback < 0) max_scrollback = 0;

    omaterm_t *term = (omaterm_t *)OMATERM_MALLOC(sizeof(omaterm_t));
    if (!term) return NULL;

    size_t buf_sz = omaterm_buffer_size_ex(cols, rows, max_scrollback);
    void *buf = OMATERM_MALLOC(buf_sz);
    if (!buf) {
        OMATERM_FREE(term);
        return NULL;
    }

    if (!omaterm_init_ex(term, cols, rows, max_scrollback, buf, buf_sz)) {
        OMATERM_FREE(buf);
        OMATERM_FREE(term);
        return NULL;
    }

    term->buffer = buf;
    term->buffer_size = buf_sz;
    term->allocated_internally = true;
    return term;
}

omaterm_t *omaterm_create(int cols, int rows) {
    return omaterm_create_ex(cols, rows, OMATERM_DEFAULT_SCROLLBACK);
}

void omaterm_destroy(omaterm_t *term) {
    if (term && term->allocated_internally) {
        if (term->buffer) {
            OMATERM_FREE(term->buffer);
            term->buffer = NULL;
        }
        OMATERM_FREE(term);
    }
}

bool omaterm_resize(omaterm_t *term, int new_cols, int new_rows) {
    if (!term || new_cols <= 0 || new_rows <= 0) return false;
    if (term->cols == new_cols && term->rows == new_rows) return true;
    if (!term->allocated_internally) return false;

    int max_scrollback = term->max_scrollback;
    size_t new_buf_sz = omaterm_buffer_size_ex(new_cols, new_rows, max_scrollback);
    uint8_t *new_buf = (uint8_t *)OMATERM_MALLOC(new_buf_sz);
    if (!new_buf) return false;

    size_t new_cells_sz  = (size_t)new_cols * (size_t)new_rows * sizeof(omaterm_cell_t);
    size_t new_scroll_sz = (size_t)new_cols * (size_t)max_scrollback * sizeof(omaterm_cell_t);
    size_t new_dirty_sz  = (size_t)new_rows * sizeof(uint8_t);
    size_t new_tabs_sz   = (size_t)new_cols * sizeof(uint8_t);

    uint8_t *ptr = new_buf;
    omaterm_cell_t *new_primary = (omaterm_cell_t *)ptr; ptr += new_cells_sz;
    omaterm_cell_t *new_alt     = (omaterm_cell_t *)ptr; ptr += new_cells_sz;
    omaterm_cell_t *new_scroll  = (max_scrollback > 0) ? (omaterm_cell_t *)ptr : NULL;
    if (max_scrollback > 0) ptr += new_scroll_sz;
    uint8_t *new_dirty          = ptr;                   ptr += new_dirty_sz;
    uint8_t *new_tabs           = ptr;                   ptr += new_tabs_sz;

    /* Fill new buffers with blank cells */
    omaterm_cell_t blank = omaterm_make_blank_cell(term);
    size_t total_cells = (size_t)new_cols * (size_t)new_rows;
    for (size_t i = 0; i < total_cells; ++i) {
        new_primary[i] = blank;
        new_alt[i] = blank;
    }

    /* Copy overlapping region of screen cells */
    int min_cols = (term->cols < new_cols) ? term->cols : new_cols;
    int min_rows = (term->rows < new_rows) ? term->rows : new_rows;
    for (int y = 0; y < min_rows; ++y) {
        OMATERM_MEMCPY(&new_primary[y * new_cols], &term->primary_cells[y * term->cols], (size_t)min_cols * sizeof(omaterm_cell_t));
        OMATERM_MEMCPY(&new_alt[y * new_cols],     &term->alt_cells[y * term->cols],     (size_t)min_cols * sizeof(omaterm_cell_t));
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
            int old_slot = (term->scrollback_head - term->scrollback_count + term->max_scrollback + i) % term->max_scrollback;
            const omaterm_cell_t *old_line = &term->scrollback_cells[(size_t)old_slot * (size_t)term->cols];
            omaterm_cell_t *dst_line = &new_scroll[(size_t)i * (size_t)new_cols];
            OMATERM_MEMCPY(dst_line, old_line, (size_t)min_cols * sizeof(omaterm_cell_t));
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
    OMATERM_FREE(term->buffer);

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
    term->tab_stops = new_tabs;

    term->top_margin = 0;
    term->bottom_margin = new_rows - 1;

    omaterm_clamp_cursor(term);
    return true;
}

void omaterm_set_write_fn(omaterm_t *term, omaterm_write_fn fn, void *user_data) {
    if (term) {
        term->write_cb = fn;
        term->write_user_data = user_data;
    }
}

void omaterm_write(omaterm_t *term, const void *data, size_t len) {
    if (!term || !data || len == 0) return;

    const uint8_t *bytes = (const uint8_t *)data;
    for (size_t i = 0; i < len; ++i) {
        omaterm_feed_byte(term, bytes[i]);
    }
}

int omaterm_cols(const omaterm_t *term) {
    return term ? term->cols : 0;
}

int omaterm_rows(const omaterm_t *term) {
    return term ? term->rows : 0;
}

const omaterm_cell_t *omaterm_cell(const omaterm_t *term, int col, int row) {
    if (!term || col < 0 || col >= term->cols || row < 0 || row >= term->rows) {
        return NULL;
    }

    if (term->viewport_offset > 0 && !term->is_alt && term->scrollback_count > 0) {
        int logical = (term->scrollback_count - term->viewport_offset) + row;
        if (logical < term->scrollback_count) {
            int slot = (term->scrollback_head - term->scrollback_count + term->max_scrollback + logical) % term->max_scrollback;
            return &term->scrollback_cells[(size_t)slot * (size_t)term->cols + (size_t)col];
        } else {
            int live_row = logical - term->scrollback_count;
            return &term->active_cells[(size_t)live_row * (size_t)term->cols + (size_t)col];
        }
    }

    return &term->active_cells[(size_t)row * (size_t)term->cols + (size_t)col];
}

const omaterm_cell_t *omaterm_screen_cell(const omaterm_t *term, int col, int row) {
    if (!term || col < 0 || col >= term->cols || row < 0 || row >= term->rows) {
        return NULL;
    }
    return &term->active_cells[(size_t)row * (size_t)term->cols + (size_t)col];
}

const omaterm_cell_t *omaterm_scrollback_cell(const omaterm_t *term, int col, int scrollback_row) {
    if (!term || col < 0 || col >= term->cols ||
        scrollback_row < 0 || scrollback_row >= term->scrollback_count ||
        !term->scrollback_cells || term->max_scrollback <= 0) {
        return NULL;
    }
    int slot = (term->scrollback_head - term->scrollback_count + term->max_scrollback + scrollback_row) % term->max_scrollback;
    return &term->scrollback_cells[(size_t)slot * (size_t)term->cols + (size_t)col];
}

void omaterm_cursor(const omaterm_t *term, int *out_col, int *out_row, bool *out_visible) {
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

void omaterm_screen_cursor(const omaterm_t *term, int *out_col, int *out_row, bool *out_visible) {
    if (!term) return;
    if (out_col) *out_col = term->cursor_x;
    if (out_row) *out_row = term->cursor_y;
    if (out_visible) *out_visible = term->cursor_visible;
}

int omaterm_scrollback_count(const omaterm_t *term) {
    return term ? term->scrollback_count : 0;
}

int omaterm_scrollback_max(const omaterm_t *term) {
    return term ? term->max_scrollback : 0;
}

void omaterm_scrollback_clear(omaterm_t *term) {
    if (!term) return;
    term->scrollback_count = 0;
    term->scrollback_head = 0;
    if (term->viewport_offset > 0) {
        term->viewport_offset = 0;
        for (int r = 0; r < term->rows; ++r) {
            term->dirty[r] = 1;
        }
    }
}

int omaterm_viewport_offset(const omaterm_t *term) {
    return (term && !term->is_alt) ? term->viewport_offset : 0;
}

void omaterm_set_viewport_offset(omaterm_t *term, int offset) {
    if (!term) return;
    if (term->is_alt || term->scrollback_count <= 0) {
        offset = 0;
    } else {
        if (offset < 0) offset = 0;
        if (offset > term->scrollback_count) offset = term->scrollback_count;
    }

    if (term->viewport_offset != offset) {
        term->viewport_offset = offset;
        for (int r = 0; r < term->rows; ++r) {
            term->dirty[r] = 1;
        }
    }
}

void omaterm_scroll_viewport(omaterm_t *term, int delta) {
    if (!term) return;
    omaterm_set_viewport_offset(term, term->viewport_offset + delta);
}

bool omaterm_row_is_dirty(const omaterm_t *term, int row) {
    if (!term || row < 0 || row >= term->rows) return false;
    if (term->viewport_offset > 0 && !term->is_alt) {
        int logical = (term->scrollback_count - term->viewport_offset) + row;
        if (logical >= term->scrollback_count) {
            int live_row = logical - term->scrollback_count;
            if (live_row >= 0 && live_row < term->rows) {
                return term->dirty[live_row] != 0;
            }
        }
        return term->dirty[row] != 0;
    }
    return term->dirty[row] != 0;
}

void omaterm_clear_dirty(omaterm_t *term) {
    if (!term) return;
    OMATERM_MEMSET(term->dirty, 0, (size_t)term->rows * sizeof(uint8_t));
}

const char *omaterm_title(const omaterm_t *term) {
    return term ? term->title : "";
}

omaterm_cursor_shape_t omaterm_cursor_shape(const omaterm_t *term) {
    return term ? term->cursor_shape : OMATERM_CURSOR_BLOCK_BLINK;
}

bool omaterm_bracketed_paste(const omaterm_t *term) {
    return term ? term->bracketed_paste : false;
}

omaterm_mouse_mode_t omaterm_mouse_mode(const omaterm_t *term) {
    return term ? term->mouse_mode : OMATERM_MOUSE_NONE;
}

bool omaterm_mouse_sgr(const omaterm_t *term) {
    return term ? term->mouse_sgr : false;
}

int omaterm_format_mouse(const omaterm_t *term, int button, int col, int row, bool pressed, char *out_buf, size_t out_sz) {
    if (!term || !out_buf || out_sz < 16) return 0;
    if (term->mouse_mode == OMATERM_MOUSE_NONE) return 0;

    if (term->mouse_sgr) {
        return snprintf(out_buf, out_sz, "\033[<%d;%d;%d%c",
                        button, col + 1, row + 1, pressed ? 'M' : 'm');
    } else {
        int cb = button + 32;
        int cx = (col + 1 <= 223) ? col + 1 + 32 : 255;
        int cy = (row + 1 <= 223) ? row + 1 + 32 : 255;
        return snprintf(out_buf, out_sz, "\033[M%c%c%c", (char)cb, (char)cx, (char)cy);
    }
}

#endif /* OMATERM_IMPLEMENTATION */
