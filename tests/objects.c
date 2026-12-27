#define draw_object test_setup_draw_object
#define redraw_window test_setup_redraw_window
#define get_border test_setup_get_border
#define mem_alloc test_setup_mem_alloc
#define open_alert test_setup_open_alert
#define daktstatus test_setup_daktstatus
#define set_daktstat test_setup_set_daktstat
#define close_daktstat test_setup_close_daktstat
#define gem_window_limit test_setup_gem_limit
#include "../src/import.h"
static WORD test_setup_wind_get (WORD handle, WORD field, WORD *x, WORD *y, WORD *w, WORD *h);
#undef wind_get
#define wind_get(a,b,c,d,e,f) test_setup_wind_get(a,b,c,d,e,f)
#include "../src/objects.c"
#undef wind_get
#undef draw_object
#undef redraw_window
#undef get_border
#undef mem_alloc
#undef open_alert
#undef daktstatus
#undef set_daktstat
#undef close_daktstat

extern VOID draw_object (WINDOWP window, WORD object);
extern VOID redraw_window (WINDOWP window, CONST RECT *area);
extern VOID get_border (WINDOWP window, WORD object, RECT *border);
extern VOID *mem_alloc (LONG size);
extern WORD open_alert (BYTE *message);

typedef struct
{
	const char *text;
	const char *transparent;
	BOOL selected;
	WORD color;
	ICONBLK *icon;
	BOOL move_field;
	BOOL add_ted;
} SETUP_VALUES;

static OBJECT tree[7];
static TEDINFO fields[3];
static ICONBLK icons[2];
static char text[16], fill_text[] = "2", transparent_text[16];
static SETUP_VALUES values[2];
static SETUP presets[2], current, edited_setup;
static EDIT actual, edited;
static RTMCLASS module;
static WINDOW window;
static int observing, grouped_regions, fail_allocation;
static int draws[7], regions[7], region_widths[7];
static int parent_value;
static char parent_text[3][16];
static int alert_choice, setup_alerts;
static char action_text[16] = "1";
static char setup_alert_text[128];
static SETUP *action_edited;
static WORD opened_modules, opened_gmi;
static WORD instance_opened;
static WORD window_limit = MAX_GEMWIND;
static BOOLEAN setup_rects;
static RECT setup_rect;

WORD test_setup_gem_limit (VOID) { return window_limit; }

static WORD test_setup_wind_get (WORD handle, WORD field, WORD *x, WORD *y, WORD *w, WORD *h)
{
	if (!setup_rects) return mt_wind_get (handle, field, x, y, w, h, aes_global);
	*x = setup_rect.x; *y = setup_rect.y; *w = setup_rect.w; *h = setup_rect.h;
	return 1;
}

static BOOLEAN test_open_module (WORD icon)
{
	opened_modules++;
	if (icon == CLASS_GMI) opened_gmi++;
	return TRUE;
}

static BOOLEAN test_open_instance (RTMCLASSP module)
{
	instance_opened++;
	return test_open_module (module->icon_number);
}

VOID test_setup_daktstatus (const BYTE *title, const BYTE *text) {}
VOID test_setup_set_daktstat (WORD percent) {}
VOID test_setup_close_daktstat (VOID) {}

static VOID action_get_dbox (RTMCLASSP target)
{
	action_edited->dummy = (VOID *)(LONG)atoi (action_text);
}

static VOID action_set_dbox (RTMCLASSP target)
{
	sprintf (action_text, "%ld", (LONG)action_edited->dummy);
}

WORD test_setup_open_alert (BYTE *message)
{
	if (observing)
	{
		setup_alerts++;
		strncpy (setup_alert_text, message, sizeof (setup_alert_text) - 1);
		setup_alert_text[sizeof (setup_alert_text) - 1] = 0;
		return alert_choice;
	}
	return open_alert (message);
}

VOID *test_setup_mem_alloc (LONG size)
{
	if (observing && fail_allocation) return NULL;
	return mem_alloc (size);
}

VOID test_setup_draw_object (WINDOWP target, WORD object)
{
	if (observing && target == &window && object >= 0 && object < 7)
		draws[object]++;
	else
		draw_object (target, object);
}

