#include <mint/osbind.h>

static void *test_dosound (void *sound);
static short test_giaccess (short value, short reg);

#undef Dosound
#undef Giaccess
#define Dosound(sound) test_dosound ((void *)(sound))
#define Giaccess(value, reg) test_giaccess ((short)(value), (short)(reg))
#define MidiGetTime test_midi_time
#define MidiTask test_tra_midi_task
#define update_var test_tra_update_var
#include "../src/tra.c"

static STATUS state;
static RTMCLASS module;
static LONG now;
static unsigned char psg[16];
static unsigned short periods[16];
static int clicks;
static int record_updates;
static LONG last_record;
static LONG task_date, task_generation;

MidiEvPtr test_tra_midi_task (MkTaskPtr proc, LONG date, SHORT ref, LONG a1, LONG a2, LONG a3)
{
	task_date = date;
	task_generation = a1;
	return (MidiEvPtr)1;
}

VOID test_tra_update_var (RTMCLASSP module, UWORD variable, LONG value, BOOL resend)
{
	if (variable == VAR_RECORD)
	{
		record_updates++;
		last_record = value;
	}
}

long test_midi_time (void)
{
	return now;
}

static void *test_dosound (void *sound)
{
	unsigned char *script = sound;

	if (sound == (void *)DS_INQUIRE || !sound) return NULL;
	psg[PSG_APITCHLOW] = script[1];
	psg[PSG_APITCHHIGH] = script[3];
	psg[PSG_AVOLUME] = 0;
	if (clicks < 16)
		periods[clicks] = script[1] | (script[3] << 8);
	clicks++;
	return NULL;
}

static short test_giaccess (short value, short reg)
{
	short index = reg & 0x7f;
	if (reg & 0x80) psg[index] = (unsigned char)value;
	return psg[index];
}

static void service_at (LONG time)
{
	now = time;
	state.posit = time - time % QUANT;
	state.position_time = state.posit;
	service_click (&module);
}

