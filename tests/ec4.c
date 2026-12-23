#define ed4_cue_revision test_ec4_revision
#define ed4_open_cue test_ec4_open_cue
#include "../src/ec4.c"

static LONG revision;
static LONG opened_cue;
static SOUNDOBJ header, first, second;
static int calls;

LONG test_ec4_revision (VOID) { return revision; }
VOID test_ec4_open_cue (SO_P event) { if (event) opened_cue = event->cue_time; }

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
	int failures = 0;

	module.status = &status;
	window.module = &module;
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
	status.event = header;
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
		if (!object->status->sound.selected)
		{
			fputs ("FAIL EC4 marks the current editor cue for inversion\n", out);
			failures++;
		}
		list_insert (window.dispobjs, list_new_el (object));
		click.mox = 12; click.moy = 22; click.breturn = 1;
		wi_click_mod (&window, &click);
		if (opened_cue != 125)
		{
			fputs ("FAIL EC4 first click opens the cue editor\n", out);
			failures++;
		}
		object->delete (object);
		list_empty (window.dispobjs);
	}
	list_destroy (window.dispobjs);
	if (calls != 4)
	{
		fputs ("FAIL EC4 did not forward cue-list requests\n", out);
		failures++;
	}
	ed4_module = previous;
	return failures;
}