VOID test_setup_get_border (WINDOWP target, WORD object, RECT *border)
{
	if (observing && target == &window)
	{
		border->x = object * 3;
		if (grouped_regions == 1 && object == 4) border->x = 10;
		if (grouped_regions == 2)
		{
			if (object == 1) border->x = 2;
			if (object == 3) border->x = 1;
			if (object == 4) border->x = 0;
		}
		border->y = 0;
		border->w = border->h = 1;
		if (grouped_regions == 3)
		{
			border->x = border->y = 0;
			border->w = 20; border->h = 10;
			if (object == 2) { border->x = 2; border->y = 2; border->w = 3; border->h = 2; }
			if (object == 3) { border->x = 8; border->y = 2; border->w = 3; border->h = 2; }
			if (object == 4) { border->x = 3; border->y = 5; border->w = 2; border->h = 2; }
			if (object == 5) { border->x = 12; border->y = 3; border->w = 4; border->h = 2; }
			if (object == 6) { border->x = 30; border->w = border->h = 2; }
		}
	}
	else
		get_border (target, object, border);
}

VOID test_setup_redraw_window (WINDOWP target, CONST RECT *area)
{
	if (observing && target == &window && area->x >= 0 && area->x < 21)
	{
		regions[area->x / 3]++;
		region_widths[area->x / 3] = area->w;
	}
	else
		redraw_window (target, area);
}

static VOID setup_fields (RTMCLASSP target)
{
	SETUP_VALUES *value = target->edited->setup->dummy;

	strcpy (text, value->text);
	strcpy (transparent_text, value->transparent);
	tree[2].ob_state &= ~SELECTED;
	if (value->selected) tree[2].ob_state |= SELECTED;
	fields[1].te_color = value->color;
	tree[4].ob_spec.iconblk = value->icon;
	if (value->move_field) tree[1].ob_x++;
	if (value->add_ted) tree[6].ob_spec.tedinfo = &fields[2];
}

static VOID clear_draws (VOID)
{
	memset (draws, 0, sizeof (draws));
	memset (regions, 0, sizeof (regions));
	memset (region_widths, 0, sizeof (region_widths));
}

static int draw_count (VOID)
{
	int i, count = 0;
	for (i = 0; i < 7; i++) count += draws[i] + regions[i];
	return count;
}

static VOID setup_parent_fields (RTMCLASSP target)
{
	sprintf (parent_text[0], "%d", parent_value);
	sprintf (parent_text[1], "%d", parent_value);
	sprintf (parent_text[2], "label %d", parent_value);
	tree[4].ob_state = parent_value ? SELECTED : NORMAL;
	tree[6].ob_state = parent_value ? SELECTED : NORMAL;
}

