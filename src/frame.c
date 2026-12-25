#include "import.h"
#include "global.h"
#include "frame.h"
#include "realtspc.h"
#include "dispobj.h"
#include <gemx.h>
#include <mint/cookie.h>

typedef struct {
	WORD method, handle, width, height, x, y, pad;
	BOOLEAN valid;
	MFDB bitmap;
} FRAME;

LOCAL WORD method = FRAME_AUTO, selected = FRAME_DIRECT, screen_handle;
LOCAL WORD physical_handle;
LOCAL WORD screen_width, screen_height, screen_planes;
LOCAL WORD screen_pixel_w, screen_pixel_h;
LOCAL VOID *screen_memory, *screen_buffer;
LOCAL VOID *logical_screen;
LOCAL LONG screen_size;
LOCAL FRAME *active;
LOCAL BOOLEAN redirected;
LOCAL BOOLEAN initialized;
LOCAL BOOLEAN probe_result;
LOCAL BOOLEAN fill_by_copy;
LOCAL MFDB fill_source;
LOCAL WORD fill_color = BLACK, fill_mode = MD_REPLACE;
LOCAL WORD fill_clip[4];
LOCAL WORD bitmap_handle, bitmap_addr_high, bitmap_addr_low, bitmap_planes;
LOCAL WORD bitmap_width, bitmap_height, bitmap_stride, bitmap_stand;

LOCAL BOOLEAN cookie (LONG name)
{
	LONG value;
	return Getcookie (name, &value) == 0;
}

LOCAL VOID screen_info (VOID)
{
	WORD out[57];
	vq_extnd (vdi_handle, 0, out);
	screen_width = out[0] + 1;
	screen_height = out[1] + 1;
	screen_pixel_w = out[3]; screen_pixel_h = out[4];
	vq_extnd (vdi_handle, 1, out);
	screen_planes = out[4];
}

LOCAL BOOLEAN native_screen (VOID)
{
	WORD mode, width = 0, height = 0, planes = 0;
	if (!cookie (C__MCH) || cookie (C_MiNT) || cookie (C_MagX)) return FALSE;
	{
		LONG machine;
		if (Getcookie (C__MCH, &machine) != 0 || (machine != 2 && (machine >> 16) != 2)) return FALSE;
	}
	mode = ScreenMode (EgetShift ());
	switch (mode)
	{
		case ST_LOW: width = 320; height = 200; planes = 4; break;
		case ST_MED: width = 640; height = 200; planes = 2; break;
		case ST_HIGH: width = 640; height = 400; planes = 1; break;
		case TT_MED: width = 640; height = 480; planes = 4; break;
		case TT_HIGH: width = 1280; height = 960; planes = 1; break;
		case TT_LOW: width = 320; height = 480; planes = 8; break;
	}
	return width == screen_width && height == screen_height && planes == screen_planes;
}

LOCAL VOID screen_restore (VOID)
{
	if (redirected)
	{
		Setscreen (logical_screen, -1L, -1);
		redirected = FALSE;
	}
}