int test_tra (FILE *out)
{
	int failures = 0;
	WINDOW window = {0};
	MSG_SET_VAR msg = {0};
	OBJECT objects[TRATEMPO + 1] = {0};
	TEDINFO tempo_text = {0};
	char tempo_value[16] = {0};
	STR128 old_info;
	BOOLEAN puf, ed4, big;

	strcpy (old_info, info_path);
	info_path[0] = 0;
	remove ("TRA.STATE");
	if (!transport_load_state (&puf, &ed4, &big) || !puf || !ed4 || !big ||
	    !transport_save_state (FALSE, TRUE, FALSE) ||
	    !transport_load_state (&puf, &ed4, &big) || puf || !ed4 || big)
	{ fputs ("FAIL TRA module toggles did not persist independently\n", out); failures++; }
	remove ("TRA.STATE");
	strcpy (info_path, old_info);

	if ((rs_object[ROOT].ob_width & 0xff) == 0x50 ||
	    rs_object[ROOT].ob_tail != TRATEMPOBOX ||
	    rs_object[TRATEMPOBOX].ob_y != rs_object[24].ob_y ||
	    rs_object[TRATEMPOBOX].ob_height != rs_object[24].ob_height)
	{
		fputs ("FAIL TRA transport ends at BPM and BPM matches POS geometry\n", out);
		failures++;
	}
	objects[ROOT].ob_width = 1284;
	objects[TRATEMPOBOX].ob_x = 596;
	objects[TRATEMPOBOX].ob_width = 48;
	if (transport_width (objects) != 644)
	{
		fputs ("FAIL TRA ignores saved/desktop width and uses its last control edge\n", out);
		failures++;
	}
	module.status = &state;
	module.window = &window;
	module.special = 1;
	msg.variable = VAR_ED4_PLAY; msg.value = TRUE;
	message (&module, SET_VAR, &msg);
	if (!state.ed4_sync || rs_tedinfo[24].te_ptext[0] != 'E' ||
	    rs_tedinfo[24].te_ptext[1] != 'D' || rs_tedinfo[24].te_ptext[2] != '4')
	{
		fputs ("FAIL TRA ED4 button is independent and labeled ED4\n", out);
		failures++;
	}
	msg.variable = VAR_PUF_PLAY; msg.value = FALSE;
	message (&module, SET_VAR, &msg);
	if (state.puf_sync || !state.ed4_sync)
	{
		fputs ("FAIL TRA PUF toggle changes ED4 activation\n", out);
		failures++;
	}
	tra_module = &module;
	modulep[1] = &module;
	state.play = TRUE;
	state.click = TRUE;
	psg[PSG_APITCHLOW] = 0x11;
	psg[PSG_APITCHHIGH] = 0x02;
	psg[PSG_MODE] = 0xff;
	psg[PSG_AVOLUME] = 5;

	service_at (0);
	service_at (100);
	if (clicks != 1 || psg[PSG_APITCHLOW] != 0x11 ||
	    psg[PSG_APITCHHIGH] != 0x02 || psg[PSG_MODE] != 0xff ||
	    psg[PSG_AVOLUME] != 5)
	{
		fputs ("FAIL first click or PSG restoration\n", out);
		failures++;
	}

	service_at (499);
	if (clicks != 1)
	{
		fputs ("FAIL premature click\n", out);
		failures++;
	}
	service_at (500);
	service_at (1000);
	service_at (1500);
	service_at (2000);
	if (clicks != 5 || periods[0] >= periods[1] ||
	    periods[1] != periods[2] || periods[2] != periods[3] ||
	    periods[4] != periods[0])
	{
		fputs ("FAIL 120 BPM click cadence or four-beat accent\n", out);
		failures++;
	}

	service_at (3100);
	if (clicks != 5)
	{
		fputs ("FAIL stale clicks after a stall\n", out);
		failures++;
	}
	service_at (3500);
	if (clicks != 6)
	{
		fputs ("FAIL click after a stall\n", out);
		failures++;
	}

	now = 4000;
	state.posit = 750;
	state.position_time = now;
	advance_generation (&state.click_generation);
	service_click (&module);
	if (clicks != 6)
	{
		fputs ("FAIL click immediately after an off-beat seek\n", out);
		failures++;
	}
	now = 4250;
	state.posit = 1000;
	state.position_time = now;
	service_click (&module);
	if (clicks != 7)
	{
		fputs ("FAIL click after a backward seek\n", out);
		failures++;
	}

	state.play = FALSE;
	service_at (4500);
	state.click = FALSE;
	state.play = TRUE;
	service_at (5000);
	if (clicks != 7)
	{
		fputs ("FAIL click while stopped or disabled\n", out);
		failures++;
	}

	state.play = TRUE;
	state.punch_in = TRUE;
	state.leftloc = 0;
	state.rightloc = 1000;
	state.posit = 125;
	state.record = FALSE;
	record_updates = 0;
	play_task_tra (0, 1, state.play_generation, 0, 0);
	if (record_updates != 1 || !last_record || !state.record)
	{
		fputs ("FAIL TRA punch-in starts recording once\n", out);
		failures++;
	}
	play_task_tra (0, 1, state.play_generation, 0, 0);
	if (record_updates != 1)
	{
		fputs ("FAIL TRA punch-in repeats recording while already active\n", out);
		failures++;
	}
	msg.variable = VAR_RECORD;
	msg.value = FALSE;
	message (&module, SET_VAR, &msg);
	if (state.record)
	{
		fputs ("FAIL TRA tracks external recording changes\n", out);
		failures++;
	}
	state.punch_in = FALSE;
	state.play = FALSE;

	now = 1000;
	state.play = TRUE;
	state.click = FALSE;
	state.tempo = TEMPO_DEFAULT;
	msg.variable = VAR_TRA_TEMPO;
	msg.value = 60;
	message (&module, SET_VAR, &msg);
	if (state.tempo != 60 || task_date != 1250 || task_generation != state.play_generation)
	{
		fprintf (out, "FAIL TRA tempo reschedules playback (%d %ld %ld)\n",
		         state.tempo, task_date, task_generation);
		failures++;
	}
	msg.value = 301;
	message (&module, SET_VAR, &msg);
	if (state.tempo != 60)
	{
		fputs ("FAIL TRA rejects out-of-range tempo\n", out);
		failures++;
	}
	state.play = FALSE;
	state.tempo = 60;
	state.click = TRUE;
	state.play = TRUE;
	state.click_scheduled = FALSE;
	clicks = 0;
	service_at (0);
	service_at (500);
	service_at (1000);
	if (clicks != 2)
	{
		fputs ("FAIL TRA metronome follows BPM\n", out);
		failures++;
	}
	state.play = FALSE;
	tempo_text.te_ptext = tempo_value;
	tempo_text.te_txtlen = sizeof (tempo_value);
	objects[TRATEMPO].ob_spec.tedinfo = &tempo_text;
	window.object = objects;
	show_tempo (&window, 60);
	if (strcmp (tempo_value, "60") != 0 || OB_TYPE (rs_object, TRATEMPO) != G_FBOXTEXT ||
	    rs_object[TRATEMPO].ob_width != 3)
	{
		fputs ("FAIL TRA tempo display object matches POS field style\n", out);
		failures++;
	}
	modulep[1] = NULL;
	tra_module = NULL;

	return failures;
}
