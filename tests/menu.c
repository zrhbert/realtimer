#define is_state test_is_state
#define menu_normal test_menu_normal
#define find_top test_find_top
#define hndl_alert test_hndl_alert
#define search_window test_menu_search_window
#define open_dialog test_menu_open_dialog
#define open_alert test_menu_open_alert
#define gem_window_count test_menu_gem_count
#define gem_window_limit test_menu_gem_limit
#define num_windows test_menu_num_windows
#include "../src/menu.c"
#include "../src/realtim5.rsh"

static WINDOW window;
static RTMCLASS module;
static WINDOW second_window;
static RTMCLASS second_module;
static RTMCLASSP modules[2];
static int help_calls, fallback_calls, alert_count;
static BOOLEAN help_succeeds;
static WORD window_count, cmo_count, module_opens, limit_alerts;
static WORD window_limit = MAX_GEMWIND;
static BOOLEAN limit_message_ok;
static WORD created_second;
static RTMCLASSP instance_target;

WORD test_menu_gem_count (VOID) { return window_count; }
WORD test_menu_gem_limit (VOID) { return window_limit; }
WORD test_menu_num_windows (WORD class, WORD mode, WINDOWP *windows)
{
	return class == CLASS_CMO ? cmo_count : 0;
}

WORD test_menu_open_alert (BYTE *message)
{
	STRING expected;
	limit_alerts++;
	sprintf (expected, "%d GEM-Fenster", window_limit);
	limit_message_ok = strstr ((char *)message, expected) != NULL;
	if (!limit_message_ok) return 0;
	return 1;
}

static BOOLEAN module_open (WORD icon) { module_opens++; return TRUE; }

static BOOLEAN open_instance (RTMCLASSP target) { instance_target = target; return TRUE; }

static RTMCLASSP create_second (VOID)
{
	created_second++;
	modules[1] = &second_module;
	rtmtop = 2;
	return &second_module;
}

WINDOWP test_menu_search_window (WORD class, WORD mode, WORD icon)
{
	return &window;
}

BOOLEAN test_menu_open_dialog (WORD icon)
{
	return TRUE;
}

BOOLEAN test_is_state (OBJECT *tree, WORD object, UWORD state)
{
	return FALSE;
}

VOID test_menu_normal (WINDOWP target, WORD title, BOOLEAN normal)
{
}

WINDOWP test_find_top (VOID)
{
	return &window;
}

WORD test_hndl_alert (WORD alert_id)
{
	alert_count++;
	return 1;
}

static BOOLEAN module_help (RTMCLASSP target)
{
	help_calls++;
	if (!help_succeeds) alert_count++;
	return help_succeeds;
}

static BOOLEAN fallback_help (WINDOWP target, WORD icon)
{
	fallback_calls++;
	return FALSE;
}

static WORD test_cmo_menu (FILE *out)
{
	WORD failures = 0, title, item;
	MKINFO key = {0};
	OBJECT *tree = rs_trindex[MENU];
	if (tree[78].ob_head != MCMO || tree[MCMO].ob_next != MCMO2 ||
	    tree[MCMO2].ob_next != MKOO || tree[MKOO].ob_next != MA3D ||
	    tree[78].ob_tail != MCOO || tree[MCMO].ob_y != 0 ||
	    tree[MCMO2].ob_y != 1 || tree[MKOO].ob_y != 2 || tree[78].ob_height != 8)
	{ fputs ("FAIL output menu links and geometry for separate CMO entries\n", out); failures++; }
	undo_state (tree, MCMO, DISABLED);
	undo_state (tree, MCMO2, DISABLED);
	key.alt = TRUE; key.scan_code = 0x15; key.kreturn = 0x1500;
	if (!is_menu_key (tree, &key, &title, &item) || title != MOUTPUTS || item != MCMO)
	{ fputs ("FAIL Alt+Y routes to CMO 1\n", out); failures++; }
	key.scan_code = 0x24; key.kreturn = 0x2400;
	if (!is_menu_key (tree, &key, &title, &item) || title != MOUTPUTS || item != MCMO2)
	{ fputs ("FAIL Alt+J routes to CMO 2\n", out); failures++; }

	memset (&module, 0, sizeof (module));
	memset (&second_module, 0, sizeof (second_module));
	module.class_number = second_module.class_number = CLASS_CMO;
	module.menu_item = MCMO; second_module.menu_item = MCMO2;
	module.window = &window; second_module.window = &second_window;
	module.open = second_module.open = module_open;
	module.open_instance = second_module.open_instance = open_instance;
	module.create = create_second;
	modules[0] = &module; modules[1] = NULL; rtmtop = 1;
	window.opened = 1; second_window.opened = 0;
	window_count = MAX_GEMWIND; window_limit = MAX_GEMWIND;
	limit_alerts = created_second = 0; instance_target = NULL;
	hndl_menu (NULL, MOUTPUTS, MCMO);
	if (limit_alerts || instance_target != &module)
	{ fputs ("FAIL CMO 1 menu did not top its own open window\n", out); failures++; }
	instance_target = NULL;
	hndl_menu (NULL, MOUTPUTS, MCMO2);
	if (limit_alerts != 1 || created_second || instance_target)
	{ fputs ("FAIL CMO 2 menu created a window at the GEM limit\n", out); failures++; }
	window_count = MAX_GEMWIND - 1; limit_alerts = 0;
	hndl_menu (NULL, MOUTPUTS, MCMO2);
	if (limit_alerts || created_second != 1 || rtmtop != 2 || instance_target != &second_module)
	{ fputs ("FAIL CMO 2 menu did not create and open the second instance\n", out); failures++; }
	second_window.opened = 1;
	instance_target = NULL;
	hndl_menu (NULL, MOUTPUTS, MCMO);
	if (instance_target != &module || created_second != 1)
	{ fputs ("FAIL CMO 1 menu selected CMO 2 after it was created\n", out); failures++; }
	instance_target = NULL;
	hndl_menu (NULL, MOUTPUTS, MCMO2);
	if (instance_target != &second_module || created_second != 1)
	{ fputs ("FAIL CMO 2 menu did not select its own instance\n", out); failures++; }
	rtmtop = 1;
	return failures;
}

