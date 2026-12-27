#include "../src/import.h"
#include "../src/global.h"
#include "../src/windows.h"
#include "../src/objects.h"
#include "../src/man.c"

int test_man (FILE *out)
{
	OBJECT tree[110] = {0};
	TEDINFO text[110] = {0};
	CHAR values[110][32] = {0};
	RTMCLASS module = {0}, control = {0}, *modules[1];
	EDIT actual = {0}, edited = {0};
	SETUP actual_setup = {0}, edited_setup = {0};
	WINDOW window = {0};
	MKINFO mouse = {0};
	OBJECT *old_tree = man_setup;
	RTMCLASSP *old_modules = rtmmodules;
	WORD old_max = max_rtmmodules, i, failures = 0;
	WINDOWP old_selected = sel_window;
	for (i = 0; i < 110; i++)
	{
		tree[i].ob_spec.tedinfo = &text[i];
		text[i].te_ptext = values[i]; text[i].te_txtlen = sizeof (values[i]);
	}
	tree[79].ob_flags = LASTOB;
	man_setup = tree;
	control.object_type = MODULE_CONTROL;
	strcpy (control.object_name, "TRA_1");
	modules[0] = &control; rtmmodules = modules; max_rtmmodules = 1;
	module.actual = &actual; module.edited = &edited;
	actual.setup = &actual_setup; edited.setup = &edited_setup;
	module.setup_length = sizeof (SETUP); module.get_dbox = get_dbox;
	window.module = &module; window.object = tree; window.exit_obj = MANCONTROL0;
	sel_window = &window;
	set_dbox (&module);
	if (actual_setup.mod_info[MODULE_CONTROL][0].module != &control ||
	    edited_setup.mod_info[MODULE_CONTROL][0].module != &control ||
	    is_state (tree, MANCONTROL0, SELECTED))
	{ fputs ("FAIL MAN runtime pointers or unchecked control state differ\n", out); failures++; }
	edited.modified = TRUE;
	wi_click_mod (&window, &mouse);
	if (edited.modified || memcmp (&actual_setup, &edited_setup, sizeof (SETUP)) != 0)
	{ fputs ("FAIL untouched MAN control falsely marks its setup dirty\n", out); failures++; }
	man_setup = old_tree; rtmmodules = old_modules; max_rtmmodules = old_max; sel_window = old_selected;
	return failures;
}