int test_objects (FILE *out)
{
	int failures = 0;
	WINDOW other_window = {0};

	memset (tree, 0, sizeof (tree));
	memset (fields, 0, sizeof (fields));
	memset (&module, 0, sizeof (module));
	memset (&window, 0, sizeof (window));
	tree[0].ob_type = G_BOX;
	tree[1].ob_type = G_FBOXTEXT;
	tree[1].ob_spec.tedinfo = &fields[0];
	fields[0].te_ptext = text;
	fields[0].te_txtlen = sizeof (text);
	fields[0].te_color = 0x1180;
	tree[2].ob_type = G_USERDEF;
	tree[3].ob_type = G_BOXTEXT;
	tree[3].ob_spec.tedinfo = &fields[1];
	fields[1].te_ptext = fill_text;
	fields[1].te_txtlen = sizeof (fill_text);
	tree[4].ob_type = G_ICON;
	tree[5].ob_type = G_BUTTON;
	tree[5].ob_spec.free_string = "Next";
	tree[6].ob_type = G_FTEXT;
	tree[6].ob_flags = LASTOB;
	tree[6].ob_spec.tedinfo = &fields[2];
	fields[2].te_ptext = transparent_text;
	fields[2].te_txtlen = sizeof (transparent_text);
	fields[2].te_color = 0x1100;

	values[0].text = "1234";
	values[0].transparent = "same";
	values[0].selected = TRUE;
	values[0].color = 0x1180;
	values[0].icon = &icons[0];
	values[1].text = "9";
	values[1].transparent = "new";
	values[1].selected = TRUE;
	values[1].color = 0x11a0;
	values[1].icon = &icons[1];
	presets[0].dummy = &values[0];
	presets[1].dummy = &values[1];
	current = edited_setup = presets[0];
	actual.setup = &current;
	edited.setup = &edited_setup;
	edited.modified = FALSE;
	module.actual = &actual;
	module.edited = &edited;
	module.standard = &presets[0];
	module.setups = presets;
	module.setup_length = sizeof (SETUP);
	module.max_setups = 2;
	module.location = SETUPS_INTERN;
	module.window = &window;
	module.set_edit = set_edit_obj;
	module.set_dbox = setup_fields;
	module.set_setnr = set_setnr_obj;
	window.module = &module;
	window.object = tree;
	window.opened = 1;
	window.exit_obj = 5;
	setup_fields (&module);
	observing = TRUE;

	clear_draws ();
	set_setnr_obj (&module, 1);
	if (draws[0] || !regions[1] || !regions[3] || !regions[4] || !regions[6] ||
	    draws[2] || draws[5] || draw_count () != 4)
	{
		fputs ("FAIL setup did not redraw only changed text, color and icon\n", out);
		failures++;
	}

	clear_draws ();
	set_setnr_obj (&module, 1);
	if (draw_count ())
	{
		fputs ("FAIL unchanged setup redrew controls\n", out);
		failures++;
	}

	grouped_regions = TRUE;
	clear_draws ();
	set_setnr_obj (&module, 0);
	if (!regions[3] || regions[4] || region_widths[3] != 2 || draw_count () != 3)
	{
		fputs ("FAIL adjacent changed setup regions were not combined\n", out);
		failures++;
	}
	grouped_regions = 2;
	clear_draws ();
	set_setnr_obj (&module, 1);
	if (!regions[0] || region_widths[0] != 3 || draw_count () != 2)
	{
		fputs ("FAIL bridging changed setup regions were not combined\n", out);
		failures++;
	}
	grouped_regions = FALSE;

	clear_draws ();
	tree[5].ob_state |= SELECTED;
	edited.modified = TRUE;
	set_nr_obj (&window, 0);
	if (draws[0] || !regions[1] || !regions[3] || !regions[4] || !regions[6] ||
	    !regions[5] || tree[5].ob_state & SELECTED || draws[2] ||
	    draw_count () != 5)
	{
		fputs ("FAIL edited setup change or pressed-button redraw\n", out);
		failures++;
	}

	values[1].selected = FALSE;
	clear_draws ();
	set_setnr_obj (&module, 1);
	if (!draws[2] || tree[2].ob_state & SELECTED || draws[0])
	{
		fputs ("FAIL changed setup checkbox was not redrawn\n", out);
		failures++;
	}

	values[1].move_field = TRUE;
	clear_draws ();
	set_setnr_obj (&module, 1);
	if (draws[0] != 1)
	{
		fputs ("FAIL setup tree geometry change did not force a full redraw\n", out);
		failures++;
	}

	values[1].move_field = FALSE;
	values[1].add_ted = TRUE;
	tree[6].ob_spec.tedinfo = NULL;
	fields[2].te_color = 0x1180;
	clear_draws ();
	set_setnr_obj (&module, 1);
	if (regions[6] != 1 || draws[6] || draws[0])
	{
		fputs ("FAIL new text descriptor did not restore its background\n", out);
		failures++;
	}

	tree[3].ob_flags |= INDIRECT;
	clear_draws ();
	set_setnr_obj (&module, 0);
	if (draws[0] != 1 || draw_count () != 1)
	{
		fputs ("FAIL indirect setup object did not force a full redraw\n", out);
		failures++;
	}

	tree[3].ob_flags &= ~INDIRECT;
	fail_allocation = TRUE;
	clear_draws ();
	set_setnr_obj (&module, 1);
	if (draws[0] != 1 || draw_count () != 1)
	{
		fputs ("FAIL setup snapshot allocation fallback\n", out);
		failures++;
	}
	fail_allocation = FALSE;
	module.window = &other_window;
	window.scroll.w = 12;
	window.scroll.h = 8;
	edited.modified = FALSE;
	clear_draws ();
	set_nr_obj (&window, 1);
	if (!regions[0] || region_widths[0] != 12)
	{
		fputs ("FAIL separate setup dialog redraws after preset navigation\n", out);
		failures++;
	}
	module.window = &window;
	setup_dialog_free (&window);
	memset (tree, 0, sizeof (tree));
	memset (fields, 0, sizeof (fields));
	tree[0].ob_type = G_BOX; tree[0].ob_head = 1; tree[0].ob_tail = 6;
	tree[1].ob_type = G_BOX; tree[1].ob_next = 6; tree[1].ob_head = 2; tree[1].ob_tail = 5;
	tree[2].ob_type = G_FTEXT; tree[2].ob_next = 3; tree[2].ob_spec.tedinfo = &fields[0];
	tree[3].ob_type = G_FTEXT; tree[3].ob_next = 4; tree[3].ob_spec.tedinfo = &fields[1];
	tree[4].ob_type = G_USERDEF; tree[4].ob_next = 5;
	tree[5].ob_type = G_BOXTEXT; tree[5].ob_next = 1; tree[5].ob_spec.tedinfo = &fields[2];
	tree[6].ob_type = G_USERDEF; tree[6].ob_flags = LASTOB;
	fields[0].te_ptext = parent_text[0]; fields[0].te_ptmplt = "___"; fields[0].te_pvalid = "999"; fields[0].te_txtlen = sizeof (parent_text[0]);
	fields[1].te_ptext = parent_text[1]; fields[1].te_ptmplt = "___"; fields[1].te_pvalid = "999"; fields[1].te_txtlen = sizeof (parent_text[1]);
	fields[2].te_ptext = parent_text[2]; fields[2].te_txtlen = sizeof (parent_text[2]);
	module.set_dbox = setup_parent_fields;
	parent_value = 0;
	setup_parent_fields (&module);
	grouped_regions = 3;
	clear_draws ();
	parent_value = 1;
	update_setup_dialog_at (&module, &window);
	if (regions[0] != 1 || region_widths[0] != 20 || draws[4] || draws[6] != 1 || draw_count () != 2)
	{ fputs ("FAIL setup parent redraws repeated or covered child redraws\n", out); failures++; }
	clear_draws ();
	update_setup_dialog_at (&module, &window);
	if (draw_count ())
	{ fputs ("FAIL unchanged setup parent was redrawn again\n", out); failures++; }
	grouped_regions = FALSE;
	setup_dialog_free (&window);
	observing = FALSE;
	return failures;
}