LOCAL BOOLEAN screen_probe (VOID)
{
	VOID *logical = Logbase ();
	WORD xy[4], x, y, old[2][2], pixel, index, i, j;
	UBYTE *data;
	BOOLEAN changed = FALSE;
	if (screen_size <= 0 || !screen_buffer) return FALSE;
	logical_screen = logical;
	memset (screen_buffer, 0, screen_size);
	for (y = 0; y < 2; y++)
		for (x = 0; x < 2; x++)
		{
			v_get_pixel (vdi_handle, x, y, &pixel, &index);
			old[y][x] = index;
		}
	Setscreen (screen_buffer, -1L, -1);
	redirected = TRUE;
	vswr_mode (vdi_handle, MD_REPLACE);
	vsf_interior (vdi_handle, FIS_SOLID);
	vsf_color (vdi_handle, BLACK);
	xy[0] = 0; xy[1] = 0; xy[2] = 1; xy[3] = 1;
	vs_clip (vdi_handle, FALSE, xy);
	vr_recfl (vdi_handle, xy);
	data = (UBYTE *)screen_buffer;
	for (i = 0; i < screen_planes && !changed; i++)
		for (j = 0; j < 2 && !changed; j++)
			if (data[(LONG)i * ((LONG)screen_width + 15) / 16 * 2 * screen_height + j] != 0)
				changed = TRUE;
	screen_restore ();
	/* Restore the tiny probe area if the VDI ignored logical redirection. */
	for (y = 0; y < 2; y++)
		for (x = 0; x < 2; x++)
		{
			v_get_pixel (vdi_handle, x, y, &pixel, &index);
			if (index != old[y][x])
			{
				xy[0] = xy[2] = x; xy[1] = xy[3] = y;
				vsl_color (vdi_handle, old[y][x]);
				v_pline (vdi_handle, 2, xy);
			}
		}
	line_default (vdi_handle);
	vsf_color (vdi_handle, BLACK);
	vs_clip (vdi_handle, FALSE, xy);
	return changed;
}

LOCAL WORD requested (VOID)
{
	FILE *file;
	CHAR value[16], path[128];
	CHAR *env = getenv ("RTM_FRAME");
	if (env && env[0]) return env[0] == 'A' ? FRAME_BITMAP :
		env[0] == 'B' ? FRAME_SCREEN : env[0] == 'C' ? FRAME_DIRECT : FRAME_AUTO;
	file = fopen ("FRAME.CFG", "r");
	if (!file && app_path[0])
	{
		snprintf (path, sizeof (path), "%sFRAME.CFG", app_path);
		file = fopen (path, "r");
	}
	if (!file) return FRAME_AUTO;
	if (fgets (value, sizeof (value), file) && value[0])
		method = value[0] == 'A' ? FRAME_BITMAP : value[0] == 'B' ? FRAME_SCREEN :
		         value[0] == 'C' ? FRAME_DIRECT : FRAME_AUTO;
	fclose (file);
	return method;
}

/* Some drivers have the EdDI cookie but send solid fills meant for a bitmap to
   the screen (xVDI on the ATW800/2, 256 colours and more), while copies into
   the bitmap arrive. There fills are done as a copy: a strip of set pixels,
   put down in the fill colour. */
#define FILL_ROWS 16

LOCAL VOID copy_fill (WORD handle, MFDB *bitmap, WORD color, WORD xy[4])
{
	WORD points[8], colors[2], y, x1, y1, x2, y2;
	x1 = max (min (xy[0], xy[2]), 0); x2 = min (max (xy[0], xy[2]), bitmap->fd_w - 1);
	y1 = max (min (xy[1], xy[3]), 0); y2 = min (max (xy[1], xy[3]), bitmap->fd_h - 1);
	if (x1 > x2) return;
	colors[0] = color; colors[1] = WHITE;
	points[0] = 0; points[1] = 0; points[2] = x2 - x1;
	points[4] = x1; points[6] = x2;
	for (y = y1; y <= y2; y += FILL_ROWS)
	{
		points[5] = y; points[7] = min (y + FILL_ROWS - 1, y2);
		points[3] = points[7] - y;
		vrt_cpyfm (handle, MD_REPLACE, points, &fill_source, bitmap, colors);
	}
}

/* Fill in two colours and read a pixel back: the same twice, and the fills
   went elsewhere. */
LOCAL BOOLEAN fill_arrives (WORD handle, MFDB *bitmap, BOOLEAN copy)
{
	WORD xy[4] = {0, 0, 15, 0}, i, pixel[2], index[2];
	for (i = 0; i < 2; i++)
	{
		if (copy) copy_fill (handle, bitmap, i ? WHITE : BLACK, xy);
		else
		{
			vsf_color (handle, i ? WHITE : BLACK);
			vr_recfl (handle, xy);
		}
		v_get_pixel (handle, 8, 0, &pixel[i], &index[i]);
	}
	return pixel[0] != pixel[1] || index[0] != index[1];
}

