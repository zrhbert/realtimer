#include "import.h"
#include "global.h"
#include "frame.h"
#include "realtspc.h"
#include "dispobj.h"
#include <gemx.h>
#include <mint/cookie.h>
#include <stdarg.h>

typedef struct {
	WORD method, handle, width, height, x, y, pad;
	BOOLEAN valid, screen_valid;
	RECT screen_area;
	MFDB bitmap;
} FRAME;

#define MAX_SCREEN_FRAMES 16

LOCAL WORD method = FRAME_AUTO, selected = FRAME_DIRECT, screen_handle;
LOCAL WORD physical_handle;
LOCAL WORD screen_width, screen_height, screen_planes;
LOCAL WORD screen_pixel_w, screen_pixel_h;
LOCAL VOID *screen_memory, *screen_buffer;
LOCAL VOID *logical_screen;
LOCAL LONG screen_size;
LOCAL FRAME *active;
LOCAL FRAME *screen_frames[MAX_SCREEN_FRAMES];
LOCAL BOOLEAN reuse_screen;
LOCAL BOOLEAN redirected;
LOCAL BOOLEAN initialized;
LOCAL BOOLEAN probe_result;
LOCAL BOOLEAN fill_by_copy, fill_clip_valid;
LOCAL MFDB fill_source;
LOCAL WORD fill_color = BLACK, fill_mode = MD_REPLACE, fill_clip[4];
LOCAL WORD bitmap_handle, bitmap_addr_high, bitmap_addr_low, bitmap_planes;
LOCAL WORD bitmap_width, bitmap_height, bitmap_stride, bitmap_stand;
LOCAL BOOLEAN log_started, log_failed;
LOCAL STR128 log_path, request_path;
LOCAL CONST CHAR *request_source = "default";
LOCAL CHAR request_value;

LOCAL CONST CHAR *method_name (WORD value)
{
	switch (value)
	{
		case FRAME_AUTO: return "auto";
		case FRAME_BITMAP: return "A (EdDI bitmap)";
		case FRAME_SCREEN: return "B (logical screen)";
		case FRAME_DIRECT: return "C (direct)";
	}
	return "unknown";
}

LOCAL VOID frame_log (CONST CHAR *format, ...)
{
	FILE *file;
	va_list args;
	if (log_failed) return;
	if (!log_started)
	{
		if (strlen (app_path) + sizeof ("FRAME.LOG") > sizeof (log_path))
			strcpy (log_path, "FRAME.LOG");
		else
			snprintf (log_path, sizeof (log_path), "%sFRAME.LOG", app_path);
	}
	file = fopen (log_path, log_started ? "a" : "w");
	if (!file)
	{
		fprintf (stderr, "FRAME.LOG: cannot open %s\n", log_path);
		log_failed = TRUE;
		return;
	}
	log_started = TRUE;
	va_start (args, format);
	vfprintf (file, format, args);
	va_end (args);
	if (ferror (file))
	{
		fprintf (stderr, "FRAME.LOG: cannot write %s\n", log_path);
		log_failed = TRUE;
	}
	if (fclose (file) && !log_failed)
	{
		fprintf (stderr, "FRAME.LOG: cannot close %s\n", log_path);
		log_failed = TRUE;
	}
}

LOCAL VOID frame_selection (WORD request, WORD selected)
{
	frame_log ("selection request=%s source=%s path=%s value=%c active=%s\n",
	           method_name (request), request_source, request_path, request_value ? request_value : '-',
	           method_name (selected));
}

LOCAL CONST CHAR *window_name (WORD class)
{
	switch (class)
	{
		case CLASS_A3D: return "A3D";
		case CLASS_CMO: return "CMO";
		case CLASS_PUF: return "PUF";
	}
	return "other";
}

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
	request_source = "default"; request_path[0] = 0; request_value = 0;
	if (env && env[0])
	{
		request_source = "environment"; request_value = env[0];
		strcpy (request_path, "RTM_FRAME");
		return env[0] == 'A' ? FRAME_BITMAP :
		       env[0] == 'B' ? FRAME_SCREEN : env[0] == 'C' ? FRAME_DIRECT : FRAME_AUTO;
	}
	file = fopen ("FRAME.CFG", "r");
	if (file) { request_source = "FRAME.CFG"; strcpy (request_path, "FRAME.CFG"); }
	else if (app_path[0])
	{
		snprintf (path, sizeof (path), "%sFRAME.CFG", app_path);
		file = fopen (path, "r");
		if (file) { request_source = "FRAME.CFG"; strcpy (request_path, path); }
	}
	if (!file) return FRAME_AUTO;
	if (fgets (value, sizeof (value), file) && value[0])
	{
		request_value = value[0];
		method = value[0] == 'A' ? FRAME_BITMAP : value[0] == 'B' ? FRAME_SCREEN :
		         value[0] == 'C' ? FRAME_DIRECT : FRAME_AUTO;
	}
	fclose (file);
	return method;
}

