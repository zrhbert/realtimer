#include "import.h"
#include "global.h"
#include "windows.h"
#include "dialog.h"
#include "objects.h"
#include "realtim5.h"
#include "realtspc.h"
#include "winclass.h"
#include "export.h"
#include "win.h"

enum { WTITLE = 1, WLABEL, WFIELD, WFIRST, WSAVE = WFIRST + WIN_LAYOUTS,
       WAPPLY, WAPPLYCLOSE, WDELETE, WHELP, WCLOSE };

static WIN_LAYOUT layouts[WIN_LAYOUTS];
static CHAR field[WIN_NAME_LEN + 1], rows[WIN_LAYOUTS][WIN_NAME_LEN + 1];
static CHAR template[WIN_NAME_LEN + 1] = "____________________________________________________________";
static CHAR valid[] = "XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX";
static TEDINFO field_info = { field, template, valid, IBM, 0, TE_LEFT, 0x1180, 0, -1, 61, 61 };

static OBJECT tree[] =
{
	{ -1, 1, WCLOSE, G_BOX, NONE, OUTLINED, (LONG)0x00001100L, 0, 0, 560, 249 },
	{ 2, -1, -1, G_STRING, NONE, NORMAL, (LONG)"WIN - Window setups", 12, 8, 480, 16 },
	{ 3, -1, -1, G_STRING, NONE, NORMAL, (LONG)"Name:", 12, 32, 48, 16 },
	{ 4, -1, -1, G_FTEXT, EDITABLE, NORMAL, (LONG)&field_info, 60, 32, 480, 20 },
	{ 5, -1, -1, G_BUTTON, SELECTABLE | EXIT | TOUCHEXIT, NORMAL, (LONG)rows[0], 12, 58, 496, 18 },
	{ 6, -1, -1, G_BUTTON, SELECTABLE | EXIT | TOUCHEXIT, NORMAL, (LONG)rows[1], 12, 78, 496, 18 },
	{ 7, -1, -1, G_BUTTON, SELECTABLE | EXIT | TOUCHEXIT, NORMAL, (LONG)rows[2], 12, 98, 496, 18 },
	{ 8, -1, -1, G_BUTTON, SELECTABLE | EXIT | TOUCHEXIT, NORMAL, (LONG)rows[3], 12, 118, 496, 18 },
	{ 9, -1, -1, G_BUTTON, SELECTABLE | EXIT | TOUCHEXIT, NORMAL, (LONG)rows[4], 12, 138, 496, 18 },
	{ 10, -1, -1, G_BUTTON, SELECTABLE | EXIT | TOUCHEXIT, NORMAL, (LONG)rows[5], 12, 158, 496, 18 },
	{ 11, -1, -1, G_BUTTON, SELECTABLE | EXIT | TOUCHEXIT, NORMAL, (LONG)rows[6], 12, 178, 496, 18 },
	{ 12, -1, -1, G_BUTTON, SELECTABLE | EXIT | TOUCHEXIT, NORMAL, (LONG)rows[7], 12, 198, 496, 18 },
	{ 13, -1, -1, G_BUTTON, SELECTABLE | DEFAULT | EXIT, NORMAL, (LONG)"Save", 12, 224, 70, 18 },
	{ 14, -1, -1, G_BUTTON, SELECTABLE | EXIT, NORMAL, (LONG)"Apply", 88, 224, 70, 18 },
	{ 15, -1, -1, G_BUTTON, SELECTABLE | EXIT, NORMAL, (LONG)"Apply & Close", 164, 224, 110, 18 },
	{ 16, -1, -1, G_BUTTON, SELECTABLE | EXIT, NORMAL, (LONG)"Delete", 280, 224, 70, 18 },
	{ 17, -1, -1, G_BUTTON, SELECTABLE | EXIT, NORMAL, (LONG)"Help", 356, 224, 70, 18 },
	{ 0, -1, -1, G_BUTTON, SELECTABLE | EXIT | LASTOB, NORMAL, (LONG)"Close", 432, 224, 70, 18 }
};

static CHAR upper (CHAR c)
{
	return c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c;
}

static BOOLEAN same_name (CONST CHAR *a, CONST CHAR *b)
{
	while (*a && *b && upper (*a) == upper (*b)) { a++; b++; }
	return *a == *b;
}

static BOOLEAN win_filename (CHAR *filename)
{
	if (strlen (app_path) + sizeof ("SETUPS\\WINDOWS.WIN") > sizeof (STR128)) return FALSE;
	sprintf (filename, "%sSETUPS\\WINDOWS.WIN", app_path);
	return TRUE;
}

