/*****************************************************************************/
/*                                                                           */
/* Modul: INIT_RTM.C                                                         */
/* Datum: 04.03.95                                                           */
/*                                                                           */
/* Objekt-Initialisierung für Realtimer                                      */
/*                                                                           */
/*****************************************************************************/

#include "import.h"
#include "global.h"
#include "windows.h"
#include "desktop.h"
#include "dialog.h"
#include "initerm.h"						/* wegen alert_msgs */
#include "errors.h"

#if INCLUDE_RTM_BASE_MODULES
#include "realtim5.h"
#include "realtspc.h"
#include <msh_unit.h>					/* Deklarationen für MidiShare */

#include "var.h"
#include "msh.h"
#endif /* INCLUDE_RTM_BASE_MODULES */

#if INCLUDE_RTM_OPT_MODULES
#include "a3d.h"
#include "cmi.h"
#include "cmo.h"
#include "ed4.h"
#include "ec4.h"
#include "eff.h"
#include "gen.h"
#include "gmi.h"
#include "koo.h"
#include "lfo.h"
#include "maa.h"
#include "mae.h"
#include "man.h"
#include "mtr.h"
#include "par.h"
#include "puf.h"
#include "spg.h"
#include "spo.h"
#include "sps.h"
#include "syn.h"
#endif /* INCLUDE_RTM_OPT_MODULES */

#if INCLUDE_RTM_UNUSED_MODULES
#include "big.h"
#include "ed4.h"
#include "pow.h"
#endif /* INCLUDE_RTM_UNUSED_MODULES */

#if INCLUDE_RTM_BASE_MODULES
#include "tra.h"
#include "objects.h"

#include "export.h"
#include "init_obj.h"
#endif /* INCLUDE_RTM_BASE_MODULES */

/****** TYPES ****************************************************************/
typedef struct setup
{
	VOID *dummy;
} SETUP;				/* Dummy Definition */

typedef struct status
{
	VOID *dummy;
} STATUS;			/* Dummy Definition */

/*****************************************************************************/
/* Initialisierung für alle Module                                           */
/*****************************************************************************/

GLOBAL BOOLEAN init_modules (VOID)

{	
	BOOLEAN ok = TRUE;

#if INCLUDE_RTM_BASE_MODULES

	WORD i;
	STR128 s;
	RTMCLASSP module;

	strcpy (setup_path,		"SETUPS\\");
	strcpy (import_path, 	"IMPORT\\");
	strcpy (export_path, 	"EXPORT\\");
	strcpy (sysdata_path,	"SYSDATA\\");
	strcpy (midishare_path,	"MIDSHARE\\");
	strcpy (info_path,		"INFOS\\");

	/* Pfade Initialisieren */
	strcpy (s, app_path);
	strcat (s, setup_path);
	strcpy (setup_path, s);

	strcpy (s, app_path);
	strcat (s, import_path);
	strcpy (import_path, s);

	strcpy (s, app_path);
	strcat (s, export_path);
	strcpy (export_path, s);

	strcpy (s, app_path);
	strcat (s, sysdata_path);
	strcpy (sysdata_path, s);

	strcpy (s, app_path);
	strcat (s, midishare_path);
	strcpy (midishare_path, s);

	strcpy (s, app_path);
	strcat (s, info_path);
	strcpy (info_path, s);
	
	rtmmodules = NULL;                     /* Kein Modulkeller */
	rtmmrec    = NULL;                     /* Keine Module */
	
	max_rtmmodules = 50;

	rtmmodules = (RTMCLASSP *)mem_alloc ((LONG)max_rtmmodules * sizeof (RTMCLASSP));
	mem_lset(rtmmodules, 0, (max_rtmmodules * sizeof (RTMCLASSP)));

	rtmmrec = (RTMCLASSP)mem_alloc ((LONG)max_rtmmodules * sizeof (RTMCLASS));
	mem_lset(rtmmrec, 0, (max_rtmmodules * sizeof (RTMCLASS)));

	begin_init_progress (2 + (INCLUDE_RTM_OPT_MODULES ? 20 : 0) +
	                     (INCLUDE_RTM_UNUSED_MODULES ? 1 : 0));
    if(&init_msh) ok &= init_msh ();		/* Initialisiere MSH */
	
	/* VAR als erstes Modul Initialisieren, wg. msg. */
    if(&init_var) ok &= init_var ();		/* Initialisiere var */



    /*	Abgeschaltete Module */
#if INCLUDE_RTM_OPT_MODULES
    if(init_eff) ok &= init_eff ();		/* Initialisiere eff */
	if(init_maa) ok &= init_maa ();		/* Initialisiere maa */


    if(&init_a3d) ok &= init_a3d ();		/* Initialisiere 3D-Anzeige */



    if(&init_cmi) ok &= init_cmi ();		/* Initialisiere cmi */
    if(&init_cmo) ok &= init_cmo ();		/* Initialisiere cmo */
    if(&init_ed4) ok &= init_ed4 ();		/* Initialisiere ED4 */
    if(&init_ec4) ok &= init_ec4 ();		/* Initialisiere EC4 */
    if(&init_gen) ok &= init_gen ();		/* Initialisiere gen */
    if(&init_gmi) ok &= init_gmi ();		/* Initialisiere gen */

    if(&init_koo) ok &= init_koo ();		/* Initialisiere koo */

	if(init_mae) ok &= init_mae ();		/* Initialisiere mae */

    if(&init_mtr) ok &= init_mtr ();		/* Initialisiere mtr */


    if(&init_par) ok &= init_par ();		/* Initialisiere par */
    if(&init_spg) ok &= init_spg ();		/* Initialisiere spg */
    if(&init_spo) ok &= init_spo ();		/* Initialisiere spo */
    if(&init_sps) ok &= init_sps ();		/* Initialisiere sps */


/* LFO muss im MAN-Standard-Setup hinten an liegen */
    if(&init_lfo) ok &= init_lfo ();		/* Initialisiere lfo */

    if(&init_syn) ok &= init_syn ();		/* Initialisiere syn */

/* MAN als letztes initialisieren, braucht Obj-Infos der anderen Module */
    if(&init_man) ok &= init_man ();		/* Initialisiere man */
#endif /* INCLUDE_RTM_OPT_MODULES */

#if INCLUDE_RTM_UNUSED_MODULES
	if(init_pow) ok &= init_pow ();		/* Initialisiere pow */
#endif /* INCLUDE_RTM_UNUSED_MODULES */

/* Ganz zum Schluß die MidiShare-Applikationen */
    if(&init_tra) ok &= init_tra ();		/* Initialisiere tra */

	#if INCLUDE_RTM_OPT_MODULES
	if(&init_puf) ok &= init_puf ();		/* Initialisiere puf */
#endif /* INCLUDE_RTM_OPT_MODULES */


	for (i = 0; i < max_rtmmodules; i++)         	/* Untersuche alle Module */
	{
		module = rtmmodules [i];
		if (module)								/* Modul vorhanden? */
		{
			copy_icon (&desktop[module->icon_position], module->icon);
		} /* if */
	} /* for */
#endif /* INCLUDE_RTM_BASE_MODULES */

	/* Status-Fenster ("Initialisierung ...") schliessen: jedes Modul
		aktualisiert es waehrend seiner Initialisierung, aber nach dem
		letzten Modul blieb es offen stehen. close_daktstat() laesst es
		noch 300 ms stehen und schliesst dann ueber den Fenster-Timer. */
	finish_init_progress ();

	return (ok);
	
} /* init_modules */
