#include "../src/import.h"
#undef wind_get
#define wind_get(a,b,c,d,e,f) test_puf_wind_get(a,b,c,d,e,f)
#define mem_avail test_puf_mem_avail
#define mem_alloc test_puf_mem_alloc
#define mem_free test_puf_mem_free
#define daktstatus test_puf_daktstatus
#define set_daktstat test_puf_set_daktstat
#define close_daktstat test_puf_close_daktstat
#define destroy_obj test_puf_destroy_obj
#define var_get_value test_puf_var_get_value
#define update_var test_puf_update_var
#define redraw_window test_puf_redraw_window
#define set_sliders test_puf_set_sliders
#define clr_scroll test_puf_clr_scroll
#define clr_area test_puf_clr_area
#define v_gtext test_puf_v_gtext
#define v_pline test_puf_v_pline
#define SetTextDispobjValue test_puf_set_text_value
#define search_window_object test_puf_search_window_object
#define top_window test_puf_top_window
#define open_alert test_puf_open_alert
#define select_file test_puf_select_file
VOID test_puf_v_gtext (WORD handle, WORD x, WORD y, const char *text);
VOID test_puf_v_pline (WORD handle, WORD count, WORD *xy);
WORD test_puf_wind_get (WORD handle, WORD field, WORD *x, WORD *y, WORD *w, WORD *h);
#include "../src/puf.c"
#undef mem_alloc
#undef redraw_window
#undef set_sliders
#undef clr_scroll
#undef clr_area
#undef v_gtext
#undef v_pline
#undef wind_get
#undef SetTextDispobjValue
#undef search_window_object
#undef top_window
extern WINDOWP search_window_object (WORD class, WORD mode, OBJECT *object);
extern VOID top_window (WINDOWP window);

extern VOID redraw_window (WINDOWP window, CONST RECT *area);
extern VOID set_sliders (WINDOWP window, WORD which, WORD mode);
extern VOID clr_scroll (WINDOWP window);
extern VOID clr_area (CONST RECT *area);
extern VOID v_gtext (WORD handle, WORD x, WORD y, const char *text);
extern VOID v_pline (WORD handle, WORD count, WORD *xy);
extern BOOL SetTextDispobjValue (DISPOBJP object, LONG value);
extern VOID *mem_alloc (LONG size);
extern WORD open_alert (BYTE *message);
extern BOOLEAN select_file (BYTE *name, BYTE *path, BYTE *suffix, BYTE *label, BYTE *filename);

static int capture_redraws, render_redraws, redraw_count;
static int text_draws, cursor_draws;
static int ruler_draws, zoom_draws;
static WORD label_colors[MAXSIGNALS];
static int cursor_x = -1, cursor_rects, cursor_rect_index, cursor_gets;
static RECT cursor_visible[2];

BOOL test_puf_set_text_value (DISPOBJP object, LONG value)
{
	BOOL changed = SetTextDispobjValue (object, value);
	if (capture_redraws && changed) text_draws++;
	return changed;
}

VOID test_puf_v_gtext (WORD handle, WORD x, WORD y, const char *text)
{
	if (capture_redraws && strlen (text) == 1 && text[0] >= '0' && text[0] <= '8')
	{
		WORD attributes[10];
		vqt_attributes (handle, attributes);
		label_colors[text[0] - '0'] = attributes[1];
	}
	if (capture_redraws && strlen (text) == 6 && strchr ("XYZV", text[0]))
		text_draws++;
	if (capture_redraws && strlen (text) == 9 && text[2] == ':' && text[5] == '.')
		ruler_draws++;
	if (capture_redraws && strncmp (text, "+/-", 3) == 0) zoom_draws++;
	v_gtext (handle, x, y, text);
}

VOID test_puf_v_pline (WORD handle, WORD count, WORD *xy)
{
	if (capture_redraws && count == 2 && xy[0] == xy[2] && xy[1] != xy[3] &&
	    (cursor_x < 0 || xy[0] == cursor_x))
		cursor_draws++;
	v_pline (handle, count, xy);
}

WORD test_puf_wind_get (WORD handle, WORD field, WORD *x, WORD *y, WORD *w, WORD *h)
{
	RECT rect = {0, 0, 0, 0};
	if (!cursor_rects) return mt_wind_get (handle, field, x, y, w, h, aes_global);
	cursor_gets++;
	if (field == WF_FIRSTXYWH) cursor_rect_index = 0;
	if (cursor_rect_index < cursor_rects) rect = cursor_visible[cursor_rect_index++];
	*x = rect.x; *y = rect.y; *w = rect.w; *h = rect.h;
	return 1;
}

static STATUS state;
static SETUP setup;
static EDIT actual;
static RTMCLASS module;
static WINDOW window;
static PUFEVENT head, events[5];
static LONG output_variables[MAXSYSVARS];
static int resets, freed_buffers, freed_locator, destroyed;
static int fail_allocations, allocation_attempts;
static WINDOWP setup_target;
static WINDOW setup_dialog;
static BOOLEAN capture_setup;
static BOOLEAN capture_buffer;
static WORD buffer_alert_choice, buffer_alerts;
static CHAR buffer_selected[128];

WORD test_puf_open_alert (BYTE *message)
{
	if (capture_buffer) { buffer_alerts++; return buffer_alert_choice; }
	return open_alert (message);
}

BOOLEAN test_puf_select_file (BYTE *name, BYTE *path, BYTE *suffix, BYTE *label, BYTE *filename)
{
	if (!capture_buffer) return select_file (name, path, suffix, label, filename);
	if (!buffer_selected[0]) return FALSE;
	strcpy (filename, buffer_selected);
	return TRUE;
}

WINDOWP test_puf_search_window_object (WORD class, WORD mode, OBJECT *object)
{
	if (capture_setup) return &setup_dialog;
	return search_window_object (class, mode, object);
}
VOID test_puf_top_window (WINDOWP window)
{
	if (capture_setup) { setup_target = window; return; }
	top_window (window);
}
static RECT redraws[16];
static int clear_count, cube_draws, cube_full_draws, cube_incremental_draws;
static VOID (*original_cube_draw) (DISPOBJP);

static VOID test_cube_draw (DISPOBJP cube)
{
	cube_draws++;
	if (cube->new) cube_full_draws++;
	if (cube->status->space.kneu && !cube->new) cube_incremental_draws++;
	original_cube_draw (cube);
}

VOID test_puf_clr_scroll (WINDOWP window)
{
	if (capture_redraws) clear_count++;
	clr_scroll (window);
}

VOID test_puf_clr_area (CONST RECT *area)
{
	if (capture_redraws) clear_count++;
	clr_area (area);
}

VOID test_puf_redraw_window (WINDOWP window, CONST RECT *area)
{
	if (!capture_redraws)
		redraw_window (window, area);
	else if (redraw_count < 16)
	{
		redraws[redraw_count++] = *area;
		if (render_redraws)
		{
			set_clip (TRUE, area);
			wi_draw_mod (window);
		}
	}
}

VOID test_puf_set_sliders (WINDOWP window, WORD which, WORD mode)
{
	if (!capture_redraws) set_sliders (window, which, mode);
}

LONG test_puf_var_get_value (RTMCLASSP var, UWORD variable)
{
	return output_variables[variable];
}

VOID test_puf_update_var (RTMCLASSP var, UWORD variable, LONG value, BOOL resend)
{
	output_variables[variable] = value;
}