LOCAL BOOLEAN bitmap_probe (VOID)
{
	WORD in[20], out[57], xy[8], i, handle = physical_handle;
	MFDB bitmap = {0}, screen = {0};
	BOOLEAN usable;
	fill_by_copy = FALSE;
	for (i = 0; i < 10; i++) in[i] = 1;
	in[10] = RC;
	in[11] = ((screen_width + 15) & ~15) - 1; in[12] = 1;
	in[13] = screen_pixel_w; in[14] = screen_pixel_h;
	for (i = 15; i < 20; i++) in[i] = 0;
	bitmap.fd_w = in[11] + 1; bitmap.fd_h = 2;
	bitmap.fd_wdwidth = bitmap.fd_w / 16;
	v_opnbm (in, &bitmap, &handle, out);
	if (!handle) return FALSE;
	if (!bitmap.fd_addr) { v_clsbm (handle); return FALSE; }
	xy[0] = xy[4] = 0; xy[1] = xy[5] = 0;
	xy[2] = xy[6] = screen_width - 1; xy[3] = xy[7] = 1;
	vs_clip (vdi_handle, FALSE, xy);
	vro_cpyfm (vdi_handle, S_ONLY, xy, &screen, &bitmap);
	vswr_mode (handle, MD_REPLACE);
	vsf_interior (handle, FIS_SOLID);
	usable = fill_arrives (handle, &bitmap, FALSE);
	if (!usable)
	{
		/* The bitmap still has the screen's first lines: put them back. */
		vro_cpyfm (vdi_handle, S_ONLY, xy, &bitmap, &screen);
		memset (&fill_source, 0, sizeof (fill_source));
		fill_source.fd_w = bitmap.fd_w; fill_source.fd_h = FILL_ROWS;
		fill_source.fd_wdwidth = bitmap.fd_wdwidth;
		fill_source.fd_nplanes = 1;
		fill_source.fd_addr = malloc ((LONG)bitmap.fd_wdwidth * 2 * FILL_ROWS);
		if (fill_source.fd_addr)
		{
			memset (fill_source.fd_addr, 0xff, (LONG)bitmap.fd_wdwidth * 2 * FILL_ROWS);
			usable = fill_by_copy = fill_arrives (handle, &bitmap, TRUE);
			if (!usable) { free (fill_source.fd_addr); fill_source.fd_addr = NULL; }
		}
	}
	v_clsbm (handle);
	return usable;
}

/* A fill in replace mode, into the bitmap of a driver that misses it. All fills
   in these windows are solid; the colour and the mode are kept here, as
   vqf_attributes is no help (xVDI gives colour 1 for every colour). */
LOCAL BOOLEAN fill_copied (WORD handle, WORD xy[4])
{
	WORD part[4];
	if (!fill_by_copy || !active || active->method != FRAME_BITMAP || fill_mode != MD_REPLACE)
		return FALSE;
	/* The copies don't keep to the clipping rectangle on every driver. */
	part[0] = max (min (xy[0], xy[2]), fill_clip[0]);
	part[1] = max (min (xy[1], xy[3]), fill_clip[1]);
	part[2] = min (max (xy[0], xy[2]), fill_clip[2]);
	part[3] = min (max (xy[1], xy[3]), fill_clip[3]);
	if (part[0] <= part[2] && part[1] <= part[3])
		copy_fill (handle, &active->bitmap, fill_color, part);
	return TRUE;
}

