#define ed4_cue_revision test_ec4_revision
#define ed4_open_cue test_ec4_open_cue
#define ed4_event_action test_ec4_event_action
#include "../src/ec4.c"

static LONG revision;
static LONG opened_cue;
static SOUNDOBJ header, first, second;
static int calls;
static WORD menu_action = -1;
static LONG menu_cue;

LONG test_ec4_revision (VOID) { return revision; }
VOID test_ec4_open_cue (SO_P event) { if (event) opened_cue = event->cue_time; }
VOID test_ec4_event_action (RTMCLASSP module, WORD action, SO_P event)
{
	menu_action = action;
	menu_cue = event ? event->cue_time : 0;
}

static VOID cue_message (RTMCLASSP module, WORD type, VOID *data)
{
	ED4_MSG *msg = data;
	calls++;
	switch ((UWORD)type)
	{
		case GET_NUM_EVENTS: msg->long_out = 3; break;
		case GET_FIRST_EVENT: msg->out1 = &header; break;
		case GET_NEXT_EVENT: msg->out1 = msg->in1->cue_time == 0 ? &first : &second; break;
		case GET_PREV_EVENT: msg->out1 = &first; break;
	}
}

int test_ec4 (FILE *out)
{
	RTMCLASS module = {0}, ed4 = {0};
	STATUS status = {0};
	WINDOW window = {0};
	RTMCLASSP previous = ed4_module;
	MKINFO click = {0};
	DISPOBJP object;
	RECT row = {10, 20, 100, 16};
	RECT row_header;
	int failures = 0;
	ED4POINT points[2] = {{1000,-40,0,-40,0},{5000,40,20,40,127}};
	WORD old_hbox = gl_hbox;

	module.status = &status;
	window.module = &module;
	if (!gl_hbox) gl_hbox = 8;
	window.scroll.x = 10; window.scroll.y = 20;
	window.scroll.w = 200; window.scroll.h = 160;
	if ((KIND & INFO) || (KIND & FULLER) == 0)
	{ fputs ("FAIL EC4 keeps an AES info line below its menu\n", out); failures++; }
	ComputeWorkDO (&window, 0, &row_header);
	if (row_header.y != window.scroll.y + gl_hbox)
	{ fputs ("FAIL EC4 cue rows do not leave room for the header below the menu\n", out); failures++; }
	ed4.message = cue_message;
	ed4_module = NULL;
	if (GetNumEvents (&module) != 0)
	{
		fputs ("FAIL EC4 without ED4 must show an empty list\n", out);
		failures++;
	}
	ed4_module = &ed4;
	header.next = &first; header.prev = &second;
	first.next = &second; first.prev = &header; first.cue_time = 125;
	second.next = &header; second.prev = &first; second.cue_time = 250;
	first.sequence = 1; second.sequence = 2;
	first.motion = ED4_MOTION_PATH; first.path = ed4_path_new (points, 2);
	status.event = header;
	status.num_events = 2;
	if (GetNumEvents (&module) != 2)
	{
		fputs ("FAIL EC4 excludes ED4's sentinel from the displayed count\n", out);
		failures++;
	}
	GetFirstEvent (&module);
	GetNextEvent (&module);
	if (status.event.cue_time != 125)
	{
		fputs ("FAIL EC4 starts at the first real cue\n", out);
		failures++;
	}
	GetNextEvent (&module);
	if (status.event.cue_time != 250)
	{
		fputs ("FAIL EC4 advances to the next cue\n", out);
		failures++;
	}
	deditor (&window);
	if (opened_cue != 250)
	{
		fputs ("FAIL EC4 opens the selected cue in ED4\n", out);
		failures++;
	}
	window.dispobjs = list_create ();
	object = CreateSODispobj (&window, 0, 0, &row);
	if (object)
	{
		object->set_uni (object, DOUniSOEvent, (LONG)&first);
		object->set_uni (object, DOUniSOSelected, TRUE);
		object->start (object);
		if (!strstr (object->status->sound.text, "Path 2"))
		{ fputs ("FAIL EC4 path cue summary shows its point count\n", out); failures++; }
		if (!object->status->sound.selected)
		{
			fputs ("FAIL EC4 marks the current editor cue for inversion\n", out);
			failures++;
		}
		list_insert (window.dispobjs, list_new_el (object));
		click.mox = 12; click.moy = 22; click.breturn = 1;
		wi_click_mod (&window, &click);
		if (opened_cue != 250 || !status.has_selection || status.selected_event.sequence != 1)
		{
			fputs ("FAIL EC4 single click must select without opening the cue editor\n", out);
			failures++;
		}
		{
			WORD rows = ec4_point_rows (&window, &status);
			WORD footer = ec4_footer_top (&window, &status, rows);
			RECT cue;
			ComputeWorkDO (&window, 1, &cue);
			if (rows != 2 || cue.h <= 0 || cue.y + cue.h > footer ||
			    footer <= cue.y + cue.h)
			{ fputs ("FAIL EC4 path footer overlaps cue rows or reserves unused point rows\n", out); failures++; }
		}
		click.breturn = 2;
		wi_click_mod (&window, &click);
		if (opened_cue != 125)
		{
			fputs ("FAIL EC4 double click must open the selected cue editor\n", out);
			failures++;
		}
		if (ec4_menu[MEC4EVENTS].ob_type != G_TITLE ||
		    strcmp (ec4_menu[MEC4NEW].ob_spec.free_string, "  Neu            INS ") ||
		    strcmp (ec4_menu[MEC4EDIT].ob_spec.free_string, "  Edit            ^E ") ||
		    strcmp (ec4_menu[MEC4DEL].ob_spec.free_string, "  L\224schen        DEL ") ||
		    strcmp (ec4_menu[MEC4ALLDEL].ob_spec.free_string, "  Alle l\224schen  \007DEL "))
		{
			fputs ("FAIL EC4 event menu does not match ED4\n", out);
			failures++;
		}
		handle_menu_mod (&window, MEC4EVENTS, MEC4EDIT);
		if (menu_action != ED4_EVENT_EDIT || menu_cue != 125)
		{
			fputs ("FAIL EC4 Event > Edit does not target the selected cue\n", out);
			failures++;
		}
		handle_menu_mod (&window, MEC4EVENTS, MEC4DEL);
		if (menu_action != ED4_EVENT_DELETE || menu_cue != 125)
		{
			fputs ("FAIL EC4 Event > Delete does not target the selected cue\n", out);
			failures++;
		}
		object->delete (object);
		list_empty (window.dispobjs);
	}
	ed4_path_release (status.selected_event.path);
	ed4_path_release (status.event.path);
	ed4_path_release (first.path);
	status.selected_event.path = status.event.path = first.path = NULL;
	list_destroy (window.dispobjs);
	if (calls != 4)
	{
		fputs ("FAIL EC4 did not forward cue-list requests\n", out);
		failures++;
	}
	ed4_module = previous;
	gl_hbox = old_hbox;
	return failures;
}
