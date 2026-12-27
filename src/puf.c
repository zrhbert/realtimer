/*****************************************************************************/
/*                                                                           */
/* Modul: PUF.C                                                              */
/*                                                                           */
/* Puffersequencer für RTM                                                   */
/*                                                                           */
/*****************************************************************************/
#define PUFVERSION "V 1.12"
#define PUFDATE "19.02.95"

/*****************************************************************************
V 1.13
- Umstellung auf RTM_POSIT etc., 19.02.95
- ClickSetupField eingebaut, 30.01.95
- Bug in find_event beseitigt, 08.01.95
- Speicherverwaltung bereinigt, 04.01.95
V 1.12 20.12.94
- in send_event Bug in midi-key berechnung korrigiert
- create_puf in create umbenannt
V 1.11 18.11.94
- OUTPUT FALSE
- ret in send_event beseitigt
V 1.10 23.07.94
- Window-Breite und Höhe standardmäßig kleiner
V 1.09 15.07.94
- load_create_infos und instance_count eingebaut
- storing of Koordinates in VAR
- send_event sends VAR's now
- send_event prepared for OUTPUT module
V 1.08
- mem_free ausgebaut in destroy_mod
- MIDI-Ausgabe angeschaltet
- MS-Namen auf TRA geändert
- Update-Zeit-Messung eingebaut
- PUFEVP in REALTSPC.H ausgelagert, wg. PUF-BIG Übertragung
- Bug in Window-Timer beseitigt
V 1.07
- ifdef TEST eingebaut
V 1.06
- ch_channels und ports aus dem Status herausgenommen
- msh_available eingebaut
- set_event_puf und get_event_puf repariert
- play_task_puf erweitert auf Flags-Verwendung
- try_all_connect eingebaut
V 1.05
- MODULE_OTHER für setup
- Umbau auf Modul-Zeiger im status
- destroy_mod eingebaut
- Umbau auf create_window_obj
V 1.04
- Abmelden alter MS-Applikationen
- PUF-Setup open jetzt immer mit define_setup
V 1.03
- Anpassung auf neue RTMCLASS-Struktur
- set_daktstat bei Verkettung von PUF-Events
V 1.02
- Aufnahmeverhinderung bei Header-Event
- Midi-Ausgabe repariert
V 1.01
- doppelte add_rcv für VAR_SET_REC entfernt
- erlauben von Spur 1 .. 64 bei Midi-Out
V 1.00, 17.04.93
- Synchronisation an/aus eingebaut
- Midi-Ausgabe auf Midi-Share eingebaut
- Berücksichtigung von CMI Port und Channel
- note_off in status eingesetzt
- Fehler in send_messages() beseitigt
*****************************************************************************/
#ifndef XRSC_CREATE
/*#define XRSC_CREATE 1 */                    /* X-Resource-File im Code */
#endif

#include "import.h"
#include "global.h"
#include "windows.h"
#include "xrsrc.h"
#include "time.h"
#include <errno.h>

#include "realtim5.h"
#include "puf_mod.h"
#include "realtspc.h"
#include "man.h"
#include "tra.h"
#include "gen.h"
#include "var.h"

#include "errors.h"
#include "desktop.h"
#include "dialog.h"
#include "resource.h"

#include "objects.h"
#include "dispobj.h"

#include "msh_unit.h"
#include "msh.h"

#include "export.h"
#include "puf.h"
#include "frame.h"

#ifndef v_pline
#define v_pline frame_v_pline
#endif
#ifndef vsf_color
#define vsf_color frame_vsf_color
#endif
#ifndef vswr_mode
#define vswr_mode frame_vswr_mode
#endif
#ifndef v_gtext
#define v_gtext frame_v_gtext
#endif

#if XRSC_CREATE
#include "puf_mod.rsh"
#include "puf_mod.rh"
#endif
/****** DEFINES **************************************************************/

#define KIND   (NAME|CLOSER|FULLER|MOVER|SIZER|UPARROW|DNARROW|VSLIDE|LFARROW|RTARROW|HSLIDE)
#define FLAGS  (WI_RESIDENT|WI_NOSCROLL)
#define XFAC   1
#define YFAC   1
#define XUNITS 16
#define YUNITS 16
#define INITX  ( 2 * gl_wbox)          /* X-Anfangsposition */
#define INITY  ( 6 * gl_hbox)          /* Y-Anfangsposition */
#define INITW  (desk.w - 4 * gl_wbox)
#define INITH  (desk.h - 8 * gl_hbox)
#define PUF_FIXED_WIDTH (64 + 9 * gl_wchar)
#define PUF_HEADER_HEIGHT (gl_hchar + 6)
#define PUF_LANE_HEIGHT ((gl_hchar + 4 > 18 && !puf_small_font) ? gl_hchar + 4 : 18)
#define PUF_PLOT_ROWS 16
#define PUF_TRACK_HEIGHT (4 * PUF_LANE_HEIGHT + 8)
#define PUF_CUBE_SIZE 48
#define PUF_DEFAULT_ZOOM 1
#define PUF_DEFAULT_HEIGHT 18
#define PUF_MIN_HEIGHT 10
#define PUF_MAX_HEIGHT 64
#define MILLI  100							/* Millisekunden für Zeitablauf */
#define MAX_DTASKS_PER_TIMER 32				/* Delayed-Tasks pro Timer-Aufruf */
#define PUF_RSC_NAME "PUF_MOD.RSC"		/* Name der Resource-Datei */
#define MAXSETUPS 20l						/* Anzahl der PUF-Setups */
enum REIHENFOLGE {RSIGNALE, RKOOR};		/* Anzeige-Reihenfolge */

enum DTaskTypes {PUFDTaskReset, PUFDTaskPrecalc, PUFDTaskBufferFull};	/* Delayed Task Typen */
LOCAL BOOLEAN puf_small_font;

PRIVATE WORD puf_min_height (VOID)
{
	return puf_small_font ? PUF_MIN_HEIGHT : max (PUF_MIN_HEIGHT, gl_hchar + 4);
}

/* Umwandlung von interner Koordinatendarstellung auf Midi-Format */
#define INTERN_TO_MIDI(koor) 64 + koor

#define NO_REFNUM		-1

/****** TYPES ****************************************************************/

typedef	struct status *STAT_P;

typedef	struct status
{
	BOOLEAN	precalc_pending;	/* Vorausberechnung im Hauptprogramm nachholen (statt MidiDTask) */
	UINT	play			: 1	;	/* PLAY gedrückt */
	UINT	record		: 1	;	/* RTM Record an/aus */
	UINT	puf_record	: 1	;	/* PUF Record an/aus */
	UINT	cycle			: 1	;	/* Cycle-Modus an/aus*/
	UINT	sync			: 1	;	/* synchron mitlaufen */
	UINT	note_off		: 1	;	/* Note-Off Events schicken */
	LONG	leftloc;					/* Linker Locator */
	LONG	rightloc;				/* Rechter Locator */
	LONG	posit;					/* SMPTE Zeit	*/
	WORD	timeline_zoom;
	WORD	timeline_lane_height;
	WORD	timeline_signals, timeline_lanes;
	BOOLEAN	timeline_configured;
	LONG	timeline_last_pos;
	BOOLEAN	timeline_last_valid;
	LONG	timeline_render_pos;
	LONG	timeline_render_value_pos;
	BOOLEAN	timeline_render_locked;
	BOOLEAN	timeline_cube_update;
	KOOR_ALL timeline_last_values;
	KOOR_ALL timeline_render_values;
	LONG	timeline_record_pos;
	BOOLEAN	timeline_record_valid;
	BOOLEAN	buffer_ready, buffer_dirty;
	STR128	buffer_file;
	WORD tempo;
	ULONG play_generation;
	DISPOBJP	timeline_cube;
	DISPOBJP	timeline_text[MAXSIGNALS][4];
	WORD	timeline_cube_work;
	WORD	timeline_font, timeline_font_height, timeline_font_width;
	LONG	timeline_sel_start, timeline_sel_end;
	WORD	timeline_sel_first, timeline_sel_last;
	BOOLEAN	timeline_selected;
	BOOLEAN	timeline_sel_all;
	LONG	timeline_cursor_drawn;
	BOOLEAN	timeline_cursor_valid;
	BOOLEAN	new;					/* Koordinaten neu ausgeben */
	BOOLEAN	zeitl;				/* Zeitlupe */
	BOOLEAN	pause;				/* Pause: Sequencer anhalten */
	PUFEVP	header;				/* Kopf für Event-Liste */
	PUFEVP	locator[10];		/* Locators */
	ULONG		max_events;			/* Maximale Event-Anzahl */
	PUF_INF		tmp_event;		/* Temporärer Event für play_task */
	KOOR_ALL		tmp_koors;		/*     "      Koordinaten */	
	TRACK_ALL	tmp_tracks;		/*     "      Tracks */
	VOL_ALL		tmp_vols;		/*     "      BIG-Volumes */
	TFilter	filter;				/* Midi-In-Filter	*/
	RTMCLASSP	manmodule,		/* Zugehöriges MAN-Modul */
					tramodule,		/* Zugehöriges TRA-Modul */
					varmodule;		/* Zugehöriges VAR-Modul */
	PUFEVP		events_p;		/* Merker für Speicherfreigabe */
	KOOR_ALL		*koors_p;		/* Merker für Speicherfreigabe */	
	TRACK_ALL	*tracks_p;		/* Merker für Speicherfreigabe */
	VOL_ALL		*vols_p;			/* Merker für Speicherfreigabe */
	clock_t		start_cl,		/* Messung: Interrupt-Start */
 					stop_cl,			/* 			Interrupt-Ende */
					last_update;	/* Messung für Intervalldauer für Fenster-Update */
} STATUS;

typedef	struct setup
{
	/* Signal Record/Play Parameter */
	BOOLEAN	rec_an[MAXSIGNALS];		/* Aufnahme an/aus */
	BOOLEAN	rec_x[MAXSIGNALS];		/* Aufnahme X-Koor */
	BOOLEAN	rec_y[MAXSIGNALS];		/* Aufnahme Y-Koor */
	BOOLEAN	rec_z[MAXSIGNALS];		/* Aufnahme Z-Koor */
	BOOLEAN	rec_vol[MAXSIGNALS];		/* Aufnahme Volume */
	BOOLEAN	rec_dub[MAXSIGNALS];		/* Overdub-Modus */
	/* Anzeige-Parameter */
	BOOLEAN	anz_an[MAXSIGNALS];	/* Anzeige für Signal x an*/
	BOOLEAN	anz_x;					/* Anzeige X-Koordinaten*/
	BOOLEAN	anz_y;					/* Anzeige Y-Koordinaten*/
	BOOLEAN	anz_z;					/* Anzeige Z-Koordinaten*/
	BOOLEAN	anz_vol;					/* Anzeige Volume */
	BOOLEAN	ausgabe[MAXSIGNALS];	/* Ausgabe */
	WORD		breite;					/* Breite eines Events */
	WORD		hoehe;					/* Höhe eines Feldes */
	WORD		reihenfolge;			/* nach Koordinaten oder nach Signalen sortiert */
} SETUP;

typedef struct setup *SET_P;

/*
PUF-Events liegen als zyklische, doppelt verkettete Liste mit Kopf
im Speicher. Jeder Event trägt einen Zeiger auf den nächsten und
den vorherigen Event. Der Kopf zeigt auf den ersten Ev.. Der letzte
Ev. zeigt wieder auf den Kopf.
*/
/****** VARIABLES ************************************************************/
PRIVATE WORD	puf_rsc_hdr;					/* Zeigerstruktur für RSC-Datei */
PRIVATE WORD	*puf_rsc_ptr = &puf_rsc_hdr;		/* Zeigerstruktur für RSC-Datei */
PRIVATE OBJECT *puf_setup;
PRIVATE OBJECT *puf_shelp;
PRIVATE OBJECT *puf_help;
PRIVATE OBJECT *puf_desk;
PRIVATE OBJECT *puf_menu;
PRIVATE OBJECT *puf_text;
PRIVATE OBJECT *puf_info;

PRIVATE WORD		instance_count = 0;			/* Anzahl der Instanzen */
PRIVATE CONST WORD max_instances = 1;			/* Max Anzahl Instanzen */
PRIVATE CONST STRING module_name = "PUF";		/* Name, für Extension etc. */

PRIVATE RTMCLASSP	modulep[MAXMSAPPLS];			/* Zeiger auf Modul-Strukturen */
/* +1: instance_count is 1-based here (see init_midishare/destroy_mod), so
   indices 1..max_instances are used, requiring max_instances+1 slots */
PRIVATE WORD		refNums[2];						/* Referenznummern */

PRIVATE	PUF_INF		tmp_event;
PRIVATE	KOOR_ALL		tmp_koors;			/* Koordinaten-Struktur */
PRIVATE	TRACK_ALL	tmp_tracks;			/* Spur-Zuweisung */
PRIVATE	VOL_ALL		tmp_volumes;		/* General-Volume aus BIG */

/****** FUNCTIONS ************************************************************/

/* MidiShare Funktionen */
MSH_RCVALARM_PROTO (receive_evts_puf);
MSH_TASK_PROTO (play_task_puf);
MSH_TASK_PROTO (delayed_task_puf);
PRIVATE VOID		InstallFilter				_((SHORT refNum));

/* Interne PUF-Funktionen */
PRIVATE VOID	dsetup				_((WINDOWP refwindow));
PRIVATE VOID	click_setup			_((WINDOWP window, MKINFO *mk));
PRIVATE RTMCLASSP define_setup	_((WINDOWP window, RTMCLASSP refmodule));
PRIVATE VOID 	position				_((RTMCLASSP module, LONG smpte));

PRIVATE VOID	start_record 		_((RTMCLASSP module));
PRIVATE VOID	tempo_up				_((RTMCLASSP module));
PRIVATE VOID	tempo_down			_((RTMCLASSP module));
PRIVATE VOID timeline_delete_selection (WINDOWP window, BOOLEAN all, BOOLEAN from_position);
PRIVATE VOID timeline_apply_setup (RTMCLASSP module);
PRIVATE VOID timeline_extent (WINDOWP window, STAT_P status);
PRIVATE PUFEVP	find_event			_((RTMCLASSP module, LONG smpte));
PRIVATE BOOLEAN midi_out_puf		_((RTMCLASSP module, PUF_INF *akt, PUF_INF *alt, BOOLEAN force));
PRIVATE BOOLEAN send_event			_((RTMCLASSP module, INT miditrack, INT vel));
PRIVATE BOOLEAN send_stop 			_((RTMCLASSP module));
PRIVATE VOID	init_messages 		_((RTMCLASSP module));
PRIVATE VOID	init_standard 		_((RTMCLASSP module));
PRIVATE BOOLEAN	init_events 		_((RTMCLASSP module));
PRIVATE SHORT	init_midishare 	_((VOID));

PRIVATE BOOL RemoveEvent (PUFEVP event);
PRIVATE PUFEVP CreateEvent (VOID);
PRIVATE VOID DestroyEvent (PUFEVP event);
PRIVATE BOOL InsertEvent (PUFEVP prev, PUFEVP event);
PRIVATE BOOL RemoveEvent (PUFEVP event);
PRIVATE PUFEVP NextEvent (PUFEVP event);
PRIVATE PUFEVP PrevEvent (PUFEVP event);

PRIVATE BOOLEAN init_rsc			_((VOID));
PRIVATE BOOLEAN term_rsc			_((VOID));

enum { PUF_BUFFER_OK, PUF_BUFFER_MISSING, PUF_BUFFER_IO, PUF_BUFFER_FORMAT, PUF_BUFFER_CAPACITY };
#define PUF_BUFFER_HEADER 16
#define PUF_BUFFER_RECORD (MAXSIGNALS * 12)

PRIVATE BOOLEAN buffer_auto_filename (STR128 filename)
{
	if (strlen (info_path) + sizeof ("PUF.PFB") > sizeof (STR128)) return FALSE;
	sprintf (filename, "%sPUF.PFB", info_path);
	return TRUE;
}

PRIVATE VOID buffer_put16 (UBYTE *data, WORD value)
{
	data[0] = (UBYTE)((UWORD)value >> 8); data[1] = (UBYTE)value;
}

PRIVATE VOID buffer_put32 (UBYTE *data, LONG value)
{
	buffer_put16 (data, (WORD)((ULONG)value >> 16));
	buffer_put16 (data + 2, (WORD)value);
}

PRIVATE WORD buffer_get16 (CONST UBYTE *data)
{
	return (WORD)((UWORD)data[0] << 8 | data[1]);
}

PRIVATE LONG buffer_get32 (CONST UBYTE *data)
{
	return (LONG)(((ULONG)(UWORD)buffer_get16 (data) << 16) | (UWORD)buffer_get16 (data + 2));
}

PRIVATE BOOLEAN buffer_event_empty (STAT_P status, LONG index)
{
	WORD signal;
	for (signal = 0; signal < MAXSIGNALS; signal++)
	{
		KOOR_SINGLE *value = &status->koors_p[index].koor[signal];
		if (value->koor.x || value->koor.y || value->koor.z || value->volume ||
		    status->tracks_p[index].track[signal] || status->vols_p[index].volume[signal])
			return FALSE;
	}
	return TRUE;
}

PRIVATE LONG buffer_count (STAT_P status)
{
	LONG index = status->max_events;
	while (index > 0 && buffer_event_empty (status, index)) index--;
	return index;
}

