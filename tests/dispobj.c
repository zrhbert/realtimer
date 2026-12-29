#include "../src/import.h"
#include "../src/global.h"
#include "../src/realtspc.h"
#include "../src/objects.h"
#include "../src/var.h"
static WORD test_space_wind_get (WORD handle, WORD field, WORD *x, WORD *y, WORD *w, WORD *h);
static LONG test_space_var_get_value (RTMCLASSP module, UWORD variable);
#undef wind_get
#define wind_get(a,b,c,d,e,f) test_space_wind_get(a,b,c,d,e,f)
#undef var_get_value
#define var_get_value test_space_var_get_value
#include "../src/dispobj.c"
#undef wind_get
#undef var_get_value

static RECT test_visible_space;
static BOOLEAN test_space_rects;
static WORD test_tracks[MAXSIGNALS], test_outputs[MAXSIGNALS];
static WORD space_pixel (WORD x, WORD y);

static LONG test_space_var_get_value (RTMCLASSP module, UWORD variable)
{
	if (variable >= VAR_CMI_SIGNAL1 && variable < VAR_CMI_SIGNAL1 + MAXSIGNALS - 1)
		return test_tracks[variable - VAR_CMI_SIGNAL1 + 1];
	if (variable >= VAR_PUF_PLAY_SIG0 + 1 && variable < VAR_PUF_PLAY_SIG0 + MAXSIGNALS)
		return test_outputs[variable - VAR_PUF_PLAY_SIG0];
	if (!module) return 0;
	return var_get_value (module, variable);
}

static WORD test_space_wind_get (WORD handle, WORD field, WORD *x, WORD *y, WORD *w, WORD *h)
{
	if (!test_space_rects) return mt_wind_get (handle, field, x, y, w, h, aes_global);
	if (field == WF_FIRSTXYWH)
		{ *x = test_visible_space.x; *y = test_visible_space.y;
		  *w = test_visible_space.w; *h = test_visible_space.h; }
	else *w = *h = 0;
	return 1;
}

static POS_3D axis_points[12];
static WORD axis_count;

static int test_variable_mask (FILE *out)
{
	DISPOBJ object = {0};
	if (!SetVarDispobj (&object, 0, 7, FALSE) || object.var_mask != 1 ||
	    !SetVarDispobj (&object, 4, 9, FALSE) || object.var_mask != 17 ||
	    !SetVarDispobj (&object, 0, 0, FALSE) || object.var_mask != 16 ||
	    SetVarDispobj (&object, MAXPOS, 1, FALSE))
	{
		fputs ("FAIL display-object variable mask tracks active slots\n", out);
		return 1;
	}
	return 0;
}

static int test_text_frames (FILE *out)
{
	WORD work_in[11], work_out[57], width, height, cell_w, cell_h, i, old_handle = vdi_handle, old_colors = colors;
	RECT clear = {90, 90, 100, 40}, first = {100, 100, 30, 15}, second = {130, 100, 30, 15};
	RECT glyph = {100, 120, 15, 8};
	DISPOBJP plain, framed, adjacent;
	int failures = 0;
	if (appl_init () < 0) return 1;
	vdi_handle = graf_handle (&width, &height, &cell_w, &cell_h);
	for (i = 0; i < 10; i++) work_in[i] = 1;
	work_in[10] = RC;
	v_opnvwk (work_in, &vdi_handle, work_out);
	colors = work_out[13];
	TextCellSizeMode (TRUE, &cell_w, &cell_h);
	glyph.h = cell_h + 1;
	plain = CreateTextDispobj (NULL, TextNormal, TextScreen, &first, 0, "");
	framed = CreateTextDispobj (NULL, TextNormal, TextScreen | TextFrame, &first, 0, "");
	adjacent = CreateTextDispobj (NULL, TextNormal, TextScreen | TextFrame | TextClear, &second, 0, "");
	if (!plain || !framed || !adjacent)
		{ fputs ("FAIL creating text frame regression objects\n", out); failures++; }
	else
	{
		clr_area (&clear);
		plain->draw (plain);
		if (space_pixel (99, 99) != WHITE || space_pixel (129, 99) != WHITE)
		{ fputs ("FAIL plain text objects do not draw frames\n", out); failures++; }
		framed->draw (framed);
		if (space_pixel (99, 99) != BLACK || space_pixel (129, 99) != BLACK ||
		    space_pixel (99, 114) != BLACK || space_pixel (129, 114) != BLACK ||
		    space_pixel (110, 100) != WHITE)
		{ fputs ("FAIL text frames draw only their outline\n", out); failures++; }
		adjacent->draw (adjacent);
		if (space_pixel (129, 99) != BLACK || space_pixel (129, 114) != BLACK ||
		    space_pixel (159, 99) != BLACK || space_pixel (159, 114) != BLACK ||
		    space_pixel (140, 100) != WHITE)
		{ fputs ("FAIL adjacent text frames share boundaries after a clear\n", out); failures++; }
	}
	if (plain) plain->delete (plain);
	if (framed) framed->delete (framed);
	if (adjacent) adjacent->delete (adjacent);
	framed = CreateTextDispobj (NULL, TextNormal, TextScreen | TextFrame | TextSmall, &glyph, 0, "0");
	if (framed)
	{
		WORD x, y, ink = 0;
		clr_area (&clear);
		framed->start (framed);
		framed->draw (framed);
		for (y = 120; y < 120 + glyph.h - 1; y++)
			for (x = 100; x < 107; x++)
				if (space_pixel (x, y) == BLACK) ink++;
		if (space_pixel (100, 119) != BLACK || space_pixel (100, 120 + glyph.h - 1) != BLACK ||
		    !ink || space_pixel (105, 120 + glyph.h - 2) != WHITE)
		{ fprintf (out, "FAIL text frame leaves a pixel between glyphs and bottom border (%d %d %d %d)\n",
		           space_pixel (100,119), space_pixel (100,120 + glyph.h - 1), ink, space_pixel (105,120 + glyph.h - 2)); failures++; }
		framed->delete (framed);
	}
	framed = CreateTextDispobj (NULL, TextNormal, TextScreen | TextFrame | TextDividers | TextSmall, &first, 0, "A");
	if (framed)
	{
		WORD attributes[10], x;
		framed->set_text (framed, 1, " B");
		clr_area (&clear);
		framed->start (framed);
		framed->draw (framed);
		vqt_attributes (vdi_handle, attributes);
		x = 100 + attributes[6] + attributes[6] / 2;
		if (space_pixel (x, 103) != BLACK || space_pixel (x, 110) != BLACK)
		{ fprintf (out, "FAIL ED4 text dividers run between fields and join frame edges (%d %d %d)\n",
		           x, space_pixel (x,103), space_pixel (x,110)); failures++; }
		framed->delete (framed);
	}
	plain = CreateTextDispobj (NULL, TextNormal, TextScreen | TextSmall, &glyph, 0, "0");
	framed = CreateTextDispobj (NULL, TextNormal, TextScreen | TextSmall | TextPad, &glyph, 0, "0");
	if (plain && framed)
	{
		WORD x, y, normal = -1, padded = -1;
		clr_area (&clear);
		plain->start (plain); plain->draw (plain);
		for (x = 100; x < 115 && normal < 0; x++)
			for (y = 120; y < 120 + glyph.h - 1; y++)
				if (space_pixel (x, y) == BLACK) { normal = x; break; }
		clr_area (&clear);
		framed->start (framed); framed->draw (framed);
		for (x = 100; x < 115 && padded < 0; x++)
			for (y = 120; y < 120 + glyph.h - 1; y++)
				if (space_pixel (x, y) == BLACK) { padded = x; break; }
		if (normal < 0 || padded != normal + TEXT_PAD)
		{ fprintf (out, "FAIL text padding moves glyphs three pixels to the right (%d %d)\n",
		           normal, padded); failures++; }
	}
	if (plain) plain->delete (plain);
	if (framed) framed->delete (framed);
	v_clsvwk (vdi_handle);
	vdi_handle = old_handle;
	colors = old_colors;
	appl_exit ();
	return failures;
}