VOID test_puf_prepare_output (SHORT source, WORD channel1, WORD port1,
                              WORD channel2, WORD port2)
{
	mem_set (&state, 0, (UWORD)sizeof (state));
	mem_set (output_variables, 0, (UWORD)sizeof (output_variables));
	module.status = &state;
	module.special = source;
	puf_module = &module;
	state.new = TRUE;
	output_variables[VAR_CMI_CHANNEL1] = channel1;
	output_variables[VAR_CMI_PORT1] = port1;
	output_variables[VAR_CMI_CHANNEL2] = channel2;
	output_variables[VAR_CMI_PORT2] = port2;
}

BOOLEAN test_puf_output (PUF_INF *current, PUF_INF *previous, BOOLEAN force)
{
	return midi_out_puf (&module, current, previous, force);
}

LONG test_puf_output_value (UWORD variable)
{
	return output_variables[variable];
}

LONG test_puf_mem_avail (VOID)
{
	return 1000;
}

VOID *test_puf_mem_alloc (LONG size)
{
	if (fail_allocations && allocation_attempts++ < 64) return NULL;
	return mem_alloc (size);
}

VOID test_puf_mem_free (VOID *ptr)
{
	if (ptr == state.locator)
	{
		freed_locator++;
		return;
	}
	if (ptr == state.events_p || ptr == state.koors_p ||
	    ptr == state.tracks_p || ptr == state.vols_p)
		freed_buffers++;
	free (ptr);
}

VOID test_puf_daktstatus (const BYTE *title, const BYTE *text) {}
VOID test_puf_set_daktstat (WORD percent) {}
VOID test_puf_close_daktstat (VOID) {}
VOID test_puf_destroy_obj (RTMCLASSP module) { destroyed++; }

static VOID reset_probe (RTMCLASSP module)
{
	resets++;
}

static PUF_INF *record_probe (RTMCLASSP module, PUF_INF *event)
{
	event->koors->koor[1].koor.x = 37;
	event->koors->koor[1].koor.y = -22;
	event->koors->koor[1].koor.z = 11;
	event->koors->koor[1].volume = 93;
	return event;
}

