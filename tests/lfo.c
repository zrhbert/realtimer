#define update_var test_lfo_update_var
#include "../src/lfo.c"

static STATUS states[2];
static EDIT actuals[2];
static RTMCLASS modules[2];
static int loads[2], echoes, deliver_peer, inject_external, nest_publication;
static LONG last_loaded[2];
static int recording, sent_count;
static UWORD sent[512];

static BOOLEAN was_sent (UWORD variable)
{
	int i;
	for (i = 0; i < sent_count; i++)
		if (sent[i] == variable) return TRUE;
	return FALSE;
}

static BOOLEAN load_probe (RTMCLASSP module, LONG number)
{
	int index = module == &modules[0] ? 0 : 1;
	loads[index]++;
	last_loaded[index] = number;
	return TRUE;
}

VOID test_lfo_update_var (RTMCLASSP var, UWORD variable, LONG value, BOOL resend)
{
	MSG_SET_VAR msg;

	if (recording)
	{
		if (sent_count < 512) sent[sent_count++] = variable;
		return;
	}
	if (variable != VAR_SET_LFA) return;
	msg.variable = variable;
	msg.value = value;
	echoes++;
	message (&modules[nest_publication == 2 ? 1 : 0], SET_VAR, &msg);
	if (deliver_peer) message (&modules[1], SET_VAR, &msg);
	if (inject_external)
	{
		msg.value++;
		message (&modules[0], SET_VAR, &msg);
	}
	if (nest_publication == 1)
	{
		nest_publication = 2;
		send_messages (&modules[1]);
		nest_publication = 0;
		message (&modules[0], SET_VAR, &msg);
	}
}

int test_lfo (FILE *out)
{
	MSG_SET_VAR msg;
	int failures = 0, i;
	{
		LFOQUELLE source = {0};
		STATQSINGLE oscillator = {0};
		modules[0].status = &states[0];
		states[0].pause = states[0].umkehr = FALSE;
		source.prop_speed = TRUE; source.phase = 0;
		oscillator.an = TRUE; oscillator.speed_koeff = 100; oscillator.step = 4;
		position_lfo (&modules[0], &source, &oscillator, 50);
		if (oscillator.position != 2 || oscillator.step_cumul != 2)
		{ fputs ("FAIL LFO 50 percent speed must advance at half speed\n", out); failures++; }
		position_lfo (&modules[0], &source, &oscillator, 150);
		if (oscillator.position != 8 || oscillator.step_cumul != 8)
		{ fputs ("FAIL LFO proportional speed must retain fractional percentages\n", out); failures++; }
		oscillator.step_cumul = 0; oscillator.step = 1;
		position_lfo (&modules[0], &source, &oscillator, 50);
		position_lfo (&modules[0], &source, &oscillator, 50);
		if (oscillator.step_cumul != 1 || oscillator.position != 1)
		{ fputs ("FAIL LFO fractional speed must accumulate across ticks\n", out); failures++; }
		source.prop_speed = FALSE; oscillator.step_cumul = 0;
		position_lfo (&modules[0], &source, &oscillator, 50);
		if (oscillator.step_cumul != 1)
		{ fputs ("FAIL LFO unticked speed P box must ignore proportion\n", out); failures++; }
	}

	for (i = 0; i < 2; i++)
	{
		modules[i].status = &states[i];
		modules[i].actual = &actuals[i];
		modules[i].set_setnr = load_probe;
		actuals[i].number = 7;
	}

	deliver_peer = TRUE;
	send_messages (&modules[0]);
	deliver_peer = FALSE;
	if (echoes != 1 || loads[0] != 0 || loads[1] != 1 || last_loaded[1] != 7)
	{
		fputs ("FAIL LFO setup echo or update to another instance\n", out);
		failures++;
	}

	msg.variable = VAR_SET_LFA;
	msg.value = 7;
	message (&modules[0], SET_VAR, &msg);
	msg.value = 8;
	message (&modules[0], SET_VAR, &msg);
	if (loads[0] != 2 || last_loaded[0] != 8)
	{
		fputs ("FAIL external or forced same-value LFO setup update\n", out);
		failures++;
	}

	loads[0] = 0;
	inject_external = TRUE;
	send_messages (&modules[0]);
	inject_external = FALSE;
	if (loads[0] != 1 || last_loaded[0] != 8)
	{
		fputs ("FAIL external LFO update during setup publication\n", out);
		failures++;
	}

	loads[0] = loads[1] = 0;
	nest_publication = 1;
	send_messages (&modules[0]);
	if (loads[0] != 0 || loads[1] != 0)
	{
		fputs ("FAIL nested LFO setup publications\n", out);
		failures++;
	}

	/* LFB publishes and listens to its own variable block only. */
	states[1].index = 1;
	recording = TRUE;
	sent_count = 0;
	send_messages (&modules[1]);
	recording = FALSE;
	if (!was_sent (VAR_SET_LFB) || !was_sent (VAR_LFB_ON1 + MAXLFOS - 1) ||
	    !was_sent (VAR_LFB_VORZUR0 + MAXSIGNALS - 1) || !was_sent (VAR_LFB_QUADPOS1 + 1) ||
	    was_sent (VAR_SET_LFA) || was_sent (VAR_LFA_ON1) || was_sent (VAR_MTR_ACC0))
	{
		fputs ("FAIL LFB publishes its own variables\n", out);
		failures++;
	}

	loads[1] = 0;
	msg.variable = VAR_SET_LFA;
	msg.value = 3;
	message (&modules[1], SET_VAR, &msg);
	msg.variable = VAR_LFA_PAUSE;
	msg.value = 1;
	message (&modules[1], SET_VAR, &msg);
	if (loads[1] != 0 || states[1].pause)
	{
		fputs ("FAIL LFB reacts to LFA variables\n", out);
		failures++;
	}
	msg.variable = VAR_SET_LFB;
	msg.value = 4;
	message (&modules[1], SET_VAR, &msg);
	msg.variable = VAR_LFB_PAUSE;
	message (&modules[1], SET_VAR, &msg);
	msg.variable = VAR_LFB_ON1 + 2;
	msg.value = 0;
	states[1].quelle[2].an = 1;
	message (&modules[1], SET_VAR, &msg);
	if (loads[1] != 1 || last_loaded[1] != 4 || !states[1].pause || states[1].quelle[2].an)
	{
		fputs ("FAIL LFB variable handling\n", out);
		failures++;
	}

	if (VAR_LFB_VORZUR0 < VAR_ED4_PLAY || VAR_LFB_VORZUR0 + MAXSIGNALS > MAXSYSVARS ||
	    VAR_LFB_PANBREITE1 != VAR_LFB_ZOOM0 + MAXSIGNALS + 4)
	{
		fputs ("FAIL LFB variable layout\n", out);
		failures++;
	}
	return failures;
}
