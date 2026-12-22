#include "import.h"
#include "global.h"
#include "resource.h"
#include "xrsrc.h"
#include "ec4_mod.rsh"
#include "ec4_mod.rh"
#include "ed4_props.h"

GLOBAL OBJECT *ed4_property_tree (VOID)
{
	static BOOLEAN fixed;
	WORD i;
	if (!fixed)
	{
		for (i = 0; i < NUM_OBS; i++) xrsrc_obfix (&rs_object[i], 0);
		fixed = TRUE;
	}
	return rs_trindex[EC4_CUE];
}