int test_puf_timeline_render (FILE *out)
{
	static WORD text_pixels[256 * 64], cube_pixels[48 * 48], text_snapshot[256 * 64];
	STATUS display = {0};
	RTMCLASS display_module = {0};
	EDIT display_edit = {0};
	SETUP display_setup = {0};
	WINDOW display_window = {0};
	KOOR_ALL samples[3] = {0};
	RECT old_desk = desk, old_clip = clip;
	WORD old_handle = vdi_handle, old_wchar = gl_wchar, old_hchar = gl_hchar, old_colors = colors;
	WORD work_in[11], work_out[57], width, height, cell_width, cell_height;
	WORD x, y, pixel, color, tick, background, text_x, text_y, cube_x, cube_y;
	WORD min_x, max_x, min_y, max_y;
	WORD attributes[10], extent[8], font_height, font_width, glyph_rows[4];
	POINT_2D point;
	SPACESTATP space;
	RECT cube_work;
	LONG updates;
	int i, different_text, different_cube, next_fits, failures = 0;
	if (PUF_DEFAULT_ZOOM != 1)
	{ fputs ("FAIL PUF default event width is not one\n", out); failures++; }

	if (appl_init () < 0)
	{
		fputs ("FAIL initializing AES for PUF timeline rendering\n", out);
		return 1;
	}
	vdi_handle = graf_handle (&width, &height, &cell_width, &cell_height);
	gl_wchar = width;
	gl_hchar = height;
	for (i = 0; i < 10; i++) work_in[i] = 1;
	work_in[10] = RC;
	v_opnvwk (work_in, &vdi_handle, work_out);
	colors = work_out[13];
	if (!vdi_handle)
	{
		fputs ("FAIL opening VDI workstation for PUF timeline rendering\n", out);
		failures = 1;
		goto done;
	}
	if (6 * gl_wchar > 256 || gl_hchar > 64)
	{
		fputs ("FAIL unsupported font size in PUF timeline rendering test\n", out);
		failures = 1;
		goto close_vdi;
	}
	desk.x = desk.y = 0;
	desk.w = work_out[0] + 1;
	desk.h = work_out[1] + 1;
	display_window.scroll.x = 16;
	display_window.scroll.y = 16;
	display_window.scroll.w = 320;
	display_window.scroll.h = 210;
	display_window.module = &display_module;
	display_module.status = &display;
	display.koors_p = samples;
	display.max_events = 2;
	display.timeline_zoom = 4;
	display.posit = 2 * QUANT;
	display.record = display.play = TRUE;
	display.timeline_record_pos = 1;
	display.timeline_record_valid = TRUE;
	samples[1].koor[0].koor.x = 37;
	samples[2].koor[0].koor.x = -17;
	render_redraws = TRUE;
	if (!timeline_init_cube (&display_window))
	{
		fputs ("FAIL creating PUF CMO display object\n", out);
		failures = 1;
		goto close_vdi;
	}
	timeline_value_font (&display);
	vqt_attributes (vdi_handle, attributes);
	vqt_extent (vdi_handle, "X  -63", extent);
	font_height = extent[5] - extent[1];
	if (font_height < 0) font_height = -font_height;
	font_height++;
	font_width = extent[2] - extent[0];
	if (font_width < 0) font_width = -font_width;
	if (attributes[7] != display.timeline_font ||
	    display.timeline_font_height != font_height ||
	    display.timeline_font_width != attributes[6] ||
	    font_height >= PUF_LANE_HEIGHT || font_width > 7 * display.timeline_font_width)
	{
		fprintf (out, "FAIL PUF KOO native font and non-overlapping text extent (%d %d %d %d %d %d %d %d)\n",
		         attributes[6], attributes[7], display.timeline_font, display.timeline_font_width,
		         display.timeline_font_height, font_width, font_height, PUF_LANE_HEIGHT);
		failures++;
	}
	space = &display.timeline_cube->status->space;
	if (space->color_signal)
	{
		fputs ("FAIL PUF cube color override was set before drawing a signal\n", out);
		failures++;
	}
	cube_work.w = cube_work.h = display.timeline_cube_work;
	cube_work.x = cube_work.y = (PUF_CUBE_SIZE - cube_work.w) / 2;
	display.timeline_cube->set_work (display.timeline_cube, &cube_work);
	min_x = min_y = PUF_CUBE_SIZE;
	max_x = max_y = 0;
	for (i = 0; i < space->spaceform->num_vertices; i++)
	{
		space->projection (display.timeline_cube, &space->spaceform->vertex[i], &point);
		if (point.x < min_x) min_x = point.x;
		if (point.x > max_x) max_x = point.x;
		if (point.y < min_y) min_y = point.y;
		if (point.y > max_y) max_y = point.y;
	}
	if (min_x < 0 || min_y < 0 || max_x >= PUF_CUBE_SIZE ||
	    max_y >= PUF_CUBE_SIZE || (max_x - min_x < 40 && max_y - min_y < 40))
	{
		fputs ("FAIL PUF cube fit within preview square\n", out);
		failures++;
	}
	cube_work.w = cube_work.h = display.timeline_cube_work + 1;
	cube_work.x = cube_work.y = (PUF_CUBE_SIZE - cube_work.w) / 2;
	display.timeline_cube->set_work (display.timeline_cube, &cube_work);
	next_fits = TRUE;
	for (i = 0; i < space->spaceform->num_vertices; i++)
	{
		space->projection (display.timeline_cube, &space->spaceform->vertex[i], &point);
		if (point.x < 0 || point.x >= PUF_CUBE_SIZE ||
		    point.y < 0 || point.y >= PUF_CUBE_SIZE) next_fits = FALSE;
	}
	if (next_fits)
	{
		fputs ("FAIL PUF cube is not maximally fitted\n", out);
		failures++;
	}
	v_hide_c (vdi_handle);
	set_clip (TRUE, &display_window.scroll);
	capture_redraws = TRUE;
	wi_draw_mod (&display_window);
	capture_redraws = FALSE;
	if (label_colors[0] != BLACK || label_colors[1] != signal_color (0) ||
	    space->color_signal < 2 || space->color_signal > MAXSIGNALS ||
	    (colors > 2 && label_colors[1] == BLACK))
	{
		fprintf (out, "FAIL PUF signal numbers and cube do not use the corresponding A3D colors (%d %d %d %d)\n",
		         label_colors[0], label_colors[1], signal_color (0), space->color_signal);
		failures++;
	}
	text_x = display_window.scroll.x + 54 + 2 * gl_wchar;
	text_y = display_window.scroll.y + PUF_HEADER_HEIGHT + 4;
	cube_x = display_window.scroll.x + 2 * gl_wchar;
	cube_y = display_window.scroll.y + PUF_HEADER_HEIGHT + (PUF_TRACK_HEIGHT - 48) / 2;
	for (i = 0; i < 4; i++) glyph_rows[i] = 0;
	for (y = 0; y < 4 * PUF_LANE_HEIGHT; y++)
		for (x = 0; x < 7 * display.timeline_font_width; x++)
		{
			v_get_pixel (vdi_handle, text_x + x, text_y + y, &pixel, &color);
			if (pixel) glyph_rows[y / PUF_LANE_HEIGHT]++;
		}
	if (!glyph_rows[0] || !glyph_rows[1] || !glyph_rows[2] || !glyph_rows[3] ||
	    glyph_rows[0] >= PUF_LANE_HEIGHT * 7 * display.timeline_font_width / 2)
	{
		fputs ("FAIL PUF KOO text visible in separate rows\n", out);
		failures++;
	}
	original_cube_draw = display.timeline_cube->draw;
	display.timeline_cube->draw = test_cube_draw;
	for (y = 0; y < gl_hchar; y++)
		for (x = 0; x < 6 * gl_wchar; x++)
		{
			v_get_pixel (vdi_handle, text_x + x, text_y + y, &pixel, &color);
			text_pixels[y * 256 + x] = pixel;
		}
	for (y = 0; y < 48; y++)
		for (x = 0; x < 48; x++)
		{
			v_get_pixel (vdi_handle, cube_x + x, cube_y + y, &pixel, &color);
			cube_pixels[y * 48 + x] = pixel;
		}
	x = display_window.scroll.x + PUF_FIXED_WIDTH;
	y = display_window.scroll.y + gl_hchar + 2;
	v_get_pixel (vdi_handle, x, y, &tick, &color);
	v_get_pixel (vdi_handle, x + 5, y, &background, &color);
	if (tick == background)
	{
		fputs ("FAIL PUF timeline ruler tick\n", out);
		failures++;
	}
	samples[1].koor[0].koor.x = -25;
	wi_draw_mod (&display_window);
	different_text = different_cube = 0;
	for (y = 0; y < gl_hchar; y++)
		for (x = 0; x < 6 * gl_wchar; x++)
		{
			v_get_pixel (vdi_handle, text_x + x, text_y + y, &pixel, &color);
			if (pixel != text_pixels[y * 256 + x]) different_text++;
			text_pixels[y * 256 + x] = pixel;
		}
	for (y = 0; y < 48; y++)
		for (x = 0; x < 48; x++)
		{
			v_get_pixel (vdi_handle, cube_x + x, cube_y + y, &pixel, &color);
			if (pixel != cube_pixels[y * 48 + x]) different_cube++;
			cube_pixels[y * 48 + x] = pixel;
		}
	if (!different_text || !different_cube)
	{
		fputs ("FAIL PUF recorded-value text or CMO cube redraw\n", out);
		failures++;
	}
	display.timeline_last_valid = TRUE;
	display.timeline_last_pos = 2;
	display.timeline_last_values = samples[1];
	display_window.doc.w = 1000;
	capture_redraws = TRUE;
	redraw_count = 0;
	updates = puf_display_updates;
	timeline_update (&display_window, &display);
	if (redraw_count || puf_display_updates != updates)
	{
		fputs ("FAIL PUF unchanged values avoid any redraw\n", out);
		failures++;
	}
	samples[1].koor[0].volume = 12;
	redraw_count = 0;
	text_draws = 0;
	updates = puf_display_updates;
	timeline_update (&display_window, &display);
	if (redraw_count || text_draws != 1 || puf_display_updates != updates + 1)
	{
		fputs ("FAIL PUF volume-only redraw\n", out);
		failures++;
	}
	samples[1].koor[0].koor.x = 7;
	redraw_count = 0;
	text_draws = 0;
	clear_count = cube_draws = cube_full_draws = cube_incremental_draws = 0;
	timeline_update (&display_window, &display);
	if (redraw_count != 1 || redraws[0].x != cube_x || text_draws != 1 ||
	    clear_count != 0 || cube_draws != 1 || cube_full_draws != 0 ||
	    cube_incremental_draws != 1)
	{
		fprintf (out, "FAIL PUF coordinate-only redraw (%d %d %d %d %d %d)\n",
		         redraw_count, text_draws, clear_count, cube_draws, cube_full_draws, cube_incremental_draws);
		failures++;
	}
	different_text = different_cube = 0;
	for (y = 0; y < gl_hchar; y++)
		for (x = 0; x < 6 * gl_wchar; x++)
		{
			v_get_pixel (vdi_handle, text_x + x, text_y + y, &pixel, &color);
			if (pixel != text_pixels[y * 256 + x]) different_text++;
		}
	for (y = 0; y < PUF_CUBE_SIZE; y++)
		for (x = 0; x < PUF_CUBE_SIZE; x++)
		{
			v_get_pixel (vdi_handle, cube_x + x, cube_y + y, &pixel, &color);
			if (pixel != cube_pixels[y * PUF_CUBE_SIZE + x]) different_cube++;
		}
	if (!different_text || !different_cube)
	{
		fputs ("FAIL PUF partial redraw updates coordinate text and cube\n", out);
		failures++;
	}
	for (y = 0; y < PUF_CUBE_SIZE; y++)
		for (x = 0; x < PUF_CUBE_SIZE; x++)
		{
			v_get_pixel (vdi_handle, cube_x + x, cube_y + y, &pixel, &color);
			cube_pixels[y * PUF_CUBE_SIZE + x] = pixel;
		}
	/* The same values must be identical after an explicit full redraw. */
	display.timeline_cube->reset (display.timeline_cube);
	capture_redraws = FALSE;
	set_clip (TRUE, &display_window.scroll);
	wi_draw_mod (&display_window);
	different_cube = 0;
	for (y = 0; y < PUF_CUBE_SIZE; y++)
		for (x = 0; x < PUF_CUBE_SIZE; x++)
		{
			v_get_pixel (vdi_handle, cube_x + x, cube_y + y, &pixel, &color);
			if (pixel != cube_pixels[y * PUF_CUBE_SIZE + x]) different_cube++;
		}
	if (different_cube)
	{
		fputs ("FAIL PUF incremental cube differs from full redraw\n", out);
		failures++;
	}
	/* Stopping switches from the recorded sample to the transport sample. */
	display.play = FALSE;
	display.timeline_record_valid = FALSE;
	capture_redraws = TRUE;
	redraw_count = 0;
	text_draws = 0;
	timeline_update (&display_window, &display);
	if (redraw_count != 1 || redraws[0].x != cube_x || text_draws != 2)
	{
		fprintf (out, "FAIL PUF stop redraw includes full value text and incremental cube (%d %d %d)\n",
		         redraw_count, text_draws, redraws[0].x);
		failures++;
	}
	for (y = 0; y < PUF_LANE_HEIGHT; y++)
		for (x = 0; x < 7 * display.timeline_font_width; x++)
		{
			v_get_pixel (vdi_handle, text_x + x, text_y + y, &pixel, &color);
			text_snapshot[y * 256 + x] = pixel;
		}
	display.play = TRUE;
	display.timeline_record_valid = TRUE;
	redraw_count = 0;
	text_draws = 0;
	timeline_update (&display_window, &display);
	if (redraw_count != 1 || redraws[0].x != cube_x || text_draws != 2)
	{
		fprintf (out, "FAIL PUF restart redraw includes full value text and incremental cube (%d %d %d)\n",
		         redraw_count, text_draws, redraws[0].x);
		failures++;
	}
	different_text = 0;
	for (y = 0; y < PUF_LANE_HEIGHT; y++)
		for (x = 0; x < 7 * display.timeline_font_width; x++)
		{
			v_get_pixel (vdi_handle, text_x + x, text_y + y, &pixel, &color);
			if (pixel != text_snapshot[y * 256 + x]) different_text++;
			text_snapshot[y * 256 + x] = pixel;
		}
	if (!different_text)
	{
		fputs ("FAIL PUF stop and restart select different values\n", out);
		failures++;
	}
	capture_redraws = FALSE;
	set_clip (TRUE, &display_window.scroll);
	wi_draw_mod (&display_window);
	different_text = 0;
	for (y = 0; y < PUF_LANE_HEIGHT; y++)
		for (x = 0; x < 7 * display.timeline_font_width; x++)
		{
			v_get_pixel (vdi_handle, text_x + x, text_y + y, &pixel, &color);
			if (pixel != text_snapshot[y * 256 + x]) different_text++;
		}
	if (different_text)
	{
		fputs ("FAIL PUF partial text redraw clips or leaves old pixels\n", out);
		failures++;
	}
	{
		RECT area = display_window.scroll;
		area.x += PUF_FIXED_WIDTH + 80;
		area.w = 12;
		area.h = PUF_HEADER_HEIGHT;
		capture_redraws = TRUE;
		ruler_draws = zoom_draws = 0;
		set_clip (TRUE, &area);
		wi_draw_mod (&display_window);
		if (ruler_draws || zoom_draws)
		{
			fprintf (out, "FAIL PUF partial ruler redraw formats invisible labels (%d %d)\n",
			         ruler_draws, zoom_draws);
			failures++;
		}
		capture_redraws = FALSE;
	}
	{
		RECT area, visible;
		WORD handle = 7, field, iterations = 0;
		display_window.opened = 1;
		display_window.handle = handle;
		display.posit = 2 * QUANT;
		display.timeline_cursor_drawn = 2;
		display.timeline_cursor_valid = TRUE;
		display.timeline_selected = FALSE;
		capture_redraws = TRUE;
		cursor_x = display_window.scroll.x + PUF_FIXED_WIDTH + 2 * display.timeline_zoom;
		cursor_rects = 2;
		cursor_gets = cursor_draws = 0;
		cursor_visible[0] = display_window.scroll;
		cursor_visible[0].h = 100;
		cursor_visible[1] = display_window.scroll;
		cursor_visible[1].y += 100;
		cursor_visible[1].h -= 100;
		area = display_window.scroll;
		/* An AES redraw owns the iterator; PUF must not restart it. */
		for (field = WF_FIRSTXYWH; ; field = WF_NEXTXYWH)
		{
			test_puf_wind_get (handle, field, &visible.x, &visible.y, &visible.w, &visible.h);
			if (visible.w <= 0 || visible.h <= 0) break;
			if (rc_intersect (&area, &visible))
			{
				set_clip (TRUE, &visible);
				wi_draw_mod (&display_window);
				iterations++;
			}
		}
		if (iterations != 2 || cursor_gets != 3 || cursor_draws != 2)
		{
			fprintf (out, "FAIL PUF partial redraw preserves AES rectangles and cursor (%d %d %d)\n",
			         iterations, cursor_gets, cursor_draws);
			failures++;
		}
		cursor_gets = cursor_draws = 0;
		timeline_cursor (&display_window, &display, 2, NULL);
		if (cursor_gets != 3 || cursor_draws != 2)
		{
			fprintf (out, "FAIL PUF standalone cursor visits all AES rectangles (%d %d)\n",
			         cursor_gets, cursor_draws);
			failures++;
		}
		cursor_rects = 0;
		cursor_x = -1;
		display_window.opened = 0;
	}
	display_window.doc.x = 20;
	capture_redraws = TRUE;
	redraw_count = 0;
	timeline_update (&display_window, &display);
	if (display_window.doc.x != 0 || redraw_count != 1 ||
	    redraws[0].x != display_window.scroll.x + PUF_FIXED_WIDTH)
	{
		fputs ("FAIL PUF page following avoids fixed display redraw\n", out);
		failures++;
	}
	display.record = FALSE;
	display.posit = QUANT;
	display.timeline_last_pos = 0;
	display.timeline_cursor_drawn = 0;
	display.timeline_cursor_valid = TRUE;
	redraw_count = cursor_draws = 0;
	timeline_update (&display_window, &display);
	if (redraw_count || cursor_draws != 2)
	{
		fputs ("FAIL PUF playback cursor uses only XOR without window redraw\n", out);
		failures++;
	}
	for (y = 0; y < 32; y++)
	{
		v_get_pixel (vdi_handle, display_window.scroll.x + PUF_FIXED_WIDTH + 4,
		             display_window.scroll.y + PUF_HEADER_HEIGHT + y, &pixel, &color);
		text_pixels[y * 256] = pixel;
	}
	timeline_cursor (&display_window, &display, 1, NULL);
	timeline_cursor (&display_window, &display, 1, NULL);
	different_text = 0;
	for (y = 0; y < 32; y++)
	{
		v_get_pixel (vdi_handle, display_window.scroll.x + PUF_FIXED_WIDTH + 4,
		             display_window.scroll.y + PUF_HEADER_HEIGHT + y, &pixel, &color);
		if (pixel != text_pixels[y * 256]) different_text++;
	}
	if (different_text)
	{
		fputs ("FAIL PUF XOR cursor does not restore underlying pixels\n", out);
		failures++;
	}
	capture_redraws = FALSE;
	set_clip (TRUE, &display_window.scroll);
	wi_draw_mod (&display_window);
	for (y = 0; y < 32; y++)
		for (x = 0; x < 64; x++)
		{
			v_get_pixel (vdi_handle, display_window.scroll.x + PUF_FIXED_WIDTH + x,
			             display_window.scroll.y + PUF_HEADER_HEIGHT + y, &pixel, &color);
			text_pixels[y * 256 + x] = pixel;
		}
	timeline_set_selection (&display, 1, 2, 0, 0);
	wi_draw_mod (&display_window);
	different_text = 0;
	for (y = 0; y < 32; y++)
		for (x = 0; x < 64; x++)
		{
			v_get_pixel (vdi_handle, display_window.scroll.x + PUF_FIXED_WIDTH + x,
			             display_window.scroll.y + PUF_HEADER_HEIGHT + y, &pixel, &color);
			if (pixel != text_pixels[y * 256 + x]) different_text++;
		}
	if (!different_text)
	{
		fputs ("FAIL PUF selection border is visible\n", out);
		failures++;
	}
	display_module.actual = &display_edit;
	display_edit.setup = &display_setup;
	for (i = 0; i < MAXSIGNALS; i++) display_setup.anz_an[i] = TRUE;
	display_setup.anz_an[1] = FALSE;
	display_setup.anz_y = display_setup.anz_z = display_setup.anz_vol = TRUE;
	display_setup.breite = 5;
	display_setup.hoehe = 24;
	timeline_apply_setup (&display_module);
	set_clip (TRUE, &display_window.scroll);
	wi_draw_mod (&display_window);
	different_text = 0;
	for (y = 0; y < display.timeline_font_height; y++)
		for (x = 0; x < 7 * display.timeline_font_width; x++)
		{
			v_get_pixel (vdi_handle, text_x + x, text_y + y, &pixel, &color);
			if (pixel) different_text++;
		}
	if (different_text)
	{
		fputs ("FAIL PUF setup hides X text\n", out);
		failures++;
	}
	different_text = 0;
	for (y = 0; y < display.timeline_font_height; y++)
		for (x = 0; x < 7 * display.timeline_font_width; x++)
		{
			v_get_pixel (vdi_handle, text_x + x, text_y + 24 + y, &pixel, &color);
			if (pixel) different_text++;
		}
	if (!different_text)
	{
		fputs ("FAIL PUF setup preserves enabled Y text at configured height\n", out);
		failures++;
	}
	display.timeline_cube->delete (display.timeline_cube);
	for (i = 0; i < MAXSIGNALS; i++)
		for (x = 0; x < 4; x++)
			if (display.timeline_text[i][x]) display.timeline_text[i][x]->delete (display.timeline_text[i][x]);
	v_show_c (vdi_handle, 1);
close_vdi:
	v_clsvwk (vdi_handle);
done:
	vdi_handle = old_handle;
	gl_wchar = old_wchar;
	gl_hchar = old_hchar;
	colors = old_colors;
	desk = old_desk;
	clip = old_clip;
	appl_exit ();
	return failures;
}