#define FILL_ROWS 16

LOCAL VOID copy_fill (WORD handle, MFDB *bitmap, WORD color, WORD xy[4])
{
	WORD points[8], colors[2], y, x1, y1, x2, y2;
	if (!fill_source.fd_addr) return;
	x1 = max (min (xy[0], xy[2]), 0); x2 = min (max (xy[0], xy[2]), bitmap->fd_w - 1);
	y1 = max (min (xy[1], xy[3]), 0); y2 = min (max (xy[1], xy[3]), bitmap->fd_h - 1);
	x2 = min (x2, fill_source.fd_w - 1);
	if (x1 > x2 || y1 > y2) return;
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
	frame_log ("bitmap probe %s black pixel=%d index=%d; white pixel=%d index=%d\n",
	           copy ? "copy" : "direct", pixel[0], index[0], pixel[1], index[1]);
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
	if (!handle)
	{
		frame_log ("bitmap probe FAIL: v_opnbm returned no handle\n");
		return FALSE;
	}
	if (!bitmap.fd_addr)
	{
		frame_log ("bitmap probe FAIL: v_opnbm returned no address (handle=%d)\n", handle);
		v_clsbm (handle);
		return FALSE;
	}
	if (!frame_bitmap_geometry (&bitmap, screen_planes) || bitmap.fd_w < (in[11] + 1) || bitmap.fd_h < 2)
	{
		frame_log ("bitmap probe FAIL: invalid geometry width=%d height=%d stride=%d planes=%d stand=%d\n",
		           bitmap.fd_w, bitmap.fd_h, bitmap.fd_wdwidth, bitmap.fd_nplanes, bitmap.fd_stand);
		v_clsbm (handle);
		return FALSE;
	}
	frame_log ("bitmap probe opened handle=%d width=%d height=%d stride=%d planes=%d stand=%d\n",
	           handle, bitmap.fd_w, bitmap.fd_h, bitmap.fd_wdwidth, bitmap.fd_nplanes, bitmap.fd_stand);
	xy[0] = xy[4] = 0; xy[1] = xy[5] = 0;
	xy[2] = xy[6] = screen_width - 1; xy[3] = xy[7] = 1;
	vs_clip (vdi_handle, FALSE, xy);
	vro_cpyfm (vdi_handle, S_ONLY, xy, &screen, &bitmap);
	vswr_mode (handle, MD_REPLACE);
	vsf_interior (handle, FIS_SOLID);
	usable = fill_arrives (handle, &bitmap, FALSE);
	if (!usable)
	{
		frame_log ("bitmap probe direct FAIL: fills did not change the bitmap\n");
		vro_cpyfm (vdi_handle, S_ONLY, xy, &bitmap, &screen);
		memset (&fill_source, 0, sizeof (fill_source));
		fill_source.fd_w = bitmap.fd_w; fill_source.fd_h = FILL_ROWS;
		fill_source.fd_wdwidth = bitmap.fd_wdwidth; fill_source.fd_nplanes = 1;
		fill_source.fd_addr = malloc ((LONG)bitmap.fd_wdwidth * 2 * FILL_ROWS);
		if (fill_source.fd_addr)
		{
			memset (fill_source.fd_addr, 0xff, (LONG)bitmap.fd_wdwidth * 2 * FILL_ROWS);
			usable = fill_by_copy = fill_arrives (handle, &bitmap, TRUE);
			if (!usable)
			{
				vro_cpyfm (vdi_handle, S_ONLY, xy, &bitmap, &screen);
				free (fill_source.fd_addr); fill_source.fd_addr = NULL;
			}
		}
		else frame_log ("bitmap probe copy FAIL: cannot allocate fill source\n");
	}
	v_clsbm (handle);
	frame_log ("bitmap probe %s fills=%s\n", usable ? "PASS" : "FAIL",
	           fill_by_copy ? "copy" : "direct");
	return usable;
}

