#include "../src/import.h"
#include "../src/global.h"
#include "../src/windows.h"
#include "../src/objects.h"
#include "../src/win.h"

static VOID test_win_close_window (WINDOWP window);
static WORD test_win_form_do (OBJECT *tree, WORD field);
static WORD test_win_form_dial (WORD action, WORD x1, WORD y1, WORD w1, WORD h1, WORD x2, WORD y2, WORD w2, WORD h2);
static VOID test_win_objc_draw (OBJECT *tree, WORD object, WORD depth, WORD x, WORD y, WORD w, WORD h);
static WORD test_win_num_windows (WORD class, WORD mode, WINDOWP *windows);
static VOID test_win_redraw (WINDOWP window, CONST RECT *area);
#define close_window test_win_close_window
#define num_windows test_win_num_windows
#define redraw_window test_win_redraw
#undef form_do
#undef form_dial
#undef objc_draw
#define form_do test_win_form_do
#define form_dial test_win_form_dial
#define objc_draw test_win_objc_draw
#include "../src/win.c"
#undef close_window
#undef num_windows
#undef redraw_window
#undef form_do
#undef form_dial
#undef objc_draw

static WIN_LAYOUT layouts[WIN_LAYOUTS], source, restored[WIN_LAYOUTS];
static WINDOW window;
static RTMCLASS module;
static RTMCLASSP modules[1];
static WORD opened;
static BOOLEAN capture_ui;
static WORD ui_buttons[3], ui_step, ui_dials[4], ui_dial_count;
static WORD redraw_count, redraw_order[4], ui_event_count, ui_events[8];
static WINDOW redraw_windows[2];

static WORD test_win_num_windows (WORD class, WORD mode, WINDOWP *windows)
{
	if (!capture_ui) return num_windows (class, mode, windows);
	windows[0] = &redraw_windows[0]; windows[1] = &redraw_windows[1];
	return 2;
}

static VOID test_win_redraw (WINDOWP target, CONST RECT *area)
{
	if (!capture_ui) { redraw_window (target, area); return; }
	redraw_order[redraw_count++] = target == &redraw_windows[0] ? 0 : 1;
	ui_events[ui_event_count++] = 2;
}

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

static WORD test_win_form_do (OBJECT *object, WORD field)
{
	if (capture_ui) return ui_buttons[ui_step++];
	return mt_form_do (object, field, aes_global);
}

static WORD test_win_form_dial (WORD action, WORD x1, WORD y1, WORD w1, WORD h1,
                                WORD x2, WORD y2, WORD w2, WORD h2)
{
	if (capture_ui) { ui_dials[ui_dial_count++] = action; ui_events[ui_event_count++] = action; return 1; }
	return mt_form_dial (action, x1, y1, w1, h1, x2, y2, w2, h2, aes_global);
}

static VOID test_win_objc_draw (OBJECT *object, WORD item, WORD depth, WORD x, WORD y, WORD w, WORD h)
{
	if (capture_ui) return;
	mt_objc_draw (object, item, depth, x, y, w, h, aes_global);
}

int test_win (FILE *out)
{
	WORD count = 0, restored_count = 0, i, x, y, old_top = rtmtop;
	RTMCLASSP *old_modules = rtmmodules;
	RECT old_desk = desk;
	STR128 filename, old_app_path, old_setup_path;
	BOOLEAN created_directory;
	int failures = 0;
	if (appl_init () < 0) return 1;
	strcpy (old_app_path, app_path);
	strcpy (old_setup_path, setup_path);
	strcpy (app_path, "C:\\REALTIMER\\");
	strcpy (setup_path, "D:\\OTHER\\");
	if (!win_filename (filename) || strcmp (filename, "C:\\REALTIMER\\SETUPS\\WINDOWS.WIN") != 0)
	{ fputs ("FAIL WIN used a module's changed setup path instead of the application path\n", out); failures++; }
	strcpy (app_path, old_app_path);
	strcpy (setup_path, old_setup_path);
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
	if (field_info.te_font != IBM || tree[WFIELD].ob_width < 480)
	{ fputs ("FAIL WIN name field does not use readable system text\n", out); failures++; }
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
	source.positions[0].opened = 1;
	created_directory = Dcreate ("SETUPS") == 0;
	strcpy (app_path, "");
	if (!win_filename (filename) || strcmp (filename, "SETUPS\\WINDOWS.WIN") != 0)
	{ fputs ("FAIL WIN lost its relative SETUPS directory\n", out); failures++; }
	if (!win_write (filename, &source, 1))
	{ fputs ("FAIL WIN could not prepare its application setup file\n", out); failures++; }
	else
	{
		strcpy (setup_path, "OTHER\\");
		opened = 0;
		redraw_windows[0].handle = 1; redraw_windows[1].handle = 2;
		redraw_count = ui_event_count = 0;
		ui_buttons[0] = WFIRST; ui_buttons[1] = WAPPLY; ui_buttons[2] = WCLOSE;
		ui_step = ui_dial_count = 0;
		capture_ui = TRUE;
		win_open ();
		capture_ui = FALSE;
		strcpy (app_path, old_app_path);
		strcpy (setup_path, old_setup_path);
		if (ui_step != 3 || opened != 1 || ui_dial_count != 4 ||
		    ui_dials[0] != FMD_START || ui_dials[1] != FMD_FINISH ||
		    ui_dials[2] != FMD_START || ui_dials[3] != FMD_FINISH)
		{ fputs ("FAIL WIN Apply closed the manager or failed to restore its dialog\n", out); failures++; }
		if (redraw_count != 4 || redraw_order[0] != 1 || redraw_order[1] != 0 ||
		    redraw_order[2] != 1 || redraw_order[3] != 0 ||
		    ui_events[0] != 2 || ui_events[1] != 2 || ui_events[2] != FMD_START ||
		    ui_events[4] != 2 || ui_events[5] != 2 || ui_events[6] != FMD_START)
		{ fputs ("FAIL WIN did not finish window redraws before displaying its dialog\n", out); failures++; }
		strcpy (app_path, "");
		strcpy (setup_path, "OTHER\\");
		window.opened = 0; window.handle = NO_HANDLE;
		opened = 0; redraw_count = ui_event_count = ui_step = ui_dial_count = 0;
		ui_buttons[0] = WFIRST | 0x8000;
		capture_ui = TRUE;
		win_open ();
		capture_ui = FALSE;
		strcpy (app_path, old_app_path);
		strcpy (setup_path, old_setup_path);
		if (ui_step != 1 || opened != 1 || ui_dial_count != 2 ||
		    ui_dials[0] != FMD_START || ui_dials[1] != FMD_FINISH ||
		    !(tree[WAPPLYCLOSE].ob_flags & DEFAULT))
		{ fputs ("FAIL WIN double-click did not apply and close with the default action\n", out); failures++; }
	}
	remove (filename);
	if (created_directory) Ddelete ("SETUPS");
	rtmmodules = old_modules; rtmtop = old_top; desk = old_desk;
	remove ("WINTEST.WIN");
	return failures;
}