static int test_puf_timeline_selection (FILE *out)
{
	STATUS selection = {0};
	RTMCLASS selection_module = {0};
	WINDOW selection_window = {0};
	KOOR_ALL koors[6] = {0};
	TRACK_ALL tracks[6] = {0};
	VOL_ALL volumes[6] = {0};
	MKINFO mk = {0};
	WORD i, signal, failures = 0;
	selection.koors_p = koors;
	selection.tracks_p = tracks;
	selection.vols_p = volumes;
	selection.max_events = 5;
	selection.timeline_zoom = 4;
	selection_module.status = &selection;
	selection_window.module = &selection_module;
	selection_window.scroll.x = selection_window.scroll.y = 16;
	selection_window.scroll.w = 320;
	selection_window.scroll.h = 210;
	for (i = 0; i <= 5; i++)
		for (signal = 0; signal < MAXSIGNALS; signal++)
		{
			koors[i].koor[signal].koor.x = i * 10 + signal;
			koors[i].koor[signal].volume = i * 20 + signal;
			tracks[i].track[signal] = i * 100 + signal;
			volumes[i].volume[signal] = i * 30 + signal;
		}
	capture_redraws = TRUE;
	render_redraws = FALSE;
	mk.mox = selection_window.scroll.x + PUF_FIXED_WIDTH + 2 * 4;
	mk.moy = selection_window.scroll.y + PUF_HEADER_HEIGHT + PUF_TRACK_HEIGHT + 2;
	mk.momask = 1;
	wi_click_timeline (&selection_window, &mk);
	if (!selection.timeline_selected || selection.timeline_sel_start != 2 ||
	    selection.timeline_sel_end != 2 || selection.timeline_sel_first != 1 ||
	    selection.timeline_sel_last != 1)
	{
		fputs ("FAIL PUF click selects one sample and signal\n", out);
		failures++;
	}
	if (!timeline_drag_selection (&selection_window, mk.mox, mk.moy,
	                              selection_window.scroll.x + PUF_FIXED_WIDTH + 4 * 4,
	                              selection_window.scroll.y + PUF_HEADER_HEIGHT + 2 * PUF_TRACK_HEIGHT + 2) ||
	    selection.timeline_sel_start != 2 || selection.timeline_sel_end != 4 ||
	    selection.timeline_sel_first != 1 || selection.timeline_sel_last != 2)
	{
		fputs ("FAIL PUF drag selects time and signal ranges\n", out);
		failures++;
	}
	selection.timeline_selected = FALSE;
	if (!timeline_set_selection (&selection, 4, 2, 2, 1) ||
	    selection.timeline_sel_start != 2 || selection.timeline_sel_end != 4 ||
	    selection.timeline_sel_first != 1 || selection.timeline_sel_last != 2)
	{
		fputs ("FAIL PUF selection normalizes reversed time and signals\n", out);
		failures++;
	}
	selection.play = TRUE;
	if (timeline_delete (&selection, 2, 4, 1, 2))
	{
		fputs ("FAIL PUF deletion while playing\n", out);
		failures++;
	}
	selection.play = FALSE;
	mk.scan_code = DELETE;
	wi_key_timeline (&selection_window, &mk);
	if (selection.timeline_selected || koors[0].koor[1].koor.x != 1 ||
	    koors[1].koor[1].koor.x != 11 || koors[2].koor[1].koor.x != 51 ||
	    koors[2].koor[2].volume != 102 || tracks[2].track[1] != 501 ||
	    volumes[2].volume[2] != 152 || koors[2].koor[0].koor.x != 20 ||
	    tracks[2].track[0] != 200 || volumes[2].volume[0] != 60 ||
	    koors[3].koor[1].koor.x || koors[5].koor[2].volume ||
	    tracks[4].track[2] || volumes[5].volume[1])
	{
		fputs ("FAIL PUF deletion shifts selected signals and clears tail\n", out);
		failures++;
	}
	mk.mox = selection_window.scroll.x + PUF_FIXED_WIDTH + 4;
	mk.moy = selection_window.scroll.y + 1;
	wi_click_timeline (&selection_window, &mk);
	if (!selection.timeline_selected || selection.timeline_sel_first != 0 ||
	    selection.timeline_sel_last != MAXSIGNALS - 1)
	{
		fputs ("FAIL PUF ruler selects all signals\n", out);
		failures++;
	}
	mk.scan_code = ESCAPE;
	wi_key_timeline (&selection_window, &mk);
	if (selection.timeline_selected)
	{
		fputs ("FAIL PUF Escape clears selection\n", out);
		failures++;
	}
	timeline_delete_selection (&selection_window, TRUE, FALSE);
	for (i = 1; i <= 5; i++)
		for (signal = 0; signal < MAXSIGNALS; signal++)
			if (koors[i].koor[signal].koor.x || koors[i].koor[signal].volume ||
			    tracks[i].track[signal] || volumes[i].volume[signal])
			{
				fputs ("FAIL PUF delete-all clears all signals\n", out);
				failures++;
				i = 6; break;
			}
	if (koors[0].koor[1].koor.x != 1)
	{
		fputs ("FAIL PUF deletion preserves header sample\n", out);
		failures++;
	}
	capture_redraws = FALSE;
	return failures;
}