int test_menu (FILE *out)
{
	int failures = 0;
	OBJECT about_tree[12] = {0};
	TEDINFO fields[12] = {0};
	char text[12][12] = {{0}};
	OBJECT *saved_about = about;
	int i;

	for (i = 0; i < 12; i++)
	{
		about_tree[i].ob_spec.tedinfo = &fields[i];
		fields[i].te_ptext = text[i];
		fields[i].te_txtlen = sizeof (text[i]);
	}
	about = about_tree;
	mabout (MDESK);
	if (strncmp (text[ABOVERDA], __DATE__, 11) != 0 ||
	    strncmp (text[ABOCOMPILE], __TIME__, 8) != 0)
	{
		fputs ("FAIL About build date and time\n", out);
		failures++;
	}
	about = saved_about;

	window.opened = 1;
	window.module = &module;
	window.showhelp = fallback_help;
	module.help = module_help;
	modules[0] = &module;
	rtmmodules = modules;
	rtmtop = 1;
	sel_window = NULL;

	hndl_menu (NULL, MFILE, MHELP);
	if (help_calls != 1 || alert_count != 1 || fallback_calls != 0)
	{
		fputs ("FAIL failed module help was dispatched more than once\n", out);
		failures++;
	}

	help_calls = fallback_calls = alert_count = 0;
	help_succeeds = TRUE;
	hndl_menu (NULL, MFILE, MHELP);
	if (help_calls != 1 || alert_count != 0 || fallback_calls != 0)
	{
		fputs ("FAIL successful module help\n", out);
		failures++;
	}

	help_calls = fallback_calls = alert_count = 0;
	module.help = NULL;
	hndl_menu (NULL, MFILE, MHELP);
	if (help_calls != 0 || alert_count != 1 || fallback_calls != 1)
	{
		fputs ("FAIL help fallback for a window without module help\n", out);
		failures++;
	}

	module.window = &window;
	module.menu_item = MA3D;
	module.class_number = CLASS_ED4;
	module.open = module_open;
	window.opened = 0;
	window_count = MAX_GEMWIND;
	limit_alerts = module_opens = 0;
	hndl_menu (NULL, MED4S, MA3D);
	if (limit_alerts != 1 || !limit_message_ok || module_opens)
	{
		fputs ("FAIL menu warns instead of opening a closed module at the GEM limit\n", out);
		failures++;
	}
	window.opened = 1;
	limit_alerts = module_opens = 0;
	hndl_menu (NULL, MED4S, MA3D);
	if (limit_alerts || module_opens != 1)
	{
		fputs ("FAIL menu can top an already-open module at the GEM limit\n", out);
		failures++;
	}
	module.class_number = CLASS_A3D;
	limit_alerts = module_opens = 0;
	hndl_menu (NULL, MED4S, MA3D);
	if (limit_alerts != 1 || module_opens)
	{
		fputs ("FAIL menu warns when A3D would create another window at the GEM limit\n", out);
		failures++;
	}
	module.class_number = CLASS_CMO;
	cmo_count = 2;
	limit_alerts = module_opens = 0;
	hndl_menu (NULL, MED4S, MA3D);
	if (limit_alerts || module_opens != 1)
	{
		fputs ("FAIL menu can top CMO when both instances already exist\n", out);
		failures++;
	}
	cmo_count = 1;
	limit_alerts = module_opens = 0;
	hndl_menu (NULL, MED4S, MA3D);
	if (limit_alerts != 1 || module_opens)
	{
		fputs ("FAIL menu warns when CMO would create its second window at the GEM limit\n", out);
		failures++;
	}
	window_count = MAX_GEMWIND - 1;
	limit_alerts = module_opens = 0;
	hndl_menu (NULL, MED4S, MA3D);
	if (limit_alerts || module_opens != 1)
	{
		fputs ("FAIL menu opens modules when a GEM slot remains\n", out);
		failures++;
	}
	window_limit = MAX_EXT_GEMWIND;
	window_count = MAX_GEMWIND;
	limit_alerts = module_opens = 0;
	hndl_menu (NULL, MED4S, MA3D);
	if (limit_alerts || module_opens != 1)
	{
		fputs ("FAIL modern AES allows more than eight GEM windows\n", out);
		failures++;
	}
	window_count = MAX_EXT_GEMWIND;
	limit_alerts = module_opens = 0;
	hndl_menu (NULL, MED4S, MA3D);
	if (limit_alerts != 1 || !limit_message_ok || module_opens)
	{
		fputs ("FAIL modern AES reports its own window limit\n", out);
		failures++;
	}
	window_limit = MAX_GEMWIND;
	failures += test_cmo_menu (out);
	return failures;
}
