#ifndef RTM_FRAME_H
#define RTM_FRAME_H

#include "windows.h"

enum { FRAME_AUTO, FRAME_BITMAP, FRAME_SCREEN, FRAME_DIRECT };

GLOBAL VOID frame_init (VOID);
GLOBAL VOID frame_term (VOID);
GLOBAL WORD frame_method (VOID);
GLOBAL BOOLEAN frame_bitmap_window (WINDOWP window);
GLOBAL WORD frame_screen_handle (VOID);
GLOBAL VOID frame_info (WORD info[7]);
GLOBAL VOID frame_bitmap_info (WORD info[9]);
GLOBAL BOOLEAN frame_bitmap_geometry (CONST MFDB *bitmap, WORD screen_planes);
GLOBAL BOOLEAN frame_bitmap_default (WORD planes, BOOLEAN eddi);
GLOBAL VOID frame_force (WORD method);
GLOBAL BOOLEAN frame_display_dirty (WINDOWP window, RECT *dirty);
GLOBAL BOOLEAN frame_begin (WINDOWP window, CONST RECT *dirty);
GLOBAL BOOLEAN frame_begin_display (WINDOWP window, CONST RECT *dirty);
GLOBAL BOOLEAN frame_replay (WINDOWP window, CONST RECT *dirty);
GLOBAL VOID frame_end (WINDOWP window, CONST RECT *dirty);
GLOBAL VOID frame_close (WINDOWP window);
GLOBAL VOID frame_clip (WORD handle, BOOLEAN flag, WORD xy[4]);
GLOBAL VOID frame_v_pline (WORD handle, WORD count, WORD *xy);
GLOBAL VOID frame_v_gtext (WORD handle, WORD x, WORD y, const char *text);
GLOBAL VOID frame_vsf_color (WORD handle, WORD color);
GLOBAL VOID frame_vswr_mode (WORD handle, WORD mode);
GLOBAL VOID frame_v_bar (WORD handle, WORD xy[4]);
GLOBAL VOID frame_v_recfl (WORD handle, WORD xy[4]);
GLOBAL VOID frame_v_pmarker (WORD handle, WORD count, WORD *xy);
GLOBAL BOOLEAN frame_save_area (MFDB *buffer, CONST RECT *area);
GLOBAL BOOLEAN frame_load_area (MFDB *buffer, CONST RECT *area);
GLOBAL VOID frame_free_area (MFDB *buffer);

#endif