static WORD trim_name (CHAR *name)
{
	WORD length = strlen (name), first = 0, i;
	while (first < length && name[first] == ' ') first++;
	while (length > first && name[length - 1] == ' ') length--;
	for (i = 0; i < length - first; i++) name[i] = name[first + i];
	name[i] = 0;
	return i;
}

GLOBAL WORD win_find (CONST WIN_LAYOUT *list, WORD count, CONST CHAR *name)
{
	WORD i;
	for (i = 0; i < count; i++)
		if (same_name (list[i].name, name)) return i;
	return -1;
}

GLOBAL BOOLEAN win_save (WIN_LAYOUT *list, WORD *count, CONST WIN_LAYOUT *layout)
{
	WORD index;
	CHAR name[WIN_NAME_LEN + 1];
	if (!layout || !count || strlen (layout->name) > WIN_NAME_LEN ||
	    layout->count < 0 || layout->count > WIN_WINDOWS) return FALSE;
	strcpy (name, layout->name);
	if (!trim_name (name)) return FALSE;
	index = win_find (list, *count, name);
	if (index < 0)
	{
		if (*count >= WIN_LAYOUTS) return FALSE;
		index = (*count)++;
	}
	list[index] = *layout;
	strcpy (list[index].name, name);
	return TRUE;
}

GLOBAL BOOLEAN win_delete (WIN_LAYOUT *list, WORD *count, WORD index)
{
	if (index < 0 || index >= *count) return FALSE;
	(*count)--;
	while (index < *count) { list[index] = list[index + 1]; index++; }
	mem_set (&list[index], 0, sizeof (WIN_LAYOUT));
	return TRUE;
}

GLOBAL BOOLEAN win_load (CONST CHAR *filename, WIN_LAYOUT *list, WORD *count)
{
	FILE *file;
	WORD i, n;
	BOOLEAN ok = TRUE;
	CHAR magic[4];
	*count = 0;
	file = fopen (filename, "rb");
	if (!file) return FALSE;
	if (fread (magic, 1, 4, file) != 4 || memcmp (magic, "WIN1", 4) ||
	    fread (&n, sizeof (n), 1, file) != 1 || n < 0 || n > WIN_LAYOUTS)
		ok = FALSE;
	else for (i = 0; i < n; i++)
		if (fread (&list[i], sizeof (WIN_LAYOUT), 1, file) != 1 ||
		    list[i].name[WIN_NAME_LEN] || list[i].count < 0 || list[i].count > WIN_WINDOWS)
		{ ok = FALSE; break; }
	if (ok) *count = n;
	if (fclose (file)) ok = FALSE;
	if (!ok) *count = 0;
	return ok;
}

GLOBAL BOOLEAN win_write (CONST CHAR *filename, CONST WIN_LAYOUT *list, WORD count)
{
	FILE *file;
	WORD i;
	BOOLEAN ok = TRUE;
	STR128 temporary;
	if (count < 0 || count > WIN_LAYOUTS) return FALSE;
	if (!file_sibling (filename, temporary, sizeof (temporary), ".TMP")) return FALSE;
	file = fopen (temporary, "wb");
	if (!file) return FALSE;
	if (fwrite ("WIN1", 1, 4, file) != 4 || fwrite (&count, sizeof (count), 1, file) != 1)
		ok = FALSE;
	else for (i = 0; i < count; i++)
		if (fwrite (&list[i], sizeof (WIN_LAYOUT), 1, file) != 1) { ok = FALSE; break; }
	if (fclose (file)) ok = FALSE;
	if (ok) ok = replace_file (filename, temporary);
	if (!ok) remove (temporary);
	return ok;
}

GLOBAL VOID win_capture (WIN_LAYOUT *layout)
{
	WORD i;
	RTMCLASSP module;
	WINDOWP window;
	WIN_POSITION *position;
	layout->count = 0;
	mem_set (layout->positions, 0, sizeof (layout->positions));
	if (!rtmmodules) return;
	for (i = 0; i < rtmtop && layout->count < WIN_WINDOWS; i++)
	{
		module = rtmmodules[i];
		window = Window(module);
		if (!window || window->class == CLASS_DIALOG || strlen (module->object_name) >= 16) continue;
		position = &layout->positions[layout->count++];
		strcpy (position->name, module->object_name);
		position->scroll = window->scroll;
		position->opened = window->opened > 0 && window->handle != NO_HANDLE;
	}
}

static RTMCLASSP find_module (CONST CHAR *name)
{
	WORD i;
	if (rtmmodules)
		for (i = 0; i < rtmtop; i++)
			if (rtmmodules[i] && same_name (rtmmodules[i]->object_name, name)) return rtmmodules[i];
	return NULL;
}