static int test_signal_colors (FILE *out)
{
	DISPOBJ object = {0};
	DISPOBJSTATUS status = {0};
	WORD old_colors = colors;
	RECT label = {0, 0, 10, 8};
	DISPOBJP text;
	int failures = 0, changed_failures = 0, i;
	object.status = &status;
	for (i = 1; i < MAXSIGNALS; i++)
	{
		test_tracks[i] = i - 1;
		test_outputs[i] = TRUE;
	}
	if (signal_color_index (0, 2) != BLACK || signal_color_index (7, 2) != BLACK ||
	    signal_color_index (0, 4) == signal_color_index (1, 4) ||
	    signal_color_index (0, 16) == signal_color_index (1, 16))
	{
		fputs ("FAIL signal colors preserve monochrome and use distinct available colors\n", out);
		failures++;
	}
	status.space.cmo = TRUE;
	object.uni[DOUniSpaceInputBase] = 8;
	colors = 2;
	if (space_color (&object, 0) != BLACK) failures++;
	colors = 4;
	if (space_color (&object, 0) != BLACK) failures++;
	object.uni[DOUniSpaceInputBase] = 0;
	if (space_color (&object, 1) == space_color (&object, 0)) failures++;
	test_tracks[2] = 8;
	test_tracks[3] = 8;
	object.uni[DOUniSpaceInputBase] = 8;
	if (space_color (&object, 0) != signal_color (1)) failures++;
	status.space.input_system = 1;
	test_tracks[2] = 40;
	if (space_color (&object, 0) != signal_color (1)) failures++;
	test_outputs[2] = FALSE;
	if (space_color (&object, 0) != BLACK) failures++;
	test_outputs[2] = TRUE;
	status.space.input_system = 0;
	object.uni[DOUniSpaceInputBase] = 0;
	test_tracks[2] = 1;
	test_tracks[3] = 2;
	colors = old_colors;
	status.space.display[1] = TRUE;
	status.space.position[1].x = 3;
	if (!space_changed (&status.space)) changed_failures++;
	status.space.pos_alt[1].x = 3;
	if (space_changed (&status.space)) changed_failures++;
	status.space.vol_line[1] = TRUE;
	status.space.volume[1] = 7;
	if (!space_changed (&status.space)) changed_failures++;
	if (changed_failures)
		fputs ("FAIL colored redraw tracks coordinates and volume\n", out);
	text = CreateSignalTextDispobj (NULL, 3, &label);
	if (!text || text->uni[0] != 3 || !(text->status->text.mode & TextColor) ||
	    strcmp (text->text[0], "3") != 0)
	{
		fputs ("FAIL KOO signal ID retains its colour identity\n", out);
		failures++;
	}
	if (text) text->delete (text);
	return failures + changed_failures;
}

static VOID axis_project (DISPOBJP dispobj, POS_3DP point, POINT_2DP projected)
{
	if (axis_count < 12) axis_points[axis_count++] = *point;
	projected->x = projected->y = 70;
}

static int test_axis_arrows (FILE *out, DISPOBJP object)
{
	SPACESTATP state = &object->status->space;
	ProjectFn *previous = state->projection;
	WORD i, p;
	int failures = 0;
	state->projection = axis_project;
	for (i = 0; i < 2; i++)
	{
		state->inside = i;
		p = state->inside ? MAXDOKOOR / 3 : MAXDOKOOR;
		axis_count = 0;
		arrows (object);
		if (axis_count != 12 || axis_points[4].x != 0 || axis_points[4].y != 0 ||
		    axis_points[4].z != -p || axis_points[5].x != 0 || axis_points[5].y != 0 ||
		    axis_points[5].z != p || axis_points[10].z != -p || axis_points[11].z != p)
		{
			fputs ("FAIL 3D Z-axis arrow endpoints and labels\n", out);
			failures++;
		}
	}
	state->projection = previous;
	state->inside = FALSE;
	return failures;
}

