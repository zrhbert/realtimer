#define update_var test_mtr_update_var
#include "../src/mtr.c"

static LONG published[MAXSIGNALS];
static int publication_count;

VOID test_mtr_update_var (RTMCLASSP module, UWORD variable, LONG value, BOOL resend)
{
	if (variable >= VAR_MTR_ON0 && variable < VAR_MTR_ON0 + MAXSIGNALS)
	{
		published[variable - VAR_MTR_ON0] = value;
		publication_count++;
	}
}

int test_mtr (FILE *out)
{
	STATUS state = {0};
	SETUP setup = {0};
	EDIT actual = {0};
	RTMCLASS module = {0};
	MSG_SET_VAR msg = {0};
	int failures = 0;

	module.status = &state;
	module.actual = &actual;
	actual.setup = &setup;
	setup.single[0].richtung = MTR_UHRZ;
	setup.single[1].richtung = MTR_STOP;
	state.status[0].pause = TRUE;
	send_messages (&module);
	if (publication_count != MAXSIGNALS || published[0] || published[1])
	{
		fputs ("FAIL MTR publishes ON only for an unpaused moving signal\n", out);
		failures++;
	}
	msg.variable = VAR_MTR_ON0;
	msg.value = TRUE;
	message (&module, SET_VAR, &msg);
	if (state.status[0].pause)
	{
		fputs ("FAIL MTR ON leaves the signal paused\n", out);
		failures++;
	}
	publication_count = 0;
	send_messages (&module);
	if (publication_count != MAXSIGNALS || !published[0] || published[1])
	{
		fputs ("FAIL MTR ON publishes the moving signal without pausing it\n", out);
		failures++;
	}
	msg.value = FALSE;
	message (&module, SET_VAR, &msg);
	if (!state.status[0].pause)
	{
		fputs ("FAIL MTR OFF does not pause the signal\n", out);
		failures++;
	}
	return failures;
}
