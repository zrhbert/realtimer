#include "../src/import.h"
#include "../src/global.h"
#include "../src/windows.h"
#include <time.h>

static short test_appl_find (const char *name);
static short test_appl_write (short id, short length, void *message);
static clock_t test_help_clock (void);
static WINDOWP test_help_search_window (WORD class, WORD mode, WORD icon);
static BOOLEAN test_help_open_dialog (WORD icon);
static VOID test_help_draw_object (WINDOWP window, WORD object);
static VOID test_help_draw_object_area (WINDOWP window, WORD object, CONST RECT *area);
static VOID test_help_close_window (WINDOWP window);

#undef appl_find
#undef appl_write
#define appl_find(name) test_appl_find (name)
#define appl_write(id, length, message) test_appl_write (id, length, message)
#define close_window test_help_close_window
#define clock test_help_clock
#define search_window test_help_search_window
#define open_dialog test_help_open_dialog
#define draw_object test_help_draw_object
#define draw_object_area test_help_draw_object_area
#include "../src/realtspc.c"
#undef search_window
#undef open_dialog
#undef draw_object
#undef draw_object_area

extern BOOLEAN open_dialog (WORD icon);

static short accessory_available, guide_available, write_succeeds;
static short writes, destination, message_length;
static int status_closes;
static WORD words[8];
static WINDOW fake_progress_window;
static WINDOWP progress_window;
static clock_t progress_clock;
static int draws[10], opens, root_draws;
static RECT time_draws[10][8];
static WORD time_draw_count[10];

static clock_t test_help_clock (void) { return progress_clock; }

static WINDOWP test_help_search_window (WORD class, WORD mode, WORD icon)
{
	if (progress_window && class == CLASS_DIALOG && icon == 100 + AKTSTAT) return progress_window;
	return search_window (class, mode, icon);
}

static BOOLEAN test_help_open_dialog (WORD icon)
{
	if (progress_window && icon == 100 + AKTSTAT) { opens++; return TRUE; }
	return open_dialog (icon);
}

static VOID test_help_draw_object (WINDOWP window, WORD object)
{
	if (window == progress_window)
	{
		if (object == ROOT) root_draws++;
		else if (object < 10) draws[object]++;
		return;
	}
	draw_object (window, object);
}

static VOID test_help_draw_object_area (WINDOWP window, WORD object, CONST RECT *area)
{
	if (window == progress_window)
	{
		if (object < 10 && time_draw_count[object] < 8)
		{
			time_draws[object][time_draw_count[object]++] = *area;
			draws[object]++;
		}
		return;
	}
	draw_object_area (window, object, area);
}

VOID test_help_close_window (WINDOWP window)
{
	status_closes++;
	window->opened = 0;
}

static short test_appl_find (const char *name)
{
	if (guide_available && strcmp (name, "ST-GUIDE") == 0) return 8;
	return accessory_available && strcmp (name, AC_NAME) == 0 ? 7 : -1;
}

static short test_appl_write (short id, short length, void *message)
{
	destination = id;
	message_length = length;
	writes++;
	if (length == sizeof (words)) memcpy (words, message, sizeof (words));
	return write_succeeds;
}