GLOBAL VOID frame_init (VOID)
{
	WORD request;
	if (initialized) return;
	initialized = TRUE;
	screen_handle = vdi_handle;
	InvalidSignalPalette ();
	physical_handle = graf_handle (&screen_width, &screen_height, &screen_planes, &screen_planes);
	screen_info ();
	request = method == FRAME_AUTO ? requested () : method;
	selected = FRAME_DIRECT;
	if (request == FRAME_BITMAP || (request == FRAME_AUTO && cookie (C_EdDI)))
	{
		if (cookie (C_EdDI) && bitmap_probe ()) selected = FRAME_BITMAP;
		return;
	}
	if (request == FRAME_DIRECT) return;
	if (!native_screen ()) return;
	screen_size = ((LONG)screen_width + 15) / 16 * 2 * screen_height * screen_planes;
	if (screen_size <= 0 || screen_size > 2L * 1024 * 1024) return;
	screen_memory = malloc (screen_size + 256L);
	if (!screen_memory) return;
	screen_buffer = (VOID *)(((ULONG)screen_memory + 255L) & ~255L);
	probe_result = screen_probe ();
	if (probe_result) selected = FRAME_SCREEN;
	else { free (screen_memory); screen_memory = screen_buffer = NULL; }
}

GLOBAL VOID frame_term (VOID)
{
	screen_restore ();
	if (screen_memory) free (screen_memory);
	screen_memory = screen_buffer = NULL;
	if (fill_source.fd_addr) free (fill_source.fd_addr);
	fill_source.fd_addr = NULL;
	fill_by_copy = FALSE;
	active = NULL;
	selected = FRAME_DIRECT;
	initialized = FALSE;
	probe_result = FALSE;
}

GLOBAL WORD frame_method (VOID) { return selected; }

GLOBAL WORD frame_screen_handle (VOID)
{
	return initialized ? screen_handle : vdi_handle;
}

GLOBAL VOID frame_info (WORD info[7])
{
	LONG machine = 0;
	Getcookie (C__MCH, &machine);
	info[0] = selected; info[1] = screen_width; info[2] = screen_height;
	info[3] = screen_planes; info[4] = (WORD)(machine >> 16);
	info[5] = native_screen () ? ScreenMode (EgetShift ()) : -1;
	info[6] = probe_result;
}

GLOBAL VOID frame_bitmap_info (WORD info[9])
{
	info[0] = bitmap_handle; info[1] = bitmap_addr_high;
	info[2] = bitmap_addr_low; info[3] = bitmap_planes;
	info[4] = bitmap_width; info[5] = bitmap_height;
	info[6] = bitmap_stride; info[7] = bitmap_stand;
	info[8] = screen_planes;
}

GLOBAL VOID frame_force (WORD value)
{
	frame_term ();
	method = value;
	frame_init ();
}

GLOBAL BOOLEAN frame_display_dirty (WINDOWP window, RECT *dirty)
{
	LIST_P header, element;
	DISPOBJP object;
	RECT found = {0, 0, 0, 0};
	BOOLEAN first = TRUE;
	if (!window || !window->dispobjs) return FALSE;
	header = window->dispobjs;
	for (element = list_next (header); element != header; element = list_next (element))
	{
		object = (DISPOBJP)element->key;
		if (!object || !dispobj_scene_dirty (object)) continue;
		if (first) { found = object->work; first = FALSE; }
		else
		{
			WORD x = min (found.x, object->work.x), y = min (found.y, object->work.y);
			WORD right = max (found.x + found.w, object->work.x + object->work.w);
			WORD bottom = max (found.y + found.h, object->work.y + object->work.h);
			found.x = x; found.y = y; found.w = right - x; found.h = bottom - y;
		}
	}
	if (first) return FALSE;
	if (selected != FRAME_DIRECT && rc_intersect (dirty, &found)) *dirty = found;
	return TRUE;
}

LOCAL BOOLEAN frame_supported (WINDOWP window)
{
	return window && window->opened > 0 &&
	       (window->class == CLASS_A3D || window->class == CLASS_CMO || window->class == CLASS_PUF);
}

GLOBAL BOOLEAN frame_bitmap_window (WINDOWP window)
{
	return selected == FRAME_BITMAP && frame_supported (window);
}