PRIVATE VOID buffer_encode (STAT_P status, LONG index, UBYTE *data)
{
	WORD signal;
	for (signal = 0; signal < MAXSIGNALS; signal++, data += 12)
	{
		KOOR_SINGLE *value = &status->koors_p[index].koor[signal];
		buffer_put16 (data, value->koor.x);
		buffer_put16 (data + 2, value->koor.y);
		buffer_put16 (data + 4, value->koor.z);
		buffer_put16 (data + 6, value->volume);
		buffer_put16 (data + 8, status->tracks_p[index].track[signal]);
		buffer_put16 (data + 10, status->vols_p[index].volume[signal]);
	}
}

PRIVATE VOID buffer_decode (STAT_P status, LONG index, CONST UBYTE *data)
{
	WORD signal;
	for (signal = 0; signal < MAXSIGNALS; signal++, data += 12)
	{
		KOOR_SINGLE *value = &status->koors_p[index].koor[signal];
		value->koor.x = (BYTE)buffer_get16 (data);
		value->koor.y = (BYTE)buffer_get16 (data + 2);
		value->koor.z = (BYTE)buffer_get16 (data + 4);
		value->volume = (UBYTE)buffer_get16 (data + 6);
		status->tracks_p[index].track[signal] = buffer_get16 (data + 8);
		status->vols_p[index].volume[signal] = buffer_get16 (data + 10);
	}
}

PRIVATE WORD buffer_write (STAT_P status, CONST CHAR *filename)
{
	STR128 temporary;
	UBYTE header[PUF_BUFFER_HEADER] = {'P','F','B','1'}, record[PUF_BUFFER_RECORD];
	LONG index, count;
	FILE *file;
	BOOLEAN ok = TRUE;
	if (!status->koors_p || !status->tracks_p || !status->vols_p) return PUF_BUFFER_IO;
	if (!file_sibling (filename, temporary, sizeof (temporary), ".TMP")) return PUF_BUFFER_IO;
	file = fopen (temporary, "wb");
	if (!file) return PUF_BUFFER_IO;
	count = buffer_count (status);
	buffer_put32 (header + 4, QUANT);
	buffer_put32 (header + 8, count);
	buffer_put16 (header + 12, MAXSIGNALS);
	if (fwrite (header, 1, sizeof (header), file) != sizeof (header)) ok = FALSE;
	for (index = 1; ok && index <= count; index++)
	{
		buffer_encode (status, index, record);
		if (fwrite (record, 1, sizeof (record), file) != sizeof (record)) ok = FALSE;
	}
	if (fclose (file) != 0) ok = FALSE;
	if (ok) ok = replace_file (filename, temporary);
	if (!ok) remove (temporary);
	return ok ? PUF_BUFFER_OK : PUF_BUFFER_IO;
}

PRIVATE WORD buffer_read (STAT_P status, CONST CHAR *filename, LONG *count)
{
	UBYTE header[PUF_BUFFER_HEADER], record[PUF_BUFFER_RECORD];
	LONG index, length;
	FILE *file;
	WORD result = PUF_BUFFER_OK;
	*count = 0;
	if (!status->koors_p || !status->tracks_p || !status->vols_p) return PUF_BUFFER_IO;
	file = fopen (filename, "rb");
	if (!file) return errno == ENOENT ? PUF_BUFFER_MISSING : PUF_BUFFER_IO;
	if (fread (header, 1, sizeof (header), file) != sizeof (header))
		{ result = ferror (file) ? PUF_BUFFER_IO : PUF_BUFFER_FORMAT; goto done; }
	if (memcmp (header, "PFB1", 4) || buffer_get32 (header + 4) != QUANT ||
	    buffer_get16 (header + 12) != MAXSIGNALS || buffer_get16 (header + 14) != 0)
		{ result = PUF_BUFFER_FORMAT; goto done; }
	length = buffer_get32 (header + 8);
	*count = length;
	if (length < 0 || length > 3600L * 1000L / QUANT)
		{ result = PUF_BUFFER_FORMAT; goto done; }
	if (length > (LONG)status->max_events) { result = PUF_BUFFER_CAPACITY; goto done; }
	for (index = 1; index <= length; index++)
		if (fread (record, 1, sizeof (record), file) != sizeof (record))
			{ result = ferror (file) ? PUF_BUFFER_IO : PUF_BUFFER_FORMAT; goto done; }
	if (fgetc (file) != EOF) { result = PUF_BUFFER_FORMAT; goto done; }
	if (ferror (file) || fseek (file, PUF_BUFFER_HEADER, SEEK_SET) != 0)
		{ result = PUF_BUFFER_IO; goto done; }
	for (index = 1; index <= (LONG)status->max_events; index++)
	{
		if (index <= length)
		{
			if (fread (record, 1, sizeof (record), file) != sizeof (record))
				{ result = PUF_BUFFER_IO; goto done; }
			buffer_decode (status, index, record);
		}
		else
		{
			mem_set (&status->koors_p[index], 0, sizeof (KOOR_ALL));
			mem_set (&status->tracks_p[index], 0, sizeof (TRACK_ALL));
			mem_set (&status->vols_p[index], 0, sizeof (VOL_ALL));
		}
	}
	status->timeline_record_valid = FALSE;
	status->timeline_last_valid = FALSE;
	status->timeline_render_locked = FALSE;
	status->timeline_selected = FALSE;
	status->new = TRUE;
done:
	if (fclose (file) != 0 && result == PUF_BUFFER_OK) result = PUF_BUFFER_IO;
	return result;
}

PRIVATE VOID buffer_error (WORD result, LONG count, LONG capacity)
{
	LONGSTR message;
	if (result == PUF_BUFFER_CAPACITY)
		sprintf (message, "[1][PUF: Buffer file has %ld events;|only %ld fit in memory.][OK]", count, capacity);
	else if (result == PUF_BUFFER_FORMAT)
		strcpy (message, "[1][PUF: Invalid or unsupported buffer file.][OK]");
	else
		strcpy (message, "[1][PUF: Buffer file could not be read or written.][OK]");
	open_alert (message);
}

PRIVATE BOOLEAN buffer_auto_save (STAT_P status)
{
	STR128 filename;
	WORD result;
	if (!buffer_auto_filename (filename)) { buffer_error (PUF_BUFFER_IO, 0, 0); return FALSE; }
	result = buffer_write (status, filename);
	if (result != PUF_BUFFER_OK) { buffer_error (result, 0, 0); return FALSE; }
	return TRUE;
}

PRIVATE BOOLEAN buffer_save (STAT_P status, CONST CHAR *filename)
{
	STR128 automatic;
	WORD result = buffer_write (status, filename);
	if (result != PUF_BUFFER_OK) { buffer_error (result, 0, 0); return FALSE; }
	if (!buffer_auto_filename (automatic)) { buffer_error (PUF_BUFFER_IO, 0, 0); return FALSE; }
	if (strcmp (filename, automatic) != 0 && !buffer_auto_save (status)) return FALSE;
	strcpy (status->buffer_file, filename);
	status->buffer_dirty = FALSE;
	return TRUE;
}

PRIVATE BOOLEAN buffer_confirm (STAT_P status)
{
	WORD choice;
	if (!status->buffer_dirty) return TRUE;
	choice = open_alert ("[2][PUF: Buffer has unsaved changes.|Save, discard or cancel?][Save|Discard|Cancel][0|1|3|0][]");
	if (choice == 1)
	{
		if (status->buffer_file[0]) return buffer_save (status, status->buffer_file);
		if (!buffer_auto_save (status)) return FALSE;
		status->buffer_dirty = FALSE;
		return TRUE;
	}
	if (choice == 2) { status->buffer_dirty = FALSE; return TRUE; }
	return FALSE;
}

PRIVATE BOOLEAN buffer_select (STAT_P status, BOOLEAN save, STR128 filename)
{
	STR128 path;
	STRING name = "PUF.PFB";
	CHAR *dot, *base, *p;
	if (status->buffer_file[0])
		file_split (status->buffer_file, NULL, path, name, NULL);
	else
		strcpy (path, setup_path);
	if (!select_file (name, path, "*.PFB", save ? "PUF-Puffer speichern" : "PUF-Puffer laden", filename))
		return FALSE;
	base = filename;
	for (p = filename; *p; p++) if (*p == '\\' || *p == '/') base = p + 1;
	dot = strrchr (base, '.');
	if (save && !dot && strlen (filename) + 4 < sizeof (STR128)) strcat (filename, ".PFB");
	return TRUE;
}

PRIVATE BOOLEAN buffer_load (STAT_P status, CONST CHAR *filename)
{
	STR128 automatic;
	LONG count;
	WORD result = buffer_read (status, filename, &count);
	if (result != PUF_BUFFER_OK) { buffer_error (result, count, status->max_events); return FALSE; }
	if (!buffer_auto_filename (automatic)) { buffer_error (PUF_BUFFER_IO, 0, 0); return FALSE; }
	status->buffer_dirty = TRUE;
	if (strcmp (filename, automatic) != 0 && !buffer_auto_save (status)) return FALSE;
	strcpy (status->buffer_file, filename);
	status->buffer_dirty = FALSE;
	return TRUE;
}

GLOBAL BOOLEAN puf_quit_check (VOID)
{
	if (!puf_module || !puf_module->status || !puf_module->status->buffer_ready) return TRUE;
	return buffer_confirm (puf_module->status);
}

/*****************************************************************************/

MSH_RCVALARM_CALLBACK (receive_evts_puf, refNum)
{
	MidiEvPtr	event;
	LONG 			n;
	INT 			r;
	MidiEvPtr	myTask;
	RTMCLASSP	module = modulep[refNum], man = module->status->manmodule;
	STAT_P		status = module->status;
	WINDOWP		window = module->window;
	
	r = refNum;
	/* Bis die Warteschlange leer ist, nicht nach vorher gezaehlter Anzahl: der Alarm kann
	   waehrend MidiSendIm() erneut aufgerufen werden, dann stimmt der Zaehler nicht mehr
	   und MidiGetEv() liefert NULL. */
	while ((event = MidiGetEv (r)) != NULL)
	{
		switch (EvType(event))
		{
#if false
			case typeRTMPosit:
				if (status->sync)
				{
					status->posit 		= get_posit((MidiSTPtr)event);
					posit(module, status->posit);    /* find actual position */
					myTask = MidiDTask(delayed_task_puf, MidiGetTime(), refNum, (LONG)PUFDTaskReset, 0, 0);
					/*
					if (status->locator[0])						/* Position plausibel? */
						if (man>0)					/* MAN-Modul vorhanden ? */
							if (man->apply >0)	/* MAN apply-Funktion da? */
								(man->apply)(man, &(status->locator[0]->event)); /* Play this event */
					*/
					status->new	  = TRUE;
					window->milli = 1;
				} /* if */
				break;
			case typeRTMCont:
				if (status->sync)
				{
					status->posit 		= get_posit((MidiSTPtr)event);
					status->play = TRUE;
					myTask = MidiTask(play_task_puf, MidiGetTime() + TEMPO_INTERVAL(status->tempo ? status->tempo : TEMPO_DEFAULT),
					                  refNum, (LONG)status->play_generation, 0, 0);
					window->milli = 1;
					status->new	  = TRUE;
				} /* if */
				break;
			case typeRTMStop:
				if (status->sync)
				{
					myTask = MidiDTask(delayed_task_puf, MidiGetTime(), refNum, (LONG)PUFDTaskReset, 0, 0);
					/*
					if (man>0)						/* MAN-Modul vorhanden ? */
						if (man->reset >0)		/* MAN reset-Funktion da? */
							(man->reset)(man);
					*/
					status->posit 		= get_posit((MidiSTPtr)event);
					if (status->play) send_stop (module);
					status->play = FALSE;
					window->milli = 1;
					status->new	  = TRUE;
				} /* if */
				break;
#endif
			case typeRTMCycleSet:
				status->leftloc 		= get_cycle_start((MidiSTPtr)event);
				status->rightloc		= get_cycle_end((MidiSTPtr)event);
				window->milli = 1;
				break;
			case typeRTMCycleOnOff:
				status->cycle 			= (UWORD) get_cycle_on((MidiSTPtr)event);
				window->milli = 1;
				break;
			case typeRTMRecordOnOff:
				if (status->record != (status->sync && get_record_on((MidiSTPtr)event)))
					status->timeline_record_valid = FALSE;
				status->record 		= status->sync && get_record_on((MidiSTPtr)event);
				status->new	  = TRUE;
				window->milli = 1;
				break;
		} /* switch */
		MidiFreeEv (event);
	} /* for */
} /* receive_evts_puf */

PRIVATE VOID InstallFilter (SHORT refNum)
{
	RTMCLASSP	module = modulep[refNum];
	STAT_P		status = module->status;
	TFilter		*filter = &status->filter;

	register int i;

	/* Nur annehmen, was der Receive-Handler wirklich verarbeitet:
		alles andere (z.B. die MTC-QuarterFrames des Transports) wurde
		bisher kopiert, zugestellt und ungenutzt wieder verworfen. */
	for (i = 0; i<256; i++)
		AcceptBit(filter->port,i);		/* alle Ports */
	AcceptBit(filter->evType,typeRTMPosit);
	AcceptBit(filter->evType,typeRTMCont);
	AcceptBit(filter->evType,typeRTMStop);
	AcceptBit(filter->evType,typeRTMCycleSet);
	AcceptBit(filter->evType,typeRTMCycleOnOff);
	AcceptBit(filter->evType,typeRTMRecordOnOff);
											
	for (i = 0; i<16; i++)
		AcceptBit(filter->channel,i);	/* et sur tous les canaux Midi		*/
		
	MidiSetFilter( refNum, filter );   /* installe le filtre				*/
} /* InstallFilter */

PRIVATE	VOID start_record (RTMCLASSP module)
{
	STAT_P		status = module->status;
	SHORT			refNum = (SHORT)module->special;
	
	rtm_pos(refNum, 0L);
	send_variable(VAR_RECORD, TRUE);		/* RECORD  für alle Module */
} /* start_record */

/*****************************************************************************/

PRIVATE PUFEVP insert_ev_puf(PUFEVP location)
{
	PUFEVP	new_event;
	
	new_event = (PUFEVP) mem_alloc(sizeof(PUFEVENT));
	if(new_event)
	{
		mem_set(new_event, 0, (UWORD)sizeof(PUFEVENT));
	
		/* Event einklinken */
		new_event->prev	= location;
		new_event->next	= location->next;
		location->next		= new_event;
		(new_event->next)->prev	= new_event;
		
		return (new_event);
	} /* if */
	else
	{
   	hndl_alert (ERR_NOMEMORY);
   	return (FALSE);
   } /* else */

} /* insert_ev_puf */

MSH_TASK_CALLBACK (delayed_task_puf, date, refNum, a1, a2, a3)
{
	/* Wird aufgerufen, um nicht Echtzeitfähige Funktionen auszuführen */
	RTMCLASSP	module 	= modulep[refNum];
	WORD action = (WORD)a1;

	switch (action)
	{
		case PUFDTaskReset:
			module->reset (module);
			break;
		case PUFDTaskPrecalc:
			module->precalc (module);
			break;
		case PUFDTaskBufferFull:
			/* Puffer-Ende: Transport anhalten (haelt auch Record an, wie
				die Stop-Taste) und den Benutzer informieren. Laeuft im
				Hauptprogramm, deshalb sind send_variable und der Alert
				(AES) hier erlaubt. */
			send_variable (VAR_TRA_STOP, TRUE);
			hndl_alert (ERR_PUFFULL);
			break;
	} /* switch */
} /* delayed_task_puf */