LOCAL BOOLEAN fill_copied (WORD handle, WORD xy[4])
{
	WORD part[4];
	if (!fill_by_copy || !active || active->method != FRAME_BITMAP || fill_mode != MD_REPLACE)
		return FALSE;
	if (!fill_clip_valid) return TRUE;
	part[0] = max (min (xy[0], xy[2]), fill_clip[0]);
	part[1] = max (min (xy[1], xy[3]), fill_clip[1]);
	part[2] = min (max (xy[0], xy[2]), fill_clip[2]);
	part[3] = min (max (xy[1], xy[3]), fill_clip[3]);
	if (part[0] <= part[2] && part[1] <= part[3])
		copy_fill (handle, &active->bitmap, fill_color, part);
	return TRUE;
}

GLOBAL BOOLEAN frame_bitmap_default (WORD planes, BOOLEAN eddi)
{
	return eddi && planes > 0;
}

GLOBAL VOID frame_init (VOID)
{
	WORD request;
	BOOLEAN eddi, native;
	if (initialized) return;
	initialized = TRUE;
	screen_handle = vdi_handle;
	InvalidSignalPalette ();
	physical_handle = graf_handle (&screen_width, &screen_height, &screen_planes, &screen_planes);
	screen_info ();
	request = method == FRAME_AUTO ? requested () : method;
	selected = FRAME_DIRECT;
	eddi = cookie (C_EdDI);
	native = native_screen ();
	frame_log ("screen=%dx%d planes=%d physical=%d virtual=%d EdDI=%s native=%s\n",
	           screen_width, screen_height, screen_planes, physical_handle, screen_handle,
	           eddi ? "yes" : "no", native ? "yes" : "no");
	if (request == FRAME_BITMAP || (request == FRAME_AUTO && eddi))
	{
		if (!eddi) frame_log ("bitmap probe SKIP: EdDI cookie absent\n");
		else if (request == FRAME_AUTO && !frame_bitmap_default (screen_planes, eddi))
			frame_log ("bitmap probe SKIP: invalid screen depth %d\n", screen_planes);
		else if (bitmap_probe ()) selected = FRAME_BITMAP;
		goto done;
	}
	if (request == FRAME_DIRECT) goto done;
	if (request == FRAME_AUTO && !eddi)
		frame_log ("bitmap probe SKIP: EdDI cookie absent\n");
	if (!native)
	{
		frame_log ("native screen probe SKIP: not a supported native TT mode\n");
		goto done;
	}
	screen_size = ((LONG)screen_width + 15) / 16 * 2 * screen_height * screen_planes;
	if (screen_size <= 0 || screen_size > 2L * 1024 * 1024)
	{
		frame_log ("native screen probe SKIP: unsupported buffer size %ld\n", screen_size);
		goto done;
	}
	screen_memory = malloc (screen_size + 256L);
	if (!screen_memory)
	{
		frame_log ("native screen probe FAIL: cannot allocate %ld bytes\n", screen_size);
		goto done;
	}
	screen_buffer = (VOID *)(((ULONG)screen_memory + 255L) & ~255L);
	probe_result = screen_probe ();
	frame_log ("native screen probe %s\n", probe_result ? "PASS" : "FAIL");
	if (probe_result) selected = FRAME_SCREEN;
	else { free (screen_memory); screen_memory = screen_buffer = NULL; }
done:
	frame_selection (request, selected);
}