LOCAL BOOLEAN frame_full_visible (WINDOWP window)
{
	RECT visible, work = window->scroll;
	WORD handle = window->handle;
	wind_get (handle, WF_FIRSTXYWH, &visible.x, &visible.y, &visible.w, &visible.h);
	while (visible.w > 0 && visible.h > 0)
	{
		RECT part = work;
		if (rc_intersect (&visible, &part) && part.w == work.w && part.h == work.h)
			return TRUE;
		wind_get (handle, WF_NEXTXYWH, &visible.x, &visible.y, &visible.w, &visible.h);
	}
	return FALSE;
}

LOCAL VOID bitmap_close (FRAME *frame)
{
	if (frame->handle) v_clsbm (frame->handle);
	frame->handle = 0;
	frame->bitmap.fd_addr = NULL;
}

LOCAL BOOLEAN bitmap_open (FRAME *frame, WINDOWP window)
{
	WORD in[20], out[57], i;
	WORD pad = window->scroll.x & 15;
	if (frame->handle && frame->width == window->scroll.w && frame->height == window->scroll.h &&
	    frame->pad == pad)
		return TRUE;
	bitmap_close (frame);
	frame->valid = FALSE;
	frame->width = window->scroll.w; frame->height = window->scroll.h;
	frame->pad = pad;
	if (frame->width <= 0 || frame->height <= 0) return FALSE;
	for (i = 0; i < 10; i++) in[i] = 1;
	in[10] = RC;
	in[11] = ((frame->width + frame->pad + 15) & ~15) - 1; in[12] = frame->height - 1;
	in[13] = screen_pixel_w; in[14] = screen_pixel_h;
	for (i = 15; i < 20; i++) in[i] = 0;
	memset (&frame->bitmap, 0, sizeof (frame->bitmap));
	frame->bitmap.fd_w = (frame->width + frame->pad + 15) & ~15;
	frame->bitmap.fd_h = frame->height;
	frame->bitmap.fd_wdwidth = frame->bitmap.fd_w / 16;
	frame->bitmap.fd_nplanes = 0;
	frame->bitmap.fd_stand = 0;
	frame->handle = physical_handle;
	v_opnbm (in, &frame->bitmap, &frame->handle, out);
	bitmap_handle = frame->handle;
	bitmap_addr_high = (ULONG)frame->bitmap.fd_addr >> 16;
	bitmap_addr_low = (ULONG)frame->bitmap.fd_addr;
	bitmap_planes = frame->bitmap.fd_nplanes;
	bitmap_width = frame->bitmap.fd_w; bitmap_height = frame->bitmap.fd_h;
	bitmap_stride = frame->bitmap.fd_wdwidth; bitmap_stand = frame->bitmap.fd_stand;
	if (!frame->handle || !frame->bitmap.fd_addr)
	{
		bitmap_close (frame);
		frame->method = FRAME_DIRECT;
		return FALSE;
	}
	return TRUE;
}

LOCAL VOID frame_rects (WINDOWP window, CONST RECT *dirty, BOOLEAN seed)
{
	FRAME *frame = (FRAME *)window->frame;
	RECT visible, work = window->scroll;
	WORD xy[8], handle = window->handle;
	MFDB screen = {0};
	if (window->opened <= 0 || !dirty || !frame) return;
	/* NVDI raster copies inherit the screen handle's clipping state. */
	vs_clip (screen_handle, FALSE, xy);
	wind_get (handle, WF_FIRSTXYWH, &visible.x, &visible.y, &visible.w, &visible.h);
	while (visible.w > 0 && visible.h > 0)
	{
		if (rc_intersect (&work, &visible) && rc_intersect (dirty, &visible) &&
		    rc_intersect (&desk, &visible))
		{
			xy[0] = visible.x; xy[1] = visible.y;
			xy[2] = visible.x + visible.w - 1; xy[3] = visible.y + visible.h - 1;
			xy[4] = xy[0] - frame->x; xy[5] = xy[1] - frame->y;
			xy[6] = xy[2] - frame->x; xy[7] = xy[3] - frame->y;
			if (!seed)
			{
				WORD i, swap;
				for (i = 0; i < 4; i++) { swap = xy[i]; xy[i] = xy[i + 4]; xy[i + 4] = swap; }
			}
			if (seed) vro_cpyfm (screen_handle, S_ONLY, xy, &screen, &frame->bitmap);
			else vro_cpyfm (screen_handle, S_ONLY, xy, &frame->bitmap, &screen);
		}
		wind_get (handle, WF_NEXTXYWH, &visible.x, &visible.y, &visible.w, &visible.h);
	}
	{
		WORD restore[4];
		rect2array (&clip, restore);
		vs_clip (screen_handle, TRUE, restore);
	}
}