MSH_TASK_CALLBACK (play_task_puf, date, refNum, a1, a2, a3)
{
	/* Wird soundso oft aufgerufen, um neue Daten in
		das Fenster einzublenden und neue Koordinaten zu berechnen und speichern */

	RTMCLASSP	module 	= modulep[refNum], man = module->status->manmodule;
	STAT_P		status 	= module->status;
	SET_P			akt 		= module->actual->setup;
	WINDOWP		window 	= module->window;
	PUFEVP		location, header = status->header, *locator = status->locator;
	REG KOOR_SINGLE	*koor, *ekoor;				/* Koordinaten-Struktur */
	REG TRACK_SINGLE	*track, *etrack;			/* Spur-Zuweisung */
	REG VOL_SINGLE		*volume, *evolume;		/* General-Volume aus BIG */
	REG WORD 	signal;
	PUF_INF		*event, *tmp = &module->status->tmp_event;
	MidiEvPtr	myTask;
    BOOLEAN		ret = FALSE,
					record 		= status->record,
					force			= status->new,
					*ausgabe		= akt->ausgabe,
					*rec_an 		= akt->rec_an,
					*rec_x 		= akt->rec_x,
					*rec_y 		= akt->rec_y,
					*rec_z 		= akt->rec_z,
					*rec_vol 	= akt->rec_vol,
					*rec_dub 	= akt->rec_dub;
	
#ifdef TEST
	/* Zeitmessung */
	status->start_cl = MidiGetTime();
#endif

	if (refNum > 0 && status->play)
	{
		if ((ULONG)a1 != status->play_generation) return;
		window->milli = 1; /* So bald wie möglich updaten */
	
		/* Wenn weiterhin aufgenommen/gespielt werden soll, 
			muß der Task wieder eingeklinkt werden */
		if (status->play)
		{
			/* Vor dem nächsten apply die Daten berechnen */
			status->precalc_pending = TRUE;	/* precalc() läuft in wi_timer_mod() im Hauptprogramm, nicht im Kernel-Kontext */
			myTask = MidiTask(play_task_puf, MidiGetTime() + TEMPO_INTERVAL(status->tempo ? status->tempo : TEMPO_DEFAULT),
			                  refNum, (LONG)status->play_generation, 0, 0);
		} /* if play */
		
		/* Zeit weiterzählen */
		status->posit += QUANT;

		/* Die aktuellen Koordinaten feststellen */
		location = locator[0];
		
		/* Zeiger auf nächsten Event setzen */
		if (location->next == header)
		{
			/* Kein Event mehr frei, evtl. vorne anfangen ... */
			if (status->cycle)
			{
				location = header->next;
			} /* if */
			else
			{
				rtm_stop(refNum, status->posit); /* ... oder anhalten */
				status->play = FALSE;	/* Puffer-Ende: selbst anhalten, da typeRTMStop-Handler deaktiviert ist */
				/* Transport-Stop und Alert im Hauptprogramm nachholen:
					hier (Interrupt) sind send_variable/AES nicht erlaubt */
				myTask = MidiDTask(delayed_task_puf, MidiGetTime(), refNum, (LONG)PUFDTaskBufferFull, 0, 0);
				if (module->window) module->window->milli = 1;
			}
		} /* if */
		else
		{
			/* Sonst: Locator auf nächsten Event setzen */
			locator[0] = location->next;	
		} /* else */
		
		/* Zeiger auf Event-Information holen */
		event 	= &location->event;
		ekoor		= event->koors->koor;
		etrack	= event->tracks->track;
		evolume	= event->volumes->volume;

		/* Zeiger auf temporären Event setzen */
		/* Zeiger setzen */		
		koor		= tmp->koors->koor;
		track 	= tmp->tracks->track;
		volume	= tmp->volumes->volume;
		
			
		/* Temporären Event aufbauen */
		for (signal = 0; signal < MAXSIGNALS; signal++)
		{
			/* Soll dieses Signal aufgenommen werden ? */
			if ( (!record && rec_an[signal]) || (record && ausgabe[signal] && rec_dub[signal]))
			{
				/* Aus Sequenzer holen und in tmp Event kopieren */
				koor[signal]		= ekoor[signal];
				track[signal]		= etrack[signal];
				volume[signal]		= evolume[signal];
			} /* if */
			else
			{
				/* Auf Standard-Wert setzen */
				koor[signal].koor.x = 0;
				koor[signal].koor.y = 0;
				koor[signal].koor.z = 0;
				koor[signal].volume = 127;
				track[signal] 	= signal;
				volume[signal] = 127;
			} /* else */
		} /* for */
	
	
		/* Modul-Manager aufrufen */
		
		if (man>0)					/* MAN-Modul vorhanden ? */
			if (man->apply >0)	/* MAN apply-Funktion da? */
				tmp = man->apply(man, tmp);	/* Werte werden verändert */

		if (location != header)
		{
			for (signal = 0; signal < MAXSIGNALS; signal++)
			{
				if (record && rec_an[signal] && ausgabe[signal])
				{
					KOOR_SINGLE *old = &ekoor[signal], *value = &koor[signal];
					if ((rec_x[signal] && old->koor.x != value->koor.x) ||
					    (rec_y[signal] && old->koor.y != value->koor.y) ||
					    (rec_z[signal] && old->koor.z != value->koor.z) ||
					    (rec_vol[signal] && old->volume != value->volume) ||
					    etrack[signal] != track[signal])
						status->buffer_dirty = TRUE;
					/* Werte aus Sequenzer kopieren */
					if (rec_x[signal])
						ekoor[signal].koor.x		= koor[signal].koor.x;
					if (rec_y[signal])
						ekoor[signal].koor.y		= koor[signal].koor.y;
					if (rec_z[signal])
						ekoor[signal].koor.z		= koor[signal].koor.z;
					if (rec_vol[signal])
						ekoor[signal].volume =  koor[signal].volume;
					etrack[signal]				= track[signal];
					/* evolume[signal]				= volume[signal]; */
				} /* if */
			} /* for */
			/* Midi-Ausgabe aufrufen mit altem und neuen Event */
			ret = midi_out_puf(module, event, &location->prev->event, force);
		} /* if */
		else	
		{
			mem_set (ekoor, 0, (UWORD) sizeof(KOOR_ALL));
			mem_set (etrack, 0, (UWORD) sizeof(TRACK_ALL));
			mem_set (evolume, 0, (UWORD) sizeof(VOL_ALL));
			/* Midi-Ausgabe aufrufen mit altem und neuen Event */
			ret = midi_out_puf(module, event, NULL, TRUE);
		} /* else */
		if (record)
		{
			status->timeline_record_pos = location - status->events_p;
			status->timeline_record_valid = TRUE;
		}
	} /* if */
	

	if (!ret)
	{
		/* hndl_alert_obj (module, ERR_MIDISHAREFULL); */
		status->play = FALSE;
	} /* if */
	
	window->milli = 1;
#ifdef TEST
	/* Zeitmessung */
	status->stop_cl = MidiGetTime();
#endif
} /* play_task_puf */

PRIVATE PUFEVP find_event (RTMCLASSP module, LONG smpte)
{
	/* Event zu einem SMPTE-Zeitpunkt finden */
	STAT_P		status = module->status;
	REG LONG		pos;
	REG PUFEVP	header = status->header, location = header;
	
	if(smpte <= status->max_events*QUANT)
	{
		/* Bei Null anfangen und vorfahren, bis Position erreicht. */
		for (pos = 0; pos<smpte; pos+= QUANT)
			location = location->next;
	} /* if */
	else
	{
		/* Letzte Position */
		location = header->prev;
	} /* if */
	return (location);
} /* find_event */

PRIVATE VOID position (RTMCLASSP module, LONG posit)
{
	/* Locator auf SMPTE-Zeit setzen */
	STAT_P		status = module->status;

	status->locator[0] = find_event(module, posit);
	status->timeline_record_valid = FALSE;
	status->new = TRUE;					/* Koor neu ausgeben */
	status->posit = posit;
} /* position */

/* Alte PUF-BIG-Routinen */
#if false
GLOBAL EVENT_INFO *get_event_puf(RTMCLASSP module, LONG smpte, EVENT_INFO *event)
{
	/* Koordinaten zu einem bestimmten Zeitpunkt abfragen */
	
	PUFEVP 	location = find_event(module, smpte);
	PUF_INF	*pevent = &location->event;
	UBYTE track = event->track;
	
	*event->koor_0 = pevent->koors->koor[track];		/* Daten hineinkopieren */
	*event->koor_1 = pevent->koors->koor[track+1];	/* Daten hineinkopieren */
	return (event);	/* Zeiger auf den Event zurückgeben */
} /* get_event_puf */

GLOBAL BOOLEAN set_event_puf (RTMCLASSP module, LONG smpte, EVENT_INFO *event)
{
	/* Koordinaten eines Zeipunktes setzen */
	
	PUFEVP	location =  find_event(module, smpte);
	PUF_INF	*pevent = &location->event;
	STAT_P	status = module->status;
	UBYTE 	track = event->track;
	
	if (location != status->header)
	{
		pevent->koors->koor[track]		= *event->koor_0; /* Koordinaten übernehmen */
		pevent->koors->koor[track+1]	= *event->koor_1; /* Koordinaten übernehmen */
		return (TRUE);		/* Hat geklappt! */
	} /* if */
	else
		return (FALSE);	/* Kein Event vorhanden für diesen Zeitpunkt */
} /* set_event_puf */
#endif


PUBLIC PUF_INF *apply	(RTMCLASSP module, PUF_INF *event)
{
	return event;
} /* apply */

PUBLIC VOID		reset	(RTMCLASSP module)
{
	RTMCLASSP man = module->status->manmodule;
	STAT_P	status = module->status;
#if 0 /* Disabled reset code */
	/* Zurücksetzen von Werten */
	if (man>0)					/* MAN-Modul vorhanden ? */
		if (man->reset >0)	/* MAN reset-Funktion da? */
			(man->reset)(man);
	status->new	  = TRUE;
#endif
} /* reset */

PUBLIC VOID		precalc	(RTMCLASSP module)
{
	RTMCLASSP man = module->status->manmodule;

	/* Vorausberechnung */
	if (man>0)					/* MAN-Modul vorhanden ? */
		if (man->precalc >0)	/* MAN precalc-Funktion da? */
			(man->precalc)(man);
} /* precalc */

PUBLIC VOID		message	(RTMCLASSP module, WORD type, VOID *msg)
{
	MidiEvPtr	myTask;
	UWORD		variable = ((MSG_SET_VAR *)msg)->variable;
	LONG		value		= ((MSG_SET_VAR *)msg)->value;
	LONG		posit 	= ((MSG_RTM_POSIT *)msg)->posit;
	STAT_P	status	= module->status;
	SET_P		akt		= module->actual->setup;
	WINDOWP	window	= module->window;
	WORD		refNum = (WORD)module->special;

	switch(type)
	{
		case RTM_POSIT:
			if (status->sync)
			{
				position(module, posit);    /* find actual position */
				module->reset (module);
				status->new	  		= TRUE;
				window->milli = 1;
			} /* if */
			break;
		case RTM_CONT:
			if (status->sync)
			{
				position(module, posit);    /* find actual position */
				status->play_generation++;
				status->play = TRUE;
				status->new	  = TRUE;
				window->milli = 1;
				myTask = MidiTask(play_task_puf, MidiGetTime(), refNum, (LONG)status->play_generation, 0, 0);
			} /* if */
			break;
		case RTM_STOP:
			if (status->sync)
			{
				status->play_generation++;
				module->reset (module);
				status->posit 			= posit;
				if (status->play)	send_stop (module);
				status->play = FALSE;
				window->milli = 1;
				status->new	  = TRUE;
			} /* if */
			break;
		case SET_VAR:
			switch (variable)
			{
				case VAR_TRA_TEMPO:
					if (value < TEMPO_MIN || value > TEMPO_MAX) break;
					if (status->tempo != (WORD)value)
					{
						status->tempo = (WORD)value;
						status->play_generation++;
						if (status->play && refNum > 0)
							MidiTask(play_task_puf, MidiGetTime() + TEMPO_INTERVAL(status->tempo),
							          refNum, (LONG)status->play_generation, 0, 0);
					}
					break;
				case VAR_RECORD:
					if (status->record != (status->sync && value))
						status->timeline_record_valid = FALSE;
					status->record		= status->sync && value;
					break;
				case VAR_PUF_PLAY:
					if (status->sync && !value)
					{
						status->play_generation++;
						if (status->play)
						{
							status->play = FALSE;
							send_stop (module);
						}
					}
					status->sync		= (BOOLEAN)value;
					if (status->record != (status->sync && var_get_value (var_module, VAR_RECORD)))
						status->timeline_record_valid = FALSE;
					status->record = status->sync && var_get_value (var_module, VAR_RECORD);
					break;
				case VAR_PUF_PAUSE:
					status->pause		= (BOOLEAN)value;
					break;
				case VAR_PUF_ZEITL:
					status->zeitl		= (BOOLEAN)value;
					break;
				default:
					if(variable>=VAR_PUF_REC_SIG0 && variable<VAR_PUF_REC_SIG0 + MAXSIGNALS)
						akt->rec_an[variable - VAR_PUF_REC_SIG0] = (BOOLEAN) value;
					else if(variable>=VAR_PUF_PLAY_SIG0 && variable<VAR_PUF_PLAY_SIG0 + MAXSIGNALS)
						akt->ausgabe[variable - VAR_PUF_PLAY_SIG0] = (BOOLEAN) value;
			} /* switch */
			window->milli = 1;
			status->new	  = TRUE;
		break;
	} /* switch */
} /* message */

PRIVATE BOOLEAN midi_out_puf (RTMCLASSP module, PUF_INF *akt, PUF_INF *alt, BOOLEAN force)
{
	STAT_P		status	= module->status;
	UWORD 		signal;
	KOOR_SINGLE *akt_s, *alt_s;
	POINT_3D		*akt_p, *alt_p;			/* XYZ-Wert eines Signals */
	UBYTE 		trackbase;					/* Basiswert für Key-Berechnung */
	BOOLEAN		xneu = FALSE,				/* X, Y, Z, Vol-Koordinate schicken */
					yneu = FALSE,
					zneu = FALSE,
					vneu = FALSE,
					ret = TRUE,
					new = status->new;	
	WORD			track;
	
	if(alt == 0)
	{
		alt = akt;			/* Noch keine alten Werte vorh. */
		force = new;
	} /* if */
	
	if(force)
	{
		xneu = TRUE;
		yneu = TRUE;
		zneu = TRUE;
		vneu = TRUE;
	} /* if */
				
	for (signal = 0; signal < MAXSIGNALS; signal ++)
	{
		track = akt->tracks->track[signal];
		if(track >= 0 && track < 2*MAXINPUTS)
		{
			akt_s = &(akt->koors->koor[signal]);
			alt_s = &(alt->koors->koor[signal]);

			if (status->new || (track != alt->tracks->track[signal]))
			{
				/* Wenn sich Spur geändert hat, alles neu schicken */
				xneu |= TRUE;
				yneu |= TRUE;
				zneu |= TRUE;
				vneu |= TRUE;
			} /* if */

			akt_p = &(akt_s->koor);
			alt_p = &(alt_s->koor);
			
			xneu |= (akt_p->x !=	alt_p->x);
			yneu |= (akt_p->y !=	alt_p->y);
			zneu |= (akt_p->z !=	alt_p->z);
			vneu |= (akt_s->volume !=	alt_s->volume);
			
			trackbase = 4 * track;
			
			if (xneu)
			{
				if (signal>0) ret &= send_event (module, trackbase, INTERN_TO_MIDI(akt_p->x));
				send_variable(VAR_PUF_KOORX0 + signal, akt_p->x);
			} /* if */
			trackbase++;						/* nächste Koor */
			
			if (yneu)
			{
				if (signal>0) ret &= send_event (module, trackbase, INTERN_TO_MIDI(akt_p->y));
				send_variable(VAR_PUF_KOORY0 + signal, akt_p->y);
			} /* if */
			trackbase++;						/* nächste Koor */

			if (zneu)
			{
				if (signal>0) ret &= send_event (module, trackbase, INTERN_TO_MIDI(akt_p->z));
				send_variable(VAR_PUF_KOORZ0 + signal, akt_p->z);
			} /* if */
			trackbase++;						/* nächste Koor */
			
			if (vneu)
			{
				if (signal>0) ret &= send_event (module, trackbase, akt_s->volume);
				send_variable(VAR_PUF_VOL0 + signal, akt_s->volume);
			} /* if */
		} /* if */
	} /* for */
	
	status->new = FALSE;					/* Koor ausgegeben */
	return (ret);
} /* midi_out_puf */

GLOBAL VOID puf_refresh_output (VOID)
{
	if (puf_module && puf_module->status)
		puf_module->status->new = TRUE;
} /* puf_refresh_output */

PRIVATE BOOLEAN send_stop (RTMCLASSP module)
{
	/* Midi-Stop Nachricht senden */
	MidiEvPtr	e;
	STAT_P		status	= module->status;
	SHORT			refNum = (SHORT)module->special;
	BOOLEAN 		ret = TRUE;
	
	if (refNum > 0)
	{
		e = MidiNewEv (typeStop);
		if (e)
		{
			Port (e) = var_get_value (var_module, VAR_CMI_PORT1);	/* vor dem Senden: danach gehoert das Event dem Kernel */
			MidiSendIm (refNum, e);
			ret &= TRUE;
		} /* if */
		e = MidiNewEv (typeStop);
		if (e)
		{
			Port (e) = var_get_value (var_module, VAR_CMI_PORT2);	/* vor dem Senden: danach gehoert das Event dem Kernel */
			MidiSendIm (refNum, e);
			ret &= TRUE;
		} /* if */
		/* if (!ret)	hndl_alert_obj (module, ERR_MIDISHAREFULL); */
	} /* if */
	return ret;
} /* send_stop */

PRIVATE BOOLEAN	send_event (RTMCLASSP module, INT miditrack, INT vel)
{
	/* Track 0 ..63 */
	/* Einen Event rausschicken */
	MidiEvPtr	e;
	WORD 		channel, port;
	STAT_P	status	= module->status;
	SHORT		refNum = (SHORT)module->special;
	
	if (refNum > 0)
	{
		if (miditrack < 128 )
		{
			/* Ausgabe auf das erste CMI-System */
			channel	= var_get_value (var_module, VAR_CMI_CHANNEL1);
			port		= var_get_value (var_module, VAR_CMI_PORT1);
			miditrack	-= 0;
		} /* if */
		else
		{
			/* Ausgabe auf das zweite CMI-System */
			channel	= var_get_value (var_module, VAR_CMI_CHANNEL2);
			port		= var_get_value (var_module, VAR_CMI_PORT2);
			/* Spur zurückrechnen (33..64->1..32) */
			miditrack	-= 128;
		} /* else */
		
		if (miditrack >= 0 && miditrack < 128
				&& vel >= 0 && vel < 128
				&& channel >= 0 && channel < 16
				&& port>=0 && port < 256)
		{
			if (status->note_off)
			{
				e = MidiNewEv (typeNote);
				if (e)
				{
					Chan (e)	= channel;
					Port (e) = port;
					Pitch (e) = miditrack;
					Vel (e)	= vel;
					Dur (e)	= QUANT/2;		/* Genug Zeit lassen vor Midi-Off */
					MidiSendIm (refNum, e);
				} /* if */
			} /* if */
			else 
			{
				e = MidiNewEv (typeKeyOn);
				if (e)
				{
					Chan (e)	= channel;
					Port (e) = port;
					Pitch (e) = miditrack;
					Vel (e)	= vel;
					MidiSendIm (refNum, e);
				} /* if */
			} /* else */
		} /* if */
	} /* if */
	return TRUE;
} /* send_event */

