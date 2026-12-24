#include "../src/import.h"
#include <mint/cookie.h>

static int test_window_getcookie (long name, long *value);
#define Getcookie test_window_getcookie
#include "../src/windows.c"
#undef Getcookie

static long cookie_name;
static BOOLEAN simulate_cookie;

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
	return failures;
}