static RTMCLASSP create_instance (CONST CHAR *name)
{
	WORD i, instance = 0, max = 0;
	CONST CHAR *suffix = strchr (name, '_');
	RTMCLASSP module, base = NULL;
	if (!suffix) return NULL;
	instance = atoi (suffix + 1);
	if (!rtmmodules) return NULL;
	for (i = 0; i < rtmtop; i++)
	{
		module = rtmmodules[i];
		if (module && !strncmp (module->object_name, name, suffix - name) &&
		    module->object_name[suffix - name] == '_')
		{
			base = module;
			if (module->class_number == CLASS_A3D) max = 20;
			if (module->class_number == CLASS_CMO) max = 2;
			break;
		}
	}
	if (!base || !base->create || instance < 2 || instance > max) return NULL;
	while (instance > 1 && (module = find_module (name)) == NULL)
	{
		WORD before = rtmtop;
		if (!base->create () || rtmtop == before) return NULL;
	}
	return find_module (name);
}

static VOID position_window (WINDOWP window, CONST RECT *scroll)
{
	WORD dx = window->work.x - window->scroll.x, dy = window->work.y - window->scroll.y;
	WORD dw = window->work.w - window->scroll.w, dh = window->work.h - window->scroll.h;
	RECT outer;
	window->scroll = *scroll;
	window->work.x = scroll->x + dx; window->work.y = scroll->y + dy;
	window->work.w = scroll->w + dw; window->work.h = scroll->h + dh;
	clamp_window_window (window);
	if (window->opened > 0 && window->handle != NO_HANDLE)
	{
		wind_calc (WC_BORDER, window->kind, window->work.x, window->work.y,
		           window->work.w, window->work.h, &outer.x, &outer.y, &outer.w, &outer.h);
		if (window->kind & SIZER) size_window (window, &outer);
		else if (window->kind & MOVER) move_window (window, &outer);
	}
}

GLOBAL BOOLEAN win_apply (CONST WIN_LAYOUT *layout)
{
	WORD i;
	RTMCLASSP module;
	WINDOWP window;
	BOOLEAN ok = TRUE;
	CONST WIN_POSITION *position;
	if (!layout || layout->count < 0 || layout->count > WIN_WINDOWS) return FALSE;
	for (i = 0; i < layout->count; i++)
	{
		position = &layout->positions[i];
		module = find_module (position->name);
		window = Window(module);
		if (window && !position->opened && window->opened > 0 && window->handle != NO_HANDLE)
			close_window (window);
	}
	for (i = 0; i < layout->count; i++)
	{
		position = &layout->positions[i];
		module = find_module (position->name);
		if (!module && position->opened) module = create_instance (position->name);
		window = Window(module);
		if (!window) { if (position->opened) ok = FALSE; continue; }
		position_window (window, &position->scroll);
		if (position->opened && !(window->opened > 0 && window->handle != NO_HANDLE))
		{
			if (module->open_instance) ok &= module->open_instance (module);
			else if (module->class_number == CLASS_A3D) ok &= open_window (window);
			else if (module->open) ok &= module->open (module->icon_number);
			else ok &= open_window (window);
			if (!(window->opened > 0 && window->handle != NO_HANDLE)) ok = FALSE;
		}
	}
	return ok;
}

static VOID refresh (WORD count, WORD selected)
{
	WORD i;
	for (i = 0; i < WIN_LAYOUTS; i++)
	{
		strcpy (rows[i], i < count ? layouts[i].name : "");
		if (i == selected) tree[WFIRST + i].ob_state |= SELECTED;
		else tree[WFIRST + i].ob_state &= ~SELECTED;
		if (i >= count) tree[WFIRST + i].ob_state |= DISABLED;
		else tree[WFIRST + i].ob_state &= ~DISABLED;
	}
	if (selected < 0 || selected >= count)
	{
		tree[WAPPLY].ob_state = tree[WAPPLYCLOSE].ob_state = tree[WDELETE].ob_state = DISABLED;
		tree[WAPPLYCLOSE].ob_flags &= ~DEFAULT;
		tree[WSAVE].ob_flags |= DEFAULT;
	}
	else
	{
		tree[WAPPLY].ob_state &= ~DISABLED;
		tree[WAPPLYCLOSE].ob_state &= ~DISABLED;
		tree[WDELETE].ob_state &= ~DISABLED;
		tree[WSAVE].ob_flags &= ~DEFAULT;
		tree[WAPPLYCLOSE].ob_flags |= DEFAULT;
	}
}