/*****************************************************************************/
PRIVATE VOID    get_dbox	(RTMCLASSP module)
{
	ED_P		edited = module->edited;
	SET_P		ed = edited->setup;
	STR128 	s;
	WORD		signal, offset;

	for (signal = 0; signal<MAXSIGNALS; signal++)
	{
		offset=(PUFANZ1-PUFANZ0)*signal;
		ed->anz_an[signal] = get_checkbox (puf_setup, PUFANZ0 + offset);
	} /* for */
	for (signal = 0; signal<MAXSIGNALS; signal++)
	{
		offset=(PUFRECON1-PUFRECON0)*signal;
		ed->rec_an[signal] = get_checkbox (puf_setup, PUFRECON0 + offset);
	} /* for */
	for (signal = 0; signal<MAXSIGNALS; signal++)
	{
		offset=(PUFRECX1-PUFRECX0)*signal;
		ed->rec_x[signal] = get_checkbox (puf_setup, PUFRECX0 + offset);
	} /* for */
	for (signal = 0; signal<MAXSIGNALS; signal++)
	{
		offset=(PUFRECY1-PUFRECY0)*signal;
		ed->rec_y[signal] = get_checkbox (puf_setup, PUFRECY0 + offset);
	} /* for */
	for (signal = 0; signal<MAXSIGNALS; signal++)
	{
		offset=(PUFRECZ1-PUFRECZ0)*signal;
		ed->rec_z[signal] = get_checkbox (puf_setup, PUFRECZ0 + offset);
	} /* for */
	for (signal = 0; signal<MAXSIGNALS; signal++)
	{
		offset=(PUFRECVOL1-PUFRECVOL0)*signal;
		ed->rec_vol[signal] = get_checkbox (puf_setup, PUFRECVOL0 + offset);
	} /* for */
	for (signal = 0; signal<MAXSIGNALS; signal++)
	{
		offset=(PUFRECDUB1-PUFRECDUB0)*signal;
		ed->rec_dub[signal] = get_checkbox (puf_setup, PUFRECDUB0 + offset);
	} /* for */
	for (signal = 0; signal<MAXSIGNALS; signal++)
	{
		offset=(PUFAUSG1-PUFAUSG0)*signal;
		ed->ausgabe[signal] = get_checkbox (puf_setup, PUFAUSG0 + offset);
	} /* for */

	ed->anz_x = get_checkbox (puf_setup, PUFANZX);
	ed->anz_y = get_checkbox (puf_setup, PUFANZY);
	ed->anz_z = get_checkbox (puf_setup, PUFANZZ);
	ed->anz_vol = get_checkbox (puf_setup, PUFANZVOL);
	
	get_ptext (puf_setup, PUFBREITE, s);
	if (sscanf (s, "%hd", &ed->breite) == 1)
		ed->breite = ed->breite < 1 ? 1 : (ed->breite > 16 ? 16 : ed->breite);
	get_ptext (puf_setup, PUFHOEHE, s);
	if (sscanf (s, "%hd", &ed->hoehe) == 1)
		ed->hoehe = ed->hoehe < puf_min_height () ? puf_min_height () :
		             (ed->hoehe > PUF_MAX_HEIGHT ? PUF_MAX_HEIGHT : ed->hoehe);

	if (get_checkbox (puf_setup, PUFREIHENFSIG + 0)) ed->reihenfolge = RSIGNALE;
	if (get_checkbox (puf_setup, PUFREIHENFKOOR + 0)) ed->reihenfolge = RKOOR;

} /* get_dbox */

PRIVATE VOID    set_dbox	(RTMCLASSP module)
{
	ED_P		edited = module->edited;
	SET_P		ed = edited->setup;
	STR128 	s;
	WORD		signal, offset;

	for (signal = 0; signal<MAXSIGNALS; signal++)
	{
		offset=(PUFANZ1-PUFANZ0)*signal;
		set_checkbox (puf_setup, PUFANZ0 + offset, ed->anz_an[signal]);
	} /* for */
	for (signal = 0; signal<MAXSIGNALS; signal++)
	{
		offset=(PUFRECON1-PUFRECON0)*signal;
		set_checkbox (puf_setup, PUFRECON0 + offset, ed->rec_an[signal]);
	} /* for */
	for (signal = 0; signal<MAXSIGNALS; signal++)
	{
		offset=(PUFRECX1-PUFRECX0)*signal;
		set_checkbox (puf_setup, PUFRECX0 + offset, ed->rec_x[signal]);
	} /* for */
	for (signal = 0; signal<MAXSIGNALS; signal++)
	{
		offset=(PUFRECY1-PUFRECY0)*signal;
		set_checkbox (puf_setup, PUFRECY0 + offset, ed->rec_y[signal]);
	} /* for */
	for (signal = 0; signal<MAXSIGNALS; signal++)
	{
		offset=(PUFRECZ1-PUFRECZ0)*signal;
		set_checkbox (puf_setup, PUFRECZ0 + offset, ed->rec_z[signal]);
	} /* for */
	for (signal = 0; signal<MAXSIGNALS; signal++)
	{
		offset=(PUFRECVOL1-PUFRECVOL0)*signal;
		set_checkbox (puf_setup, PUFRECVOL0 + offset, ed->rec_vol[signal]);
	} /* for */
	for (signal = 0; signal<MAXSIGNALS; signal++)
	{
		offset=(PUFRECDUB1-PUFRECDUB0)*signal;
		set_checkbox (puf_setup, PUFRECDUB0 + offset, ed->rec_dub[signal]);
	} /* for */
	for (signal = 0; signal<MAXSIGNALS; signal++)
	{
		offset=(PUFAUSG1-PUFAUSG0)*signal;
		set_checkbox (puf_setup, PUFAUSG0 + offset, ed->ausgabe[signal]);
	} /* for */

	set_checkbox (puf_setup, PUFANZX, ed->anz_x);
	set_checkbox (puf_setup, PUFANZY, ed->anz_y);
	set_checkbox (puf_setup, PUFANZZ, ed->anz_z);
	set_checkbox (puf_setup, PUFANZVOL, ed->anz_vol);
	
	sprintf (s, "%d", ed->breite < 1 ? 1 : (ed->breite > 16 ? 16 : ed->breite));
	set_ptext (puf_setup, PUFBREITE, s);
	sprintf (s, "%d", ed->hoehe < puf_min_height () ? puf_min_height () :
	         (ed->hoehe > PUF_MAX_HEIGHT ? PUF_MAX_HEIGHT : ed->hoehe));
	set_ptext (puf_setup, PUFHOEHE, s);

	set_checkbox (puf_setup, PUFREIHENFSIG + 0, ed->reihenfolge == RSIGNALE);
	set_checkbox (puf_setup, PUFREIHENFKOOR + 0, ed->reihenfolge == RKOOR);

	if (edited->modified)
		sprintf (s, "%ld*", edited->number);
	else
		sprintf (s, "%ld", edited->number);
	set_ptext (puf_setup, PUFSETNR, s);
	
} /* set_dbox */

PRIVATE VOID    send_messages	(RTMCLASSP module)
{
	ED_P		actual = module->actual;
	SET_P		akt = actual->setup;
	WORD 		signal;

	send_variable(VAR_SET_PUF, actual->number);
	timeline_apply_setup (module);
	for (signal = 0; signal<MAXSIGNALS; signal++)
	{
		send_variable (VAR_PUF_REC_SIG0 + signal, akt->rec_an[signal]);
		send_variable (VAR_PUF_PLAY_SIG0 + signal, akt->ausgabe[signal]);
	} /* for */

} /* send_messages */
/*****************************************************************************/

LOCAL VOID click_setup (WINDOWP window, MKINFO *mk)

{
	RTMCLASSP	module = Module(window);
	ED_P		edited = module->edited;
	SET_P		ed = edited->setup;
	WORD		signal, offset;
	STRING	s;
	LONG		x;

	if (sel_window != window) unclick_window (sel_window); /* Deselektieren */
	switch (window->exit_obj)
	{
		case PUFSETINC:
			module->set_nr (window, edited->number+1);
			break;
		case PUFSETDEC:
			module->set_nr (window, edited->number-1);
			break;
		case PUFSETNR:
			ClickSetupField (window, window->exit_obj, mk);
			break;
		case PUFSETSTORE:
			module->set_store (window, edited->number);
			break;
		case PUFSETRECALL:
			module->set_recall (window, edited->number);
			break;
		case PUFOK   :
			module->set_ok (window);
			break;
		case PUFCANCEL:
			module->set_cancel (window);
		   break;
		case PUFHELP :
			module->help (module);
			undo_state (window->object, window->exit_obj, SELECTED);
			draw_object (window, window->exit_obj);
			break;
		case PUFSTANDARD:
			module->set_standard (window);
		   break;
		case ROOT:
		case NIL:
			break;
		default :	
			if(edited->modified == FALSE)
			{
				edited->modified = TRUE;
				sprintf(s, "%ld*", edited->number);
				set_ptext (puf_setup, PUFSETNR, s);
				draw_object(window, PUFSETNR);
			} /* if */
			switch (window->exit_obj)
			{
				case PUFANZKOORALL:
					x = !(ed->anz_x && ed->anz_y && ed->anz_z && ed->anz_vol);
					ed->anz_x = ed->anz_y = ed->anz_z = ed->anz_vol = (BOOLEAN)x;
					set_checkbox (puf_setup, PUFANZX, ed->anz_x);
					draw_object(window, PUFANZX);
					set_checkbox (puf_setup, PUFANZY, ed->anz_y);
					draw_object(window, PUFANZY);
					set_checkbox (puf_setup, PUFANZZ, ed->anz_z);
					draw_object(window, PUFANZZ);
					set_checkbox (puf_setup, PUFANZVOL, ed->anz_vol);
					draw_object(window, PUFANZVOL);
               undo_state (window->object, window->exit_obj, SELECTED);
					draw_object(window, window->exit_obj);
					break;
				case PUFANZALL:
					x = FALSE;
					for (signal = 0; signal < MAXSIGNALS; signal++)
						if (!ed->anz_an[signal]) x = TRUE;
					for (signal = 0; signal<MAXSIGNALS; signal++)
					{
						offset=(PUFANZ1-PUFANZ0)*signal;
						ed->anz_an[signal] = (BOOLEAN)x;
						set_checkbox (puf_setup, PUFANZ0 + offset, ed->anz_an[signal]);
						draw_object(window, PUFANZ0 + offset);
					} /* for */
               undo_state (window->object, window->exit_obj, SELECTED);
					draw_object(window, window->exit_obj);
					break;
				case PUFRECONALL:
					for (signal = 0; signal<MAXSIGNALS; signal++)
					{
						offset=(PUFRECON1-PUFRECON0)*signal;
						ed->rec_an[signal] = !ed->rec_an[signal];
						set_checkbox (puf_setup, PUFRECON0 + offset, ed->rec_an[signal]);
						draw_object(window, PUFRECON0 + offset);
					} /* for */
               undo_state (window->object, window->exit_obj, SELECTED);
					draw_object(window, window->exit_obj);
					break;
				case PUFRECXALL:
					for (signal = 0; signal<MAXSIGNALS; signal++)
					{
						offset=(PUFRECX1-PUFRECX0)*signal;
						ed->rec_x[signal] = !ed->rec_x[signal];
						set_checkbox (puf_setup, PUFRECX0 + offset, ed->rec_x[signal]);
						draw_object(window, PUFRECX0 + offset);
					} /* for */
               undo_state (window->object, window->exit_obj, SELECTED);
					draw_object(window, window->exit_obj);
					break;
				case PUFRECYALL:
					for (signal = 0; signal<MAXSIGNALS; signal++)
					{
						offset=(PUFRECY1-PUFRECY0)*signal;
						ed->rec_y[signal] = !ed->rec_y[signal];
						set_checkbox (puf_setup, PUFRECY0 + offset, ed->rec_y[signal]);
						draw_object(window, PUFRECY0 + offset);
					} /* for */
               undo_state (window->object, window->exit_obj, SELECTED);
					draw_object(window, window->exit_obj);
					break;
				case PUFRECZALL:
					for (signal = 0; signal<MAXSIGNALS; signal++)
					{
						offset=(PUFRECZ1-PUFRECZ0)*signal;
						ed->rec_z[signal] = ! ed->rec_z[signal];
						set_checkbox (puf_setup, PUFRECZ0 + offset, ed->rec_z[signal]);
						draw_object(window, PUFRECZ0 + offset);
					} /* for */
               undo_state (window->object, window->exit_obj, SELECTED);
					draw_object(window, window->exit_obj);
					break;
				case PUFRECVOLALL:
					for (signal = 0; signal<MAXSIGNALS; signal++)
					{
						offset=(PUFRECVOL1-PUFRECVOL0)*signal;
						ed->rec_vol[signal] = !ed->rec_vol[signal];
						set_checkbox (puf_setup, PUFRECVOL0 + offset, ed->rec_vol[signal]);
						draw_object(window, PUFRECVOL0 + offset);
					} /* for */
               undo_state (window->object, window->exit_obj, SELECTED);
					draw_object(window, window->exit_obj);
					break;
				case PUFRECDUBALL:
					for (signal = 0; signal<MAXSIGNALS; signal++)
					{
						offset=(PUFRECDUB1-PUFRECDUB0)*signal;
						ed->rec_dub[signal] = !ed->rec_dub[signal];
						set_checkbox (puf_setup, PUFRECDUB0 + offset, ed->rec_dub[signal]);
						draw_object(window, PUFRECDUB0 + offset);
					} /* for */
               undo_state (window->object, window->exit_obj, SELECTED);
					draw_object(window, window->exit_obj);
					break;
				case PUFAUSGALL:
					for (signal = 0; signal<MAXSIGNALS; signal++)
					{
						offset=(PUFAUSG1-PUFAUSG0)*signal;
						ed->ausgabe[signal] = !ed->ausgabe[signal];
						set_checkbox (puf_setup, PUFAUSG0 + offset, ed->ausgabe[signal]);
						draw_object(window, PUFAUSG0 + offset);
					} /* for */
               undo_state (window->object, window->exit_obj, SELECTED);
					draw_object(window, window->exit_obj);
					break;
				default:
					module->get_dbox(module);
					break;
			} /* switch */
		break;
	} /* switch */
} /* click_setup */

/*****************************************************************************/

PRIVATE VOID dsetup (WINDOWP refwindow)
{
	RTMCLASSP	module;
	WINDOWP window;
	WORD    ret;
	
	window = search_window_object (CLASS_DIALOG, SRCH_ANY, puf_setup);
	
	if (window == NULL)
	{
		form_center (puf_setup, &ret, &ret, &ret, &ret);
		
		window = crt_dialog (puf_setup, NULL, PUF_SETUP, puf_text [FPUFSN].ob_spec.free_string, WI_MODELESS);
		
	} /* if */
		
	if (window != NULL)
	{
		if (window->opened == 0)
		{
			window->edit_obj = find_flags (puf_setup, ROOT, EDITABLE);
			window->edit_inx = NIL;
			
			module = define_setup(window, (RTMCLASSP)refwindow->module); 
			window->module = (VOID*) module;

			module->set_edit (module);
			module->set_dbox (module);
			undo_state (window->object, PUFHELP, DISABLED);

			if (! open_window (window)) hndl_alert (ERR_NOOPEN);
		} /* if */
		else top_window(window);
	
	} /* if */
} /* dsetup */

PRIVATE RTMCLASSP define_setup (WINDOWP window, RTMCLASSP refmodule)
{
	window->click = click_setup;
	return refmodule;
} /* define_setup */

/*****************************************************************************/

PRIVATE VOID handle_menu_mod (WINDOWP window, WORD title, WORD item)

{
	RTMCLASSP	module 	= Module(window);
	STAT_P		status 	= module->status;
	SET_P			akt 		= module->actual->setup;
	PUFEVP		location, header = status->header, *locator = status->locator;
	SHORT			refnum = (LONG)module->special;
	
	if (window != NULL)
		menu_normal (window, title, FALSE);         /* Titel invers darstellen */
	
	switch (title)
	{
		case MPUFINFO:
			switch (item)
			{
				case MPUFSETUPS: dsetup(window); break;
				case MPUFINFOANZEIG:
					info_mod(window, NIL);
					break;
			} /* switch */
			break;
		case MPUFCOMMANDS:
			switch (item)
			{
				case MPUFDELETEREST:
					timeline_delete_selection (window, FALSE, TRUE);
					break;
				case MPUFDELETEALL:
					timeline_delete_selection (window, TRUE, FALSE);
					break;
			} /* switch */
			break;
		case MPUFFILE:
			if (status->play || status->record) { beep (); break; }
			switch (item)
			{
				case MPUFLOAD:
				{
					STR128 filename;
					if (buffer_select (status, FALSE, filename) && buffer_confirm (status) &&
					    buffer_load (status, filename) && window)
						window->milli = 1;
					break;
				}
				case MPUFSAVE:
					if (status->buffer_file[0]) buffer_save (status, status->buffer_file);
					else
					{
						STR128 filename;
						if (buffer_select (status, TRUE, filename)) buffer_save (status, filename);
					}
					break;
				case MPUFSAVEAS:
				{
					STR128 filename;
					if (buffer_select (status, TRUE, filename)) buffer_save (status, filename);
					break;
				}
			}
			break;
		case MPUFCOMM:
			switch (item)
			{
				case MPUFCOMMBIG:
					send_part_big (refnum, locator[0]);
					break;
			} /* switch */
			break;
	} /* switch */
	
	if (window != NULL)
		menu_normal (window, title, TRUE);          /* Titel wieder normal darstellen */
} /* handle_menu_mod */