int test_setup_actions (FILE *out)
{
	static char apply[] = "~OK", undo[] = "~Abbruch";
	OBJECT controls[4] = {0};
	TEDINFO field = {0};
	EDIT active = {0}, editing = {0};
	SETUP active_setup = {0}, editing_setup = {0};
	WINDOW dialog = {0};
	RTMCLASS owner = {0};
	WORD failures = 0;
	{
		OBJECT anchor[5] = {0};
		WINDOW anchored = {0};
		WORD x, y;
		anchor[0].ob_head = 1; anchor[0].ob_tail = 2; anchor[0].ob_x = 100; anchor[0].ob_y = 100;
		anchor[1].ob_next = 2; anchor[1].ob_type = G_BUTTON;
		anchor[2].ob_next = 0; anchor[2].ob_head = 3; anchor[2].ob_tail = 4;
		anchor[2].ob_type = G_BOX; anchor[2].ob_x = 20; anchor[2].ob_y = 10;
		anchor[3].ob_next = 4; anchor[3].ob_type = G_STRING;
		anchor[4].ob_next = 2; anchor[4].ob_type = G_FTEXT; anchor[4].ob_flags = EDITABLE | LASTOB;
		anchor[4].ob_x = 5; anchor[4].ob_y = 3;
		anchored.object = anchor; anchored.exit_obj = 1;
		setup_number_position (&anchored, &x, &y);
		if (x != 125 || y != 113)
		{ fputs ("FAIL Store/Recall popup did not use the nested setup-number field\n", out); failures++; }
	}
	action_edited = &editing_setup;
	editing_setup.dummy = (VOID *)1L;
	active_setup.dummy = (VOID *)1L;
	strcpy (action_text, "1");
	controls[0].ob_type = G_BOX;
	controls[1].ob_type = G_FTEXT;
	controls[1].ob_flags = EDITABLE;
	controls[1].ob_spec.tedinfo = &field;
	field.te_ptext = action_text;
	field.te_txtlen = sizeof (action_text);
	field.te_ptmplt = "___";
	field.te_pvalid = "9";
	controls[2].ob_type = controls[3].ob_type = G_BUTTON;
	controls[2].ob_flags = SELECTABLE | DEFAULT;
	controls[2].ob_spec.free_string = apply;
	controls[3].ob_flags = SELECTABLE | UNDO_FLAG | LASTOB;
	controls[3].ob_spec.free_string = undo;
	active.setup = &active_setup;
	editing.setup = &editing_setup;
	owner.actual = &active;
	owner.edited = &editing;
	strcpy (owner.object_name, "PUF_1");
	owner.setup_length = sizeof (SETUP);
	owner.get_dbox = action_get_dbox;
	owner.set_dbox = action_set_dbox;
	owner.get_edit = get_edit_obj;
	owner.set_edit = set_edit_obj;
	owner.window = &dialog;
	dialog.module = &owner;
	dialog.object = controls;
	dialog.flags = WI_MODELESS;
	dialog.opened = 0;
	observing = TRUE;
	alert_choice = 3;
	setup_alerts = 0;
	setup_dialog_snapshot (&dialog);
	{
		CHAR value[] = "  1_";
		WORD before = setup_alerts;
		strcpy (action_text, value);
		if (!setup_dialog_close (&dialog) || setup_alerts != before)
		{ fputs ("FAIL setup formatting alone warns on close\n", out); failures++; }
		strcpy (action_text, "1");
		setup_dialog_snapshot (&dialog);
	}
	if (strcmp (controls[2].ob_spec.free_string, "Apply") ||
	    strcmp (controls[3].ob_spec.free_string, "Undo") ||
	    (controls[2].ob_type >> 8) != 1 || (controls[3].ob_type >> 8) != 1 ||
	    !setup_dialog_action (&dialog, 2) || !setup_dialog_action (&dialog, 3))
	{
		fputs ("FAIL setup Apply/Undo labels and actions\n", out);
		failures++;
	}
	{
		WORD before = setup_alerts;
		editing_setup.dummy = (VOID *)2L;
		if (setup_dialog_close (&dialog) || setup_alerts != before + 1)
		{ fputs ("FAIL setup raw changes after snapshot did not warn\n", out); failures++; }
		editing_setup.dummy = (VOID *)1L;
		setup_dialog_snapshot (&dialog);
		setup_alerts = 0;
	}
	strcpy (action_text, "2");
	if (setup_dialog_close (&dialog) || setup_alerts != 1)
	{
		fputs ("FAIL setup typed field warns and Keep editing cancels close\n", out);
		failures++;
	}
	if (strstr (setup_alert_text, "[0|1|3|0][]") == NULL ||
	    strstr (setup_alert_text, "[Apply&close|Discard|Keep editing]") == NULL ||
	    strstr (setup_alert_text, "PUF_1: Setup wurde ge\204ndert.") == NULL)
	{
		fputs ("FAIL setup warning uses complete alert format and short buttons\n", out);
		failures++;
	}
	alert_choice = 2;
	if (!setup_dialog_close (&dialog) || setup_alerts != 2 || strcmp (action_text, "1"))
	{
		fputs ("FAIL setup Discard allows close\n", out);
		failures++;
	}
	setup_dialog_snapshot (&dialog);
	strcpy (action_text, "3");
	alert_choice = 1;
	if (!setup_dialog_close (&dialog) || setup_alerts != 3 || setup_dialog_close (&dialog) == FALSE)
	{
		fputs ("FAIL setup Apply and close is not repeated\n", out);
		failures++;
	}
	dialog.exit_obj = 2;
	strcpy (action_text, "4");
	set_ok_obj (&dialog);
	if ((LONG)active_setup.dummy != 4 || dialog.flags & WI_DLCLOSE ||
	    setup_dialog_dirty (&dialog))
	{
		fputs ("FAIL setup Apply leaves dialog open and updates active settings\n", out);
		failures++;
	}
	strcpy (action_text, "5");
	dialog.exit_obj = 3;
	set_cancel_obj (&dialog);
	if ((LONG)active_setup.dummy != 4 || strcmp (action_text, "4") ||
	    dialog.flags & WI_DLCLOSE || setup_dialog_dirty (&dialog))
	{
		fputs ("FAIL setup Undo restores active settings and stays open\n", out);
		failures++;
	}
	{
		WORD before = setup_alerts;
		dialog.class = CLASS_GMI;
		editing_setup.dummy = (VOID *)99L;
		strcpy (action_text, "99");
		if (setup_dialog_window (&dialog) || setup_dialog_dirty (&dialog) ||
		    !setup_dialog_close (&dialog) || setup_alerts != before)
		{
			fputs ("FAIL GEN-Mini live controls prompt as a dirty setup\n", out);
			failures++;
		}
	}
	setup_dialog_free (&dialog);
	observing = FALSE;
	return failures;
}