static VOID flush_redraws (VOID)
{
	WINDOWP opened[MAX_EXT_GEMWIND + 1];
	WORD count = num_windows (NIL, SRCH_OPENED, opened), i;
	for (i = count - 1; i >= 0; i--)
		if (opened[i] && opened[i]->handle != NO_HANDLE)
			redraw_window (opened[i], &opened[i]->work);
}

GLOBAL VOID win_open (VOID)
{
	STR128 filename;
	WORD x, y, w, h, button, raw, selected = -1, count = 0;
	BOOLEAN loaded, done = FALSE, dialog_visible = TRUE;
	WIN_LAYOUT layout;
	if (!win_filename (filename))
	{
		open_alert ("[3][Cannot find window setups.][OK]");
		return;
	}
	loaded = file_exist (filename) ? win_load (filename, layouts, &count) : TRUE;
	if (!loaded)
	{
		open_alert ("[3][Cannot read window setups.][OK]");
		return;
	}
	field[0] = 0;
	refresh (count, selected);
	tree[WFIELD].ob_height = max (20, gl_hchar + 4);
	form_center (tree, &x, &y, &w, &h);
	flush_redraws ();
	form_dial (FMD_START, 0, 0, 0, 0, x, y, w, h);
	objc_draw (tree, ROOT, MAX_DEPTH, x, y, w, h);
	while (!done)
	{
		raw = form_do (tree, WFIELD);
		button = raw & 0x7fff;
		tree[button].ob_state &= ~SELECTED;
		if (button >= WFIRST && button < WSAVE)
		{
			selected = button - WFIRST;
			strcpy (field, layouts[selected].name);
			refresh (count, selected);
			if (raw & 0x8000)
			{
				form_dial (FMD_FINISH, 0, 0, 0, 0, x, y, w, h);
				if (!win_apply (&layouts[selected]))
					open_alert ("[3][Some windows could not be opened|or positioned.][OK]");
				flush_redraws ();
				dialog_visible = FALSE;
				done = TRUE;
			}
			else objc_draw (tree, ROOT, MAX_DEPTH, x, y, w, h);
		}
		else if (button == WSAVE)
		{
			layout.name[0] = 0;
			strncpy (layout.name, field, WIN_NAME_LEN);
			layout.name[WIN_NAME_LEN] = 0;
			if (!trim_name (layout.name))
				open_alert ("[3][Enter a setup name (1-60 characters).][OK]");
			else
			{
				win_capture (&layout);
				if (!win_save (layouts, &count, &layout))
					open_alert ("[3][No free window setup.][OK]");
				else if (!win_write (filename, layouts, count))
				{
					open_alert ("[3][Cannot save window setups.][OK]");
					if (file_exist (filename)) win_load (filename, layouts, &count);
					else count = 0;
					selected = -1;
					refresh (count, selected);
				}
				else
				{
					selected = win_find (layouts, count, layout.name);
					strcpy (field, layout.name);
					refresh (count, selected);
					objc_draw (tree, ROOT, MAX_DEPTH, x, y, w, h);
				}
			}
		}
		else if ((button == WAPPLY || button == WAPPLYCLOSE) && selected >= 0)
		{
			form_dial (FMD_FINISH, 0, 0, 0, 0, x, y, w, h);
			if (!win_apply (&layouts[selected]))
				open_alert ("[3][Some windows could not be opened|or positioned.][OK]");
			flush_redraws ();
			if (button == WAPPLYCLOSE) { dialog_visible = FALSE; done = TRUE; }
			else
			{
				form_dial (FMD_START, 0, 0, 0, 0, x, y, w, h);
				objc_draw (tree, ROOT, MAX_DEPTH, x, y, w, h);
			}
		}
		else if (button == WDELETE && selected >= 0)
		{
			if (open_alert ("[2][Delete the selected window setup?][Delete|Cancel]") == 1)
			{
				win_delete (layouts, &count, selected);
				if (!win_write (filename, layouts, count))
				{
					open_alert ("[3][Cannot save window setups.][OK]");
					win_load (filename, layouts, &count);
				}
				selected = -1;
				field[0] = 0;
				refresh (count, selected);
				objc_draw (tree, ROOT, MAX_DEPTH, x, y, w, h);
			}
		}
		else if (button == WHELP)
		{
			help_rtm ("WIN");
			objc_draw (tree, ROOT, MAX_DEPTH, x, y, w, h);
		}
		else if (button == WCLOSE) done = TRUE;
	}
	if (dialog_visible) form_dial (FMD_FINISH, 0, 0, 0, 0, x, y, w, h);
}
