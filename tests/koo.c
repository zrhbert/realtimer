#define var_get_value test_koo_var_get_value
#include "../src/koo.c"
#undef var_get_value

static LONG values[MAXSETVARS];
LONG test_koo_var_get_value (RTMCLASSP module, UWORD variable)
{
	return variable >= VAR_VAR0 && variable < VAR_VAR0 + MAXSETVARS ? values[variable - VAR_VAR0] : 0;
}

int test_koo (FILE *out)
{
	WINDOW window = {0};
	RTMCLASS module = {0};
	STATUS status = {0};
	WORD work_in[11], work_out[57], i, w, h, old_handle = vdi_handle;
	WORD old_wchar = gl_wchar, old_hchar = gl_hchar, small_w, small_h, large_w, large_h;
	LIST_P element;
	DISPOBJP object;
	WORD quad[2] = {0}, seen = 0;
	int failures = 0;
	if (appl_init () < 0) return 1;
	vdi_handle = graf_handle (&gl_wchar, &gl_hchar, &w, &h);
	for (i = 0; i < 10; i++) work_in[i] = 1;
	work_in[10] = RC;
	v_opnvwk (work_in, &vdi_handle, work_out);
	window.dispobjs = list_create ();
	module.status = &status; window.module = &module;
	window.scroll.w = 200; window.scroll.h = 100;
	create_displayobs (&window);
	TextCellSizeMode (TRUE, &w, &h);
	h++;
	small_w = w; small_h = h;
	element = list_next (window.dispobjs);
	object = (DISPOBJP)element->key;
	if (window.special != 2 || !(object->status->text.mode & TextSmall) ||
	    (object->status->text.mode & TextFrame) ||
	    strcmp (object->text[0], "Sig    X     Y     Z  Zoom   VOL   Spd   Pos   CMI ") ||
	    object->work.w != 51 * w)
	{ fputs ("FAIL KOO compact font and shifted Zoom/CMI header\n", out); failures++; }
	element = list_next (element);
	object = (DISPOBJP)element->key;
	if (strcmp (object->text[0], "0") || object->work.w != w + 2 * TEXT_PAD || object->work.x != w - TEXT_PAD ||
	    !(object->status->text.mode & TextSmall) || !(object->status->text.mode & TextFrame) ||
	    !(object->status->text.mode & TextColor) || !(object->status->text.mode & TextPad) || object->work.h != h)
	{ fputs ("FAIL KOO signal digit has balanced padding without moving the glyph\n", out); failures++; }
	for (element = list_next (window.dispobjs); element != window.dispobjs; element = list_next (element))
	{
		object = (DISPOBJP)element->key;
		if (object->var[0] == VAR_LFA_QUADPOS1 || object->var[0] == VAR_LFA_QUADPOS1 + 1)
		{
			if (!(object->status->text.mode & TextFrame) || !(object->status->text.mode & TextClear) ||
			    strcmp (object->text[0], " %4ld ") || object->work.w != 6 * w)
			{ fputs ("FAIL KOO value cells opt into frames and clearing\n", out); failures++; }
			quad[object->var[0] - VAR_LFA_QUADPOS1] = object->work.x;
			seen++;
		}
	}
	if (seen != 2 || quad[0] != 10 * w || quad[1] != 19 * w)
	{ fputs ("FAIL KOO small-font QuadPos values do not align under their groups\n", out); failures++; }
	{
		DISPOBJP grid[MAXSETVARS] = {0}, labels[4] = {0}, header = NULL;
		WORD row, column, count = 0, label_count = 0;
		for (element = list_next (window.dispobjs); element != window.dispobjs; element = list_next (element))
		{
			object = (DISPOBJP)element->key;
			if (object->var[0] >= VAR_VAR0 && object->var[0] < VAR_VAR0 + MAXSETVARS)
			{
				grid[object->var[0] - VAR_VAR0] = object; count++;
			}
			else if (object->text[0] && strncmp (object->text[0], "Sysvar", 6) == 0) header = object;
			else if (object->text[0] && strlen (object->text[0]) == 6)
				for (row = 0; row < 4; row++)
					if (atoi (object->text[0]) == row * 10 && object->work.y == (17 + row) * h)
					{ labels[row] = object; label_count++; }
		}
		if (count != MAXSETVARS || !header || header->work.y != 16 * h || header->work.x != 0 ||
		    strcmp (header->text[0], "Sysvar  0    1    2    3    4    5    6    7    8    9") ||
		    label_count != 4)
		{ fputs ("FAIL KOO SysVAR header or four row labels\n", out); failures++; }
		for (row = 0; row < 4; row++)
		{
			CHAR label[7];
			sprintf (label, "%5d ", row * 10);
			if (!labels[row] || strcmp (labels[row]->text[0], label) || labels[row]->work.x != 0)
			{ fputs ("FAIL KOO SysVAR row label alignment\n", out); failures++; }
			for (column = 0; column < 10; column++)
			{
				object = grid[row * 10 + column];
				if (!object || object->work.x != (6 + 5 * column) * w ||
				    object->work.y != (17 + row) * h || object->work.w != 5 * w ||
				    !(object->status->text.mode & TextSmall) || !(object->status->text.mode & TextBounded) ||
				    !(object->status->text.mode & TextFrame) || !(object->status->text.mode & TextPad) ||
				    strcmp (object->text[0], "%4ld "))
				{ fputs ("FAIL KOO SysVAR grid geometry or variable binding\n", out); failures++; break; }
			}
		}
		if (grid[0])
		{
			grid[0]->var_mask = 0;
			grid[0]->var_value[0] = 9999; grid[0]->new = TRUE; grid[0]->start (grid[0]);
			if (strcmp (grid[0]->status->text.text[0], "9999 ")) { fputs ("FAIL KOO SysVAR upper boundary\n", out); failures++; }
			grid[0]->var_value[0] = -999; grid[0]->new = TRUE; grid[0]->start (grid[0]);
			if (strcmp (grid[0]->status->text.text[0], "-999 ")) { fputs ("FAIL KOO SysVAR lower boundary\n", out); failures++; }
			grid[0]->var_value[0] = 10000; grid[0]->new = TRUE; grid[0]->start (grid[0]);
			if (strcmp (grid[0]->status->text.text[0], "**** ")) { fputs ("FAIL KOO SysVAR overflow indicator\n", out); failures++; }
			grid[0]->var_value[0] = -1000; grid[0]->new = TRUE; grid[0]->start (grid[0]);
			if (strcmp (grid[0]->status->text.text[0], "**** ")) { fputs ("FAIL KOO SysVAR negative overflow indicator\n", out); failures++; }
		}
	}
	TextCellSizeMode (FALSE, &large_w, &large_h);
	large_h++;
	window.scroll.w = 600; window.scroll.h = max (400, KOO_ROWS * large_h);
	wi_start_mod (&window);
	element = list_next (window.dispobjs);
	object = (DISPOBJP)element->key;
	if (window.special != 1 || !(object->status->text.mode & TextLarge) ||
	    object->work.w != 51 * large_w || koo_small_font (&window))
	{ fputs ("FAIL KOO restores the large font when the window fits\n", out); failures++; }
	window.scroll.w = 200; window.scroll.h = 100;
	wi_start_mod (&window);
	if (!koo_small_font (&window) || window.special != 2 || small_w > large_w || small_h > large_h)
	{ fputs ("FAIL KOO does not switch back to small font when shortened\n", out); failures++; }
	element = list_next (window.dispobjs);
	while (element != window.dispobjs)
	{
		object = (DISPOBJP)element->key;
		element = list_next (element);
		object->delete (object);
	}
	list_destroy (window.dispobjs);
	v_clsvwk (vdi_handle);
	vdi_handle = old_handle; gl_wchar = old_wchar; gl_hchar = old_hchar;
	appl_exit ();
	return failures;
}