static int test_puf_timeline_setup (FILE *out)
{
	STATUS selection = {0};
	RTMCLASS selection_module = {0};
	EDIT edit = {0};
	SETUP settings = {0};
	WINDOW selection_window = {0};
	KOOR_ALL koors[6] = {0};
	TRACK_ALL tracks[6] = {0};
	VOL_ALL volumes[6] = {0};
	MKINFO mk = {0};
	WORD signal, failures = 0;
	selection.koors_p = koors;
	selection.tracks_p = tracks;
	selection.vols_p = volumes;
	selection.max_events = 5;
	selection.timeline_zoom = 4;
	selection_module.status = &selection;
	selection_module.actual = &edit;
	selection_module.window = &selection_window;
	selection_window.module = &selection_module;
	selection_window.scroll.x = selection_window.scroll.y = 16;
	selection_window.scroll.w = 320;
	selection_window.scroll.h = 210;
	edit.setup = &settings;
	for (signal = 0; signal < MAXSIGNALS; signal++) settings.anz_an[signal] = TRUE;
	settings.anz_an[1] = FALSE;
	settings.anz_x = settings.anz_z = TRUE;
	settings.breite = 5;
	settings.hoehe = 24;
	timeline_apply_setup (&selection_module);
	if (selection.timeline_zoom != 5 || timeline_lane_height (&selection) != 24 ||
	    timeline_track_height (&selection) != 104 || timeline_visible_count (&selection) != 8 ||
	    timeline_track_top (&selection_window, &selection, 1) != -1 ||
	    timeline_track_top (&selection_window, &selection, 2) !=
	      selection_window.scroll.y + PUF_HEADER_HEIGHT + 104 ||
	    timeline_row (&selection_window, selection_window.scroll.y + PUF_HEADER_HEIGHT + 104) != 2 ||
	    !timeline_lane_visible (&selection, 0) || !timeline_lane_visible (&selection, 2) ||
	    timeline_lane_visible (&selection, 1) || timeline_lane_visible (&selection, 3) ||
	    selection_window.doc.h != PUF_HEADER_HEIGHT + 8 * 104)
	{
		fputs ("FAIL PUF setup configures visible tracks, text and pixel sizes\n", out);
		failures++;
	}
	settings.hoehe = 10;
	timeline_apply_setup (&selection_module);
	if (timeline_lane_height (&selection) != puf_min_height () ||
	    timeline_track_height (&selection) != 4 * puf_min_height () + 8 ||
	    timeline_cube_size (&selection) != min (PUF_CUBE_SIZE, 4 * puf_min_height ()) ||
	    timeline_plot_rows (&selection) != min (PUF_PLOT_ROWS, puf_min_height () - 2))
	{
		fputs ("FAIL PUF compact tracks scale cube and plot heights\n", out);
		failures++;
	}
	settings.hoehe = 24;
	timeline_apply_setup (&selection_module);
	koors[2].koor[1].koor.x = 11;
	koors[3].koor[1].koor.x = 12;
	koors[2].koor[2].koor.x = 21;
	koors[3].koor[2].koor.x = 22;
	timeline_set_selection (&selection, 2, 2, 1, 2);
	capture_redraws = TRUE;
	render_redraws = FALSE;
	timeline_delete_selection (&selection_window, FALSE, FALSE);
	if (koors[2].koor[1].koor.x != 11 || koors[2].koor[2].koor.x != 22)
	{
		fputs ("FAIL PUF deletion skips hidden signals\n", out);
		failures++;
	}
	mk.ascii_code = '+';
	wi_key_timeline (&selection_window, &mk);
	if (selection.timeline_zoom != 10 || settings.breite != 10)
	{
		fputs ("FAIL PUF keyboard zoom updates setup pixel width\n", out);
		failures++;
	}
	capture_redraws = FALSE;
	return failures;
}