static WORD space_pixel (WORD x, WORD y)
{
	WORD pixel, color;

	v_get_pixel (vdi_handle, x, y, &pixel, &color);
	return colors > 2 ? color : pixel;
}

static void save_space_pixels (CONST RECT *work, WORD *pixels)
{
	WORD x, y;

	for (y = 0; y < work->h; y++)
		for (x = 0; x < work->w; x++)
			pixels[y * work->w + x] = space_pixel (work->x + x, work->y + y);
}

static int space_pixel_differences (CONST RECT *work, CONST RECT *area, WORD *pixels)
{
	WORD x, y;
	int differences = 0;

	for (y = area->y; y < area->y + area->h; y++)
		for (x = area->x; x < area->x + area->w; x++)
			if (pixels[(y - work->y) * work->w + x - work->x] != space_pixel (x, y))
				differences++;
	return differences;
}

static void space_clip (CONST RECT *area)
{
	WORD clip[4];

	clip[0] = area->x;
	clip[1] = area->y;
	clip[2] = area->x + area->w - 1;
	clip[3] = area->y + area->h - 1;
	vs_clip (vdi_handle, TRUE, clip);
}

static int test_top_view (FILE *out)
{
	static WORD pixels[160 * 112];
	RECT work = {64, 64, 160, 112};
	RECT left, right, gap;
	RECT labels[MAXSIGNALS - 1];
	TOP_LAYOUT layout, label_layout;
	SPACESTATUS label_state;
	WORD work_in[11], work_out[57], clip[4] = {0, 0, 0, 0};
	WORD width, height, cell_width, cell_height, old_wchar, old_hchar;
	WORD old_colors = colors;
	WORD xpositive, xnegative, zpositive, znegative, ypositive, ynegative;
	WORD marker_x, marker_z, absent, single, duplicate;
	WORD label_x[MAXSIGNALS], label_z[MAXSIGNALS];
	WORD i, signal;
	DISPOBJP object;
	SPACESTATP state;
	int failures = 0, differences;

	if (appl_init () < 0)
	{
		fputs ("FAIL initializing AES for A3D top-view test\n", out);
		return 1;
	}
	old_wchar = gl_wchar;
	old_hchar = gl_hchar;
	vdi_handle = graf_handle (&width, &height, &cell_width, &cell_height);
	gl_wchar = width;
	gl_hchar = height;
	for (i = 0; i < 10; i++) work_in[i] = 1;
	work_in[10] = RC;
	v_opnvwk (work_in, &vdi_handle, work_out);
	colors = work_out[13];
	if (!vdi_handle)
	{
		fputs ("FAIL opening VDI workstation for A3D top-view test\n", out);
		gl_wchar = old_wchar;
		gl_hchar = old_hchar;
		appl_exit ();
		return 1;
	}
	v_hide_c (vdi_handle);
	space_clip (&work);
	init_dispobj ();
	if (colors > 2)
	{
		WORD color = signal_color (0);
		space_marker_at (work.x + 5, work.y + 5, color);
		if (space_pixel (work.x + 5, work.y + 5) != color)
		{
			fputs ("FAIL A3D solid signal marker uses its VDI colour\n", out);
			failures++;
		}
	}
	object = CreateSpaceDispobj (NULL, WUERFEL, 0, &work);
	object->set_type (object, DOTypeSpaceMode, MONO);
	object->set_uni (object, DOUniSpaceCrosshair, 1);
	object->set_uni (object, DOUniSpaceDisplay, 2);
	state = &object->status->space;
	test_tracks[1] = 0;
	test_outputs[1] = TRUE;
	failures += test_axis_arrows (out, object);
	state->position[0].x = 70;
	state->position[0].y = 40;
	state->position[0].z = 60;
	state->position[1].x = -50;
	state->position[1].y = -20;
	state->position[1].z = -30;
	InvalidVdiTextState ();
	DrawSpace (object);
	FinishSpace (object);
	save_space_pixels (&work, pixels);
	object->set_type (object, DOTypeSpaceForm, DRAUFSICHT);
	DrawSpace (object);
	FinishSpace (object);
	object->set_type (object, DOTypeSpaceForm, WUERFEL);
	InvalidVdiTextState ();
	DrawSpace (object);
	differences = space_pixel_differences (&work, &work, pixels);
	if (differences)
	{
		fprintf (out, "FAIL returning from A3D top view to 3D: %d pixels\n", differences);
		failures++;
	}
	FinishSpace (object);

	object->set_type (object, DOTypeSpaceForm, DRAUFSICHT);
	object->set_uni (object, DOUniSpaceDisplay, 0);
	DrawSpace (object);
	FinishSpace (object);
	if (!top_layout (object, &layout))
	{
		fputs ("FAIL A3D top-view layout\n", out);
		failures++;
		goto cleanup;
	}
	xpositive = top_coordinate (70, layout.plot.x, layout.plot.w, FALSE, FALSE);
	xnegative = top_coordinate (-70, layout.plot.x, layout.plot.w, FALSE, FALSE);
	zpositive = top_coordinate (60, layout.plot.y, layout.plot.h, FALSE, FALSE);
	znegative = top_coordinate (-60, layout.plot.y, layout.plot.h, FALSE, FALSE);
	ypositive = top_coordinate (40, layout.plot.y, layout.plot.h, TRUE, FALSE);
	ynegative = top_coordinate (-40, layout.plot.y, layout.plot.h, TRUE, FALSE);
	if (xpositive <= xnegative || zpositive <= znegative || ypositive >= ynegative ||
	    space_pixel (xpositive, layout.plot.y + 1) == space_pixel (xnegative, layout.plot.y + 1) ||
	    space_pixel (layout.plot.x + 1, zpositive) == space_pixel (layout.plot.x + 1, znegative) ||
	    space_pixel (layout.gauge_x - 2, ypositive) == space_pixel (layout.gauge_x - 2, ynegative))
	{
		fputs ("FAIL A3D top-view axis orientation or crosshair\n", out);
		failures++;
	}
	if (top_coordinate (40, layout.plot.x, layout.plot.w, FALSE, TRUE) !=
	    top_coordinate (100, layout.plot.x, layout.plot.w, FALSE, FALSE) ||
	    top_coordinate (-200, layout.plot.y, layout.plot.h, TRUE, FALSE) !=
	    top_coordinate (-100, layout.plot.y, layout.plot.h, TRUE, FALSE) ||
	    top_coordinate (20, layout.plot.x, layout.plot.w, FALSE, TRUE) <=
	    top_coordinate (20, layout.plot.x, layout.plot.w, FALSE, FALSE))
	{
		fputs ("FAIL A3D top-view inside zoom or coordinate clamping\n", out);
		failures++;
	}

	label_layout = layout;
	label_layout.plot.w = label_layout.plot.h = 200;
	memset (&label_state, 0, sizeof (label_state));
	label_state.crosshair[0] = TRUE;
	label_x[0] = label_layout.plot.x + label_layout.plot.w / 2;
	label_z[0] = label_layout.plot.y + label_layout.plot.h / 2;
	for (signal = 1; signal < MAXSIGNALS; signal++)
	{
		label_x[signal] = label_x[0] - 6 + signal;
		label_z[signal] = label_z[0] - 6 + signal;
		label_state.display[signal] = TRUE;
	}
	for (signal = 1; signal < MAXSIGNALS; signal++)
	{
		WORD other;
		RECT *label = &labels[signal - 1];

		top_place_label (&label_layout, &label_state, label_x, label_z, signal, 1,
		                 labels, signal - 1, label);
		if (label->x <= label_layout.plot.x || label->y <= label_layout.plot.y ||
		    label->x + label->w >= label_layout.plot.x + label_layout.plot.w ||
		    label->y + label->h >= label_layout.plot.y + label_layout.plot.h)
		{
			fputs ("FAIL A3D signal label outside the plot\n", out);
			failures++;
		}
		if ((label_x[0] >= label->x && label_x[0] < label->x + label->w) ||
		    (label_z[0] >= label->y && label_z[0] < label->y + label->h))
		{
			fputs ("FAIL A3D crosshair through a signal label\n", out);
			failures++;
		}
		for (other = 1; other < MAXSIGNALS; other++)
			if (label->x <= label_x[other] + 2 &&
			    label->x + label->w > label_x[other] - 2 &&
			    label->y <= label_z[other] + 2 &&
			    label->y + label->h > label_z[other] - 2)
			{
				fputs ("FAIL A3D marker through a signal label\n", out);
				failures++;
			}
		for (other = 0; other < signal - 1; other++)
			if (label->x < labels[other].x + labels[other].w &&
			    label->x + label->w > labels[other].x &&
			    label->y < labels[other].y + labels[other].h &&
			    label->y + label->h > labels[other].y)
			{
				fputs ("FAIL overlapping A3D signal labels\n", out);
				failures++;
			}
	}

	memset (&label_state, 0, sizeof (label_state));
	label_state.crosshair[0] = label_state.display[1] = TRUE;
	for (i = 0; i < 4; i++)
	{
		RECT *label = &labels[0];

		label_x[0] = label_x[1] = label_layout.plot.x +
		              (i & 1 ? 3 : label_layout.plot.w - 4);
		label_z[0] = label_z[1] = label_layout.plot.y +
		              (i & 2 ? 3 : label_layout.plot.h - 4);
		top_place_label (&label_layout, &label_state, label_x, label_z, 1,
		                 MAXSIGNALS - 1, labels, 0, label);
		if (label->x <= label_layout.plot.x || label->y <= label_layout.plot.y ||
		    label->x + label->w >= label_layout.plot.x + label_layout.plot.w ||
		    label->y + label->h >= label_layout.plot.y + label_layout.plot.h ||
		    (label_x[0] >= label->x && label_x[0] < label->x + label->w) ||
		    (label_z[0] >= label->y && label_z[0] < label->y + label->h))
		{
			fputs ("FAIL A3D grouped signal labels at a plot edge\n", out);
			failures++;
		}
	}

	label_layout.plot.w = label_layout.plot.h =
		MAXSIGNALS * label_layout.text_height + 2;
	for (signal = 0; signal < MAXSIGNALS; signal++)
	{
		label_x[signal] = label_layout.plot.x + label_layout.plot.w / 2;
		label_z[signal] = label_layout.plot.y + 1 +
		                  signal * label_layout.text_height + label_layout.text_height / 2;
		label_state.crosshair[signal] = TRUE;
		label_state.display[signal] = signal > 0;
	}
	for (signal = 1; signal < MAXSIGNALS; signal++)
	{
		WORD other;
		RECT *label = &labels[signal - 1];

		top_place_label (&label_layout, &label_state, label_x, label_z, signal, 1,
		                 labels, signal - 1, label);
		for (other = 0; other < signal - 1; other++)
			if (label->x < labels[other].x + labels[other].w &&
			    label->x + label->w > labels[other].x &&
			    label->y < labels[other].y + labels[other].h &&
			    label->y + label->h > labels[other].y)
			{
				fputs ("FAIL crowded A3D label fallback\n", out);
				failures++;
			}
	}

	state->position[2] = state->position[1];
	marker_x = top_coordinate (state->position[1].x, layout.plot.x, layout.plot.w, FALSE, FALSE);
	marker_z = top_coordinate (state->position[1].z, layout.plot.y, layout.plot.h, FALSE, FALSE);
	absent = space_pixel (marker_x + 1, marker_z - 1);
	object->set_uni (object, DOUniSpaceDisplay, 2);
	DrawSpace (object);
	FinishSpace (object);
	single = space_pixel (marker_x + 1, marker_z - 1);
	save_space_pixels (&work, pixels);
	state->position[2].x = 30;
	state->kneu = TRUE;
	DrawSpace (object);
	FinishSpace (object);
	differences = space_pixel_differences (&work, &work, pixels);
	if (absent == single || differences)
	{
		fprintf (out, "FAIL A3D enabled and disabled signal markers: %d %d, %d pixels\n",
		         absent, single, differences);
		failures++;
	}
	state->position[2] = state->position[1];
	object->set_uni (object, DOUniSpaceDisplay, 6);
	DrawSpace (object);
	FinishSpace (object);
	duplicate = space_pixel (marker_x + 1, marker_z - 1);
	if (duplicate != single || !space_pixel_differences (&work, &layout.plot, pixels))
	{
		fputs ("FAIL coincident A3D markers and labels\n", out);
		failures++;
	}

	object->set_uni (object, DOUniSpaceDisplay, 0);
	state->position[1] = state->position[0];
	DrawSpace (object);
	FinishSpace (object);
	save_space_pixels (&work, pixels);
	object->set_uni (object, DOUniSpaceCrosshair, 3);
	DrawSpace (object);
	FinishSpace (object);
	if (space_pixel_differences (&work, &layout.plot, pixels))
	{
		fputs ("FAIL coincident A3D crosshairs\n", out);
		failures++;
	}

	{
		static const struct { WORD mode, display, edges; } cases[] = {
			{ MONO,   0x1fe, 0x00 },
			{ STEREO, 0x1fe, 0x55 },
			{ QUADRO, 0x1fe, 0x77 },
			{ OKTO,   0x1fe, 0x77 },
			{ QUADRO, 0x1fa, 0x74 }, /* Signal 2 off: no 1-2, 2-3 or 1-3. */
		};
		WORD projected[MAXSIGNALS], background, z, x;
		RECT gauge = work, gauge_numbers = work;
		WORD tick;

		object->set_uni (object, DOUniSpaceCrosshair, 0);
		object->set_uni (object, DOUniSpaceDisplay, 0x1fe);
		z = top_coordinate (0, layout.plot.y, layout.plot.h, TRUE, FALSE);
		for (signal = 1; signal < MAXSIGNALS; signal++)
		{
			state->position[signal] = (POS_3D){ -100 + (signal - 1) * 28, 0, 0 };
			projected[signal] = top_coordinate (state->position[signal].x,
			                        layout.plot.x, layout.plot.w, FALSE, FALSE);
		}
		DrawSpace (object);
		FinishSpace (object);
		save_space_pixels (&work, pixels);
		gauge.x = layout.gauge_x - 3;
		gauge.w = work.x + work.w - gauge.x;
		gauge_numbers = gauge;
		gauge_numbers.x = layout.gauge_x + 6;
		gauge_numbers.w = work.x + work.w - gauge_numbers.x;
		tick = space_pixel (gauge.x, z);
		object->set_uni (object, DOUniSpaceNumbers, FALSE);
		DrawSpace (object);
		FinishSpace (object);
		background = space_pixel (layout.plot.x + 1, z + 3);
		if (!space_pixel_differences (&work, &layout.plot, pixels) ||
		    !space_pixel_differences (&work, &gauge_numbers, pixels) ||
		    space_pixel (gauge.x, z) != tick ||
		    space_pixel (projected[1] + 1, z - 1) == background)
		{
			fputs ("FAIL A3D hiding signal numbers without hiding the marks\n", out);
			failures++;
		}
		save_space_pixels (&work, pixels);
		for (i = 0; i < sizeof (cases) / sizeof (cases[0]); i++)
		{
			object->set_type (object, DOTypeSpaceMode, cases[i].mode);
			object->set_uni (object, DOUniSpaceDisplay, cases[i].display);
			DrawSpace (object);
			FinishSpace (object);
			for (signal = 1; signal < MAXSIGNALS - 1; signal++)
			{
				x = (projected[signal] + projected[signal + 1]) / 2;
				if ((space_pixel (x, z) != background) !=
				    !!(cases[i].edges & (1 << (signal - 1))))
				{
					fprintf (out, "FAIL A3D connection %d-%d in case %d\n", signal, signal + 1, i);
					failures++;
				}
			}
			if (space_pixel_differences (&work, &gauge, pixels))
			{
				fputs ("FAIL A3D X/Z connections affected the Y gauge\n", out);
				failures++;
			}
		}
	}

	object->set_uni (object, DOUniSpaceCrosshair, 3);
	object->set_uni (object, DOUniSpaceNumbers, TRUE);
	object->set_uni (object, DOUniSpaceDisplay, 0x1fe);
	DrawSpace (object);
	FinishSpace (object);
	left = work;
	left.w = work.w / 2;
	right = work;
	right.x += left.w;
	right.w -= left.w;
	for (i = 0; i < 12; i++)
	{
		for (signal = 0; signal < MAXSIGNALS; signal++)
		{
			WORD source = i % 4 == 0 ? 0 : signal;
			state->position[signal].x = i % 4 == 3 ? source * 3 - 12 :
			                            (i * 19 + source * 29) % 201 - 100;
			state->position[signal].y = i % 4 == 3 ? source * 3 - 12 :
			                            (i * 31 + source * 17) % 201 - 100;
			state->position[signal].z = i % 4 == 3 ? source * 2 - 8 :
			                            (i * 13 + source * 37) % 201 - 100;
		}
		state->kneu = TRUE;
		space_clip (&left);
		DrawSpace (object);
		space_clip (&right);
		DrawSpace (object);
		FinishSpace (object);
	}
	space_clip (&work);
	save_space_pixels (&work, pixels);
	object->new = TRUE;
	DrawSpace (object);
	FinishSpace (object);
	differences = space_pixel_differences (&work, &work, pixels);
	if (differences)
	{
		fprintf (out, "FAIL A3D incremental redraw: %d pixels\n", differences);
		failures++;
	}

	save_space_pixels (&work, pixels);
	gap = work;
	gap.x += 60;
	gap.w = 30;
	left.w = 60;
	right.x = gap.x + gap.w;
	right.w = work.x + work.w - right.x;
	state->position[0].x = -70;
	state->position[0].y = -60;
	state->position[0].z = -50;
	state->position[1] = state->position[0];
	state->kneu = TRUE;
	space_clip (&left);
	DrawSpace (object);
	space_clip (&right);
	DrawSpace (object);
	FinishSpace (object);
	if (space_pixel_differences (&work, &gap, pixels))
	{
		fputs ("FAIL A3D redraw touched an occluded region\n", out);
		failures++;
	}
	object->new = TRUE;
	space_clip (&gap);
	DrawSpace (object);
	FinishSpace (object);
	space_clip (&work);
	save_space_pixels (&work, pixels);
	object->new = TRUE;
	DrawSpace (object);
	FinishSpace (object);
	differences = space_pixel_differences (&work, &work, pixels);
	if (differences)
	{
		fprintf (out, "FAIL A3D redraw after exposure: %d pixels\n", differences);
		failures++;
	}

	object->set_uni (object, DOUniSpaceCrosshair, 1);
	object->set_uni (object, DOUniSpaceDisplay, 0);
	state->position[0].x = state->position[0].y = state->position[0].z = 100;
	DrawSpace (object);
	FinishSpace (object);
	save_space_pixels (&work, pixels);
	object->set_uni (object, DOUniSpaceInside, TRUE);
	state->position[0].x = state->position[0].y = state->position[0].z = 40;
	DrawSpace (object);
	FinishSpace (object);
	if (space_pixel_differences (&work, &work, pixels))
	{
		fputs ("FAIL A3D inside-view rendering and clamping\n", out);
		failures++;
	}

	work.w = 58;
	work.h = 40;
	space_clip (&work);
	object->set_work (object, &work);
	DrawSpace (object);
	FinishSpace (object);
	if (!top_layout (object, &layout) || layout.labels)
	{
		fputs ("FAIL compact A3D top-view layout\n", out);
		failures++;
	}
	state->position[0].x = -20;
	state->position[0].y = 10;
	state->position[0].z = -25;
	state->kneu = TRUE;
	DrawSpace (object);
	FinishSpace (object);
	save_space_pixels (&work, pixels);
	object->new = TRUE;
	DrawSpace (object);
	FinishSpace (object);
	differences = space_pixel_differences (&work, &work, pixels);
	if (differences)
	{
		fprintf (out, "FAIL compact A3D incremental redraw: %d pixels\n", differences);
		failures++;
	}

cleanup:
	object->delete (object);
	vs_clip (vdi_handle, FALSE, clip);
	v_show_c (vdi_handle, 1);
	v_clsvwk (vdi_handle);
	gl_wchar = old_wchar;
	gl_hchar = old_hchar;
	colors = old_colors;
	appl_exit ();
	return failures;
}