GLOBAL BOOLEAN frame_begin (WINDOWP window, CONST RECT *dirty)
{
	FRAME *frame;
	if (active || !frame_supported (window) || selected == FRAME_DIRECT) return FALSE;
	if (!window->frame)
	{
		window->frame = malloc (sizeof (FRAME));
		if (!window->frame) return FALSE;
		memset (window->frame, 0, sizeof (FRAME));
	}
	frame = (FRAME *)window->frame;
	if (frame->method == FRAME_DIRECT) return FALSE;
	if (frame->method == FRAME_AUTO) frame->method = selected;
	if (frame->method == FRAME_BITMAP && !bitmap_open (frame, window)) return FALSE;
	if (frame->method == FRAME_SCREEN)
	{
		frame->bitmap.fd_addr = screen_buffer;
		frame->bitmap.fd_w = screen_width; frame->bitmap.fd_h = screen_height;
		frame->bitmap.fd_wdwidth = (screen_width + 15) / 16;
		frame->bitmap.fd_nplanes = screen_planes;
	}
	if (frame->method == FRAME_BITMAP)
	{
		frame->x = window->scroll.x - frame->pad; frame->y = window->scroll.y;
	}
	else frame->x = frame->y = 0;
	if (!frame->valid || frame->method == FRAME_SCREEN)
	{
		if (frame->method == FRAME_BITMAP) hide_mouse ();
		frame_rects (window, dirty, TRUE);
		if (frame->method == FRAME_BITMAP) show_mouse ();
	}
	if (frame->method == FRAME_SCREEN)
	{
		logical_screen = Logbase ();
		Setscreen (screen_buffer, -1L, -1);
		redirected = TRUE;
	}
	else vdi_handle = frame->handle;
	active = frame;
	line_default (vdi_handle);
	text_default (vdi_handle);
	vsf_interior (vdi_handle, FIS_SOLID);
	frame_vsf_color (vdi_handle, WHITE);
	{
		WORD xy[4];
		rect2array (&clip, xy);
		frame_clip (vdi_handle, TRUE, xy);
	}
	return TRUE;
}

GLOBAL BOOLEAN frame_replay (WINDOWP window, CONST RECT *dirty)
{
	FRAME *frame;
	if (selected != FRAME_BITMAP || !frame_supported (window) || window->class != CLASS_PUF ||
	    !(window->flags & WI_JUNK)) return FALSE;
	frame = (FRAME *)window->frame;
	if (!frame || !frame->valid || frame->method != FRAME_BITMAP || frame->width != window->scroll.w ||
	    frame->height != window->scroll.h || frame->pad != (window->scroll.x & 15)) return FALSE;
	frame->x = window->scroll.x - frame->pad; frame->y = window->scroll.y;
	frame_rects (window, dirty, FALSE);
	return TRUE;
}