/*****************************************************************************/
/* Zeichne Fensterinhalt                                                     */
/*****************************************************************************/

/* Index zero is the list header; the first real event is at QUANT. */
PRIVATE LONG timeline_index (LONG posit, ULONG max_events)
{
	LONG index;
	if (posit <= 0) return 0;
	index = (posit - 1) / QUANT + 1;
	return index > (LONG)max_events ? (LONG)max_events : index;
}

PRIVATE LONG timeline_value_index (STAT_P status)
{
	if (status->play && status->record && status->timeline_record_valid &&
	    status->timeline_record_pos >= 0 &&
	    status->timeline_record_pos <= (LONG)status->max_events)
		return status->timeline_record_pos;
	return timeline_index (status->posit, status->max_events);
}

PRIVATE WORD timeline_level_rows (WORD value, WORD lane, WORD rows)
{
	LONG range, offset;
	if (lane == 3)
	{
		range = 127;
		offset = 0;
	}
	else
	{
		range = 2 * MAXKOOR;
		offset = MAXKOOR;
	}
	value += offset;
	if (value < 0) value = 0;
	if (value > range) value = range;
	return (value * (rows - 1) + range / 2) / range;
}

PRIVATE WORD timeline_level (WORD value, WORD lane)
{
	return timeline_level_rows (value, lane, PUF_PLOT_ROWS);
}

PRIVATE LONG timeline_page (LONG cursor, LONG left, LONG width, LONG max_left)
{
	if (width <= 0 || (cursor >= left && cursor < left + width)) return left;
	left = (cursor / width) * width;
	if (left > max_left) left = max_left;
	return left < 0 ? 0 : left;
}

PRIVATE WORD timeline_lane_height (STAT_P status)
{
	return status->timeline_lane_height ? status->timeline_lane_height : PUF_LANE_HEIGHT;
}

PRIVATE WORD timeline_track_height (STAT_P status)
{
	return 4 * timeline_lane_height (status) + 8;
}

PRIVATE WORD timeline_plot_rows (STAT_P status)
{
	return min (PUF_PLOT_ROWS, timeline_lane_height (status) - 2);
}

PRIVATE WORD timeline_cube_size (STAT_P status)
{
	return min (PUF_CUBE_SIZE, timeline_track_height (status) - 8);
}

PRIVATE BOOLEAN timeline_signal_visible (STAT_P status, WORD signal)
{
	return !status->timeline_configured || (status->timeline_signals & (1 << signal));
}

PRIVATE BOOLEAN timeline_lane_visible (STAT_P status, WORD lane)
{
	return !status->timeline_configured || (status->timeline_lanes & (1 << lane));
}

PRIVATE WORD timeline_visible_count (STAT_P status)
{
	WORD signal, count = 0;
	for (signal = 0; signal < MAXSIGNALS; signal++)
		if (timeline_signal_visible (status, signal)) count++;
	return count;
}

PRIVATE LONG timeline_track_top (WINDOWP window, STAT_P status, WORD signal)
{
	WORD row, visible = 0;
	if (!timeline_signal_visible (status, signal)) return -1;
	for (row = 0; row < signal; row++)
		if (timeline_signal_visible (status, row)) visible++;
	return (LONG)window->scroll.y + PUF_HEADER_HEIGHT +
	       (LONG)visible * timeline_track_height (status) - window->doc.y;
}

PRIVATE VOID timeline_apply_setup (RTMCLASSP module)
{
	STAT_P status = module->status;
	SET_P setup = module->actual ? module->actual->setup : NULL;
	WINDOWP window = module->window;
	WORD signal, signals = 0, lanes = 0, width, height, old_zoom;
	BOOLEAN changed;
	if (!status || !setup) return;
	for (signal = 0; signal < MAXSIGNALS; signal++)
		if (setup->anz_an[signal]) signals |= 1 << signal;
	if (setup->anz_x) lanes |= 1;
	if (setup->anz_y) lanes |= 2;
	if (setup->anz_z) lanes |= 4;
	if (setup->anz_vol) lanes |= 8;
	width = setup->breite < 1 ? 1 : (setup->breite > 16 ? 16 : setup->breite);
	height = setup->hoehe < puf_min_height () ? puf_min_height () :
	         (setup->hoehe > PUF_MAX_HEIGHT ? PUF_MAX_HEIGHT : setup->hoehe);
	changed = status->timeline_configured &&
	          (signals != status->timeline_signals || lanes != status->timeline_lanes ||
	           width != status->timeline_zoom || height != timeline_lane_height (status));
	if (changed && signals != status->timeline_signals) status->timeline_selected = FALSE;
	old_zoom = status->timeline_zoom > 0 ? status->timeline_zoom : PUF_DEFAULT_ZOOM;
	if (window && width != old_zoom) window->doc.x = (window->doc.x / old_zoom) * width;
	status->timeline_zoom = width;
	status->timeline_lane_height = height;
	status->timeline_signals = signals;
	status->timeline_lanes = lanes;
	status->timeline_configured = TRUE;
	if (window)
	{
		timeline_extent (window, status);
		if (changed && window->opened > 0)
		{
			status->timeline_last_valid = FALSE;
			set_sliders (window, HORIZONTAL | VERTICAL, SLPOS | SLSIZE);
			redraw_window (window, &window->scroll);
		}
	}
}

PRIVATE VOID timeline_extent (WINDOWP window, STAT_P status)
{
	LONG max_left;
	window->doc.w = PUF_FIXED_WIDTH + ((LONG)status->max_events + 1) * status->timeline_zoom;
	window->doc.h = PUF_HEADER_HEIGHT + timeline_visible_count (status) * timeline_track_height (status);
	max_left = window->doc.w - window->scroll.w;
	if (max_left < 0) max_left = 0;
	if (window->doc.x > max_left) window->doc.x = max_left;
	max_left = window->doc.h - window->scroll.h;
	if (max_left < 0) max_left = 0;
	if (window->doc.y > max_left) window->doc.y = max_left;
}

PRIVATE VOID wi_snap_mod (WINDOWP window, RECT *new, WORD mode)
{
	STAT_P status = Status(window);
	wi_snap_obj (window, new, mode);
	if (mode & SIZED)
	{
		status->new = TRUE;
		status->timeline_last_valid = FALSE;
		window->milli = 1;
	}
}

PRIVATE VOID timeline_line (WORD x1, WORD y1, WORD x2, WORD y2)
{
	WORD xy[4];
	xy[0] = x1; xy[1] = y1; xy[2] = x2; xy[3] = y2;
	v_pline (vdi_handle, 2, xy);
}

PRIVATE WORD timeline_value (KOOR_SINGLE *koor, WORD lane)
{
	switch (lane)
	{
		case 0: return koor->koor.x;
		case 1: return koor->koor.y;
		case 2: return koor->koor.z;
		default: return koor->volume;
	}
}

PRIVATE LONG timeline_sample (WINDOWP window, WORD x)
{
	STAT_P status = Module(window)->status;
	LONG position = (LONG)window->doc.x + x - window->scroll.x - PUF_FIXED_WIDTH;
	LONG index;
	if (position < 0) position = 0;
	index = (position + status->timeline_zoom / 2) / status->timeline_zoom;
	if (index < 1) return 1;
	return index > (LONG)status->max_events ? (LONG)status->max_events : index;
}

PRIVATE WORD timeline_row (WINDOWP window, WORD y)
{
	STAT_P status = Module(window)->status;
	LONG position = (LONG)window->doc.y + y - window->scroll.y - PUF_HEADER_HEIGHT;
	WORD row, visible = 0, last = -1;
	for (row = 0; row < MAXSIGNALS; row++)
		if (timeline_signal_visible (status, row))
		{
			last = row;
			if (position < ((LONG)visible + 1) * timeline_track_height (status)) return row;
			visible++;
		}
	return last;
}

PRIVATE BOOLEAN timeline_set_selection (STAT_P status, LONG start, LONG end, WORD first, WORD last)
{
	LONG swap;
	WORD row;
	if (start < 1 || end < 1 || start > (LONG)status->max_events ||
	    end > (LONG)status->max_events || first < 0 || last < 0 ||
	    first >= MAXSIGNALS || last >= MAXSIGNALS) return FALSE;
	if (start > end) { swap = start; start = end; end = swap; }
	if (first > last) { row = first; first = last; last = row; }
	if (status->timeline_selected && start == status->timeline_sel_start &&
	    end == status->timeline_sel_end && first == status->timeline_sel_first &&
	    last == status->timeline_sel_last) return FALSE;
	status->timeline_selected = TRUE;
	status->timeline_sel_start = start;
	status->timeline_sel_end = end;
	status->timeline_sel_first = first;
	status->timeline_sel_last = last;
	return TRUE;
}

PRIVATE BOOLEAN timeline_delete (STAT_P status, LONG start, LONG end, WORD first, WORD last)
{
	LONG index, count;
	WORD signal;
	if (start < 1 || end < start || end > (LONG)status->max_events ||
	    first < 0 || last >= MAXSIGNALS || first > last || !status->koors_p ||
	    !status->tracks_p || !status->vols_p || status->play || status->record) return FALSE;
	count = end - start + 1;
	for (index = start; index <= (LONG)status->max_events - count; index++)
		for (signal = first; signal <= last; signal++)
		{
			status->koors_p[index].koor[signal] = status->koors_p[index + count].koor[signal];
			status->tracks_p[index].track[signal] = status->tracks_p[index + count].track[signal];
			status->vols_p[index].volume[signal] = status->vols_p[index + count].volume[signal];
		}
	for (index = (LONG)status->max_events - count + 1; index <= (LONG)status->max_events; index++)
		for (signal = first; signal <= last; signal++)
		{
			mem_set (&status->koors_p[index].koor[signal], 0, sizeof (KOOR_SINGLE));
			status->tracks_p[index].track[signal] = 0;
			status->vols_p[index].volume[signal] = 0;
		}
	status->timeline_record_valid = FALSE;
	status->new = TRUE;
	status->buffer_dirty = TRUE;
	return TRUE;
}

PRIVATE VOID timeline_init_font (STAT_P status)
{
	WORD dummy, height, attributes[10], extent[8];
	if (status->timeline_font) return;
	text_default (vdi_handle);
	vqt_attributes (vdi_handle, attributes);
	vqt_extent (vdi_handle, "X  -63", extent);
	status->timeline_font = gl_hchar;
	status->timeline_font_width = attributes[6];
	status->timeline_font_height = extent[5] - extent[1] + 1;
	/* The small system font is native at height 6; never request a scaled size. */
	vst_height (vdi_handle, 6, &dummy, &height, &dummy, &dummy);
	puf_small_font = height == 6;
	if (height == 6)
	{
		vqt_attributes (vdi_handle, attributes);
		vqt_extent (vdi_handle, "X  -63", extent);
		status->timeline_font = height;
		status->timeline_font_width = attributes[6];
		status->timeline_font_height = extent[5] - extent[1] + 1;
	}
	text_default (vdi_handle);
}

PRIVATE VOID timeline_value_font (STAT_P status)
{
	WORD dummy;
	if (status->timeline_font && status->timeline_font != gl_hchar)
	{
		WORD attributes[10];
		vqt_attributes (vdi_handle, attributes);
		if (attributes[7] != status->timeline_font)
			vst_height (vdi_handle, status->timeline_font, &dummy, &dummy, &dummy, &dummy);
	}
}

PRIVATE DISPOBJP timeline_text (WINDOWP window, STAT_P status, WORD row, WORD lane)
{
	DISPOBJP object = status->timeline_text[row][lane];
	RECT area = {0, 0, 0, 0};
	STRING format;
	LONG top = timeline_track_top (window, status, row);
	WORD mode = TextClear | TextScreen | TextInset | TextValue;
	if (top < 0) return NULL;
	area.x = window->scroll.x + 53 + 2 * gl_wchar;
	area.y = (WORD)(top + 2 + lane * timeline_lane_height (status));
	area.w = 8 * status->timeline_font_width;
	area.h = status->timeline_font_height + 4;
	if (!object)
	{
		if (status->timeline_font == 6) mode |= TextSmall;
		sprintf (format, "%c %%4d", "XYZV"[lane]);
		object = CreateTextDispobj (window, TextNormal, mode, &area, 0, format);
		if (!object) return NULL;
		status->timeline_text[row][lane] = object;
	}
	else if (object->work.x != area.x || object->work.y != area.y ||
	         object->work.w != area.w || object->work.h != area.h)
		object->set_work (object, &area);
	return object;
}

PRIVATE VOID timeline_cursor (WINDOWP window, STAT_P status, LONG position, CONST RECT *limit)
{
	RECT area = window->scroll, visible, saved = clip;
	WORD handle, x;
	if (position < 0 || !status->timeline_zoom) return;
	x = (WORD)((LONG)window->scroll.x + PUF_FIXED_WIDTH +
	            position * status->timeline_zoom - window->doc.x);
	area.x += PUF_FIXED_WIDTH;
	area.w -= PUF_FIXED_WIDTH;
	area.y += PUF_HEADER_HEIGHT;
	area.h -= PUF_HEADER_HEIGHT;
	if (limit && !rc_intersect (limit, &area)) return;
	if (area.w <= 0 || area.h <= 0 || x < area.x || x >= area.x + area.w) return;
	line_default (vdi_handle);
	vswr_mode (vdi_handle, MD_XOR);
	/* A window redraw already owns the AES rectangle iterator. Drawing here
	   must not restart it, or the outer redraw skips the remaining rectangles. */
	if (window->opened > 0 && !limit)
	{
		handle = window->handle;
		wind_get (handle, WF_FIRSTXYWH, &visible.x, &visible.y, &visible.w, &visible.h);
		while (visible.w > 0 && visible.h > 0)
		{
			if (rc_intersect (&area, &visible))
			{
				set_clip (TRUE, &visible);
				timeline_line (x, visible.y, x, visible.y + visible.h - 1);
			}
			wind_get (handle, WF_NEXTXYWH, &visible.x, &visible.y, &visible.w, &visible.h);
		}
	}
	else
	{
		set_clip (TRUE, &area);
		timeline_line (x, area.y, x, area.y + area.h - 1);
	}
	line_default (vdi_handle);
	set_clip (TRUE, &saved);
}

PRIVATE BOOLEAN timeline_init_cube (WINDOWP window)
{
	STAT_P status = Status(window);
	RECT area = {0, 0, PUF_CUBE_SIZE, PUF_CUBE_SIZE};
	DISPOBJP cube;
	SPACESTATP space;
	WORD low, high, size, i;
	if (status->timeline_cube) return TRUE;
	timeline_init_font (status);
	cube = CreateCMOSpaceDispobj (window, WUERFEL, 0, &area, 0);
	if (!cube) return FALSE;
	cube->set_type (cube, DOTypeSpaceMode, MONO);
	cube->set_uni (cube, DOUniSpaceCrosshair, 1);
	cube->set_uni (cube, DOUniSpaceDisplay, 0);
	cube->set_uni (cube, DOUniSpaceVolume, 0);
	space = &cube->status->space;
	/* Fit the projected cube, not the larger CMO projection workspace. */
	low = PUF_CUBE_SIZE;
	high = 4 * PUF_CUBE_SIZE;
	while (low < high)
	{
		POINT_2D point;
		BOOLEAN fits = TRUE;
		size = (low + high + 1) / 2;
		area.x = area.y = (PUF_CUBE_SIZE - size) / 2;
		area.w = area.h = size;
		cube->set_work (cube, &area);
		for (i = 0; i < space->spaceform->num_vertices; i++)
		{
			space->projection (cube, &space->spaceform->vertex[i], &point);
			if (point.x < 0 || point.x >= PUF_CUBE_SIZE ||
			    point.y < 0 || point.y >= PUF_CUBE_SIZE)
			{
				fits = FALSE;
				break;
			}
		}
		if (fits) low = size;
		else high = size - 1;
	}
	status->timeline_cube_work = low;
	SpaceBackgroundCache (cube);
	status->timeline_cube = cube;
	return TRUE;
}

PRIVATE VOID timeline_cube (DISPOBJP cube, WORD size, WORD x, WORD y,
                            KOOR_SINGLE *koor, KOOR_SINGLE *old, BOOLEAN incremental, WORD row, WORD cube_size)
{
	RECT saved = clip, visible = {x, y, cube_size, cube_size}, work;
	SPACESTATP space;
	if (!rc_intersect (&saved, &visible)) return;
	set_clip (TRUE, &visible);
	size = max (1, size * cube_size / PUF_CUBE_SIZE);
	work.x = x + (cube_size - size) / 2;
	work.y = y + (cube_size - size) / 2;
	work.w = work.h = size;
	cube->set_work (cube, &work);
	space = &cube->status->space;
	space->color_signal = row + 1;
	space->position[0].x = (LONG)koor->koor.x * MAXDOKOOR / MAXKOOR;
	space->position[0].y = (LONG)koor->koor.y * MAXDOKOOR / MAXKOOR;
	space->position[0].z = (LONG)koor->koor.z * MAXDOKOOR / MAXKOOR;
	space->volume[0] = koor->volume;
	if (incremental)
	{
		/* The shared object moves between rows; only the crosshairs change. */
		cube->new = FALSE;
		space->pos_alt[0].x = (LONG)old->koor.x * MAXDOKOOR / MAXKOOR;
		space->pos_alt[0].y = (LONG)old->koor.y * MAXDOKOOR / MAXKOOR;
		space->pos_alt[0].z = (LONG)old->koor.z * MAXDOKOOR / MAXKOOR;
		space->vol_alt[0] = old->volume;
		space->kneu = TRUE;
	}
	line_default (vdi_handle);
	cube->draw (cube);
	cube->finished (cube);
	set_clip (TRUE, &saved);
	line_default (vdi_handle);
}