int test_setup_files (FILE *out)
{
	RTMCLASS owner = {0};
	EDIT active = {0}, editing = {0};
	SETUP active_setup = {0}, editing_setup = {0}, standard = {0};
	SETUP internal[4] = {0};
	RTMCLASSP registered[MAXMSAPPLS] = {0};
	FILE *file;
	STR128 temporary, backup;
	char value[4];
	WORD failures = 0;
	remove ("SETFILE.TST");
	standard.dummy = (VOID *)3L;
	active_setup.dummy = (VOID *)7L;
	active.setup = &active_setup;
	editing.setup = &editing_setup;
	owner.actual = &active;
	owner.edited = &editing;
	owner.standard = &standard;
	owner.setup_length = sizeof (SETUP);
	owner.max_setups = 4;
	owner.location = SETUPS_EXTERN;
	strcpy (owner.file_name, "SETFILE.TST");
	strcpy (owner.file_version, "TEST V 1.00\n");
	if (!get_setnr_obj (&owner, 1) || !(owner.file_status & FILE_OPENED))
	{
		fputs ("FAIL external setup store creates a missing default file\n", out);
		failures++;
	}
	active_setup.dummy = (VOID *)9L;
	if (!set_setnr_obj (&owner, 1) || (LONG)active_setup.dummy != 7)
	{
		fputs ("FAIL external setup recall reads stored values\n", out);
		failures++;
	}
	if (!save_obj (&owner, NULL, FALSE))
	{
		fputs ("FAIL external setup save\n", out);
		failures++;
	}
	if (!load_obj (&owner, NULL, FALSE))
	{
		fputs ("FAIL external setup load\n", out);
		failures++;
	}
	if (!set_setnr_obj (&owner, 1) ||
	    (LONG)active_setup.dummy != 7)
	{
		fputs ("FAIL external setup save/load persists stored values\n", out);
		failures++;
	}
	if (owner.file_pointer && (owner.file_status & FILE_OPENED)) fclose (owner.file_pointer);
	remove ("SETFILE.TST");
	if (register_midi_module (registered, -1, &owner) ||
	    register_midi_module (registered, 0, &owner) ||
	    register_midi_module (registered, MAXMSAPPLS, &owner) ||
	    !register_midi_module (registered, 1, &owner) || registered[1] != &owner ||
	    unregister_midi_module (registered, -1, &owner) ||
	    !unregister_midi_module (registered, 1, &owner) || registered[1])
	{
		fputs ("FAIL MIDI module registration rejects invalid references\n", out);
		failures++;
	}
	remove ("SETIN.TST");
	owner.location = SETUPS_INTERN;
	owner.file_status = 0;
	owner.file_pointer = NULL;
	owner.setups = internal;
	owner.ram_modified = TRUE;
	strcpy (owner.file_name, "SETIN.TST");
	internal[1].dummy = (VOID *)11L;
	if (!save_obj (&owner, NULL, FALSE) || owner.ram_modified)
	{
		fputs ("FAIL internal setup save creates a missing file\n", out);
		failures++;
	}
	internal[1].dummy = (VOID *)22L;
	if (!load_obj (&owner, NULL, FALSE) || (LONG)internal[1].dummy != 11)
	{
		fputs ("FAIL internal setup load restores saved data\n", out);
		failures++;
	}
	file = fopen ("SETIN.TST", "wb");
	if (file)
	{
		fputs (owner.file_version, file);
		fputc ('x', file);
		fclose (file);
	}
	internal[1].dummy = (VOID *)33L;
	owner.ram_modified = TRUE;
	if (load_obj (&owner, NULL, FALSE) || (LONG)internal[1].dummy != 33 || !owner.ram_modified)
	{
		fputs ("FAIL truncated internal setup load preserves current data\n", out);
		failures++;
	}
	remove ("SETIN.TST");
	remove ("SETREP.TST");
	remove ("SETREP.TMP");
	remove ("SETREP.BAK");
	file = fopen ("SETREP.TST", "wb");
	if (file) { fputs ("old", file); fclose (file); }
	if (replace_file ("SETREP.TST", "MISSING.TMP"))
	{
		fputs ("FAIL file replacement accepts a missing temporary file\n", out);
		failures++;
	}
	file = fopen ("SETREP.TST", "rb");
	if (!file || !fgets (value, sizeof (value), file) || strcmp (value, "old") != 0)
	{
		fputs ("FAIL failed file replacement restores the original\n", out);
		failures++;
	}
	if (file) fclose (file);
	file = fopen ("SETREP.TMP", "wb");
	if (file) { fputs ("new", file); fclose (file); }
	if (!replace_file ("SETREP.TST", "SETREP.TMP"))
	{
		fputs ("FAIL successful file replacement\n", out);
		failures++;
	}
	file = fopen ("SETREP.TST", "rb");
	if (!file || !fgets (value, sizeof (value), file) || strcmp (value, "new") != 0)
	{
		fputs ("FAIL successful file replacement installs new contents\n", out);
		failures++;
	}
	if (file) fclose (file);
	if (!file_sibling ("SETREP.TST", temporary, sizeof (temporary), ".TMP") ||
	    strcmp (temporary, "SETREP.TMP") != 0 ||
	    !file_sibling ("SETREP.TST", backup, sizeof (backup), ".BAK") ||
	    strcmp (backup, "SETREP.BAK") != 0)
	{
		fputs ("FAIL setup replacement sibling filenames\n", out);
		failures++;
	}
	remove ("SETREP.TST");
	remove ("SETREP.TMP");
	remove ("SETREP.BAK");
	return failures;
}

