#include "../src/import.h"
#include <mint/cookie.h>

static int test_window_getcookie (long name, long *value);
static short test_window_objc_edit (OBJECT *tree, short object, short key, short *index, short kind);
#define Getcookie test_window_getcookie
#undef objc_edit
#define objc_edit test_window_objc_edit
#include "../src/windows.c"
#undef Getcookie
#undef objc_edit

static long cookie_name;
static BOOLEAN simulate_cookie;
static BOOLEAN capture_edit;
static WORD edit_index, edit_kind;

static int test_window_getcookie (long name, long *value)
{
	if (simulate_cookie)
	{
		if (name != cookie_name) return -1;
		*value = 1;
		return 0;
	}
	return Getcookie (name, value);
}

static short test_window_objc_edit (OBJECT *tree, short object, short key, short *index, short kind)
{
	if (capture_edit) { edit_index = *index; edit_kind = kind; return 1; }
	return mt_objc_edit (tree, object, key, index, kind, aes_global);
}

static WORD test_numeric_edit_cursor (FILE *out)
{
	OBJECT tree[2] = {0};
	TEDINFO ted = {0};
	CHAR value[8] = "    12", template[] = "______", validation[] = "999999";
	WINDOW window = {0};
	WORD failures = 0;
	tree[1].ob_type = G_FTEXT; tree[1].ob_flags = EDITABLE | LASTOB; tree[1].ob_spec.tedinfo = &ted;
	ted.te_ptext = value; ted.te_ptmplt = template; ted.te_pvalid = validation; ted.te_txtlen = sizeof (value);
	window.object = tree; window.flags = WI_MODELESS; window.edit_obj = 1; window.edit_inx = 4;
	capture_edit = TRUE;
	edit_object (&window, 0, EDINIT);
	if (edit_kind != EDINIT || edit_index != 2 || strcmp (value, "12") != 0)
	{ fputs ("FAIL numeric edit did not left-align and place cursor after the value\n", out); failures++; }
	edit_object (&window, 0, EDEND);
	if (edit_kind != EDEND || strcmp (value, "    12") != 0)
	{ fputs ("FAIL numeric edit did not restore display alignment\n", out); failures++; }
	capture_edit = FALSE;
	return failures;
}

static WORD test_field_parent (FILE *out)
{
	OBJECT tree[4] = {0};
	tree[0].ob_head = 1; tree[0].ob_tail = 1; tree[0].ob_type = G_BOX;
	tree[1].ob_next = 0; tree[1].ob_head = 2; tree[1].ob_tail = 3; tree[1].ob_type = G_BOX;
	tree[2].ob_next = 3; tree[3].ob_next = 1;
	if (field_draw_parent (tree, 2) != 1 || field_draw_parent (tree, 3) != 1)
	{ fputs ("FAIL numeric field did not find its enclosing redraw box\n", out); return 1; }
	return 0;
}

static VOID menu_tree (OBJECT *tree)
{
	memset (tree, 0, 11 * sizeof (OBJECT));
	tree[0].ob_head = 1; tree[0].ob_tail = 5; tree[0].ob_type = G_IBOX;
	tree[1].ob_next = 5; tree[1].ob_head = 2; tree[1].ob_tail = 2; tree[1].ob_type = G_BOX;
	tree[2].ob_next = 1; tree[2].ob_head = 3; tree[2].ob_tail = 4; tree[2].ob_type = G_IBOX;
	tree[3].ob_next = 4; tree[3].ob_type = G_TITLE;
	tree[4].ob_next = 2; tree[4].ob_type = G_TITLE;
	tree[5].ob_next = 0; tree[5].ob_head = 6; tree[5].ob_tail = 8; tree[5].ob_type = G_IBOX;
	tree[6].ob_next = 8; tree[6].ob_head = 10; tree[6].ob_tail = 7; tree[6].ob_type = G_BOX;
	tree[6].ob_width = 20; tree[6].ob_height = 2;
	tree[7].ob_next = 6; tree[7].ob_type = G_STRING; tree[7].ob_width = 20; tree[7].ob_height = 1;
	tree[8].ob_next = 5; tree[8].ob_head = 9; tree[8].ob_tail = 9; tree[8].ob_type = G_BOX;
	tree[8].ob_width = 20; tree[8].ob_height = 1;
	tree[9].ob_next = 8; tree[9].ob_type = G_STRING; tree[9].ob_width = 20; tree[9].ob_height = 1;
	tree[10].ob_next = 7; tree[10].ob_type = G_STRING; tree[10].ob_width = 20; tree[10].ob_height = 1;
	tree[10].ob_y = 1;
}

static WORD test_menu_dropdowns (FILE *out)
{
	OBJECT tree[11];
	WINDOW window = {0};
	WORD failures = 0, old_class = class_desk;
	RECT old_desk = desk;
	desk.x = desk.y = 0; desk.w = 640; desk.h = 400;
	class_desk = DESKWINDOW;
	menu_tree (tree);
	window.handle = 1; window.class = CLASS_A3D; window.menu = tree;
	fix_menu (&window);
	if (tree[6].ob_height != 2 || tree[6].ob_tail != 7 ||
	    tree[6].ob_head != 10 || tree[10].ob_next != 7 || tree[7].ob_next != 6)
	{
		fputs ("FAIL module Info dropdown lost its two rows or linked entries\n", out);
		failures++;
	}
	menu_tree (tree);
	tree[6].ob_head = 7; tree[6].ob_tail = 10;
	tree[7].ob_next = 10; tree[10].ob_next = 6;
	window.class = class_desk;
	fix_menu (&window);
	if (tree[6].ob_height != 1 || tree[6].ob_tail != 7 || tree[7].ob_next != 6)
	{
		fputs ("FAIL desktop-in-window menu did not hide accessories\n", out);
		failures++;
	}
	class_desk = old_class;
	desk = old_desk;
	return failures;
}

int test_window_limit (FILE *out)
{
	WORD failures = 0;
	simulate_cookie = TRUE;
	cookie_name = 0x5f5f4e46L;
	if (gem_window_limit () != MAX_GEMWIND)
	{ fputs ("FAIL ARAnyM NatFeat alone must not increase classic AES window capacity\n", out); failures++; }
	cookie_name = 0;
	if (gem_window_limit () != MAX_GEMWIND)
	{ fputs ("FAIL classic AES window capacity\n", out); failures++; }
	cookie_name = C_MiNT;
	if (gem_window_limit () != MAX_EXT_GEMWIND)
	{ fputs ("FAIL MiNT AES window capacity\n", out); failures++; }
	cookie_name = C_MagX;
	if (gem_window_limit () != MAX_EXT_GEMWIND)
	{ fputs ("FAIL MagiC AES window capacity\n", out); failures++; }
	cookie_name = C_nAES;
	if (gem_window_limit () != MAX_EXT_GEMWIND)
	{ fputs ("FAIL N.AES window capacity\n", out); failures++; }
	cookie_name = C_Gnva;
	if (gem_window_limit () != MAX_EXT_GEMWIND)
	{ fputs ("FAIL Geneva AES window capacity\n", out); failures++; }
	simulate_cookie = FALSE;
	failures += test_menu_dropdowns (out);
	failures += test_numeric_edit_cursor (out);
	failures += test_field_parent (out);
	return failures;
}