PRIVATE VOID timeline_selection_draw (WINDOWP window, STAT_P status, RECT *visible)
{
	RECT body = window->scroll, selection;
	LONG x1, x2, y1, y2;
	WORD xy[10], first, last;
	if (!status->timeline_selected) return;
	first = status->timeline_sel_first; last = status->timeline_sel_last;
	while (first <= last && !timeline_signal_visible (status, first)) first++;
	while (last >= first && !timeline_signal_visible (status, last)) last--;
	if (first > last) return;
	body.x += PUF_FIXED_WIDTH;
	body.w -= PUF_FIXED_WIDTH;
	body.y += PUF_HEADER_HEIGHT;
	body.h -= PUF_HEADER_HEIGHT;
	if (body.w <= 0 || body.h <= 0 || !rc_intersect (visible, &body)) return;
	x1 = (LONG)window->scroll.x + PUF_FIXED_WIDTH +
	     status->timeline_sel_start * status->timeline_zoom - window->doc.x - 2;
	x2 = (LONG)window->scroll.x + PUF_FIXED_WIDTH +
	     status->timeline_sel_end * status->timeline_zoom - window->doc.x + 2;
	y1 = timeline_track_top (window, status, first) + 1;
	y2 = timeline_track_top (window, status, last) + timeline_track_height (status) - 2;
	if (x1 < body.x) x1 = body.x;
	if (x2 >= body.x + body.w) x2 = body.x + body.w - 1;
	if (y1 < body.y) y1 = body.y;
	if (y2 >= body.y + body.h) y2 = body.y + body.h - 1;
	if (x1 > x2 || y1 > y2) return;
	selection = body;
	set_clip (TRUE, &selection);
	vswr_mode (vdi_handle, MD_XOR);
	vsl_type (vdi_handle, DOTTED);
	xy[0] = xy[8] = (WORD)x1; xy[1] = xy[9] = (WORD)y1;
	xy[2] = (WORD)x2; xy[3] = (WORD)y1;
	xy[4] = (WORD)x2; xy[5] = (WORD)y2;
	xy[6] = (WORD)x1; xy[7] = (WORD)y2;
	v_pline (vdi_handle, 5, xy);
	line_default (vdi_handle);
}

GLOBAL VOID wi_draw_mod (WINDOWP window)
{
	STAT_P status = Module(window)->status;
	RECT saved = clip, area;
	LONG first, last, index, current, value_index, x, step, millis;
	WORD row, lane, y, value, py, count, xy[256];
	WORD left = window->scroll.x + PUF_FIXED_WIDTH;
	WORD right = window->scroll.x + window->scroll.w;
	WORD track_height = timeline_track_height (status), lane_height = timeline_lane_height (status);
	WORD plot_rows = timeline_plot_rows (status), cube_size = timeline_cube_size (status);
	STRING text;
	KOOR_SINGLE *koor;

	if (!status->timeline_cube_update)
	{
		RECT clear = window->scroll;
		if (saved.w <= 0 || saved.h <= 0 ||
		    (rc_intersect (&saved, &clear) && clear.x == window->scroll.x &&
		     clear.y == window->scroll.y && clear.w == window->scroll.w &&
		     clear.h == window->scroll.h))
			clr_scroll (window);
		else if (clear.w > 0 && clear.h > 0)
			clr_area (&clear);
	}
	if (!status->koors_p || status->timeline_zoom <= 0) return;
	text_default (vdi_handle);
	InvalidVdiTextState ();
	line_default (vdi_handle);
	timeline_init_font (status);
	area = window->scroll;
	area.w = PUF_FIXED_WIDTH < area.w ? PUF_FIXED_WIDTH : area.w;
	area.h = PUF_HEADER_HEIGHT < area.h ? PUF_HEADER_HEIGHT : area.h;
	if (area.w > 0 && area.h > 0 && rc_intersect (&saved, &area))
	{
		sprintf (text, "+/- %dpx", status->timeline_zoom);
		v_gtext (vdi_handle, window->scroll.x + 2, window->scroll.y + 1, text);
	}

	area = window->scroll;
	area.x = left;
	area.w = right - left;
	area.h = PUF_HEADER_HEIGHT;
	if (area.w > 0 && rc_intersect (&saved, &area))
	{
		set_clip (TRUE, &area);
		step = 1;
		while (step * status->timeline_zoom < 12 * gl_wchar) step *= 2;
		first = (window->doc.x + area.x - left - 9 * gl_wchar) / (step * status->timeline_zoom);
		if (first < 0) first = 0;
		first *= step;
		last = (window->doc.x + area.x + area.w - left) / status->timeline_zoom;
		for (index = first; index <= last && index <= (LONG)status->max_events; index += step)
		{
			x = (LONG)left + index * status->timeline_zoom - window->doc.x;
			if (x + 2 < area.x + area.w && x + 2 + 9 * gl_wchar > area.x)
			{
				millis = index * QUANT;
				sprintf (text, "%02ld:%02ld.%03ld", millis / 60000,
				         (millis / 1000) % 60, millis % 1000);
				v_gtext (vdi_handle, (WORD)x + 2, window->scroll.y + 1, text);
			}
			if (x >= area.x && x < area.x + area.w)
				timeline_line ((WORD)x, window->scroll.y + gl_hchar + 1,
				               (WORD)x, window->scroll.y + gl_hchar + 3);
		}
		set_clip (TRUE, &saved);
	}

	area = window->scroll;
	area.y += PUF_HEADER_HEIGHT;
	area.h -= PUF_HEADER_HEIGHT;
	area.w = PUF_FIXED_WIDTH < area.w ? PUF_FIXED_WIDTH : area.w;
	current = status->timeline_render_locked ? status->timeline_render_pos :
	          timeline_index (status->posit, status->max_events);
	value_index = status->timeline_render_locked ? status->timeline_render_value_pos :
	              timeline_value_index (status);

	if (area.h > 0 && area.w > 0 && rc_intersect (&saved, &area))
	{
		set_clip (TRUE, &area);
		timeline_value_font (status);
		for (row = 0; row < MAXSIGNALS; row++)
		{
			LONG row_y = timeline_track_top (window, status, row);
			if (row_y < 0 || row_y + track_height <= area.y || row_y >= area.y + area.h) continue;
			y = (WORD)row_y;
			koor = status->timeline_render_locked ?
			       &status->timeline_render_values.koor[row] :
			       &status->koors_p[value_index].koor[row];
			if (!status->timeline_cube_update)
			{
				sprintf (text, "%d", row);
				vst_color (vdi_handle, row ? signal_color (row - 1) : BLACK);
				v_gtext (vdi_handle, window->scroll.x + 2, y + 2, text);
				vst_color (vdi_handle, BLACK);
			}
			timeline_cube (status->timeline_cube, status->timeline_cube_work,
			               window->scroll.x + 2 * gl_wchar,
			               y + (track_height - cube_size) / 2, koor,
			               &status->timeline_last_values.koor[row],
			               status->timeline_cube_update && status->timeline_render_locked &&
			               status->timeline_last_valid, row, cube_size);
			for (lane = 0; lane < 4; lane++)
			{
				DISPOBJP object;
				if (!timeline_lane_visible (status, lane)) continue;
				object = timeline_text (window, status, row, lane);
				if (!object) continue;
				{
					RECT text_area = object->work;
					if (!rc_intersect (&saved, &text_area)) continue;
				}
				SetTextDispobjValue (object, timeline_value (koor, lane));
				object->reset (object);
				object->start (object);
				object->draw (object);
				object->finished (object);
			}
			if (!status->timeline_cube_update)
				timeline_line (window->scroll.x, y + track_height - 1,
				               right - 1, y + track_height - 1);
		}
	}

	text_default (vdi_handle);
	InvalidVdiTextState ();
	area = window->scroll;
	area.x = left;
	area.w = right - left;
	area.y += PUF_HEADER_HEIGHT;
	area.h -= PUF_HEADER_HEIGHT;
	if (area.w > 0 && area.h > 0 && rc_intersect (&saved, &area))
	{
		set_clip (TRUE, &area);
		first = (window->doc.x + area.x - left) / status->timeline_zoom;
		if (first > 0) first--;
		last = (window->doc.x + area.x + area.w - left) / status->timeline_zoom + 1;
		if (last > (LONG)status->max_events) last = status->max_events;
		for (row = 0; row < MAXSIGNALS; row++)
		{
			LONG row_y = timeline_track_top (window, status, row);
			if (row_y < 0 || row_y + track_height <= area.y || row_y >= area.y + area.h) continue;
			y = (WORD)row_y;
			timeline_line (left, y + track_height - 1,
			               right - 1, y + track_height - 1);
			for (lane = 0; lane < 4; lane++)
			{
				count = 0;
				for (index = first; index <= last; index++)
				{
					value = timeline_value (&status->koors_p[index].koor[row], lane);
					py = y + 4 + lane * lane_height +
					     plot_rows - 1 - timeline_level_rows (value, lane, plot_rows);
					x = (LONG)left + index * status->timeline_zoom - window->doc.x;
					xy[count * 2] = (WORD)x;
					xy[count * 2 + 1] = py;
					count++;
					if (count == 128 || index == last)
					{
						if (count > 1) v_pline (vdi_handle, count, xy);
						xy[0] = xy[(count - 1) * 2];
						xy[1] = xy[(count - 1) * 2 + 1];
						count = 1;
					}
				}
			}
		}
	}
	timeline_selection_draw (window, status, &saved);
	if (status->timeline_cursor_valid && status->timeline_cursor_drawn != current)
	{
		LONG old_x = (LONG)left + status->timeline_cursor_drawn * status->timeline_zoom - window->doc.x;
		if (old_x >= saved.x && old_x < saved.x + saved.w)
			status->timeline_cursor_valid = FALSE;
	}
	{
		LONG x = (LONG)left + current * status->timeline_zoom - window->doc.x;
		if (x >= saved.x && x < saved.x + saved.w && saved.y < window->scroll.y + window->scroll.h &&
		    saved.y + saved.h > window->scroll.y + PUF_HEADER_HEIGHT)
		{
			timeline_cursor (window, status, current, &saved);
			status->timeline_cursor_drawn = current;
			status->timeline_cursor_valid = TRUE;
		}
	}
	set_clip (TRUE, &saved);
} /* wi_draw_mod */

PRIVATE VOID timeline_redraw_view (WINDOWP window)
{
	RECT area = window->scroll;
	area.x += PUF_FIXED_WIDTH;
	area.w -= PUF_FIXED_WIDTH;
	if (area.w > 0) redraw_window (window, &area);
}

GLOBAL volatile LONG puf_display_updates;

GLOBAL VOID timeline_display_updated (VOID) __attribute__((noinline));
GLOBAL VOID timeline_display_updated (VOID)
{
	puf_display_updates++;
}

PRIVATE VOID timeline_draw_text (WINDOWP window, STAT_P status, WORD row, WORD lane,
                                 KOOR_SINGLE *koor)
{
	RECT area, visible, saved = clip;
	DISPOBJP object = timeline_text (window, status, row, lane);
	WORD handle;
	if (!object) return;
	SetTextDispobjValue (object, timeline_value (koor, lane));
	if (!object->new) return;
	area = object->work;
	if (window->opened > 0)
	{
		handle = window->handle;
		wind_get (handle, WF_FIRSTXYWH, &visible.x, &visible.y, &visible.w, &visible.h);
		while (visible.w > 0 && visible.h > 0)
		{
			if (rc_intersect (&area, &visible))
			{
				set_clip (TRUE, &visible);
				object->start (object);
				object->draw (object);
			}
			wind_get (handle, WF_NEXTXYWH, &visible.x, &visible.y, &visible.w, &visible.h);
		}
	}
	else
	{
		set_clip (TRUE, &area);
		object->start (object);
		object->draw (object);
	}
	object->finished (object);
	set_clip (TRUE, &saved);
}

PRIVATE VOID timeline_delete_selection (WINDOWP window, BOOLEAN all, BOOLEAN from_position)
{
	STAT_P status = Module(window)->status;
	LONG start, end;
	WORD first, last, signal;
	BOOLEAN deleted = FALSE;
	if (status->play || status->record) { beep (); return; }
	if (all)
	{
		start = 1; end = status->max_events; first = 0; last = MAXSIGNALS - 1;
	}
	else if (status->timeline_selected)
	{
		start = status->timeline_sel_start; end = status->timeline_sel_end;
		first = status->timeline_sel_first; last = status->timeline_sel_last;
		if (status->timeline_sel_all)
			deleted = timeline_delete (status, start, end, 0, MAXSIGNALS - 1);
		else
			for (signal = first; signal <= last; signal++)
				if (timeline_signal_visible (status, signal))
					deleted |= timeline_delete (status, start, end, signal, signal);
		if (!deleted) { beep (); return; }
		status->timeline_selected = FALSE;
		window->milli = 1;
		timeline_redraw_view (window);
		return;
	}
	else if (from_position)
	{
		start = timeline_index (status->posit, status->max_events);
		if (start < 1) start = 1;
		end = status->max_events; first = 0; last = MAXSIGNALS - 1;
	}
	else return;
	if (!timeline_delete (status, start, end, first, last)) { beep (); return; }
	status->timeline_selected = FALSE;
	window->milli = 1;
	timeline_redraw_view (window);
}

PRIVATE BOOLEAN timeline_drag_selection (WINDOWP window, WORD anchor_x, WORD anchor_y, WORD x, WORD y)
{
	STAT_P status = Module(window)->status;
	WORD left = window->scroll.x + PUF_FIXED_WIDTH;
	WORD right = window->scroll.x + window->scroll.w;
	WORD first, last, anchor_row, current_row;
	BOOLEAN ruler = anchor_y < window->scroll.y + PUF_HEADER_HEIGHT;
	BOOLEAN changed;
	if (x < left) x = left;
	if (x >= right) x = right - 1;
	if (y < window->scroll.y + PUF_HEADER_HEIGHT)
		y = window->scroll.y + PUF_HEADER_HEIGHT;
	if (y >= window->scroll.y + window->scroll.h)
		y = window->scroll.y + window->scroll.h - 1;
	anchor_row = ruler ? 0 : timeline_row (window, anchor_y);
	current_row = ruler ? MAXSIGNALS - 1 : timeline_row (window, y);
	if (anchor_row < 0 || current_row < 0) return FALSE;
	first = anchor_row < current_row ? anchor_row : current_row;
	last = anchor_row > current_row ? anchor_row : current_row;
	changed = timeline_set_selection (status, timeline_sample (window, anchor_x),
	                                 timeline_sample (window, x), first, last);
	if (status->timeline_selected) status->timeline_sel_all = ruler;
	return changed;
}

PRIVATE VOID wi_click_timeline (WINDOWP window, MKINFO *mk)
{
	WORD x, y, buttons, modifiers;
	WORD left = window->scroll.x + PUF_FIXED_WIDTH;
	WORD right = window->scroll.x + window->scroll.w;
	if (!inside (mk->mox, mk->moy, &window->scroll) || mk->mox < left ||
	    mk->mox >= right || !(mk->momask & 1)) return;
	x = mk->mox; y = mk->moy;
	do
	{
		if (timeline_drag_selection (window, mk->mox, mk->moy, x, y))
			timeline_redraw_view (window);
		if (!(mk->mobutton & 1)) break;
		graf_mkstate (&x, &y, &buttons, &modifiers);
		if (!(buttons & 1))
		{
			if (timeline_drag_selection (window, mk->mox, mk->moy, x, y))
				timeline_redraw_view (window);
			break;
		}
		evnt_timer (10);
	} while (TRUE);
}

PRIVATE BOOLEAN wi_key_timeline (WINDOWP window, MKINFO *mk)
{
	STAT_P status = Module(window)->status;
	WORD zoom = status->timeline_zoom;
	LONG anchor = window->doc.x / zoom;
	if (mk->scan_code == DELETE || mk->scan_code == BACKSPACE || mk->ascii_code == DEL)
	{
		timeline_delete_selection (window, FALSE, FALSE);
		return TRUE;
	}
	if (mk->scan_code == ESCAPE || mk->ascii_code == ESC)
	{
		if (status->timeline_selected)
		{
			status->timeline_selected = FALSE;
			timeline_redraw_view (window);
		}
		return TRUE;
	}
	if (mk->ascii_code == '+' || mk->scan_code == PLUS)
	{
		if (zoom < 16) zoom *= 2;
	}
	else if (mk->ascii_code == '-' || mk->scan_code == MINUS)
	{
		if (zoom > 1) zoom /= 2;
	}
	else return wi_key_obj (window, mk);
	if (zoom != status->timeline_zoom)
	{
		RTMCLASSP module = Module(window);
		status->timeline_zoom = zoom;
		if (module->actual && module->actual->setup)
			((SET_P)module->actual->setup)->breite = zoom;
		window->doc.x = anchor * zoom;
		timeline_extent (window, status);
		set_sliders (window, HORIZONTAL, SLPOS | SLSIZE);
		timeline_redraw_view (window);
		{
			RECT area = window->scroll;
			area.w = PUF_FIXED_WIDTH < area.w ? PUF_FIXED_WIDTH : area.w;
			area.h = PUF_HEADER_HEIGHT < area.h ? PUF_HEADER_HEIGHT : area.h;
			if (area.w > 0 && area.h > 0) redraw_window (window, &area);
		}
	}
	return TRUE;
}