int test_setup_positions (FILE *out)
{
	RTMCLASS owner = {0}, clone = {0};
	EDIT active = {0}, editing = {0};
	SETUP settings = {0};
	WINDOW main_window = {0}, dialog = {0};
	OBJECT controls[1] = {0};
	RTMCLASSP modules[2] = {&owner, &clone}, *old_modules = rtmmodules;
	WORD old_max = max_rtmmodules;
	int failures = 0;
	remove ("SETD_1.INF");
	remove ("SETD_1.SIF");
	active.setup = editing.setup = &settings;
	owner.actual = clone.actual = &active;
	owner.edited = clone.edited = &editing;
	owner.get_dbox = clone.get_dbox = action_get_dbox;
	owner.set_dbox = clone.set_dbox = action_set_dbox;
	strcpy (owner.info_name, "SETD_1.INF");
	strcpy (clone.info_name, "SETD_1.INF");
	strcpy (owner.file_name, "DEFAULT.TST");
	strcpy (clone.file_name, "DEFAULT.TST");
	main_window.scroll = (RECT){10, 20, 200, 100};
	main_window.work = main_window.scroll;
	main_window.module = &owner;
	owner.window = &main_window;
	dialog.class = CLASS_DIALOG;
	dialog.flags = WI_MODELESS;
	dialog.scroll = (RECT){100, 120, 180, 80};
	dialog.work = (RECT){95, 110, 190, 90};
	dialog.object = controls;
	dialog.module = &clone;
	clone.window = &dialog;
	rtmmodules = modules;
	max_rtmmodules = 2;
	save_infos_obj ();
	rtmmodules = old_modules;
	max_rtmmodules = old_max;
	save_setup_dialog_position (&dialog);
	dialog.scroll.x = 200; dialog.scroll.y = 220;
	dialog.work.x = 195; dialog.work.y = 210;
	load_setup_dialog_position (&dialog);
	if (dialog.scroll.x != 100 || dialog.scroll.y != 120 ||
	    dialog.work.x != 95 || dialog.work.y != 110)
	{
		fputs ("FAIL setup dialog restores its independent position\n", out);
		failures++;
	}
	{
		STR128 setup_name;
		LONG setup_nr;
		RECT position;
		BOOL opened;
		if (!load_info_obj ("SETD_1.INF", setup_name, &setup_nr, &position, &opened) ||
		    position.x != 10 || position.y != 20)
		{
			fputs ("FAIL setup dialog clone overwrites its main window position\n", out);
			failures++;
		}
	}
	remove ("SETD_1.INF");
	remove ("SETD_1.SIF");
	return failures;
}

