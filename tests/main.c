#include <stdio.h>

int test_global (FILE *out);
int test_var (FILE *out);
int test_puf (FILE *out);
int test_puf_timeline_render (FILE *out);
int test_tra (FILE *out);
int test_a3d (FILE *out);
int test_cmi (FILE *out);
int test_lfo (FILE *out);
int test_mtr (FILE *out);
int test_objects (FILE *out);
int test_setup_actions (FILE *out);
int test_setup_files (FILE *out);
int test_setup_positions (FILE *out);
int test_saved_window_limit (FILE *out);
int test_cmo (FILE *out);
int test_dispobj (FILE *out);
int test_frame (FILE *out);
int test_menu (FILE *out);
int test_help (FILE *out);
int test_midikern (FILE *out);
int test_ed4 (FILE *out);
int test_ec4 (FILE *out);
int test_win (FILE *out);
int test_window_limit (FILE *out);
int test_koo (FILE *out);
int test_man (FILE *out);

int main (void)
{
	FILE *out = fopen ("RESULT.TXT", "w");
	int failures;

	if (!out) return 1;
	failures = test_global (out);
	failures += test_var (out);
	failures += test_puf (out);
	failures += test_tra (out);
	failures += test_a3d (out);
	failures += test_cmi (out);
	failures += test_lfo (out);
	failures += test_mtr (out);
	failures += test_objects (out);
	failures += test_setup_actions (out);
	failures += test_setup_files (out);
	failures += test_setup_positions (out);
	failures += test_saved_window_limit (out);
	failures += test_cmo (out);
	failures += test_dispobj (out);
	failures += test_frame (out);
	/* test_dispobj initializes the shared 3D forms. */
	failures += test_puf_timeline_render (out);
	failures += test_menu (out);
	failures += test_help (out);
	failures += test_midikern (out);
	failures += test_ed4 (out);
	failures += test_ec4 (out);
	failures += test_win (out);
	failures += test_window_limit (out);
	failures += test_koo (out);
	failures += test_man (out);
	fprintf (out, "RESULT %d\n", failures);
	if (fclose (out) != 0) return 1;
	return failures ? 1 : 0;
}