PRIVATE VOID timeline_update (WINDOWP window, STAT_P status)
{
	LONG current = timeline_index (status->posit, status->max_events);
	LONG cursor = current * status->timeline_zoom;
	LONG width = window->scroll.w - PUF_FIXED_WIDTH;
	LONG max_left = window->doc.w - window->scroll.w;
	LONG left = window->doc.x;
	RECT area;
	BOOLEAN mouse = FALSE;
	RECT cubes = {0, 0, 0, 0};
	BOOLEAN cube_changed = FALSE, rendered = FALSE;

	status->timeline_render_pos = current;
	status->timeline_render_value_pos = timeline_value_index (status);
	status->timeline_render_values = status->koors_p[status->timeline_render_value_pos];
	status->timeline_render_locked = TRUE;
	if (max_left < 0) max_left = 0;
	if (status->play) window->doc.x = timeline_page (cursor, left, width, max_left);
	if (!status->timeline_last_valid)
	{
		set_sliders (window, HORIZONTAL, SLPOS);
		redraw_window (window, &window->scroll);
		rendered = TRUE;
	}
	else
	{
		WORD row, lane;
		RECT body = window->scroll;
		LONG body_top = (LONG)window->scroll.y + PUF_HEADER_HEIGHT;
		LONG body_bottom = (LONG)window->scroll.y + window->scroll.h;
		body.y += PUF_HEADER_HEIGHT;
		body.h -= PUF_HEADER_HEIGHT;
		body.w = PUF_FIXED_WIDTH < body.w ? PUF_FIXED_WIDTH : body.w;
		for (row = 0; row < MAXSIGNALS; row++)
		{
			KOOR_SINGLE *old = &status->timeline_last_values.koor[row];
			KOOR_SINGLE *new = &status->timeline_render_values.koor[row];
			LONG top = timeline_track_top (window, status, row);
			if (top < 0 || top + timeline_track_height (status) <= body_top || top >= body_bottom ||
			    body.w <= 0 || body.h <= 0) continue;
			if (old->koor.x != new->koor.x || old->koor.y != new->koor.y ||
			    old->koor.z != new->koor.z)
			{
				area.x = window->scroll.x + 2 * gl_wchar;
				area.y = (WORD)(top + (timeline_track_height (status) - timeline_cube_size (status)) / 2);
				area.w = area.h = timeline_cube_size (status);
				if (rc_intersect (&body, &area))
				{
					if (!cube_changed) { cubes = area; cube_changed = TRUE; }
					else rc_union (&area, &cubes);
				}
			}
			for (lane = 0; lane < 4; lane++)
			{
				if (!timeline_lane_visible (status, lane) ||
				    timeline_value (old, lane) == timeline_value (new, lane)) continue;
				if (!mouse && window->opened > 0) { hide_mouse (); mouse = TRUE; }
				area.x = window->scroll.x + 54 + 2 * gl_wchar;
				area.y = (WORD)(top + 4 + lane * timeline_lane_height (status));
				area.x -= 1;
				area.y -= 2;
				area.w = 8 * status->timeline_font_width;
				area.h = status->timeline_font_height + 4;
				if (rc_intersect (&body, &area))
				{
					timeline_draw_text (window, status, row, lane, new);
					rendered = TRUE;
				}
			}
		}
		if (cube_changed)
		{
			status->timeline_cube_update = TRUE;
			redraw_window (window, &cubes);
			status->timeline_cube_update = FALSE;
			rendered = TRUE;
		}
		if (window->doc.x != left)
		{
			set_sliders (window, HORIZONTAL, SLPOS);
			status->timeline_cursor_valid = FALSE;
			timeline_redraw_view (window);
			rendered = TRUE;
		}
		else
		/* Redraw the full traversed range in case several samples were recorded. */
		{
			LONG first = current < status->timeline_last_pos ? current : status->timeline_last_pos;
			LONG last = current > status->timeline_last_pos ? current : status->timeline_last_pos;
			LONG edge = (LONG)window->scroll.x + PUF_FIXED_WIDTH;
			LONG right_edge = (LONG)window->scroll.x + window->scroll.w;
			LONG start = edge + first * status->timeline_zoom - window->doc.x -
			             status->timeline_zoom - 2;
			LONG end = edge + last * status->timeline_zoom - window->doc.x +
			           status->timeline_zoom + 2;
			if (start < edge) start = edge;
			if (end > right_edge) end = right_edge;
			if (status->record && current != status->timeline_last_pos && start < end)
			{
				area = window->scroll;
				area.x = (WORD)start;
				area.w = (WORD)(end - start);
				redraw_window (window, &area);
				rendered = TRUE;
			}
			else if (current != status->timeline_last_pos)
			{
				if (!mouse && window->opened > 0) { hide_mouse (); mouse = TRUE; }
				if (status->timeline_cursor_valid)
					timeline_cursor (window, status, status->timeline_cursor_drawn, NULL);
				timeline_cursor (window, status, current, NULL);
				status->timeline_cursor_drawn = current;
				status->timeline_cursor_valid = TRUE;
				rendered = TRUE;
			}
		}
		if (mouse) show_mouse ();
	}
	status->timeline_last_pos = current;
	status->timeline_last_values = status->timeline_render_values;
	status->timeline_last_valid = TRUE;
	status->timeline_render_locked = FALSE;
	if (rendered) timeline_display_updated ();
}

/*****************************************************************************/
/* Zeitablauf für Fenster                                                    */
/*****************************************************************************/

PRIVATE VOID wi_timer_mod (WINDOWP window)
{
	RTMCLASSP	module = Module (window);
	SHORT			refNum = (SHORT)module->special;
	STAT_P		status = module->status;
	LONG			numtasks;		
	
/* BD 2012_01_21: Midi blockieren*/
#if false
	/* Max. einen Event ausführen */
	numtasks = MidiCountDTasks(refNum);
	if (numtasks > 0)
	{
		MidiExec1DTask(refNum);
		/* Den Rest wegschmeissen */
		if (numtasks > 1)
			MidiFlushDTasks(refNum);
	} /* if numtasks */
#endif


	/* Alle Delayed-Tasks ausführen: play_task_puf() reiht pro Takt einen
		Precalc-Task ein (und Positionswechsel einen Reset-Task). Werden sie
		nicht hier im Hauptprogramm abgearbeitet, bleiben sie in der
		MidiShare-Warteschlange liegen und der Speicher der Events ist nach
		etwa zwei Minuten erschöpft. Begrenzt pro Aufruf, bei Rest sofort
		wieder dran. */
	/* Vorausberechnung der Module im Kontext des Hauptprogramms. Frueher
		per MidiDTask/MidiExec1DTask: der Kernel fuehrt den Task aber im
		Supervisor-Modus auf dem kleinen Systemstack aus, und die Module
		(GetPFloat/atof) brauchen dort mehrere KB Stack -> Absturz. */
	if (status->precalc_pending)
	{
		status->precalc_pending = FALSE;
		if (module->precalc) module->precalc (module);
	} /* if */
	if (refNum > 0)
	{
		LONG done = 0;
		for (numtasks = MidiCountDTasks (refNum); numtasks > 0 && done < MAX_DTASKS_PER_TIMER; numtasks--, done++)
			MidiExec1DTask (refNum);
		if (MidiCountDTasks (refNum) > 0)
		{
			window->milli = 1;		/* Rest beim nächsten Zeitereignis */
			if (window->opened > 0)
				timeline_update (window, status);
			return;
		} /* if */
	} /* if */
	window->milli = window->opened > 0 ? MILLI : 0;

	if (window->opened >0)
		timeline_update (window, status);

} /* wi_timer_mod */

/*****************************************************************************/
/* Kreieren eines Fensters                                                   */
/*****************************************************************************/

PUBLIC WINDOWP crt_mod (OBJECT *obj, OBJECT *menu, WORD icon)

{
	WINDOWP window;
	WORD    menu_height, inx;
	
	inx    = num_windows (CLASS_PUF, SRCH_ANY, NULL);
	window = create_window_obj (KIND, CLASS_PUF);
	
	if (window != NULL)
	{
		
		WINDOW_INITOBJ_OBJ
		if (!winit.w) window->scroll.w = INITW;
		if (!winit.h) window->scroll.h = INITH;

		window->flags     = FLAGS;
		window->icon      = icon;
		window->doc.x     = 0;
		window->doc.y     = 0;
		window->doc.w     = INITW / XFAC;
		window->doc.h     = 0;
		window->xfac      = XFAC;
		window->yfac      = YFAC;
		window->xunits    = XUNITS;
		window->yunits    = YUNITS;
		window->work.x    = window->scroll.x;
		window->work.y    = window->scroll.y - menu_height;
		window->work.w    = window->scroll.w;
		window->work.h    = window->scroll.h + menu_height;
		window->bg_color  = -1;
		window->mousenum  = ARROW;
		window->mouseform = NULL;
		window->milli     = MILLI;
		window->special   = 0;
		window->edit_obj  = 0;
		window->edit_inx  = 0;
		window->exit_obj  = 0;
		window->object    = 0;
		window->menu      = menu;
		window->hndl_menu = handle_menu_mod;
		window->draw		= wi_draw_mod;
		window->snap        = wi_snap_mod;
		window->click		= wi_click_timeline;
		window->key       = wi_key_timeline;
		window->timer     = wi_timer_mod;
		window->timer     = wi_timer_mod;
		window->showinfo  = info_mod;
		
        sprintf (window->name, "%s", puf_text [FPUFN].ob_spec.free_string);
		sprintf (window->info, puf_text [FPUFI].ob_spec.free_string, 0);
	} /* if */
	
	return (window);                      /* Fenster zurückgeben */
} /* crt_mod */

/*****************************************************************************/
/* Öffnen des Objekts                                                        */
/*****************************************************************************/

PUBLIC BOOLEAN open_mod (WORD icon)
{
	BOOLEAN ok = FALSE;
	WINDOWP window;
	STAT_P status;
	
	window = search_window (CLASS_PUF, SRCH_ANY, icon);
			
	if (window != NULL)
	{
		status = Status(window);
		if (window->opened == 0)
		{	
			if (!timeline_init_cube (window)) return FALSE;
			timeline_extent (window, status);
			status->timeline_last_valid = FALSE;
			ok = open_window (window);
			if (!ok) hndl_alert (ERR_NOOPEN);
		} /* if */
		else
		{
			top_window (window);
			ok = TRUE;
		}
	} /* if */
	return (ok);
} /* open_mod */

/*****************************************************************************/
/* Info des Objekts                                                          */
/*****************************************************************************/

PUBLIC BOOLEAN info_mod (WINDOWP window, WORD icon)
{
	RTMCLASSP	module = Module(window);
	WORD			ret;
	STRING		s;

	window = search_window (CLASS_DIALOG, SRCH_ANY, IPUF);
		
	if (window == NULL)
	{
		 form_center (puf_info, &ret, &ret, &ret, &ret);
		 window = crt_dialog (puf_info, NULL, IPUF, puf_text [FPUFIN].ob_spec.free_string, WI_MODAL);
	} /* if */
		
	if (window != NULL)
	{
		sprintf(s, "%-20s", PUFDATE);
		set_ptext (puf_info, PUFIVERDA, s);
		sprintf(s, "%-20s", __DATE__);
		set_ptext (puf_info, PUFCOMPILE, s);
		sprintf(s, "%-20s", PUFVERSION);
		set_ptext (puf_info, PUFIVERNR, s);
		if (module)
			sprintf(s, "%-20ld", module->status->max_events);
		else		
			sprintf(s, "(kein Modul selektiert)    ");
		set_ptext (puf_info, PUFIEVENTS, s);
			
		/* sprintf(s, "%-20ld           ", puf_free); */
		sprintf(s, "(ohne Funktion)");
		set_ptext (puf_info, PUFIFREE, s);

		if (! open_dialog (IPUF)) hndl_alert (ERR_NOOPEN);
	}
	
	return (window != NULL);
} /* info_mod */

/*****************************************************************************/
/* Kreiere Modul                                                             */
/*****************************************************************************/
PRIVATE	RTMCLASSP create (VOID)
{
	RTMCLASSP 	module;
	WINDOWP		window;
	STAT_P		status;
	FILE			*fp;
	SHORT			refNum;

	daktstatus("Initialisierung PUF", "Start");

	module = create_module (module_name, instance_count);
		
	if (module != NULL)
	{	
		module->class_number	= CLASS_PUF;
		module->icon			= &puf_desk[PUFICON];
		module->icon_position= IPUF;
		module->icon_number	= IPUF;	/* Soll bei Init vergeben werden */
		module->menu_title	= MPUFS;
		module->menu_position= MPUF;
		module->menu_item		= MPUF;	/* Soll bei Init vergeben werden */
		module->multiple		= FALSE;
		
		module->crt				= crt_mod;
		module->open			= open_mod;
		module->info			= info_mod;
		module->init			= init_puf;
		module->term			= term_mod;

		module->priority			= 50000L;
		module->object_type		= MODULE_OTHER;
		module->apply				= apply;
		module->reset				= reset;
		module->precalc			= precalc;
		module->message			= message;
		module->create				= create;
		module->destroy			= destroy_mod;
		module->test				= test_obj;
	
		module->file_pointer			= mem_alloc (sizeof (FILE));
		mem_set((VOID*)module->file_pointer, 0, (UWORD)sizeof(FILE));
		module->import_pointer		= mem_alloc (sizeof (FILE));
		mem_set((VOID*)module->import_pointer, 0, (UWORD)sizeof(FILE));
		module->setup_length			= sizeof(SETUP);
		module->location				= SETUPS_EXTERN;
		module->ram_modified 		= FALSE;
		module->max_setups		 		= MAXSETUPS;
		sprintf(module->file_name, 		"%sDEFAULT.PUF", setup_path);
		sprintf(module->file_extension,	"PUF");
		sprintf(module->file_version,		"PUF V 1.00\n");
		sprintf(module->import_name, 		"%sPUF.EXP", import_path);
		module->standard				= (SET_P)mem_alloc(sizeof(SETUP));
		module->actual->setup		= (SET_P)mem_alloc(sizeof(SETUP));
		module->edited->setup		= (SET_P)mem_alloc(sizeof(SETUP));
		module->status 				= (STATUS *)mem_alloc (sizeof(STATUS));
		module->stat_alt 				= (STATUS *)mem_alloc (sizeof(STATUS));
		module->load					= load_obj;
		module->save					= save_obj;
		module->get_dbox				= get_dbox;
		module->set_dbox				= set_dbox;
		module->get_edit				= get_edit_obj;
		module->set_edit				= set_edit_obj;
		module->get_setnr				= get_setnr_obj;
		module->set_setnr				= set_setnr_obj;
		module->set_nr					= set_nr_obj;
		module->set_store				= set_store_obj;
		module->set_recall			= set_recall_obj;
		module->set_ok					= set_ok_obj;
		module->set_cancel			= set_cancel_obj;
		module->set_standard			= set_standard_obj;
		module->send_messages		= send_messages;
		if (module->location == SETUPS_INTERN)
		{
			module->setups	= mem_alloc (sizeof (SETUP) * MAXSETUPS);
			mem_lset (module->setups, 0, sizeof (SETUP) * MAXSETUPS);
		} /* if */
		else
		{
		} /* else */
		/* Prüfen, ob DEFAULT-Datei vorhanden */
		if((fp=fopen(module->file_name, "rb"))!=0)
		{
			/* Wenn vorhanden, laden */
			fclose(fp);
			module->load(module, module->file_name, FALSE);
		} /* if */

		/* Status-Struktur initialisieren */
		status = module->status;
		mem_set(status, 0, (UWORD) sizeof(STATUS));
		status->play = FALSE;
		status->note_off = FALSE;
		status->timeline_zoom = PUF_DEFAULT_ZOOM;

		/* Temporärer Event */
		status->tmp_event.koors 	= &status->tmp_koors;
		status->tmp_event.tracks	= &status->tmp_tracks;
		status->tmp_event.volumes	= &status->tmp_vols;

		/* Standard-Module */
		status->varmodule = var_module;
		status->manmodule = man_module;
		status->tramodule = tra_module; 
		if (!init_events(module))
		{
			hndl_alert (ERR_NOMEMORY);
			destroy_obj (module);
			return NULL;
		}
		status->buffer_ready = TRUE;
		{
			STR128 filename;
			LONG count;
			WORD result;
			if (buffer_auto_filename (filename))
			{
				result = buffer_read (status, filename, &count);
				if (result != PUF_BUFFER_OK && result != PUF_BUFFER_MISSING)
					buffer_error (result, count, status->max_events);
			}
		}
		
		/* Setup-Strukturen initialisieren */
		init_standard(module);
		
		/* Fenster generieren */
		window = crt_mod (puf_setup, puf_menu, IPUF);
		/* Modul-Struktur einbinden */
		window->module		= (VOID*) module;
		module->window		= window;
		timeline_extent (window, status);
		refNum				= init_midishare();
		module->special	= (LONG) refNum;
		if (register_midi_module (modulep, refNum, module))
		{
			InstallFilter(refNum);
		}
		init_messages(module);

		/* Initialisierung auf erstes Setup */
		module->set_setnr(module, 0);		
	
		puf_module = module;	/* globaler Zeiger auf PUF-Modulparameter */
	} /* if */
	
	daktstatus("Initialisierung PUF", "Ende");

	return module;
} /* create */

