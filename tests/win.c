#include "../src/import.h"
#include "../src/global.h"
#include "../src/windows.h"
#include "../src/objects.h"
#include "../src/win.h"

static VOID test_win_close_window (WINDOWP window);
#define close_window test_win_close_window
#include "../src/win.c"
#undef close_window

static WIN_LAYOUT layouts[WIN_LAYOUTS], source, restored[WIN_LAYOUTS];
static WINDOW window;
static RTMCLASS module;
static RTMCLASSP modules[1];
static WORD opened;

static VOID test_win_close_window (WINDOWP target)
{
	target->opened = 0;
	target->handle = NO_HANDLE;
}

static BOOLEAN open_test_window (WORD icon)
{
	window.opened = 1;
	window.handle = DESK;
	opened++;
	return TRUE;
}

int test_win (FILE *out)
{
	WORD count = 0, restored_count = 0, i, x, y, old_top = rtmtop;
	RTMCLASSP *old_modules = rtmmodules;
	RECT old_desk = desk;
	int failures = 0;
	if (appl_init () < 0) return 1;
	desk.x = desk.y = 0; desk.w = 640; desk.h = 400;
	wind_get (DESK, WF_WORKXYWH, &x, &y, &x, &y);
	memset (&source, 0, sizeof (source));
	strcpy (source.name, "  My layout  ");
	source.count = 1;
	strcpy (source.positions[0].name, "PUF_1");
	source.positions[0].scroll.x = 48; source.positions[0].scroll.y = 64;
	source.positions[0].scroll.w = 320; source.positions[0].scroll.h = 200;
	if (!win_save (layouts, &count, &source) || count != 1 || strcmp (layouts[0].name, "My layout") ||
	    win_find (layouts, count, "MY LAYOUT") != 0)
	{ fputs ("FAIL WIN names were not trimmed or matched case-insensitively\n", out); failures++; }
	strcpy (source.name, "my layout");
	source.positions[0].scroll.x = 80;
	if (!win_save (layouts, &count, &source) || count != 1 || layouts[0].positions[0].scroll.x != 80)
	{ fputs ("FAIL WIN saving an existing name did not replace its layout\n", out); failures++; }
	if (!win_write ("WINTEST.WIN", layouts, count) || !win_load ("WINTEST.WIN", restored, &restored_count) ||
	    restored_count != 1 || strcmp (restored[0].name, "my layout") ||
	    restored[0].positions[0].scroll.x != 80)
	{ fputs ("FAIL WIN layouts did not persist\n", out); failures++; }
	for (i = 1; i < WIN_LAYOUTS; i++)
	{
		sprintf (source.name, "Layout %d", i);
		win_save (layouts, &count, &source);
	}
	strcpy (source.name, "Overflow");
	if (count != WIN_LAYOUTS || win_save (layouts, &count, &source))
	{ fputs ("FAIL WIN allowed more than eight layouts\n", out); failures++; }
	memset (source.name, 'A', WIN_NAME_LEN);
	source.name[WIN_NAME_LEN] = 0;
	if (win_delete (layouts, &count, 0) && !win_save (layouts, &count, &source))
	{ fputs ("FAIL WIN rejected a 60-character name\n", out); failures++; }
	source.name[WIN_NAME_LEN] = 'A';
	source.count = 0;
	if (win_save (layouts, &count, &source))
	{ fputs ("FAIL WIN accepted a name longer than 60 characters\n", out); failures++; }
	memset (&module, 0, sizeof (module));
	memset (&window, 0, sizeof (window));
	strcpy (module.object_name, "PUF_1");
	module.window = &window; module.open = open_test_window;
	window.handle = NO_HANDLE; window.class = CLASS_PUF;
	window.scroll = restored[0].positions[0].scroll;
	window.work = window.scroll;
	modules[0] = &module; rtmmodules = modules; rtmtop = 1;
	memset (&source, 0, sizeof (source));
	strcpy (source.name, "Captured");
	win_capture (&source);
	if (source.count != 1 || strcmp (source.positions[0].name, "PUF_1") ||
	    source.positions[0].opened || source.positions[0].scroll.x != 80)
	{ fputs ("FAIL WIN did not capture the module's closed window position\n", out); failures++; }
	source.positions[0].opened = 1;
	if (!win_apply (&source) || opened != 1 || window.opened != 1)
	{ fputs ("FAIL WIN did not open the saved module window\n", out); failures++; }
	source.positions[0].scroll.x = 96;
	if (!win_apply (&source) || window.scroll.x != 96)
	{ fputs ("FAIL WIN did not reposition the open module window\n", out); failures++; }
	source.positions[0].opened = 0;
	win_apply (&source);
	if (window.opened != 0)
	{ fputs ("FAIL WIN did not close a window recorded as closed\n", out); failures++; }
	rtmmodules = old_modules; rtmtop = old_top; desk = old_desk;
	remove ("WINTEST.WIN");
	return failures;
}