GLOBAL VOID frame_end (WINDOWP window, CONST RECT *dirty)
{
	FRAME *frame = (FRAME *)window->frame;
	RECT work;
	if (!frame || active != frame) return;
	if (frame->method == FRAME_SCREEN)
		screen_restore ();
	else vdi_handle = screen_handle;
	active = NULL;
	if (frame->method == FRAME_BITMAP) hide_mouse ();
	frame_rects (window, dirty, FALSE);
	if (frame->method == FRAME_BITMAP) show_mouse ();
	work = window->scroll;
	if (dirty && rc_intersect (dirty, &work) && work.w == window->scroll.w &&
	    work.h == window->scroll.h && frame_full_visible (window))
		frame->valid = TRUE;
	else if (frame->method == FRAME_BITMAP)
		frame->valid = FALSE;
}

GLOBAL VOID frame_close (WINDOWP window)
{
	FRAME *frame;
	if (!window || !window->frame) return;
	frame = (FRAME *)window->frame;
	bitmap_close (frame);
	free (frame);
	window->frame = NULL;
}

GLOBAL VOID frame_clip (WORD handle, BOOLEAN flag, WORD xy[4])
{
	if (active && active->method == FRAME_BITMAP)
	{
		xy[0] -= active->x; xy[1] -= active->y;
		xy[2] -= active->x; xy[3] -= active->y;
		if (xy[0] < 0) xy[0] = 0;
		if (xy[1] < 0) xy[1] = 0;
		if (xy[2] >= active->width + active->pad) xy[2] = active->width + active->pad - 1;
		if (xy[3] >= active->height) xy[3] = active->height - 1;
		if (xy[2] < xy[0] || xy[3] < xy[1]) flag = FALSE;
		fill_clip[0] = flag ? xy[0] : 0;
		fill_clip[1] = flag ? xy[1] : 0;
		fill_clip[2] = flag ? xy[2] : active->bitmap.fd_w - 1;
		fill_clip[3] = flag ? xy[3] : active->bitmap.fd_h - 1;
	}
	vs_clip (handle, flag, xy);
}

LOCAL VOID translate (WORD *xy, WORD count)
{
	WORD i;
	if (active && active->method == FRAME_BITMAP)
		for (i = 0; i < count; i += 2)
		{
			xy[i] -= active->x;
			xy[i + 1] -= active->y;
		}
}

GLOBAL VOID frame_v_pline (WORD handle, WORD count, WORD *xy)
{
	WORD copy[256], i;
	if (!active || active->method != FRAME_BITMAP) { v_pline (handle, count, xy); return; }
	if (count > 128) count = 128;
	for (i = 0; i < count * 2; i++) copy[i] = xy[i];
	translate (copy, count * 2);
	v_pline (handle, count, copy);
}

GLOBAL VOID frame_v_gtext (WORD handle, WORD x, WORD y, const char *text)
{
	if (active && active->method == FRAME_BITMAP) { x -= active->x; y -= active->y; }
	v_gtext (handle, x, y, text);
}

GLOBAL VOID frame_vsf_color (WORD handle, WORD color)
{
	fill_color = color;
	vsf_color (handle, color);
}

GLOBAL VOID frame_vswr_mode (WORD handle, WORD mode)
{
	fill_mode = mode;
	vswr_mode (handle, mode);
}

GLOBAL VOID frame_v_bar (WORD handle, WORD xy[4])
{
	WORD copy[4];
	memcpy (copy, xy, sizeof (copy)); translate (copy, 4);
	if (!fill_copied (handle, copy)) v_bar (handle, copy);
}

GLOBAL VOID frame_v_recfl (WORD handle, WORD xy[4])
{
	WORD copy[4];
	memcpy (copy, xy, sizeof (copy)); translate (copy, 4);
	if (!fill_copied (handle, copy)) vr_recfl (handle, copy);
}

GLOBAL VOID frame_v_pmarker (WORD handle, WORD count, WORD *xy)
{
	WORD copy[256], i;
	if (!active || active->method != FRAME_BITMAP) { v_pmarker (handle, count, xy); return; }
	if (count > 128) count = 128;
	for (i = 0; i < count * 2; i++) copy[i] = xy[i];
	translate (copy, count * 2);
	v_pmarker (handle, count, copy);
}