static int test_puf_buffer (FILE *out)
{
	STATUS saved = {0}, loaded = {0};
	KOOR_ALL a[6] = {0}, b[6] = {0};
	TRACK_ALL at[6] = {0}, bt[6] = {0};
	VOL_ALL av[6] = {0}, bv[6] = {0};
	UBYTE header[PUF_BUFFER_HEADER];
	STR128 old_info, automatic, selected;
	RTMCLASS owner = {0};
	WINDOW owner_window = {0};
	RTMCLASSP old_module = puf_module;
	LONG count;
	WORD failures = 0, result;
	FILE *file;
	OBJECT *menu = rs_trindex[PUF_MENU];
	strcpy (old_info, info_path); info_path[0] = 0;
	remove ("PUF.PFB"); remove ("PUFNAM.PFB"); remove ("PUFBAD.PFB");
	saved.max_events = loaded.max_events = 5;
	saved.koors_p = a; saved.tracks_p = at; saved.vols_p = av;
	loaded.koors_p = b; loaded.tracks_p = bt; loaded.vols_p = bv;
	if (menu[MPUFFILE].ob_state & DISABLED || menu[14].ob_tail != MPUFSAVEAS ||
	    menu[MPUFLOAD].ob_next != MPUFSAVE || menu[MPUFSAVE].ob_next != MPUFSAVEAS ||
	    menu[MPUFSAVEAS].ob_next != 14 || menu[14].ob_height != 3)
	{ fputs ("FAIL PUF file menu is enabled and linked\n", out); failures++; }
	if (!buffer_auto_filename (automatic) || strcmp (automatic, "PUF.PFB") ||
	    buffer_read (&loaded, automatic, &count) != PUF_BUFFER_MISSING)
	{ fputs ("FAIL PUF automatic state filename or absent file handling\n", out); failures++; }
	a[2].koor[3].koor.x = -63; a[2].koor[3].koor.y = 42; a[2].koor[3].koor.z = -1;
	a[2].koor[3].volume = 127; at[2].track[3] = 7; av[2].volume[3] = 99;
	a[5].koor[8].koor.z = 63; at[5].track[8] = 8;
	if (buffer_count (&saved) != 5 || buffer_write (&saved, "PUFNAM.PFB") != PUF_BUFFER_OK)
	{ fputs ("FAIL PUF buffer save or used event count\n", out); failures++; }
	file = fopen ("PUFNAM.PFB", "rb");
	if (!file || fread (header, 1, sizeof (header), file) != sizeof (header))
	{ fputs ("FAIL PUF buffer header\n", out); failures++; }
	else
	{
		if (memcmp (header, "PFB1", 4) || buffer_get32 (header + 4) != QUANT ||
		    buffer_get32 (header + 8) != 5 || buffer_get16 (header + 12) != MAXSIGNALS)
		{ fputs ("FAIL PUF buffer header version, quantization or event count\n", out); failures++; }
		fclose (file);
	}
	if (buffer_read (&loaded, "PUFNAM.PFB", &count) != PUF_BUFFER_OK || count != 5 ||
	    b[2].koor[3].koor.x != -63 || b[2].koor[3].koor.y != 42 ||
	    b[2].koor[3].koor.z != -1 || b[2].koor[3].volume != 127 ||
	    bt[2].track[3] != 7 || bv[2].volume[3] != 99 || b[5].koor[8].koor.z != 63)
	{ fputs ("FAIL PUF buffer round trip lost coordinates, tracks or volume\n", out); failures++; }
	b[1].koor[0].koor.x = 12;
	if (buffer_read (&loaded, "PUFNAM.PFB", &count) != PUF_BUFFER_OK || b[1].koor[0].koor.x)
	{ fputs ("FAIL PUF buffer load did not clear unused samples\n", out); failures++; }
	file = fopen ("PUFBAD.PFB", "wb");
	if (file)
	{
		memcpy (header, "PFB9", 4);
		fwrite (header, 1, sizeof (header), file);
		fclose (file);
	}
	if (buffer_read (&loaded, "PUFBAD.PFB", &count) != PUF_BUFFER_FORMAT ||
	    b[2].koor[3].koor.x != -63)
	{ fputs ("FAIL PUF invalid file must preserve current contents\n", out); failures++; }
	loaded.max_events = 4;
	result = buffer_read (&loaded, "PUFNAM.PFB", &count);
	if (result != PUF_BUFFER_CAPACITY || count != 5 || b[2].koor[3].koor.x != -63)
	{ fputs ("FAIL PUF oversized buffer must preserve current contents\n", out); failures++; }
	loaded.max_events = 5;
	capture_buffer = TRUE; buffer_alerts = 0; buffer_alert_choice = 3;
	saved.buffer_dirty = TRUE;
	if (buffer_confirm (&saved) || buffer_alerts != 1 || !saved.buffer_dirty)
	{ fputs ("FAIL PUF unsaved cancel leaves buffer dirty\n", out); failures++; }
	buffer_alert_choice = 2;
	if (!buffer_confirm (&saved) || saved.buffer_dirty)
	{ fputs ("FAIL PUF discard allows proceeding\n", out); failures++; }
	saved.buffer_dirty = TRUE; buffer_alert_choice = 1;
	if (!buffer_confirm (&saved) || saved.buffer_dirty ||
	    buffer_read (&loaded, automatic, &count) != PUF_BUFFER_OK || b[2].koor[3].koor.x != -63)
	{ fputs ("FAIL PUF quit save writes automatic state\n", out); failures++; }
	strcpy (buffer_selected, "PUFNAM.PFB");
	if (!buffer_select (&saved, TRUE, selected) || strcmp (selected, buffer_selected))
	{ fputs ("FAIL PUF file selector returns chosen buffer\n", out); failures++; }
	owner.status = &saved; owner_window.module = &owner; puf_module = &owner;
	saved.buffer_ready = TRUE; saved.buffer_dirty = TRUE; buffer_alert_choice = 3;
	if (puf_quit_check () || !saved.buffer_dirty)
	{ fputs ("FAIL PUF quit hook must honor unsaved cancellation\n", out); failures++; }
	handle_menu_mod (&owner_window, MPUFFILE, MPUFSAVEAS);
	if (strcmp (saved.buffer_file, buffer_selected) || saved.buffer_dirty ||
	    buffer_read (&loaded, automatic, &count) != PUF_BUFFER_OK)
	{ fputs ("FAIL PUF Save As writes named and automatic buffers\n", out); failures++; }
	a[2].koor[3].koor.x = 20;
	saved.buffer_dirty = TRUE; buffer_alert_choice = 2;
	handle_menu_mod (&owner_window, MPUFFILE, MPUFLOAD);
	if (saved.buffer_dirty || a[2].koor[3].koor.x != -63 || owner_window.milli != 1)
	{ fputs ("FAIL PUF Load confirms unsaved changes and restores named data\n", out); failures++; }
	capture_buffer = FALSE;
	remove ("PUF.PFB"); remove ("PUFNAM.PFB"); remove ("PUFBAD.PFB");
	strcpy (info_path, old_info);
	puf_module = old_module;
	return failures;
}