/*****************************************************************************/
/* Lösche Objekt                                                            */
/*****************************************************************************/
PUBLIC VOID destroy_mod (RTMCLASSP module)
{
	STRING 	s;
	INT		refNum;
	STAT_P	status = module->status;
	WORD		count = 0;
	PUFEVP	event, header;
	WORD row, lane;
		
	refNum = (SHORT)module->special;
	if (msh_available && unregister_midi_module (modulep, refNum, module))
	{
		if (instance_count > 0) refNums[instance_count--] = 0;
		MidiClose (refNum);
	} /* if */
	sprintf (s, "%ld Events werden freigegeben ...", status->max_events);
	daktstatus(" PUF-Terminierung ", s);
	if (status->timeline_cube)
	{
		status->timeline_cube->delete (status->timeline_cube);
		status->timeline_cube = NULL;
	}
	for (row = 0; row < MAXSIGNALS; row++)
		for (lane = 0; lane < 4; lane++)
			if (status->timeline_text[row][lane])
				status->timeline_text[row][lane]->delete (status->timeline_text[row][lane]);

#if false
	header = status->header;
	event = NextEvent (header);
	while (event != header)
	{
		DestroyEvent (event);
		event = NextEvent (header);
		count++;
		if (count % 1000 == 0)
			set_daktstat((WORD)(100L*count/status->max_events));
	} /* while */
#else
	mem_free (status->events_p);
	mem_free (status->koors_p);
	mem_free (status->tracks_p);
	mem_free (status->vols_p);
#endif

	set_daktstat(100);
	close_daktstat();
	destroy_obj (module);	/* weiter mit Standard-Routine */
	if (puf_module == module) puf_module = NULL;
} /* destroy_mod */

/*****************************************************************************/
/* MidiShare initialisieren                                                  */
/*****************************************************************************/

PRIVATE SHORT init_midishare (VOID)
{
	/* Meldet ein neues Modul bei MidiShare an und gibt die refNum zurück */
	SHORT		refNum = 0;			/* temporäre Referenznummer */
	STRING	s;
	
	if (msh_available)
	{
		if (MidiShare())
		{
			if (instance_count <= max_instances)
			{
				if (instance_count == 0)
					sprintf (s, "PUF");
				else
					sprintf (s, "PUF %d", instance_count + 1);
				refNum = MidiGetNamedAppl(s); /* Alte Applikation schliessen */
				if (refNum > 0) MidiClose(refNum);
				refNum = MidiOpen(s);				/* Applikation für MidiShare öffnen	*/
			} /* if */
		} /* if */
	
		if (refNum == 0)
			 hndl_alert (ERR_NOMIDISHARE);
	
		if (refNum == MIDIerrSpace)			/* Prüfen genug Platz war */
		{
			 hndl_alert (ERR_MIDISHAREFULL);
		} /* if */
	
		if (refNum > 0)							/* Prüfen ob alles klar */
		{
			instance_count++;
			refNums[min(instance_count, max_instances)] = refNum;				/* Merken für term_mod */
			MidiSetRcvAlarm(refNum, receive_evts_puf);	/* Interrupt-Handler */		
			/* An alle anschließen */
			try_all_connect (refNum);
		} /* if */
	} /* if */
	
	return refNum;
	
} /* init_midishare */

PRIVATE VOID init_messages (RTMCLASSP module)
{
	WORD	signal;

	add_rcv(VAR_SET_PUF,  module);	/* Message einklinken */
	var_set_max(var_module, VAR_SET_PUF, MAXSETUPS);
	add_rcv(VAR_TRA_TEMPO, module);
	add_rcv(VAR_RECORD, module);	/* Message einklinken */
	for (signal = 0; signal<MAXSIGNALS; signal++)
	{
		add_rcv(VAR_PUF_REC_SIG0 + signal, module);	/* Message einklinken */
		add_rcv(VAR_PUF_PLAY_SIG0 + signal, module);	/* Message einklinken */
	}
	add_rcv(VAR_PUF_PLAY, module);	/* Message einklinken */
	add_rcv(VAR_PUF_PAUSE, module);	/* Message einklinken */
	add_rcv(VAR_PUF_ZEITL, module);	/* Message einklinken */

} /* init_messages */

PRIVATE VOID init_standard (RTMCLASSP module)
{
	SET_P			standard = module->standard;
	WORD			signal;

	mem_set(standard, 0, (UWORD) sizeof(SETUP));

	for (signal = 0; signal<MAXSIGNALS; signal++)
	{
		standard->anz_an[signal] = TRUE;

		standard->rec_an[signal] = TRUE;
		standard->rec_x[signal] = TRUE;
		standard->rec_y[signal] = TRUE;
		standard->rec_z[signal] = TRUE;
		standard->rec_vol[signal] = TRUE;
		standard->rec_dub[signal] = FALSE;

		standard->ausgabe[signal] = TRUE;
	} /* for */
	standard->anz_x = TRUE;
	standard->anz_y = TRUE;
	standard->anz_z = TRUE;
	standard->anz_vol = TRUE;
	standard->breite = PUF_DEFAULT_ZOOM;
	standard->hoehe = PUF_DEFAULT_HEIGHT;
	standard->reihenfolge = RSIGNALE;
} /* init_standard */

PRIVATE BOOLEAN init_events (RTMCLASSP module)
{
	STAT_P		status = module->status;
	LONG			event, max_events = 0, event_size;
	PUFEVP		location, previous, header = status->header, *locator = status->locator;
	KOOR_ALL		*koors;
	TRACK_ALL	*tracks;
	VOL_ALL		*volumes;
	WORD			x;
	STRING		s;
	BOOL			ok = FALSE;

	/* Die Hälfte des Speichers reservieren */
	event_size = sizeof(PUFEVENT)
						+sizeof(KOOR_ALL)
						+sizeof(TRACK_ALL)
						+sizeof(VOL_ALL);

	max_events = mem_avail()/(event_size)/2 ;
	/* Obergrenze: eine Stunde Aufnahme (8 Ereignisse/s bei QUANT=125ms).
		Die fruehere harte Grenze von 1000 (BD 2012_01_21) begrenzte die
		Aufnahme auf 2:05 Minuten; danach blieb der Puffer-Sequenzer
		stehen, waehrend die Transport-Uhr weiterlief. Auf dem TT regelt
		ohnehin der Speicher (die Haelfte des freien Heaps, mit
		Halbierungs-Fallback beim Allozieren). */
		if (max_events > 3600L*1000L/QUANT)
			max_events = 3600L*1000L/QUANT;
		
	/* Events verketten */
	sprintf (s, "%ld Events ...", max_events);
	daktstatus(" PUF-Initialisierung", s);

#if false
	header	= CreateEvent();
#else
	do {
		/* +1: index 0 is the circular-list dummy header node, indices
		   1..max_events hold the real events, so max_events+1 slots
		   are needed to avoid writing past the end of the arrays */
		header	= (PUFEVP) mem_alloc((max_events + 1) * sizeof(PUFEVENT));
		koors		= (KOOR_ALL*) mem_alloc((max_events + 1) * sizeof(KOOR_ALL));
		tracks	= (TRACK_ALL*) mem_alloc((max_events + 1) * sizeof(TRACK_ALL));
		volumes	= (VOL_ALL*) mem_alloc((max_events + 1) * sizeof(VOL_ALL));

		/* Prüfen ob Allozieren geklappt hat */
		if(!header || !koors || !tracks || !volumes)
		{
			/* Alles wieder freigeben, wenn nicht ok. */
			mem_free (header);
			mem_free (koors);
			mem_free (tracks);
			mem_free (volumes);
			if (!max_events)
			{
				close_daktstat ();
				return FALSE;
			}
			/* Kleineres Stück probieren */
			max_events /= 2;
		}
		else
			ok = TRUE;
	} while (!ok);

	/* Speicheradressen merken für mem_free() in destroy */
	status->events_p	= header;
	status->koors_p	= koors;
	status->tracks_p	= tracks;
	status->vols_p		= volumes;

	mem_lset(header, 0, (max_events + 1) * sizeof(PUFEVENT));
	mem_lset(koors, 0, (max_events + 1) * sizeof(KOOR_ALL));
	mem_lset(tracks, 0, (max_events + 1) * sizeof(TRACK_ALL));
	mem_lset(volumes, 0, (max_events + 1) * sizeof(VOL_ALL));

	/* Header Initialisieren */
	header->next = header;
	header->prev = header;
	header->event.koors	= &koors[0];	/* Zeiger auf zugehörigen KOOR_ALL Block */
	header->event.tracks	= &tracks[0];	/* Zeiger auf zugehörigen TRACK_ALL Block */
	header->event.volumes	= &volumes[0];	/* Zeiger auf zugehörigen VOL_ALL Block */
#endif

	/* Die Locator sind bereits Teil der Status-Struktur. */
	for (x = 0; x < 10; x++)
	{
		locator[x] = header;
	} /* for */
	
	event = 0;
	previous = header;
	ok = TRUE;
	while (ok && event<max_events)
	{
#if false
		location = CreateEvent ();
		event++;
#else
		event++;
		location = &header[event];					/* Zeiger auf diesen Event holen */
		location->event.koors	= &koors[event];	/* Zeiger auf zugehörigen KOOR_ALL Block */
		location->event.tracks	= &tracks[event];	/* Zeiger auf zugehörigen TRACK_ALL Block */
		location->event.volumes	= &volumes[event];	/* Zeiger auf zugehörigen VOL_ALL Block */
#endif
		if (location)
		{
			InsertEvent (previous, location);
			previous = location;
			if (event % 1000 == 0)
				set_daktstat((WORD)(100L*event/max_events));
		} /* if event */
		else ok = FALSE;
	} /* while */
	set_daktstat(100);
	status->max_events	= event;
	status->header			= header;		/* Zeiger auf Header-Event übernehmen */
	close_daktstat();
	return TRUE;
} /* init_events */

PRIVATE PUFEVP CreateEvent (VOID)
{
	PUFEVP 	event;
	BOOL		ok;
	
	event = new(PUFEVENT);
	event->event.koors	= new(KOOR_ALL);		/* Speicher für KOOR_ALL anfordern */
	event->event.tracks	= new(TRACK_ALL);		/* Speicher für KOOR_ALL anfordern */
	event->event.volumes	= new(VOL_ALL);		/* Speicher für KOOR_ALL anfordern */
	event->next = event;
	event->prev = event;
	/* Prüfen ob alles geklappt hat */
	ok = event && 
			event->event.koors &&
			event->event.tracks &&
			event->event.volumes;
	if (!ok)
	{ /* Speicher wieder freigeben */
		mem_free (event->event.koors);
		mem_free (event->event.tracks);
		mem_free (event->event.volumes);
		mem_free (event);
		return NULL;
	} /* if not ok */
	
	return event;
} /* CreateEvent */

PRIVATE VOID DestroyEvent (PUFEVP event)
{
	mem_free (event->event.koors);
	mem_free (event->event.tracks);
	mem_free (event->event.volumes);
	mem_free (event);
} /* DestroyEvent */

PRIVATE BOOL InsertEvent (PUFEVP prev, PUFEVP event)
{
	PUFEVP	next;
	
	if (prev && event)
	{
		next = prev->next;
		event->prev	= prev;
		event->next	= next;
		prev->next	= event;
		next->prev	= event;
		return TRUE;
	} /* if */
	return FALSE;
} /* InsertEvent */

PRIVATE BOOL RemoveEvent (PUFEVP event)
{
	PUFEVP	prev, next;
	
	if (event)
	{
		next = event->next;
		prev = event->prev;
		
		if (next && prev)
		{
			next->prev = prev;
			prev->next = next;
		} /* if next and prev */
		event->prev	= NULL;
		event->next	= NULL;
		return TRUE;
	} /* if */
	return FALSE;
} /* InsertEvent */

PRIVATE PUFEVP NextEvent (PUFEVP event)
{
	return event->next;
} /* NextEvent */

PRIVATE PUFEVP PrevEvent (PUFEVP event)
{
	return event->prev;
} /* PrevEvent */

/*****************************************************************************/
/* RSC öffnen                                                      		     */
/*****************************************************************************/

PRIVATE BOOLEAN init_rsc (VOID)

{
  WORD   i, y, iconw, iconh, iconr;
  STRING s, rsc_name;
#if GEM & (GEM2 | GEM3 | XGEM)
  BYTE   *p;
#endif

#if RSC_CREATE || XRSC_CREATE
#if RSC_CREATE
  rsc_create (gl_wbox, gl_hbox, NUM_TREE, NUM_OBS, NUM_FRSTR, NUM_FRIMG,
              rs_strings, rs_frstr, rs_bitblk, rs_frimg, rs_iconblk,
              rs_tedinfo, rs_object, (OBJECT **)rs_trindex, (RS_IMDOPE *)rs_imdope);
#endif
#if false
  alertmsg = &rs_strings [FREESTR];             /* Adresse der Fehlermeldungen */
#endif
  puf_setup = (OBJECT *)rs_trindex [PUF_SETUP]; /* Adresse der PUF-Setup-Box */
  puf_shelp = (OBJECT *)rs_trindex [PUF_SHELP];	/* Adresse der PUF-Setup-Hilfe */
  puf_help  = (OBJECT *)rs_trindex [PUF_HELP];	/* Adresse der PUF-Hilfe (allg)*/
  puf_desk  = (OBJECT *)rs_trindex [PUF_DESK];	/* Adresse des PUF-Desktops */
  puf_menu  = (OBJECT *)rs_trindex [PUF_MENU];  /* Adresse der PUF-Menüzeile */
  puf_text  = (OBJECT *)rs_trindex [PUF_TEXT];  /* Adresse der PUF-Texte */
  puf_info 	= (OBJECT *)rs_trindex [PUF_INFO];	/* Adresse der PUF-Info-Anzeige */
#else

  strcpy (rsc_name, PUF_RSC_NAME);                  /* Einsetzen des Modul-Resource-Namens */

  if (! rs_load (puf_rsc_ptr, rsc_name))
  {
    strcpy (s, "[3][Resource-File|");
    strcat (s, rsc_name);
    strcat (s, "?][ EXIT ]");
    beep ();
    form_alert (1, s);
    if (! deskacc) return (FALSE);
    menu_unregister (gl_apid);                  /* Wieder abmelden */
    while (TRUE) evnt_timer (65536L);             /* Lasse andere Prozesse ran */
  } /* if */

  rs_gaddr (puf_rsc_ptr, R_TREE,  PUF_MENU,	&puf_menu);    /* Adresse des PUF-Menüs */
  rs_gaddr (puf_rsc_ptr, R_TREE,  PUF_SETUP,	&puf_setup);   /* Adresse der PUF-Setup-Box */
  rs_gaddr (puf_rsc_ptr, R_TREE,  PUF_SHELP,	&puf_shelp);   /* Adresse der PUF-Setup-Hilfe */
  rs_gaddr (puf_rsc_ptr, R_TREE,  PUF_HELP,	&puf_help);    /* Adresse der PUF-Hilfe */
  rs_gaddr (puf_rsc_ptr, R_TREE,  PUF_DESK,	&puf_desk);    /* Adresse der PUF-Desktop */
  rs_gaddr (puf_rsc_ptr, R_TREE,  PUF_TEXT,	&puf_text);    /* Adresse der PUF-Texte */
  rs_gaddr (puf_rsc_ptr, R_TREE,  PUF_INFO,	&puf_info);    /* Adresse der PUF-Info-Anzeige */
#endif
#if XRSC_CREATE

for (i = 0; i < NUM_OBS; i++)
   xrsrc_obfix (&rs_object[i], 0);

#endif

	puf_menu[MPUFDELETEREST].ob_spec.free_string = "  L\224schen Auswahl/Pos. \001DEL";
	puf_setup[PUFANZXT].ob_spec.free_string = "~x";
	puf_setup[PUFANZY + 1].ob_spec.free_string = "~y";
	puf_setup[PUFANZZ + 1].ob_spec.free_string = "~z";
	puf_setup[PUFANZVOL + 1].ob_spec.free_string = "~v";
	fix_objs (puf_menu, TRUE);
	fix_objs (puf_setup, TRUE);
	fix_objs (puf_shelp, TRUE);
	fix_objs (puf_help, TRUE);
	fix_objs (puf_desk, TRUE);
	fix_objs (puf_text, TRUE);
	fix_objs (puf_info, TRUE);
	
	do_flags (puf_setup, PUFCANCEL, UNDO_FLAG);
	do_flags (puf_setup, PUFHELP, HELP_FLAG);

	menu_enable(menu, MPUF, TRUE);

	return (TRUE);
} /* init_rsc */

/*****************************************************************************/
/* RSC freigeben                                                      		  */
/*****************************************************************************/

PRIVATE BOOLEAN term_rsc (VOID)
{
  BOOLEAN ok = TRUE;

#if ((XRSC_CREATE|RSC_CREATE) == 0)
  ok = rs_free (puf_rsc_ptr) != 0;               /* Resourcen freigeben */
#endif

  return (ok);
} /* term_rsc */

/*****************************************************************************/
/* Initialisieren des Moduls                                                 */
/*****************************************************************************/

GLOBAL BOOLEAN init_puf (VOID)

{
	BOOLEAN		ok = TRUE;
	STR128 		s;
	
	ok &= init_rsc ();
	instance_count = load_create_infos (create, "PUF", max_instances);

	return (ok);
} /* init_puf */

/*****************************************************************************/
/* Terminieren des Moduls                                                    */
/*****************************************************************************/

PUBLIC BOOLEAN term_mod (VOID)
{
	BOOLEAN ok = TRUE;

	if (puf_module && puf_module->status && puf_module->status->buffer_ready &&
	    puf_module->status->buffer_dirty)
		ok &= buffer_auto_save (puf_module->status);
	ok &= term_rsc ();
	return (ok);
} /* term_mod */