static int test_cmo_redraw (FILE *out)
{
	static WORD pixels[64 * 64];
	RECT work = {64, 64, 64, 64};
	WORD work_in[11], work_out[57], clip[4];
	WORD width, height, cell_width, cell_height, pel, color;
	WORD old_colors = colors;
	WORD x, y, i;
	DISPOBJP object;
	SPACESTATP state;
	int failures = 0;

	if (appl_init () < 0)
	{
		fputs ("FAIL initializing AES for CMO redraw test\n", out);
		return 1;
	}
	vdi_handle = graf_handle (&width, &height, &cell_width, &cell_height);
	for (i = 0; i < 10; i++) work_in[i] = 1;
	work_in[10] = RC;
	v_opnvwk (work_in, &vdi_handle, work_out);
	colors = work_out[13];
	if (!vdi_handle)
	{
		fputs ("FAIL opening VDI workstation for CMO redraw test\n", out);
		appl_exit ();
		return 1;
	}
	v_hide_c (vdi_handle);
	clip[0] = work.x;
	clip[1] = work.y;
	clip[2] = work.x + work.w - 1;
	clip[3] = work.y + work.h - 1;
	vs_clip (vdi_handle, TRUE, clip);

	init_dispobj ();
	object = CreateCMOSpaceDispobj (NULL, WUERFEL, 0, &work, 0);
	object->set_type (object, DOTypeSpaceMode, MONO);
	object->set_uni (object, DOUniSpaceCrosshair, 1);
	object->set_uni (object, DOUniSpaceDisplay, 0);
	state = &object->status->space;
	DrawSpace (object);
	FinishSpace (object);
	if (colors > 2)
	{
		WORD x = work.x + work.w / 10;
		WORD y = work.y + (MAXDOKOOR - 2) * work.h / 100;
		if (space_pixel (x + 1, y + 1) != signal_color (0))
		{
			fputs ("FAIL CMO zero volume has a visible coloured marker\n", out);
			failures++;
		}
		object->set_uni (object, DOUniSpaceInputBase, 8);
		object->new = TRUE;
		DrawSpace (object);
		FinishSpace (object);
		if (space_pixel (x + 1, y + 1) != BLACK)
		{
			fputs ("FAIL unassigned CMO input is not black\n", out);
			failures++;
		}
		object->set_uni (object, DOUniSpaceInputBase, 0);
		object->new = TRUE;
		DrawSpace (object);
		FinishSpace (object);
	}
	for (i = 0; i < 32; i++)
	{
		state->position[0].x = (i * 17) % 161 - 80;
		state->position[0].y = (i * 29) % 161 - 80;
		state->position[0].z = (i * 37) % 161 - 80;
		state->volume[0] = (i * 17) % 128;
		state->kneu = TRUE;
		if (i % 4 == 0) vsl_color (vdi_handle, WHITE);
		DrawSpace (object);
		FinishSpace (object);
	}
	for (y = 0; y < work.h; y++)
		for (x = 0; x < work.w; x++)
		{
			v_get_pixel (vdi_handle, work.x + x, work.y + y, &pel, &color);
			pixels[y * work.w + x] = colors > 2 ? color : pel;
		}

	object->new = TRUE;
	DrawSpace (object);
	for (y = 0; y < work.h; y++)
		for (x = 0; x < work.w; x++)
		{
			v_get_pixel (vdi_handle, work.x + x, work.y + y, &pel, &color);
			if (pixels[y * work.w + x] != (colors > 2 ? color : pel))
				failures++;
		}
	if (failures)
		fprintf (out, "FAIL CMO incremental redraw differs at %d pixels\n", failures);
	object->delete (object);
	vs_clip (vdi_handle, FALSE, clip);
	v_show_c (vdi_handle, 1);
	v_clsvwk (vdi_handle);
	colors = old_colors;
	appl_exit ();
	return failures ? 1 : 0;
}