int test_puf (FILE *out)
{
	union
	{
		MSG_RTM_POSIT posit;
		MSG_SET_VAR variable;
	} msg = {0};
	RTMCLASS manager = {0};
	ULONG coordinate_levels = 0, volume_levels = 0;
	SHORT ref;
	int i, failures = 0;

	if (!(KIND & FULLER))
	{ fputs ("FAIL PUF is missing the AES maximize element\n", out); failures++; }
	failures += test_puf_timeline_selection (out);
	failures += test_puf_timeline_setup (out);
	failures += test_puf_buffer (out);
	module.status = &state;
	module.actual = &actual;
	module.window = &window;
	module.reset = reset_probe;
	actual.setup = &setup;
	state.header = &head;
	state.max_events = 5;
	{
		MKINFO key = {0}; WORD title, item;
		puf_menu = rs_trindex[PUF_MENU];
		key.alt = TRUE; key.scan_code = 0x1f; key.kreturn = 0x1f00;
		if (puf_menu[9].ob_head != MPUFSETUPS || puf_menu[MPUFSETUPS].ob_next != MPUFINFOANZEIG ||
		    puf_menu[8].ob_tail != 17 || !is_menu_key (puf_menu, &key, &title, &item) ||
		    title != MPUFINFO || item != MPUFSETUPS)
		{ fputs ("FAIL PUF Info menu and Alt+S route to Setups\n", out); failures++; }
		setup_dialog.opened = 1; capture_setup = TRUE;
		window.module = &module;
		handle_menu_mod (&window, MPUFINFO, MPUFSETUPS);
		capture_setup = FALSE;
		window.module = NULL;
		if (setup_target != &setup_dialog) { fputs ("FAIL PUF Info > Setups opens dialog\n", out); failures++; }
	}
	msg.variable.variable = VAR_TRA_TEMPO;
	msg.variable.value = 60;
	message (&module, SET_VAR, &msg);
	if (state.tempo != 60 || TEMPO_INTERVAL (state.tempo) != 250)
	{
		fputs ("FAIL PUF follows the shared tempo\n", out);
		failures++;
	}
	msg.variable.value = 301;
	message (&module, SET_VAR, &msg);
	if (state.tempo != 60)
	{
		fputs ("FAIL PUF rejects out-of-range tempo\n", out);
		failures++;
	}
	state.tempo = TEMPO_DEFAULT;
	head.next = &events[0];
	head.prev = &events[4];
	for (i = 0; i < 4; i++) events[i].next = &events[i + 1];
	events[4].next = &head;

	state.sync = TRUE;
	msg.posit.posit = 250;
	message (&module, RTM_POSIT, &msg);
	if (state.posit != 250 || state.locator[0] != &events[1] ||
	    !state.new || window.milli != 1 || resets != 1)
	{
		fputs ("FAIL synchronized PUF seek while stopped\n", out);
		failures++;
	}

	state.play = TRUE;
	msg.posit.posit = 500;
	message (&module, RTM_POSIT, &msg);
	if (state.posit != 500 || state.locator[0] != &events[3] ||
	    !state.play || resets != 2)
	{
		fputs ("FAIL synchronized PUF forward seek while playing\n", out);
		failures++;
	}
	msg.posit.posit = 125;
	message (&module, RTM_POSIT, &msg);
	if (state.posit != 125 || state.locator[0] != &events[0] ||
	    !state.play || resets != 3)
	{
		fputs ("FAIL synchronized PUF reverse seek while playing\n", out);
		failures++;
	}

	state.sync = FALSE;
	state.play = FALSE;
	msg.posit.posit = 375;
	message (&module, RTM_POSIT, &msg);
	message (&module, RTM_CONT, &msg);
	if (state.posit != 125 || state.locator[0] != &events[0] ||
	    state.play || resets != 3)
	{
		fputs ("FAIL unsynchronized PUF ignored transport position\n", out);
		failures++;
	}

	state.sync = TRUE;
	output_variables[VAR_RECORD] = TRUE;
	msg.variable.variable = VAR_PUF_PLAY;
	msg.variable.value = FALSE;
	message (&module, SET_VAR, &msg);
	if (state.sync || state.record)
	{ fputs ("FAIL PUF deactivation stops recording\n", out); failures++; }
	msg.variable.value = TRUE;
	message (&module, SET_VAR, &msg);
	if (!state.sync || !state.record)
	{ fputs ("FAIL PUF activation restores transport recording\n", out); failures++; }
	output_variables[VAR_RECORD] = FALSE;
	msg.posit.posit = 375;
	message (&module, RTM_CONT, &msg);
	if (state.posit != 375 || state.locator[0] != &events[2] || !state.play)
	{
		fputs ("FAIL synchronized PUF continued at transport position\n", out);
		failures++;
	}

	mem_set (&state, 0, (UWORD)sizeof (state));
	fail_allocations = TRUE;
	allocation_attempts = 0;
	if (init_events (&module) || state.header || state.max_events)
	{
		fputs ("FAIL PUF stops when no event buffer can be allocated\n", out);
		failures++;
	}
	fail_allocations = FALSE;
	freed_buffers = freed_locator = 0;
	if (!init_events (&module))
	{
		fputs ("FAIL PUF event buffer initialization\n", out);
		failures++;
	}
	if (timeline_index (-1, state.max_events) != 0 ||
	    timeline_index (0, state.max_events) != 0 ||
	    timeline_index (1, state.max_events) != 1 ||
	    timeline_index (QUANT, state.max_events) != 1 ||
	    timeline_index (QUANT + 1, state.max_events) != 2 ||
	    timeline_index ((state.max_events + 1) * QUANT, state.max_events) != state.max_events ||
	    state.header != &state.events_p[0] ||
	    find_event (&module, QUANT) != &state.events_p[1] ||
	    find_event (&module, state.max_events * QUANT) != &state.events_p[state.max_events])
	{
		fputs ("FAIL PUF timeline sample mapping\n", out);
		failures++;
	}
	if (timeline_page (99, 0, 100, 450) != 0 ||
	    timeline_page (100, 0, 100, 450) != 100 ||
	    timeline_page (99, 100, 100, 450) != 0 ||
	    timeline_page (499, 0, 100, 450) != 400 ||
	    timeline_page (599, 0, 100, 450) != 450 ||
	    timeline_page (100, 0, 0, 450) != 0)
	{
		fputs ("FAIL PUF timeline page following\n", out);
		failures++;
	}
	for (i = -MAXKOOR; i <= MAXKOOR; i++)
		coordinate_levels |= 1UL << timeline_level (i, 0);
	for (i = 0; i <= 127; i++)
		volume_levels |= 1UL << timeline_level (i, 3);
	if (PUF_LANE_HEIGHT < 18 || coordinate_levels != 0xffffUL ||
	    volume_levels != 0xffffUL ||
	    timeline_level (-128, 0) != 0 || timeline_level (127, 0) != 15 ||
	    timeline_level (255, 3) != 15)
	{
		fputs ("FAIL PUF timeline 16-row value scaling\n", out);
		failures++;
	}
	if (!MidiInternalStart ())
	{
		fputs ("FAIL starting MIDI kernel for PUF recording test\n", out);
		failures++;
	}
	else
	{
		ref = MidiOpen ("PUF recording test");
		if (ref <= 0)
		{
			fputs ("FAIL opening MIDI client for PUF recording test\n", out);
			failures++;
		}
		else
		{
			manager.apply = record_probe;
			state.manmodule = &manager;
			state.tmp_event.koors = &state.tmp_koors;
			state.tmp_event.tracks = &state.tmp_tracks;
			state.tmp_event.volumes = &state.tmp_vols;
			state.locator[0] = &state.events_p[1];
			state.posit = QUANT;
			state.play = TRUE;
			state.record = TRUE;
			setup.rec_an[1] = setup.rec_x[1] = setup.rec_y[1] = TRUE;
			setup.rec_z[1] = setup.rec_vol[1] = setup.ausgabe[1] = TRUE;
			module.special = ref;
			modulep[ref] = &module;
			play_task_puf (0, ref, 0, 0, 0);
			if (!state.play || !state.timeline_record_valid ||
			    timeline_value_index (&state) != 1 ||
			    state.koors_p[timeline_value_index (&state)].koor[1].koor.x != 37 ||
			    state.koors_p[timeline_value_index (&state)].koor[1].koor.y != -22 ||
			    state.koors_p[timeline_value_index (&state)].koor[1].koor.z != 11 ||
			    state.koors_p[timeline_value_index (&state)].koor[1].volume != 93)
			{
				fputs ("FAIL PUF timeline live recorded values\n", out);
				failures++;
			}
			state.play = FALSE;
			if (timeline_value_index (&state) != 2)
			{
				fputs ("FAIL PUF timeline stopped position after recording\n", out);
				failures++;
			}
			MidiClose (ref);
			modulep[ref] = NULL;
		}
		MidiInternalStop ();
		state.record = FALSE;
		state.manmodule = NULL;
		state.locator[0] = state.header;
	}
	state.timeline_zoom = 4;
	window.scroll.w = 16;
	window.scroll.h = 16;
	window.doc.x = 100000;
	window.doc.y = 100000;
	timeline_extent (&window, &state);
	if (window.doc.w != PUF_FIXED_WIDTH + (state.max_events + 1) * 4 ||
	    window.doc.x != window.doc.w - window.scroll.w ||
	    window.doc.y != window.doc.h - window.scroll.h)
	{
		fputs ("FAIL PUF timeline extent and scroll bounds\n", out);
		failures++;
	}
	state.timeline_zoom = 1;
	window.scroll.w = window.doc.w + 100;
	window.scroll.h = window.doc.h + 100;
	timeline_extent (&window, &state);
	if (window.doc.x != 0 || window.doc.y != 0)
	{
		fputs ("FAIL PUF timeline zoom-out scroll bounds\n", out);
		failures++;
	}
	state.koors_p[1].koor[0].koor.x = -128;
	state.koors_p[1].koor[0].koor.y = 127;
	state.koors_p[1].koor[0].koor.z = -1;
	state.koors_p[1].koor[0].volume = 127;
	if (timeline_value (&state.koors_p[1].koor[0], 0) != -128 ||
	    timeline_value (&state.koors_p[1].koor[0], 1) != 127 ||
	    timeline_value (&state.koors_p[1].koor[0], 2) != -1 ||
	    timeline_value (&state.koors_p[1].koor[0], 3) != 127)
	{
		fputs ("FAIL PUF timeline coordinate values\n", out);
		failures++;
	}
	for (i = 0; i < 10; i++)
	{
		if (state.locator[i] != state.header)
		{
			fputs ("FAIL PUF locator initialization\n", out);
			failures++;
			break;
		}
	}
	msh_available = FALSE;
	destroy_mod (&module);
	if (freed_locator || freed_buffers != 4 || destroyed != 1)
	{
		fputs ("FAIL PUF buffer ownership during shutdown\n", out);
		failures++;
	}
	return failures;
}