int test_help (FILE *out)
{
	WORD old_apid = gl_apid;
	WORD old_wbox = gl_wbox;
	char *keyword;
	WINDOW status_window = {0};
	AKTSTATUS *status;
	AKTSTATUS progress = {0};
	OBJECT tree[10] = {0};
	TEDINFO fields[4] = {0};
	char text[4][32] = {0};
	OBJECT *old_tree = aktstat;
	int failures = 0;

	gl_wbox = 8;
	if (OB_TYPE (rs_trindex[AKTSTAT], 6) != G_STRING ||
	    OB_TYPE (rs_trindex[AKTSTAT], 7) != G_STRING ||
	    strcmp (rs_trindex[AKTSTAT][6].ob_spec.free_string, "0%") != 0 ||
	    strcmp (rs_trindex[AKTSTAT][7].ob_spec.free_string, "100%") != 0 ||
	    (rs_trindex[AKTSTAT][6].ob_flags & HIDETREE) ||
	    (rs_trindex[AKTSTAT][7].ob_flags & HIDETREE) ||
	    rs_trindex[AKTSTAT][AKTCANCEL].ob_next != 6 ||
	    rs_trindex[AKTSTAT][6].ob_next != 7 ||
	    rs_trindex[AKTSTAT][7].ob_next != AKTLAUFZEIT ||
	    rs_trindex[AKTSTAT][AKTWORKBOX].ob_tail != AKTPROZENT ||
	    rs_trindex[AKTSTAT][AKTPROZENT].ob_next != AKTWORKBOX)
	{
		fputs ("FAIL progress endpoints cannot draw a static percentage and dynamic text is a bar sibling\n", out);
		failures++;
	}
	begin_init_progress (4);
	if (progress_percent (0) != 0 || progress_percent (100) != 0 ||
	    progress_module_event ("Initialisierung VAR", "Start") != 1 ||
	    progress_module_event ("Initialisierung VAR", "Ende") != 2 ||
	    progress_percent (0) != 25 || progress_percent (50) != 25 ||
	    progress_module_event ("Initialisierung VAR", "Ende") != 2 ||
	    progress_percent (0) != 25)
	{
		fputs ("FAIL aggregate initialization progress and duplicate completion\n", out);
		failures++;
	}
	progress_module_event ("Initialisierung GMI", "Ende");
	progress_module_event ("Initialisierung VAR", "Ende");
	if (progress_percent (0) != 50)
	{
		fputs ("FAIL initialization module without a separate start or duplicate completion\n", out);
		failures++;
	}
	progress_active = FALSE;

	aktstat = tree;
	fields[0].te_ptext = text[0]; fields[0].te_txtlen = sizeof (text[0]);
	fields[1].te_ptext = text[1]; fields[1].te_txtlen = sizeof (text[1]);
	fields[2].te_ptext = text[2]; fields[2].te_txtlen = sizeof (text[2]);
	fields[3].te_ptext = text[3]; fields[3].te_txtlen = sizeof (text[3]);
	fields[2].te_ptmplt = "Laufzeit: ________";
	fields[3].te_ptmplt = "Restzeit: ________";
	tree[0].ob_head = 1; tree[0].ob_tail = 9;
	tree[1].ob_next = 2; tree[2].ob_next = 5; tree[2].ob_head = 3; tree[2].ob_tail = 4;
	tree[3].ob_next = 4; tree[4].ob_next = 2; tree[5].ob_next = 8;
	tree[8].ob_next = 9; tree[9].ob_next = 0;
	tree[AKTTEXT].ob_spec.tedinfo = &fields[0];
	tree[AKTPROZENT].ob_spec.tedinfo = &fields[1];
	tree[AKTLAUFZEIT].ob_spec.tedinfo = &fields[2];
	tree[AKTERWARTZEIT].ob_spec.tedinfo = &fields[3];
	tree[AKTWORKBOX].ob_width = 100;
	tree[AKTPROZENT].ob_width = 20;
	tree[AKTWORKSLIDER].ob_width = 1;
	tree[AKTLAUFZEIT].ob_x = 8; tree[AKTLAUFZEIT].ob_width = 144; tree[AKTLAUFZEIT].ob_height = 8;
	tree[AKTERWARTZEIT].ob_x = 400; tree[AKTERWARTZEIT].ob_width = 144; tree[AKTERWARTZEIT].ob_height = 8;
	progress_window = &fake_progress_window;
	progress_window->opened = 1;
	progress_window->special = (LONG)&progress;
	progress_clock = 0;
	progress.started = TRUE;
	progress.percent = 100;
	begin_init_progress (21);
	if (progress.started || progress.percent != 0)
	{
		fputs ("FAIL aggregate startup resets an earlier completed progress phase\n", out);
		failures++;
	}
	set_daktstat (100);
	if (progress.percent != 0 || strcmp (text[1], "0%") != 0)
	{
		fputs ("FAIL initialization percent is bounded and aggregated\n", out);
		failures++;
	}
	if (tree[AKTPROZENT].ob_x != 40)
	{
		fputs ("FAIL 0 percent is centered in the startup bar\n", out);
		failures++;
	}
	progress_done = 21;
	set_daktstat (100);
	if (progress.percent != 100 || strcmp (text[1], "100%") != 0 ||
	    strcmp (text[3], "00:00:00") != 0 ||
	    tree[AKTPROZENT].ob_x + tree[AKTPROZENT].ob_width > 100)
	{
		fputs ("FAIL final progress or remaining time at 100 percent\n", out);
		failures++;
	}
	progress_done = 22;
	set_daktstat (200);
	if (progress.percent != 100 || strcmp (text[1], "100%") != 0)
	{
		fputs ("FAIL excess progress must stay at 100 percent\n", out);
		failures++;
	}
	progress_active = FALSE;
	progress_clock = 0;
	progress.started = FALSE;
	set_daktstat (0);
	progress_clock = 2 * CLOCKS_PER_SEC;
	set_daktstat (25);
	if (tree[AKTPROZENT].ob_x != 40)
	{
		fputs ("FAIL current percentage stays centered while progress advances\n", out);
		failures++;
	}
	if (strcmp (text[2], "00:00:02") != 0 || strcmp (text[3], "00:00:06") != 0)
	{
		fprintf (out, "FAIL progress elapsed and estimated remaining time (%s %s)\n", text[2], text[3]);
		failures++;
	}
	memset (draws, 0, sizeof (draws));
	set_daktstat (25);
	if (draws[AKTWORKBOX] || draws[AKTWORKSLIDER] || draws[AKTLAUFZEIT] || draws[AKTERWARTZEIT])
	{
		fputs ("FAIL unchanged progress redraws flicker\n", out);
		failures++;
	}
	progress_clock = 3 * CLOCKS_PER_SEC;
	memset (time_draw_count, 0, sizeof (time_draw_count));
	set_daktstat (25);
	if (draws[AKTWORKBOX] || draws[AKTWORKSLIDER] || draws[AKTLAUFZEIT] != 1 ||
	    draws[AKTERWARTZEIT] != 1)
	{
		fputs ("FAIL progress redraws only changed time fields\n", out);
		failures++;
	}
	if (time_draw_count[AKTLAUFZEIT] != 1 || time_draws[AKTLAUFZEIT][0].w != 8 ||
	    time_draws[AKTLAUFZEIT][0].x != 8 + 17 * 8 ||
	    time_draw_count[AKTERWARTZEIT] != 1 || time_draws[AKTERWARTZEIT][0].w != 8 ||
	    time_draws[AKTERWARTZEIT][0].x != 400 + 17 * 8)
	{
		fputs ("FAIL progress time redraws did not clip to the changed digit\n", out);
		failures++;
	}
	begin_init_progress (21);
	daktstatus ("Initialisierung VAR", "Start");
	memset (draws, 0, sizeof (draws));
	root_draws = 0;
	daktstatus ("Initialisierung VAR", "Start");
	if (root_draws || draws[AKTTEXT])
	{
		fputs ("FAIL repeated progress text redraws the dialog\n", out);
		failures++;
	}
	daktstatus ("Initialisierung VAR", "Ende");
	if (root_draws || draws[AKTTEXT] != 1)
	{
		fputs ("FAIL changed progress text redraws only its field\n", out);
		failures++;
	}
	memset (draws, 0, sizeof (draws));
	root_draws = 0;
	daktstatus ("Initialisierung KOO", "Start");
	if (root_draws || draws[AKTTEXT] != 1 || draws[AKTLAUFZEIT] || draws[AKTERWARTZEIT])
	{
		fputs ("FAIL a new progress phase repaints the dialog or unchanged bottom fields\n", out);
		failures++;
	}
	progress_window = NULL;
	progress_active = FALSE;
	aktstat = old_tree;
	gl_wbox = old_wbox;

	status = malloc (sizeof (*status));
	if (!status)
	{
		fputs ("FAIL allocating initialization status\n", out);
		failures++;
	}
	else
	{
		status_window.special = (LONG)status;
		status_window.opened = 1;
		status->close = FALSE;
		timer_daktstat (&status_window);
		if (status_closes || status_window.special != (LONG)status)
		{
			fputs ("FAIL keeping an active initialization status\n", out);
			failures++;
		}
		status->close = TRUE;
		timer_daktstat (&status_window);
		if (status_closes != 1 || status_window.opened || status_window.special)
		{
			fputs ("FAIL releasing the closed initialization status\n", out);
			failures++;
		}
	}

	gl_apid = 42;
	if (help_rtm ("CMI") || writes != 0)
	{
		fputs ("FAIL help request when PC_HELP is absent\n", out);
		failures++;
	}

	accessory_available = TRUE;
	write_succeeds = TRUE;
	if (!help_rtm ("  CMI setup") || writes != 1 || destination != 7 ||
	    message_length != 16 || words[0] != AC_HELP ||
	    words[1] != gl_apid || words[2] != 0)
	{
		fputs ("FAIL PC_HELP message header\n", out);
		failures++;
	}
	else
	{
		memcpy (&keyword, &words[3], sizeof (keyword));
		if (!keyword || strcmp (keyword, "CMI") != 0)
		{
			fputs ("FAIL PC_HELP message keyword\n", out);
			failures++;
		}
	}

	write_succeeds = FALSE;
	if (help_rtm ("CMI") || writes != 2)
	{
		fputs ("FAIL PC_HELP delivery failure\n", out);
		failures++;
	}
	guide_available = TRUE;
	write_succeeds = TRUE;
	strcpy (app_path, "C:\\");
	if (!help_rtm ("CMI") || destination != 8 || words[0] != 0x4711 ||
	    words[1] != gl_apid)
	{
		fputs ("FAIL ST-Guide receives bundled module help\n", out);
		failures++;
	}
	else
	{
		memcpy (&keyword, &words[3], sizeof (keyword));
		if (!keyword || strcmp (keyword, "C:\\HELP\\REALTIM5.HYP CMI") != 0)
		{
			fputs ("FAIL ST-Guide path selects the CMI node\n", out);
			failures++;
		}
	}
	if (help_rtm ("ED4 Sound Object"))
	{
		memcpy (&keyword, &words[3], sizeof (keyword));
		if (!keyword || strcmp (keyword, "C:\\HELP\\REALTIM5.HYP ED4") != 0)
		{
			fputs ("FAIL ST-Guide editor title selects the ED4 node\n", out);
			failures++;
		}
	}
	if (help_rtm ("CMO_1"))
	{
		memcpy (&keyword, &words[3], sizeof (keyword));
		if (!keyword || strcmp (keyword, "C:\\HELP\\REALTIM5.HYP CMO") != 0)
		{
			fputs ("FAIL ST-Guide instance title selects the CMO node\n", out);
			failures++;
		}
	}
	if (!help_rtm ("LFO"))
	{
		fputs ("FAIL ST-Guide receives LFO module help\n", out);
		failures++;
	}
	else
	{
		memcpy (&keyword, &words[3], sizeof (keyword));
		if (!keyword || strcmp (keyword, "C:\\HELP\\REALTIM5.HYP LFO") != 0)
		{ fputs ("FAIL ST-Guide path and LFO node are separate arguments\n", out); failures++; }
	}
	if (!help_rtm ("UNKNOWN") || destination != 7 || words[0] != AC_HELP)
	{
		fputs ("FAIL non-module help still falls back to PC_HELP\n", out);
		failures++;
	}
	gl_apid = old_apid;
	return failures;
}