static int test_a3d_mono_positions (FILE *out)
{
	static WORD pixels[160 * 112];
	RECT work = {64, 64, 160, 112};
	WINDOW window = {0};
	WORD work_in[11], work_out[57], i, x, y, old_colors = colors, physical_colors;
	WORD old_handle = vdi_handle;
	BOOLEAN old_rects = test_space_rects;
	RECT old_visible = test_visible_space;
	DISPOBJP object;
	SPACESTATP state;
	int failures = 0;
	if (appl_init () < 0) return 1;
	vdi_handle = graf_handle (&x, &y, &x, &y);
	for (i = 0; i < 10; i++) work_in[i] = 1;
	work_in[10] = RC;
	v_opnvwk (work_in, &vdi_handle, work_out);
	physical_colors = work_out[13];
	if (!vdi_handle) { appl_exit (); return 1; }
	v_hide_c (vdi_handle);
	space_clip (&work);
	window.class = CLASS_A3D; window.opened = 1; window.handle = DESK; window.scroll = work;
	test_visible_space = work; test_space_rects = TRUE;
	object = CreateSpaceDispobj (&window, WUERFEL, 0, &work);
	object->set_type (object, DOTypeSpaceMode, MONO);
	object->set_uni (object, DOUniSpaceCrosshair, 0);
	object->set_uni (object, DOUniSpaceDisplay, 2);
	state = &object->status->space;
	colors = 2;
	DrawSpace (object);
	FinishSpace (object);
	save_space_pixels (&work, pixels);
	state->position[1].x = 60;
	state->position[1].y = -50;
	state->position[1].z = 40;
	state->kneu = TRUE;
	DrawSpace (object);
	if (!object->new)
	{
		fputs ("FAIL monochrome A3D coordinate changes did not request a full scene redraw\n", out);
		failures++;
	}
	if (physical_colors <= 2 && !space_pixel_differences (&work, &work, pixels))
	{
		fputs ("FAIL monochrome A3D did not draw the changed position\n", out);
		failures++;
	}
	FinishSpace (object);
	save_space_pixels (&work, pixels);
	object->new = TRUE;
	DrawSpace (object);
	if (physical_colors <= 2 && space_pixel_differences (&work, &work, pixels))
	{
		fputs ("FAIL monochrome A3D coordinate redraw differs from a full redraw\n", out);
		failures++;
	}
	object->delete (object);
	test_space_rects = old_rects; test_visible_space = old_visible;
	colors = old_colors;
	vs_clip (vdi_handle, FALSE, (WORD[4]){0, 0, 0, 0});
	v_show_c (vdi_handle, 1);
	v_clsvwk (vdi_handle);
	vdi_handle = old_handle;
	appl_exit ();
	return failures;
}