int test_saved_window_limit (FILE *out)
{
	RTMCLASS modules[9] = {0};
	RTMCLASSP pointers[9], *old_modules = rtmmodules;
	WORD old_max = max_rtmmodules, i;
	FILE *file;
	STR128 setup_name;
	LONG setup_nr;
	RECT position = {0};
	BOOL opened = TRUE;
	EDIT edit = {0};
	WINDOW fake = {0};
	int failures = 0;
	{
		OBJECT tree[1] = {0};
		WINDOW target = {0};
		RECT moved = {28, 56, 112, 232};
		tree[ROOT].ob_width = 96; tree[ROOT].ob_height = 216;
		target.object = tree; target.handle = 42; target.xfac = 8; target.yfac = 16;
		setup_rects = TRUE;
		setup_rect.x = 20; setup_rect.y = 40; setup_rect.w = 112; setup_rect.h = 232;
		wi_snap_obj (&target, &moved, MOVED);
		setup_rects = FALSE;
		if (moved.w != 112 || moved.h != 232)
		{
			fputs ("FAIL moving GEN-Mini replaces AES border dimensions with resource dimensions\n", out);
			failures++;
		}
	}
	file = fopen ("WINSTATE.INF", "w");
	if (file)
	{
		fputs ("C:\\SETUPS\\DEFAULT.A3D\n2\n10 20 30 40\n", file);
		fclose (file);
		if (!load_info_obj ("WINSTATE.INF", setup_name, &setup_nr, &position, &opened) || opened)
		{
			fputs ("FAIL missing window-open flag defaults to closed\n", out);
			failures++;
		}
		file = fopen ("WINSTATE.INF", "w");
		fputs ("C:\\SETUPS\\DEFAULT.A3D\n2\n10 20 30 40\n0", file);
		fclose (file);
		opened = TRUE;
		if (!load_info_obj ("WINSTATE.INF", setup_name, &setup_nr, &position, &opened) || opened)
		{
			fputs ("FAIL explicit closed window flag is respected\n", out);
			failures++;
		}
		remove ("WINSTATE.INF");
	}
	for (i = 0; i < 9; i++)
	{
		pointers[i] = &modules[i];
		modules[i].start_open = TRUE;
		modules[i].class_number = i == 4 ? CLASS_GMI : CLASS_A3D;
		modules[i].icon_number = modules[i].class_number;
		modules[i].open = test_open_module;
	}
	opened_modules = opened_gmi = 0;
	rtmmodules = pointers;
	max_rtmmodules = 9;
	if (!open_module_windows () || opened_modules != 8 || opened_gmi)
	{
		fputs ("FAIL saved windows defer GEN-Mini when GEM has only eight slots\n", out);
		failures++;
	}
	if (modules[4].start_open)
	{
		fputs ("FAIL deferred saved window remains marked open\n", out);
		failures++;
	}
	window_limit = MAX_EXT_GEMWIND;
	for (i = 0; i < 9; i++) modules[i].start_open = TRUE;
	opened_modules = opened_gmi = 0;
	if (!open_module_windows () || opened_modules != 9 || opened_gmi != 1)
	{
		fputs ("FAIL modern AES retains GEN-Mini above eight saved windows\n", out);
		failures++;
	}
	window_limit = MAX_GEMWIND;
	modules[0].actual = &edit;
	modules[0].window = &fake;
	fake.handle = NO_HANDLE;
	fake.opened = 1;
	if (open_module_windows () || modules[0].start_open || fake.opened)
	{
		fputs ("FAIL an invalid opened handle is cleared for a saved window\n", out);
		failures++;
	}
	{
		RTMCLASS instances[2] = {0};
		RTMCLASSP saved[2] = {&instances[0], &instances[1]};
		instances[0].start_open = FALSE;
		instances[1].start_open = TRUE;
		instances[1].class_number = CLASS_CMO;
		instances[1].icon_number = CLASS_CMO;
		instances[1].open = test_open_module;
		instances[1].open_instance = test_open_instance;
		rtmmodules = saved; max_rtmmodules = 2;
		opened_modules = 0;
		instance_opened = 0;
		if (!open_module_windows () || opened_modules != 1 || instance_opened != 1 || instances[0].start_open)
		{
			fputs ("FAIL saved CMO instance did not use its own open callback\n", out);
			failures++;
		}
		rtmmodules = pointers; max_rtmmodules = 9;
	}
	strcpy (modules[0].info_name, "WINSTATE.INF");
	strcpy (modules[0].file_name, "C:\\SETUPS\\DEFAULT.A3D");
	modules[0].start_open = TRUE;
	fake.handle = NO_HANDLE;
	fake.opened = 0;
	max_rtmmodules = 1;
	save_infos_obj ();
	opened = TRUE;
	if (!load_info_obj ("WINSTATE.INF", setup_name, &setup_nr, &position, &opened) || opened)
	{
		fputs ("FAIL a closed window is not saved open from a stale preference\n", out);
		failures++;
	}
	fake.handle = 1;
	fake.opened = 1;
	save_infos_obj ();
	opened = FALSE;
	if (!load_info_obj ("WINSTATE.INF", setup_name, &setup_nr, &position, &opened) || !opened)
	{
		fputs ("FAIL an actually opened window is saved open\n", out);
		failures++;
	}
	remove ("WINSTATE.INF");
	rtmmodules = old_modules;
	max_rtmmodules = old_max;
	return failures;
}