GLOBAL VOID frame_term (VOID)
{
	WORD i;
	for (i = 0; i < MAX_SCREEN_FRAMES; i++)
	{
		if (screen_frames[i]) screen_frames[i]->screen_valid = FALSE;
		screen_frames[i] = NULL;
	}
	screen_restore ();
	if (screen_memory) free (screen_memory);
	screen_memory = screen_buffer = NULL;
	if (fill_source.fd_addr) free (fill_source.fd_addr);
	fill_source.fd_addr = NULL;
	fill_by_copy = fill_clip_valid = FALSE;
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
	request_source = "programmatic override"; request_path[0] = 0; request_value = 0;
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
	FRAME *frame;
	if (selected != FRAME_BITMAP || !frame_supported (window)) return FALSE;
	frame = (FRAME *)window->frame;
	return !frame || frame->method != FRAME_DIRECT;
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

GLOBAL BOOLEAN frame_bitmap_geometry (CONST MFDB *bitmap, WORD screen_planes)
{
	WORD stride = (bitmap->fd_w + 15) / 16;
	if (!bitmap->fd_addr || bitmap->fd_w <= 0 || bitmap->fd_h <= 0 ||
	    bitmap->fd_nplanes <= 0 || bitmap->fd_stand != 0) return FALSE;
	if (bitmap->fd_nplanes != 1 && bitmap->fd_nplanes < screen_planes) return FALSE;
	if (bitmap->fd_nplanes == 1 && screen_planes > 1)
		stride = (WORD)(((LONG)bitmap->fd_w * screen_planes + 15) / 16);
	return bitmap->fd_wdwidth >= stride;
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
	if (!frame->handle || !frame_bitmap_geometry (&frame->bitmap, screen_planes) ||
	    frame->bitmap.fd_w < frame->width + frame->pad || frame->bitmap.fd_h < frame->height)
	{
		frame_log ("window=%s handle=%d fallback=C (direct) global=%s: bitmap handle=%d address=%04x%04x size=%dx%d stride=%d planes=%d stand=%d requested=%dx%d pad=%d screen_planes=%d\n",
		           window_name (window->class), window->handle, method_name (selected),
		           frame->handle, bitmap_addr_high, bitmap_addr_low, bitmap_width, bitmap_height,
		           bitmap_stride, bitmap_planes, bitmap_stand, frame->width, frame->height, frame->pad, screen_planes);
		bitmap_close (frame);
		frame->method = FRAME_DIRECT;
		return FALSE;
	}
	frame_log ("window=%s handle=%d bitmap open handle=%d size=%dx%d stride=%d planes=%d stand=%d\n",
	           window_name (window->class), window->handle, frame->handle, bitmap_width, bitmap_height,
	           bitmap_stride, bitmap_planes, bitmap_stand);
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
	xy[0] = 0; xy[1] = 0; xy[2] = screen_width - 1; xy[3] = screen_height - 1;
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

/* Remember which window area of the shared screen buffer is current, so
   display-object updates can skip copying the screen into the buffer. */
LOCAL VOID screen_track (FRAME *frame, WINDOWP window, CONST RECT *dirty)
{
	WORD i, slot = -1;
	RECT drawn = window->scroll, other;
	BOOLEAN full = dirty && rc_intersect (dirty, &drawn) && drawn.w == window->scroll.w &&
	               drawn.h == window->scroll.h;
	if (!dirty) drawn.w = drawn.h = 0;
	for (i = 0; i < MAX_SCREEN_FRAMES; i++)
	{
		if (screen_frames[i] == frame) slot = i;
		else if (screen_frames[i] && screen_frames[i]->screen_valid)
		{
			other = screen_frames[i]->screen_area;
			if (drawn.w > 0 && drawn.h > 0 && rc_intersect (&drawn, &other))
				screen_frames[i]->screen_valid = FALSE;
		}
	}
	if (slot < 0)
		for (i = 0; i < MAX_SCREEN_FRAMES && slot < 0; i++)
			if (!screen_frames[i]) { screen_frames[i] = frame; slot = i; }
	if (full && slot >= 0 && frame_full_visible (window))
	{
		frame->screen_area = window->scroll;
		frame->screen_valid = TRUE;
	}
	else if (!rc_equal (&frame->screen_area, &window->scroll) || !frame_full_visible (window))
		frame->screen_valid = FALSE;
}

GLOBAL BOOLEAN frame_begin (WINDOWP window, CONST RECT *dirty)
{
	FRAME *frame;
	if (active || !frame_supported (window) || selected == FRAME_DIRECT) return FALSE;
	if (!window->frame)
	{
		window->frame = malloc (sizeof (FRAME));
		if (!window->frame)
		{
			frame_log ("window=%s handle=%d fallback=C (direct) global=%s: cannot allocate frame\n",
			           window_name (window->class), window->handle, method_name (selected));
			return FALSE;
		}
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
	if (frame->method == FRAME_SCREEN && reuse_screen && frame->screen_valid &&
	    rc_equal (&frame->screen_area, &window->scroll) && frame_full_visible (window))
		;	/* The shared buffer still holds this window's last full redraw. */
	else if (!frame->valid || frame->method == FRAME_SCREEN)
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
	{
		screen_restore ();
		screen_track (frame, window, dirty);
	}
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

GLOBAL BOOLEAN frame_begin_display (WINDOWP window, CONST RECT *dirty)
{
	BOOLEAN framed;
	reuse_screen = TRUE;
	framed = frame_begin (window, dirty);
	reuse_screen = FALSE;
	return framed;
}

GLOBAL VOID frame_close (WINDOWP window)
{
	FRAME *frame;
	WORD i;
	if (!window || !window->frame) return;
	frame = (FRAME *)window->frame;
	for (i = 0; i < MAX_SCREEN_FRAMES; i++)
		if (screen_frames[i] == frame) screen_frames[i] = NULL;
	bitmap_close (frame);
	free (frame);
	window->frame = NULL;
}

GLOBAL VOID frame_clip (WORD handle, BOOLEAN flag, WORD xy[4])
{
	if (active && active->method == FRAME_BITMAP)
	{
		BOOLEAN empty;
		xy[0] -= active->x; xy[1] -= active->y;
		xy[2] -= active->x; xy[3] -= active->y;
		if (xy[0] < 0) xy[0] = 0;
		if (xy[1] < 0) xy[1] = 0;
		if (xy[2] >= active->width + active->pad) xy[2] = active->width + active->pad - 1;
		if (xy[3] >= active->height) xy[3] = active->height - 1;
		empty = xy[2] < xy[0] || xy[3] < xy[1];
		fill_clip_valid = !flag || !empty;
		fill_clip[0] = flag && !empty ? xy[0] : 0;
		fill_clip[1] = flag && !empty ? xy[1] : 0;
		fill_clip[2] = flag && !empty ? xy[2] : active->bitmap.fd_w - 1;
		fill_clip[3] = flag && !empty ? xy[3] : active->bitmap.fd_h - 1;
		if (empty) flag = FALSE;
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

/* The MFDB and origin that drawing currently lands in: the window bitmap
   (method A) or the logical screen (B and C; B redirects it to a buffer). */
LOCAL MFDB *draw_target (MFDB *screen, WORD *dx, WORD *dy, WORD *w, WORD *h)
{
	memset (screen, 0, sizeof (MFDB));
	if (active && active->method == FRAME_BITMAP)
	{
		*dx = active->x; *dy = active->y;
		*w = active->width + active->pad; *h = active->height;
		return &active->bitmap;
	}
	*dx = *dy = 0; *w = screen_width; *h = screen_height;
	return screen;
}

GLOBAL VOID frame_free_area (MFDB *buffer)
{
	if (buffer->fd_addr) free (buffer->fd_addr);
	memset (buffer, 0, sizeof (MFDB));
}

/* Copy a fully drawn, fully clip-visible area of the drawing target into
   buffer (allocated as needed). Returns FALSE if it cannot be captured. */
GLOBAL BOOLEAN frame_save_area (MFDB *buffer, CONST RECT *area)
{
	MFDB screen, *target;
	RECT part = *area;
	WORD xy[8], dx, dy, w, h;
	if (area->w <= 0 || area->h <= 0 || screen_planes <= 0 || !rc_intersect (&clip, &part) ||
	    part.w != area->w || part.h != area->h) return FALSE;
	target = draw_target (&screen, &dx, &dy, &w, &h);
	if (area->x - dx < 0 || area->y - dy < 0 || area->x - dx + area->w > w ||
	    area->y - dy + area->h > h) return FALSE;
	if (!buffer->fd_addr || buffer->fd_w != area->w || buffer->fd_h != area->h ||
	    buffer->fd_nplanes != screen_planes)
	{
		frame_free_area (buffer);
		buffer->fd_wdwidth = (area->w + 15) / 16;
		buffer->fd_addr = malloc ((LONG)buffer->fd_wdwidth * 2 * area->h * screen_planes);
		if (!buffer->fd_addr) return FALSE;
		buffer->fd_w = area->w; buffer->fd_h = area->h;
		buffer->fd_nplanes = screen_planes; buffer->fd_stand = 0;
	}
	xy[0] = area->x - dx; xy[1] = area->y - dy;
	xy[2] = xy[0] + area->w - 1; xy[3] = xy[1] + area->h - 1;
	xy[4] = 0; xy[5] = 0; xy[6] = area->w - 1; xy[7] = area->h - 1;
	vro_cpyfm (vdi_handle, S_ONLY, xy, target, buffer);
	return TRUE;
}

/* Copy buffer back to area of the drawing target, limited to clip. */
GLOBAL BOOLEAN frame_load_area (MFDB *buffer, CONST RECT *area)
{
	MFDB screen, *target;
	RECT part = *area;
	WORD xy[8], dx, dy, w, h;
	if (!buffer->fd_addr || buffer->fd_w != area->w || buffer->fd_h != area->h ||
	    buffer->fd_nplanes != screen_planes) return FALSE;
	if (!rc_intersect (&clip, &part)) return TRUE;
	target = draw_target (&screen, &dx, &dy, &w, &h);
	xy[0] = part.x - area->x; xy[1] = part.y - area->y;
	xy[2] = xy[0] + part.w - 1; xy[3] = xy[1] + part.h - 1;
	xy[4] = part.x - dx; xy[5] = part.y - dy;
	xy[6] = xy[4] + part.w - 1; xy[7] = xy[5] + part.h - 1;
	vro_cpyfm (vdi_handle, S_ONLY, xy, buffer, target);
	return TRUE;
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