static int test_cmo_covered_redraw (FILE *out)
{
	DISPOBJ object = {0};
	DISPOBJSTATUS state = {0};
	WINDOW window = {0};
	RECT work = {100, 100, 50, 50};
	int failures = 0;

	object.parent = &window;
	object.status = &state;
	object.work = work;
	window.opened = 1;
	window.scroll = work;
	window.class = CLASS_CMO;
	state.space.cmo = TRUE;
	state.space.position[0].x = 25;
	state.space.volume[0] = 80;
	state.space.kneu = TRUE;
	test_space_rects = TRUE;
	test_visible_space.x = 200;
	test_visible_space.y = 100;
	test_visible_space.w = 50;
	test_visible_space.h = 50;
	FinishSpace (&object);
	if (!object.new || !state.space.kneu || state.space.pos_alt[0].x != 0 ||
	    state.space.vol_alt[0] != 0)
	{
		fputs ("FAIL covered CMO cube loses old XOR state or its redraw request\n", out);
		failures++;
	}
	test_visible_space = work;
	FinishSpace (&object);
	if (object.new || state.space.kneu || state.space.pos_alt[0].x != 25 ||
	    state.space.vol_alt[0] != 80)
	{
		fputs ("FAIL exposed CMO cube does not finish its pending redraw\n", out);
		failures++;
	}
	test_visible_space.x = 200;
	FinishSpace (&object);
	if (object.new || state.space.kneu)
	{
		fputs ("FAIL unchanged covered CMO cube keeps requesting redraws\n", out);
		failures++;
	}
	test_space_rects = FALSE;
	window.class = CLASS_A3D;
	state.space.cmo = FALSE;
	state.space.position[0].x = 30;
	state.space.kneu = TRUE;
	test_space_rects = TRUE;
	test_visible_space.x = 200;
	FinishSpace (&object);
	if (!object.new || !state.space.kneu || state.space.pos_alt[0].x != 25)
	{
		fputs ("FAIL covered A3D scene loses its old position or redraw request\n", out);
		failures++;
	}
	test_visible_space = work;
	FinishSpace (&object);
	if (object.new || state.space.kneu || state.space.pos_alt[0].x != 30)
	{
		fputs ("FAIL exposed A3D scene does not redraw the latest position\n", out);
		failures++;
	}
	test_space_rects = FALSE;
	return failures;
}

static DISPOBJP drawn_object;
static int start_calls, draw_calls, finish_calls;

static VOID stub_start (DISPOBJP dispobj)
{
	start_calls++;
}

static VOID stub_draw (DISPOBJP dispobj)
{
	draw_calls++;
	drawn_object = dispobj;
}

static VOID stub_finish (DISPOBJP dispobj)
{
	finish_calls++;
	dispobj->new = FALSE;
}

static int test_update_dispobjs (FILE *out)
{
	static WINDOW window;
	static DISPOBJ unchanged, changed;
	WORD work_in[11], work_out[57], width, height, cell_width, cell_height, i;
	BOOLEAN drew;
	int failures = 0;

	if (appl_init () < 0)
	{
		fputs ("FAIL initializing AES for display update test\n", out);
		return 1;
	}
	vdi_handle = graf_handle (&width, &height, &cell_width, &cell_height);
	for (i = 0; i < 10; i++) work_in[i] = 1;
	work_in[10] = RC;
	v_opnvwk (work_in, &vdi_handle, work_out);

	window.opened = 1;
	window.handle = DESK;
	xywh2rect (64, 64, 64, 64, &window.scroll);
	window.dispobjs = list_create ();
	unchanged.start = changed.start = stub_start;
	unchanged.draw = changed.draw = stub_draw;
	unchanged.finished = changed.finished = stub_finish;
	list_rear_insert (window.dispobjs, list_new_el ((KEYTYPE) &unchanged));
	list_rear_insert (window.dispobjs, list_new_el ((KEYTYPE) &changed));

	drew = update_dispobjs (&window);
	if (drew || start_calls != 2 || draw_calls != 0 || finish_calls != 0)
	{
		fprintf (out, "FAIL unchanged display update drew=%d start=%d draw=%d finish=%d\n",
			drew, start_calls, draw_calls, finish_calls);
		failures++;
	}

	changed.new = TRUE;
	drew = update_dispobjs (&window);
	if (!drew || draw_calls == 0 || drawn_object != &changed || finish_calls != 1
		|| changed.new || unchanged.new)
	{
		fprintf (out, "FAIL changed display update drew=%d draw=%d finish=%d\n",
			drew, draw_calls, finish_calls);
		failures++;
	}

	list_destroy (window.dispobjs);
	if (vdi_handle) v_clsvwk (vdi_handle);
	appl_exit ();
	return failures;
}

int test_dispobj (FILE *out)
{
	static WORD xwin[800], ywin[800], xpersp[800], ypersp[800];
	static WORD xzoff[800], yzoff[800];
	static DISPOBJ object;
	static DISPOBJSTATUS state;
	RECT text_area = {0, 0, 40, 20};
	DISPOBJP text_object;
	POS_3D point;
	POINT_2D projected;
	int i, failures = 0;

	failures += test_variable_mask (out);
	failures += test_signal_colors (out);
	failures += test_text_frames (out);
	for (i = 0; i < 800; i++) xwin[i] = ywin[i] = 30000;
	for (i = 0; i < 400; i++)
	{
		xwin[i + 200] = ywin[i + 200] = i - 200;
		xpersp[i + 200] = ypersp[i + 200] = 128;
	}
	object.status = &state;
	object.work.x = object.work.y = -100;
	object.work.w = object.work.h = 200;
	state.space.xwin = &xwin[200];
	state.space.ywin = &ywin[200];
	state.space.xpersp = &xpersp[200];
	state.space.ypersp = &ypersp[200];
	state.space.xzoff = &xzoff[200];
	state.space.yzoff = &yzoff[200];

	point.x = 100;
	point.y = -100;
	point.z = 0;
	state.space.inside = TRUE;
	Project3D (&object, &point, &projected);
	if (projected.x != 100 || projected.y != -100)
	{
		fputs ("FAIL clipping projected coordinates before lookup\n", out);
		failures++;
	}

	point.x = 10;
	point.y = -20;
	point.z = 250;
	state.space.inside = FALSE;
	Project3D (&object, &point, &projected);
	if (projected.x != 10 || projected.y != -20)
	{
		fputs ("FAIL clipping depth before perspective lookup\n", out);
		failures++;
	}
	text_object = CreateTextDispobj (NULL, TextNormal, TextClear | TextScreen | TextValue,
	                                 &text_area, 0, "X %4d");
	if (!text_object)
	{
		fputs ("FAIL creating explicit-value text display object\n", out);
		failures++;
	}
	else
	{
		if (SetTextDispobjValue (text_object, 0) || !text_object->new)
		{
			fputs ("FAIL explicit text object starts dirty at zero\n", out);
			failures++;
		}
		text_object->start (text_object);
		if (strcmp (text_object->status->text.text[0], "X    0") != 0)
		{
			fputs ("FAIL explicit text object formats buffer values\n", out);
			failures++;
		}
		text_object->finished (text_object);
		if (SetTextDispobjValue (text_object, 0) || text_object->new ||
		    !SetTextDispobjValue (text_object, -63) || !text_object->new)
		{
			fputs ("FAIL explicit text object only dirties changed values\n", out);
			failures++;
		}
		text_object->start (text_object);
		if (strcmp (text_object->status->text.text[0], "X  -63") != 0)
		{
			fputs ("FAIL explicit text object updates negative values\n", out);
			failures++;
		}
		text_object->delete (text_object);
	}
	failures += test_cmo_redraw (out);
	failures += test_top_view (out);
	failures += test_a3d_mono_positions (out);
	failures += test_update_dispobjs (out);
	failures += test_cmo_covered_redraw (out);
	return failures;
}
