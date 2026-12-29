/*****************************************************************************/
/*                                                                           */
/* Modul: ED4.C                                                              */
/*                                                                           */
/* 4D-Editor                                                                 */
/*                                                                           */
/*****************************************************************************/
#define ED4VERSION "V 1.00"
#define ED4DATE "04.03.95"

/*****************************************************************************
 V 1.00
 - VAR_MAE_SPERRE_AUSSEN FALSE, 04.03.95
 - umstellung auf RTM_POSIT etc., 19.02.95
 V 0.03
 - ClickSetupField eingebaut, 30.01.95
 - MAXPERCENT ausgebaut, 03.01.95
 - CreateStandardEvent eingebaut und Standard-Event neu positioniert
 V 0.02	
 - Message-Funktionen erweitert
 V 0.01	28.11.94
 *****************************************************************************/

#include "import.h"
#include "global.h"
#include "windows.h"
#include "xrsrc.h"
#include "time.h"
#include <errno.h>
#include <stddef.h>
#include <gemx.h>
#include <mint/cookie.h>

#include "realtim5.h"
#include "ed4_mod.h"
#include "realtspc.h"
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
#include "ed4.h"
#include "ed4_props.h"

#if XRSC_CREATE
#include "ed4_mod.rsh"
#include "ed4_mod.rh"
#endif
/****** DEFINES **************************************************************/

#define KIND   (NAME|CLOSER|FULLER|MOVER|SIZER)
#define FLAGS  (WI_RESIDENT | WI_MOUSE | WI_NOSCROLL)
#define XFAC   gl_wbox                  /* X-Faktor */
#define YFAC   gl_hbox                  /* Y-Faktor */
#define XUNITS 1                        /* X-Einheiten fÅr Scrolling */
#define YUNITS 1                        /* Y-Einheiten fÅr Scrolling */
#define INITX  ( 2 * gl_wbox)           /* X-Anfangsposition */
#define INITY  ( 6 * gl_hbox)           /* Y-Anfangsposition */
#define INITW  (620)				         /* Anfangsbreite in Pixel */
#define INITH  (400)         				/* Anfangshîhe in Pixel */
#define MILLI  100                    	/* Millisekunden fÅr Zeitablauf */

#define MOD_RSC_NAME "ED4_MOD.RSC"		/* Name der Resource-Datei */

#define MAXSETUPS 100L					/* Anzahl der ED4-Setups */
#define ED4_CUE_V2_SIZE offsetof (SOUNDOBJ, motion)
#define ED4_PATH_OFFSET 1000

#define DIRECT_CONTROL 1					/* Steuerung direkt statt Åber VAR an/aus */

enum { ED4_INPUT_MAE, ED4_INPUT_MAA };

enum koor_states 
{USED, NEW, FREE};		/* Zustand der Koordinaten in den zwei Gruppen */

enum DTaskTypes {ED4DTaskReset, ED4DTaskPrecalc};	/* Delayed Task Typen */

PRIVATE WORD		instance_count = 0;			/* Anzahl der Instanzen */
PRIVATE CONST WORD max_instances = 1;			/* Max Anzahl Instanzen */
PRIVATE CONST STRING module_name = "ED4";		/* Name, fÅr Extension etc. */

/* Umwandlung von interner Koordinatendarstellung auf Midi-Format */
#define INTERN_TO_MIDI(koor) 64 + koor

/****** TYPES ****************************************************************/

typedef struct status *STAT_P;

typedef struct status
{
    UINT	editing		: 1	;	/* Event wird gerade eingefÅgt */
    UINT	play			: 1	;	/* PLAY gedrÅckt */
    UINT	record		: 1	;	/* RTM Record an/aus */
    UINT	ed4_record	: 1	;	/* ED4 Record an/aus */
    UINT	cycle			: 1	;	/* Cycle-Modus an/aus*/
    UINT	sync			: 1	;	/* synchron mitlaufen */
    UINT	note_off		: 1	;	/* Note-Off Events schicken */
    LONG	leftloc;					/* Linker Locator */
    LONG	rightloc;				/* Rechter Locator */
    LONG	posit;					/* SMPTE Zeit	*/
    ULONG play_generation;
    BOOLEAN	new;					/* Anzeige neu aufbauen */
    BOOLEAN	midi_new;			/* Koordinaten neu ausgeben */
    BOOLEAN	zeitl;				/* Zeitlupe */
    BOOLEAN	pause;				/* Pause: Sequencer anhalten */
    BOOLEAN	reset_flag;	/* Parameter wurden zurueckgesetzt */
    BOOLEAN	precalc_pending;
    BOOLEAN	property_open;
    WINDOWP		refwindow;
    RTMCLASSP	refmodule;
    SO_P			cue_list;		/* Kopf fÅr Liste der Sound-Events */
    
    WORD			z_cursor;		/* Durchlaufender Cursor */
    
    POS_3D		speed;			/* Koor/Quant */
    WORD			pos_x,			/* Vorwahl fÅr X-Pos des nÑchsten Objektes */
    pos_y;			/* Vorwahl fÅr Y-Pos des nÑchsten Objektes */
    WORD			volume;			/* Vorwahl fÅr Volume des nÑchsten Objektes */
    WORD			input_ch;		/* Vorwahl fÅr Input-Ch am CM des nÑchsten Objektes */
    
    BOOLEAN	anzeige[MAXSIGNALS],		/* Flags fÅr Anzeige an/aus */
    fadenkreuz[MAXSIGNALS]; /* Flags fÅr Fadenkreuz pro Signal */
    
    PUF_INF		tmp_event;		/* TemporÑrer Event fÅr play_task */
    KOOR_ALL		tmp_koors;		/*     "      Koordinaten */	
    TRACK_ALL	tmp_tracks;		/*     "      Tracks */
    VOL_ALL		tmp_vols;		/*     "      BIG-Volumes */
    PUF_INF		old_event;		/* Voriger Event fÅr play_task */
    KOOR_ALL		old_koors;		/*     "      Koordinaten */	
    TRACK_ALL	old_tracks;		/*     "      Tracks */
    VOL_ALL		old_vols;		/*     "      BIG-Volumes */
    TFilter		filter;				/* Midi-In-Filter	*/
    clock_t		start_cl,		/* Messung: Interrupt-Start */
    stop_cl,			/* 			Interrupt-Ende */
    last_update;	/* Messung fÅr Intervalldauer fÅr Fenster-Update */
    RTMCLASSP	manmodule,		/* Zugehîriges MAN-Modul */
    tramodule,		/* Zugehîriges TRA-Modul */
    varmodule;		/* Zugehîriges VAR-Modul */
} STATUS;

typedef struct setup *SET_P;
typedef struct setup
{
    WORD		rot_x,						/* Grafik-Parameter: Rotationen */
    rot_y,
    rot_z,
    distanz,						/* Distanz */
    persp;						/* Perspektive */
    WORD		modus;				/* In diesem F. benutzte Darstellung */
    BOOLEAN	innenraum;					/* Nur Innenraum anzeigen */
    BOOLEAN	pfeile;						/* Nur Innenraum anzeigen */
    WORD		raumform;					/* Raumform fÅr dieses Fenster */
    WORD		input_source;
    WORD		reserved;					/* Keeps the existing setup record size */
} SETUP;	/* EnthÑlt alle Parameter einer kompletten ED4-Einstellung */

/****** VARIABLES ************************************************************/
PRIVATE WORD	ed4_rsc_hdr;					/* Zeigerstruktur fÅr RSC-Datei */
PRIVATE WORD	*ed4_rsc_ptr = &ed4_rsc_hdr;		/* Zeigerstruktur fÅr RSC-Datei */
PRIVATE OBJECT *ed4_menu;
PRIVATE OBJECT *ed4_setup;
PRIVATE OBJECT *ed4_shelp;
PRIVATE OBJECT *ed4_help;
PRIVATE OBJECT *ed4_desk;
PRIVATE OBJECT *ed4_text;
PRIVATE OBJECT *ed4_info;
PRIVATE OBJECT *ed4_raum;
PRIVATE WINDOWP property_window;
PRIVATE RTMCLASSP property_module;
PRIVATE LONG cue_revision;
PRIVATE LONG next_sequence = 1;
PRIVATE SO_P property_event;
PRIVATE SOUNDOBJ property_original;
PRIVATE VOID (*property_close_previous) (WINDOWP);
PRIVATE BOOLEAN property_fixed;
PRIVATE CHAR sequence_label[16];
PRIVATE CHAR property_before[EC4CUEOK + 1][32];
PRIVATE ED4POINT path_draft[ED4_PATH_MAX];
PRIVATE WORD path_count, path_selected, path_start, path_mode;
PRIVATE BOOLEAN path_invalid;
PRIVATE LBOX_ITEM path_items[ED4_PATH_MAX];
PRIVATE LIST_BOX *path_list;
PRIVATE BOOLEAN path_list_checked, path_wdialog;
PRIVATE DISPOBJP path_preview;
PRIVATE WORD path_rows[ED4_PATH_ROWS] = {ED4PATHROW0,ED4PATHROW1,ED4PATHROW2,ED4PATHROW3,ED4PATHROW4,ED4PATHROW5};
PRIVATE WORD path_controls[] = {ED4PATHLIST,ED4PATHUP,ED4PATHDOWN,ED4PATHBACK,ED4PATHSLIDER};

PRIVATE RTMCLASSP	modulep[MAXMSAPPLS];			/* Zeiger auf Modul-Strukturen */
PRIVATE WORD		refNums[2];				/* Index 1..max_instances, siehe init_midishare */						/* Referenznummern */

/****** FUNCTIONS ************************************************************/

/* MidiShare Funktionen */
PUBLIC VOID			CDECL	receive_evts_ed4	_((SHORT refNum));
PUBLIC VOID			CDECL play_task_ed4		_((LONG date, SHORT refNum, LONG a1, LONG a2, LONG a3));
PUBLIC VOID			CDECL delayed_task_ed4	_((LONG date, SHORT refNum, LONG a1, LONG a2, LONG a3));
PRIVATE VOID		InstallFilter				_((SHORT refNum));

/* Interne ED4-Funktionen */
PRIVATE VOID		dsetup			_((WINDOWP refwindow));
PRIVATE VOID		click_setup		_((WINDOWP window, MKINFO *mk));
PRIVATE RTMCLASSP define_setup	_((WINDOWP window, RTMCLASSP refmodule));
PUBLIC VOID    	get_edit_setup		_((RTMCLASSP module));
PUBLIC BOOLEAN		set_setnr_setup	_((RTMCLASSP module, LONG setupnr));
PRIVATE BOOLEAN midi_out_ed4 (RTMCLASSP module, PUF_INF *akt, PUF_INF *alt, BOOLEAN force);

PRIVATE VOID 	position					_((RTMCLASSP module, LONG smpte));
PRIVATE VOID	start_record 		_((RTMCLASSP module));
PRIVATE VOID	tempo_up				_((RTMCLASSP module));
PRIVATE VOID	tempo_down			_((RTMCLASSP module));
PRIVATE BOOLEAN midi_out			_((RTMCLASSP module));
PRIVATE BOOLEAN send_event			_((RTMCLASSP module, INT miditrack, INT vel));
PRIVATE BOOLEAN send_stop 			_((RTMCLASSP module));
PRIVATE VOID	init_messages 		_((RTMCLASSP module));
PRIVATE VOID	init_standard 		_((RTMCLASSP module));
PRIVATE VOID	init_events 		_((RTMCLASSP module));
PRIVATE SHORT	init_midishare 	_((VOID));

PRIVATE VOID create_displayobs (WINDOWP window);
PRIVATE VOID ed4_text_work (WINDOWP window, RECT *area);

PRIVATE BOOLEAN	init_rsc			_((VOID));
PRIVATE BOOLEAN	term_rsc			_((VOID));

/* Sound Object Handling */
PRIVATE SO_P PrevSO (SO_P event);
PRIVATE SO_P NextSO (SO_P event);
PRIVATE SO_P CreateSO (VOID);
PRIVATE VOID DestroySO (SO_P event);
PRIVATE SO_P RemoveSO (SO_P event);
PRIVATE SO_P InsertSO (SO_P prev, SO_P event);
PRIVATE SO_P CopySO (SO_P dest, SO_P source);
PRIVATE SO_P CreateCopySO (SO_P source);
PRIVATE LONG CountSO (SO_P header);

PRIVATE SO_P FindSOByTime (LONG location, SO_P header);
PRIVATE SO_P NextSOByTime (LONG location, SO_P header);
PRIVATE SO_P PrevSOByTime (LONG location, SO_P header);
PRIVATE SO_P FindSOBySequence (LONG sequence, SO_P header);
PRIVATE SO_P InsertSOByTime (LONG location, SO_P event, SO_P header);
PRIVATE SO_P InsertSOByOwnTime (SO_P event, SO_P header);

PRIVATE VOID ComputeSOTimes (SO_P event);
PRIVATE SO_P CreateStandardEvent (RTMCLASSP module);

PRIVATE VOID init_standard (RTMCLASSP module);
PRIVATE BOOLEAN load_cues (RTMCLASSP module, CONST CHAR *filename);
PRIVATE BOOLEAN save_cues (RTMCLASSP module, CONST CHAR *filename);
PRIVATE VOID cue_filename (STR128 filename);
PRIVATE BOOLEAN load_ed4 (RTMCLASSP module, STR128 filename, BOOLEAN fileselect);
PRIVATE BOOLEAN save_ed4 (RTMCLASSP module, STR128 filename, BOOLEAN fileselect);
PRIVATE VOID property_set (OBJECT *tree, SO_P event);
PRIVATE VOID property_get (OBJECT *tree, SO_P event);
PRIVATE VOID property_open (WINDOWP refwindow);
PRIVATE VOID property_click (WINDOWP window, MKINFO *mk);
PRIVATE VOID property_close (WINDOWP window);
PRIVATE BOOLEAN property_apply (VOID);
PRIVATE VOID property_select (SO_P event);
PRIVATE VOID property_path_load (SO_P event);
PRIVATE VOID property_path_show (OBJECT *tree);
PRIVATE BOOLEAN property_path_get (OBJECT *tree);
PRIVATE BOOLEAN property_path_dirty (VOID);
PRIVATE VOID property_original_set (SO_P event);
PRIVATE VOID property_path_preview (WINDOWP window, BOOLEAN draw);
PRIVATE VOID property_path_list (OBJECT *tree, BOOLEAN redraw);
PRIVATE VOID property_path_select (WORD index);
PRIVATE VOID property_path_scroll (WINDOWP window, WORD first);
PRIVATE VOID property_path_draw (WINDOWP window);
PRIVATE VOID property_path_fields (OBJECT *tree);
PRIVATE VOID property_path_time (WINDOWP window, WORD obj, LONG value);
PRIVATE VOID property_path_value (WINDOWP window, WORD obj, LONG value);
PRIVATE WORD property_path_row (WORD obj);

PRIVATE VOID property_path_row_data (OBJECT *tree, WORD row, WORD index, BOOLEAN selected)
{
	WORD col, obj = ED4_PATH_ROW(row);
	CHAR *cell;
	ED4POINT *point = index >= 0 && index < path_count ? &path_draft[index] : NULL;
	for (col = 0; col < ED4_PATH_COLS; col++)
	{
		TEDINFO *ted = tree[ED4_PATH_CELL(row,col)].ob_spec.tedinfo;
		cell = ted->te_ptext;
		if (!point) *cell = 0;
		else switch (col)
		{
			case 0: sprintf (cell, "%d", index+1); break;
			case 1: sprintf (cell, "%02ld:%02ld:%02ld:%03ld", point->time/3600000L,
			                 (point->time/60000L)%60, (point->time/1000L)%60, point->time%1000L); break;
			case 2: sprintf (cell, "%d", point->x); break;
			case 3: sprintf (cell, "%d", point->y); break;
			case 4: sprintf (cell, "%d", point->z); break;
			case 5: sprintf (cell, "%d", point->volume); break;
		}
		ted->te_color = 0x1100;
		if (selected && point) do_state (tree, ED4_PATH_CELL(row,col), SELECTED);
		else undo_state (tree, ED4_PATH_CELL(row,col), SELECTED);
	}
	if (selected && point) do_state (tree, obj, SELECTED);
	else undo_state (tree, obj, SELECTED);
}

PRIVATE WORD property_path_row (WORD obj)
{
	WORD row;
	for (row = 0; row < ED4_PATH_ROWS; row++)
		if (obj >= ED4_PATH_ROW(row) && obj <= ED4_PATH_CELL(row,ED4_PATH_COLS-1)) return row;
	return NIL;
}

PRIVATE short __CDECL property_wdlg_set (struct SET_ITEM_args args)
{
	WORD row = property_path_row (args.obj_index);
	if (row >= 0)
		property_path_row_data (args.tree, row, args.item ? args.item->data1 : -1,
		                        args.item && args.item->selected);
	return args.obj_index;
}

PRIVATE void __CDECL property_wdlg_select (struct SLCT_ITEM_args args)
{
	if (args.item && args.item->data1 >= 0 && args.item->data1 < path_count)
	{
		path_selected = args.item->data1;
		property_path_fields (args.tree);
		property_path_preview (property_window, TRUE);
	}
}

PRIVATE VOID property_path_list (OBJECT *tree, BOOLEAN redraw)
{
	WORD i, a=0,b=0,c=0,d=0, max, height, y;
	LONG cookie;
	if (!path_list_checked)
	{
		path_list_checked = TRUE;
		if ((aes_global[0] >= 0x400 || Getcookie (C_MagX, &cookie) == 0) &&
		    appl_getinfo (AES_WDIALOG, &a, &b, &c, &d) && a)
			path_wdialog = TRUE;
	}
	for (i = 0; i < path_count; i++)
	{
		path_items[i].next = i+1 < path_count ? &path_items[i+1] : NULL;
		path_items[i].selected = i == path_selected;
		path_items[i].data1 = i; path_items[i].data2 = &path_draft[i]; path_items[i].data3 = NULL;
	}
	if (path_count <= ED4_PATH_ROWS)
	{
		do_flags (tree, ED4PATHSLIDER, HIDETREE);
		do_state (tree, ED4PATHUP, DISABLED); do_state (tree, ED4PATHDOWN, DISABLED);
	}
	else
	{
		undo_flags (tree, ED4PATHSLIDER, HIDETREE);
		undo_state (tree, ED4PATHUP, DISABLED); undo_state (tree, ED4PATHDOWN, DISABLED);
	}
	if (path_wdialog && property_window && property_window->opened)
	{
		if (!path_list)
			path_list = lbox_create (tree, property_wdlg_select, property_wdlg_set,
			                         path_count ? path_items : NULL, ED4_PATH_ROWS, path_start,
			                         path_controls, path_rows, LBOX_VERT|LBOX_AUTO|LBOX_REAL|LBOX_SNGL,
			                         100, NULL, NULL, 0, 0, 0, 0);
		else lbox_set_items (path_list, path_count ? path_items : NULL);
		if (path_list)
		{
			lbox_set_asldr (path_list, path_start, NULL);
			lbox_update (path_list, NULL);
			if (redraw) draw_object (property_window, ED4PATHLIST);
			return;
		}
	}
	max = max (0, path_count - ED4_PATH_ROWS);
	if (path_start > max) path_start = max;
	for (i = 0; i < ED4_PATH_ROWS; i++)
		property_path_row_data (tree, i, path_start+i < path_count ? path_start+i : -1,
		                        path_start+i == path_selected);
	height = tree[ED4PATHBACK].ob_height;
	tree[ED4PATHSLIDER].ob_height = path_count > ED4_PATH_ROWS ?
		max (gl_hbox, (LONG)height * ED4_PATH_ROWS / path_count) : height;
	y = max ? (LONG)(height-tree[ED4PATHSLIDER].ob_height)*path_start/max : 0;
	tree[ED4PATHSLIDER].ob_y = y;
	if (redraw && property_window && property_window->opened) draw_object (property_window, ED4PATHLIST);
}

PRIVATE VOID property_path_select (WORD index)
{
	if (index < 0 || index >= path_count) return;
	path_selected = index;
	if (path_selected < path_start) path_start = path_selected;
	if (path_selected >= path_start+ED4_PATH_ROWS) path_start = path_selected-ED4_PATH_ROWS+1;
	property_path_fields (property_window ? property_window->object : ed4_property_tree ());
	if (path_list) lbox_ascroll_to (path_list, path_start, NULL, NULL);
	property_path_list (property_window ? property_window->object : ed4_property_tree (), TRUE);
	if (property_window && property_window->opened) draw_object (property_window, ED4PATHBOX);
	property_path_preview (property_window, TRUE);
}

PRIVATE VOID property_path_scroll (WINDOWP window, WORD first)
{
	WORD max = max (0, path_count-ED4_PATH_ROWS);
	if (first < 0) first = 0;
	if (first > max) first = max;
	path_start = first;
	if (path_list) lbox_ascroll_to (path_list, first, NULL, NULL);
	else if (window && window->opened)
	{
		property_path_list (window->object, TRUE);
		draw_object (window, ED4PATHBACK);
	}
}

PRIVATE VOID property_path_preview (WINDOWP window, BOOLEAN draw)
{
	RECT area;
	SPACESTATP status;
	ED4POINT *point;
	if (!window || !window->object || !window->opened || path_mode != ED4_MOTION_PATH || !path_count) return;
	point = &path_draft[path_selected];
	objc_rect (window->object, ED4PATHCUBE, &area, FALSE);
	area.x++; area.y++; area.w -= 2; area.h -= 2;
	if (!path_preview)
	{
		path_preview = CreateSpaceDispobj (window, WUERFEL, 0, &area);
		if (!path_preview) return;
	}
	status = &path_preview->status->space;
	status->numpoints = 1; status->base = 0; status->line_width = 1;
	status->arrows = status->numbers = FALSE;
	status->crosshair[0] = status->display[0] = status->vol_line[0] = TRUE;
	status->position[0].x = point->x; status->position[0].y = point->y; status->position[0].z = point->z;
	status->volume[0] = point->volume; status->kneu = TRUE;
	path_preview->set_work (path_preview, &area);
	path_preview->new = TRUE;
	if (draw && window->opened > 0) redraw_window (window, &area);
}

PRIVATE VOID property_path_draw (WINDOWP window)
{
	RECT area, saved = clip;
	if (path_mode != ED4_MOTION_PATH || !path_count || !window || !window->object) return;
	property_path_preview (window, FALSE);
	if (!path_preview) return;
	objc_rect (window->object, ED4PATHCUBE, &area, FALSE);
	if (rc_intersect (&saved, &area))
	{
		set_clip (TRUE, &area);
		path_preview->draw (path_preview);
		path_preview->finished (path_preview);
		set_clip (TRUE, &saved);
	}
}

PRIVATE VOID property_path_time (WINDOWP window, WORD obj, LONG value)
{
	if (!path_count) return;
	if (value < 0) value = 0;
	path_draft[path_selected].time = value;
	SetPTime (window->object, obj, value);
	property_path_list (window->object, TRUE);
	property_path_preview (window, TRUE);
	draw_object (window, obj);
}

PRIVATE VOID property_path_value (WINDOWP window, WORD obj, LONG value)
{
	ED4POINT *point;
	if (!path_count) return;
	point = &path_draft[path_selected];
	if (obj == ED4PATHX) point->x = max (-MAXKOOR, min (MAXKOOR, value));
	if (obj == ED4PATHY) point->y = max (-MAXKOOR, min (MAXKOOR, value));
	if (obj == ED4PATHZ) point->z = max (-MAXKOOR, min (MAXKOOR, value));
	if (obj == ED4PATHV) point->volume = max (0, min (127, value));
	if (obj == ED4PATHX) value = point->x;
	if (obj == ED4PATHY) value = point->y;
	if (obj == ED4PATHZ) value = point->z;
	if (obj == ED4PATHV) value = point->volume;
	SetPWord (window->object, obj, value);
	property_path_list (window->object, TRUE);
	property_path_preview (window, TRUE);
	draw_object (window, obj);
}
/*** Sound-Objekt Handling ***********************************************************/

PRIVATE SO_P PrevSO (SO_P event)
{
    return event->prev;
} /* PrevSO */

PRIVATE SO_P NextSO (SO_P event)
{
    return event->next;
} /* NextSO */

PRIVATE SO_P CreateSO (VOID)
{
    SO_P	event, next;
    
    event = new(SOUNDOBJ);
    
    if(!event)
    {
        hndl_alert (ERR_NOMEMORY);
        return NULL;
    } /* if */
    
    mem_set(event, 0, (UWORD)sizeof(SOUNDOBJ));		
    return event;
    
} /* CreateSO */

PRIVATE VOID DestroySO (SO_P event)
{
    if (event)
    {
        /* Noch ausklinken ? */
        if (event->next)
        {
            RemoveSO (event);
        } /* if next */
        
        /* Speicher freigeben */
        ed4_path_release (event->path);
        mem_free (event);
    } /* if event */
} /* DestroySO */

PRIVATE SO_P RemoveSO (SO_P event)
{
    SO_P	next,	prev;
    
    if (event && event->prev && event->next)
    {
        prev = event->prev;
        next = event->next;
        
        /* Nachbarn verketten */
        prev->next = next;
        next->prev = prev;
        
        /* Event ausklinken */
        event->prev = NULL;
        event->next = NULL;
        cue_revision++;
        return event;
    } /* if event */
    
    return NULL;
} /* RemoveSO */

PRIVATE SO_P InsertSO (SO_P prev, SO_P event)
{
    SO_P next = prev->next;
    if (!event->sequence) event->sequence = next_sequence++;
    if (event->sequence >= next_sequence) next_sequence = event->sequence + 1;
    
    /* Event einklinken */
    event->prev	= prev;
    event->next	= next;
    prev->next	= event;
    next->prev	= event;
    cue_revision++;
    
    return event;
    
} /* InsertSO */

PRIVATE SO_P CopySO (SO_P dest, SO_P source)
{
    /* Kopiert alle Infos auûer Verkettung */
    SO_P prev = dest->prev, next = dest->next;
    
    /* Info komplett kopieren */
    ed4_cue_copy (dest, source);
    
    /* Verkettung wiederherstellen */
    dest->prev = prev;
    dest->next = next;
    
    return dest;
} /* CopySO */

PRIVATE SO_P CreateCopySO (SO_P source)
{
    /* Kopiert alle Infos in einen neuen Event */
    SO_P event;
    
    event = CreateSO();
    if (event) CopySO (event, source);
    
    return event;
} /* CreateCopySO */

PRIVATE LONG CountSO (SO_P header)
{
    SO_P event = NextSO(header);
    LONG num = 1;
    
    while (event != header)
    {
        num++;
        event = NextSO(event);
    } /* while */
    
    return num;
} /* CountSO */

PRIVATE VOID cue_filename (STR128 filename)
{
    strcpy (filename, setup_path);
    strcat (filename, "ED4.CUE");
}

PRIVATE BOOLEAN load_cues (RTMCLASSP module, CONST CHAR *filename)
{
    FILE *file;
    STR128 header;
    LONG count, size, i, saved_next = 1;
    BOOLEAN legacy, paths = FALSE;
    SOUNDOBJ data, temporary = {0};
    SO_P event, list, next;
    WORD motion, n, j;
    UBYTE record[12];
    ED4POINT points[ED4_PATH_MAX];
    STAT_P status = module->status;
    if (!status || !status->cue_list) return TRUE;
    list = status->cue_list;
    file = fopen (filename, "rb");
    if (!file) return errno == ENOENT ? TRUE : (hndl_alert_obj (module, ERR_MFOPEN), FALSE);
    if (!fgets (header, sizeof (header), file)) goto invalid;
    legacy = strcmp (header, "ED4 CUE V1\n") == 0;
    paths = strcmp (header, "ED4 CUE V3\n") == 0;
    if (!legacy && !paths && strcmp (header, "ED4 CUE V2\n") != 0) goto invalid;
    if (fread (&count, sizeof (count), 1, file) != 1 ||
        fread (&size, sizeof (size), 1, file) != 1 || count < 0 || count > 10000 ||
        size != (legacy ? ED4_CUE_V2_SIZE - sizeof (LONG) : ED4_CUE_V2_SIZE))
        goto invalid;
    if (!legacy && (fread (&saved_next, sizeof (saved_next), 1, file) != 1 || saved_next < 1))
        goto invalid;
    if (legacy) next_sequence = 1;
    temporary.next = temporary.prev = &temporary;
    for (i = 0; i < count; i++)
    {
        mem_set (&data, 0, sizeof (data));
        if (fread (&data, size, 1, file) != 1) goto invalid;
        data.next = data.prev = NULL;
        data.active = FALSE;
        if (paths)
        {
            if (fread (record, 1, 4, file) != 4) goto invalid;
            motion = (record[0] << 8) | record[1];
            n = (record[2] << 8) | record[3];
            if (motion != ED4_MOTION_SPEED && motion != ED4_MOTION_PATH) goto invalid;
            if (motion == ED4_MOTION_SPEED && n) goto invalid;
            if (motion == ED4_MOTION_PATH && (n < 2 || n > ED4_PATH_MAX)) goto invalid;
            for (j = 0; j < n; j++)
            {
                if (fread (record, 1, sizeof (record), file) != sizeof (record)) goto invalid;
                points[j].time = ((LONG)record[0] << 24) | ((LONG)record[1] << 16) |
                                  ((LONG)record[2] << 8) | record[3];
                points[j].x = (WORD)((record[4] << 8) | record[5]);
                points[j].y = (WORD)((record[6] << 8) | record[7]);
                points[j].z = (WORD)((record[8] << 8) | record[9]);
                points[j].volume = (record[10] << 8) | record[11];
            }
            if (motion == ED4_MOTION_PATH)
            {
                if (!ed4_path_valid (points, n)) goto invalid;
                data.path = ed4_path_new (points, n);
                if (!data.path) goto invalid;
            }
            data.motion = motion;
        }
        event = CreateCopySO (&data);
        ed4_path_release (data.path);
        if (!event) goto invalid;
        InsertSOByOwnTime (event, &temporary);
    }
    fclose (file);
    while (list->next != list) DestroySO (list->next);
    while (temporary.next != &temporary)
    {
        next = RemoveSO (temporary.next);
        InsertSO (list->prev, next);
    }
    if (saved_next > next_sequence) next_sequence = saved_next;
    return TRUE;
invalid:
    while (temporary.next && temporary.next != &temporary) DestroySO (temporary.next);
    fclose (file);
    hndl_alert_obj (module, ERR_FILEFORMAT);
    return FALSE;
}

PRIVATE BOOLEAN save_cues (RTMCLASSP module, CONST CHAR *filename)
{
    FILE *file = NULL;
    STR128 temporary;
    LONG count, size = ED4_CUE_V2_SIZE;
    SOUNDOBJ data;
    SO_P event, list;
    UBYTE record[12];
    WORD j;
    STAT_P status = module->status;
    if (!status || !status->cue_list) return TRUE;
    list = status->cue_list;
    count = CountSO (list) - 1;
    if (!file_sibling (filename, temporary, sizeof (temporary), ".TMP"))
    { hndl_alert_obj (module, ERR_MFWRITE); return FALSE; }
    file = fopen (temporary, "wb");
    if (!file) { hndl_alert_obj (module, ERR_MFOPEN); return FALSE; }
    if (fputs ("ED4 CUE V3\n", file) == EOF ||
        fwrite (&count, sizeof (count), 1, file) != 1 ||
        fwrite (&size, sizeof (size), 1, file) != 1 ||
        fwrite (&next_sequence, sizeof (next_sequence), 1, file) != 1) goto failure;
    for (event = list->next; event != list; event = event->next)
    {
        data = *event;
        data.next = data.prev = NULL;
        data.active = FALSE;
        if (data.motion == ED4_MOTION_PATH && (!data.path || !ed4_path_valid (data.path->points, data.path->count)))
            goto failure;
        if (fwrite (&data, ED4_CUE_V2_SIZE, 1, file) != 1) goto failure;
        record[0] = 0; record[1] = data.motion;
        j = data.path ? data.path->count : 0;
        record[2] = j >> 8; record[3] = j;
        if (fwrite (record, 1, 4, file) != 4) goto failure;
        for (j = 0; j < (data.path ? data.path->count : 0); j++)
        {
            ED4POINT *point = &data.path->points[j];
            record[0] = point->time >> 24; record[1] = point->time >> 16;
            record[2] = point->time >> 8; record[3] = point->time;
            record[4] = point->x >> 8; record[5] = point->x;
            record[6] = point->y >> 8; record[7] = point->y;
            record[8] = point->z >> 8; record[9] = point->z;
            record[10] = point->volume >> 8; record[11] = point->volume;
            if (fwrite (record, 1, sizeof (record), file) != sizeof (record)) goto failure;
        }
    }
    if (fclose (file) != 0) goto cleanup;
    if (!replace_file (filename, temporary)) goto cleanup;
    return TRUE;
failure:
    if (file) fclose (file);
cleanup:
    remove (temporary);
    hndl_alert_obj (module, ERR_MFWRITE);
    return FALSE;
}

PRIVATE BOOLEAN load_ed4 (RTMCLASSP module, STR128 filename, BOOLEAN fileselect)
{
    STR128 cues;
    BOOLEAN ok = load_obj (module, filename, fileselect);
    if (ok) { cue_filename (cues); ok = load_cues (module, cues); }
    return ok;
}

PRIVATE BOOLEAN save_ed4 (RTMCLASSP module, STR128 filename, BOOLEAN fileselect)
{
    STR128 cues;
    BOOLEAN ok = save_obj (module, filename, fileselect);
    if (ok) { cue_filename (cues); ok = save_cues (module, cues); }
    return ok;
}

/****** By-Time Funktionen ********/

PRIVATE SO_P FindSOByTime (LONG location, SO_P header)
{
    /* Findet letzten Event vor oder auf angegebener Zeit */
    SO_P event, next;
    
    if (location < header->cue_time)
        return header;
    
    event = header;
    next = NextSO (event);
    
    /* Noch nicht am Ende und immer noch nicht da? */
    while ((next != header) &&  (next->cue_time <= location))
    {
        event = next;
        next = NextSO (event);
    }
    
    return event;
} /* FindSOByTime */

PRIVATE SO_P NextSOByTime (LONG location, SO_P header)
{
    SO_P event;
    
    event = FindSOByTime (location, header);
    event = NextSO (event);
    
    return event;
} /* NextSOByTime */

PRIVATE SO_P PrevSOByTime (LONG location, SO_P header)
{
    SO_P event;
    
    event = FindSOByTime (location, header);
    event = PrevSO (event);
    
    return event;
} /* PrevSOByTime */

PRIVATE SO_P FindSOBySequence (LONG sequence, SO_P header)
{
    SO_P event;
    if (sequence <= 0) return header;
    for (event = header->next; event != header; event = event->next)
        if (event->sequence == sequence) return event;
    return header;
}

PRIVATE SO_P InsertSOByTime (LONG location, SO_P event, SO_P header)
{
    SO_P	prev;
    
    prev = FindSOByTime (location, header);
    InsertSO (prev, event);
    
    return event;
} /* InsertSOByTime */

PRIVATE SO_P InsertSOByOwnTime (SO_P event, SO_P header)
{
    return InsertSOByTime (event->cue_time, event, header);
} /* InsertSOByOwnTime */

PRIVATE VOID ComputeSOTimes (SO_P event)
{
    /* Berechnet entry und exit time fÅr 
     gegebenen CUE-Punkt und Geschwindigkeit */
    
    LONG duration;
    
    if (event->motion == ED4_MOTION_PATH && event->path && event->path->count >= 2)
    {
        event->cue_time = event->path->points[0].time;
        event->entry_time = event->path->points[0].time;
        event->exit_time = event->path->points[event->path->count - 1].time;
        return;
    }
    duration = 2L * MAXKOOR / (event->speed.z ? abs(event->speed.z) : 1) * QUANT;
    event->entry_time = event->cue_time - duration/2;
    event->exit_time	= event->cue_time + duration/2;
    
} /* ComputeSOTimes */

PRIVATE SO_P CreateStandardEvent (RTMCLASSP module)
{
    STAT_P		status = module->status;
    SO_P	event;
    WORD			signal;
    
    event = CreateSO ();
    if (event)
    {
        /* Auf akt. Werte setzen */
        event->entry_time 	= status->posit;
        /* DIV/0 verhindern durch Default Speed */
        event->speed.z			= (status->speed.z!=0) ? status->speed.z : 1;
        event->position[0].x = status->pos_x - 15;
        event->position[0].y = status->pos_y;
        event->position[1].x = 30;
        event->position[1].y = 0;
        event->position[1].z = 0;
        event->volume 			= status->volume;
        event->input_ch[0]	= status->input_ch;
        event->input_ch[1]	= status->input_ch+1;
        /* Restl. Signale abschalten */
        for (signal = 2; signal < MAXSIGNALS; signal++)
            event->input_ch[signal]	= -1;
        
        /* Cue-time ist erwarteter Nulldurchgang bei momentaner Geschw. */
        event->cue_time 		= MAXKOOR / abs(event->speed.z) * QUANT + status->posit;
        
        ComputeSOTimes (event);					
        
        /* Semaphore setzen */
        status->editing = TRUE;
        InsertSOByOwnTime (event, status->cue_list);
        status->input_ch = (status->input_ch + 1) % MAXINPUTS;
        /* Semaphore freigeben */
        status->editing = FALSE;
        
        return event;
    } /* if event */
    return NULL;
} /* CreateStandardEvent */

/*** Midi-Event-Verwaltung **************************************************************/

PUBLIC VOID CDECL receive_evts_ed4 (SHORT refNum)
{
    MidiEvPtr	event;
    LONG 			n;
    INT 			r;
    MidiEvPtr	myTask;
    RTMCLASSP	module = modulep[refNum], man = module->status->manmodule;
    STAT_P		status = module->status;
    WINDOWP		window = module->window;
    
    r = refNum;
    while ((event = MidiGetEv (r)) != NULL)
    {
        switch (EvType(event))
        {
            case typeRTMPosit:
                if (status->sync)
                {
                    status->posit 		= get_posit((MidiSTPtr)event);
                    position(module, status->posit);    /* find actual position */
                    module->reset(module);
                    status->new	  		= TRUE;
                    status->midi_new  = TRUE;
                    window->milli = 1;
                } /* if */
                break;
            case typeRTMCont:
                if (status->sync)
                {
                    status->posit 		= get_posit((MidiSTPtr)event);
                    status->play_generation++;
                    status->play = TRUE;
                    myTask = MidiTask(play_task_ed4, MidiGetTime() + QUANT, refNum, (LONG)status->play_generation, 0, 0);
                    window->milli = 1;
                    status->new	  = TRUE;
                    status->midi_new  = TRUE;
                } /* if */
                break;
            case typeRTMStop:
                if (status->sync)
                {
                    status->play_generation++;
                    module->reset(module);
                    status->posit 		= get_posit((MidiSTPtr)event);
                    if (status->play)
                    {
                        if (man>0)						/* MAN-Modul vorhanden ? */
                            if (man->reset >0)		/* MAN reset-Funktion da? */
                                (man->reset)(man);
                        send_stop (module);
                    }
                    status->play = FALSE;
                    window->milli = 1;
                    status->new	  = TRUE;
                    status->midi_new  = TRUE;
                } /* if */
                break;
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
                status->record 		= status->sync && get_record_on((MidiSTPtr)event);
                status->new	  = TRUE;
                status->midi_new  = TRUE;
                window->milli = 1;
                break;
        } /* switch */
        MidiFreeEv (event);
    } /* for */
} /* receive_evts_ed4 */

PUBLIC VOID CDECL delayed_task_ed4 (LONG date, SHORT refNum, LONG a1, LONG a2, LONG a3)
{
    /* Wird aufgerufen, um nicht EchtzeitfÑhige Funktionen auszufÅhren */
    RTMCLASSP	module 	= modulep[refNum];
    WORD action = (WORD)a1;
    
    switch (action)
    {
        case ED4DTaskReset:
            module->reset (module);
            break;
        case ED4DTaskPrecalc:
            module->precalc (module);
            break;
    } /* switch */
} /* delayed_task_ed4 */

PUBLIC VOID CDECL play_task_ed4 (LONG date, SHORT refNum, LONG a1, LONG a2, LONG a3)
{
    /* Wird soundso oft aufgerufen, um neue Daten in
     das Fenster einzublenden und neue Koordinaten zu berechnen und speichern */
    
    RTMCLASSP	module 	= modulep[refNum];
    STAT_P		status 	= module->status;
    SET_P			akt 		= module->actual->setup;
    WINDOWP		window 	= module->window;
    REG WORD 	signal;
    PUF_INF		*tmp = &module->status->tmp_event;
    PUF_INF		*old = &module->status->old_event;
    REG KOOR_SINGLE	*koor;			/* Koordinaten-Struktur */
    REG TRACK_SINGLE	*track;			/* Spur-Zuweisung */
    REG TRACK_SINGLE	*vol;				/* Volume-Info */
    MidiEvPtr	myTask;
    BOOLEAN		ret = FALSE,
    record 		= status->record,
    force			= status->new;
    
#ifdef TEST
    /* Zeitmessung */
    status->start_cl = MidiGetTime();
#endif
    
    if (refNum > 0 && status->play)
    {
        if ((ULONG)a1 != status->play_generation) return;
        window->milli = 1; /* So bald wie mîglich updaten */
        
        /* Wenn weiterhin aufgenommen/gespielt werden soll, 
         muû der Task wieder eingeklinkt werden */
        if (status->play)
        {
            /* Vor dem nÑchsten apply die Daten berechnen */
            status->precalc_pending = TRUE;
            myTask = MidiTask(play_task_ed4, MidiGetTime() + QUANT, refNum, (LONG)status->play_generation, 0, 0);
        } /* if play */
        
        /* Zeit weiterzÑhlen */
        status->posit += QUANT;
        
#if false
        /* Cycle Mode Handling */
        if (status->posit > status->rightloc)
        {
            if (status->cycle)
            {
                status->posit = status->leftloc;
            } /* if */
            else
                rtm_stop(refNum, status->posit); /* ... oder anhalten */
        } /* if */
#endif
        
        /* Zeiger auf Event setzen */
        koor		= tmp->koors->koor;
        track		= tmp->tracks->track;
        vol		= tmp->volumes->volume;
        
        /* Event aufbauen */
        mem_set (koor,  0, (UWORD) sizeof(KOOR_ALL));
        mem_set (track, -1, (UWORD) sizeof(TRACK_ALL));
        mem_set (vol,   0, (UWORD) sizeof(VOL_ALL));
        
        if (!status->editing && !status->property_open)
        {
            module->apply (module, tmp);
            
            if (status->posit != 0)
            {
                /* Midi-Ausgabe aufrufen mit neuem Event */
                ret = midi_out_ed4(module, tmp, old, force);
            } /* if */
            else	
            {
                /* Midi-Ausgabe aufrufen mit NULL Event */
                mem_set (koor, 0, (UWORD) sizeof(KOOR_ALL));
                mem_set (track, 0, (UWORD) sizeof(TRACK_ALL));
                mem_set (vol, 0, (UWORD) sizeof(VOL_ALL));
                /* Midi-Ausgabe aufrufen mit altem und neuen Event */
                ret = midi_out_ed4(module, tmp, NULL, TRUE);
            } /* else */
            
            /* Alte Werte kopieren */
            *old->koors = *tmp->koors;
            *old->tracks = *tmp->tracks;
            *old->volumes = *tmp->volumes;
        } /* if not editing */
        else ret = TRUE;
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
} /* play_task_ed4 */

PRIVATE VOID position (RTMCLASSP module, LONG posit)
{
    /* Locator auf SMPTE-Zeit setzen */
    STAT_P		status = module->status;
    
    status->posit = posit;
    status->new = TRUE;					/* Koor neu ausgeben */
    status->midi_new  = TRUE;
} /* position */

PRIVATE VOID InstallFilter (SHORT refNum)
{
    RTMCLASSP	module = modulep[refNum];
    STAT_P		status = module->status;
    TFilter		*filter = &status->filter;
    
    register int i;
    
    for (i = 0; i<256; i++)
    {
        AcceptBit(filter->port,i);		/* en provenance de tous les ports		*/
    } /* for */
    AcceptBit(filter->evType, typeRTMPosit);
    AcceptBit(filter->evType, typeRTMCont);
    AcceptBit(filter->evType, typeRTMStop);
    AcceptBit(filter->evType, typeRTMCycleSet);
    AcceptBit(filter->evType, typeRTMCycleOnOff);
    AcceptBit(filter->evType, typeRTMRecordOnOff);
    
    for (i = 0; i<16; i++)
        AcceptBit(filter->channel,i);	/* et sur tous les canaux Midi		*/
    
    MidiSetFilter( refNum, filter );   /* installe le filtre				*/
} /* InstallFilter */

PRIVATE	VOID start_record (RTMCLASSP module)
{
    STAT_P		status = module->status;
    SHORT			refNum = (SHORT)module->special;
    
    rtm_pos(refNum, 0L);
    send_variable(VAR_RECORD, TRUE);		/* RECORD  fÅr alle Module */
} /* start_record */

PRIVATE BOOLEAN midi_out_ed4 (RTMCLASSP module, PUF_INF *akt, PUF_INF *alt, BOOLEAN force)
{
    STAT_P		status	= module->status;
    UWORD 		signal;
    KOOR_SINGLE *akt_s, *alt_s;
    POINT_3D		*akt_p, *alt_p;			/* XYZ-Wert eines Signals */
    UBYTE 		trackbase;					/* Basiswert fÅr Key-Berechnung */
    BOOLEAN		xneu = FALSE,				/* X, Y, Z, Vol-Koordinate schicken */
    yneu = FALSE,
    zneu = FALSE,
    vneu = FALSE,
    ret = TRUE,
    new = status->midi_new;	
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
    
    for (signal = 1; signal < MAXSIGNALS; signal ++)
    {
        xneu = yneu = zneu = vneu = force;
        track = akt->tracks->track[signal];
        if(track >= 0 && track < 2*MAXINPUTS)
        {
            akt_s = &(akt->koors->koor[signal]);
            alt_s = &(alt->koors->koor[signal]);
            
            if (new || (track != alt->tracks->track[signal]))
            {
                /* Wenn sich Spur geÑndert hat, alles neu schicken */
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
            trackbase++;						/* nÑchste Koor */
            
            if (yneu)
            {
                if (signal>0) ret &= send_event (module, trackbase, INTERN_TO_MIDI(akt_p->y));
                send_variable(VAR_PUF_KOORY0 + signal, akt_p->y);
            } /* if */
            trackbase++;						/* nÑchste Koor */
            
            if (zneu)
            {
                if (signal>0) ret &= send_event (module, trackbase, INTERN_TO_MIDI(akt_p->z));
                send_variable(VAR_PUF_KOORZ0 + signal, akt_p->z);
            } /* if */
            trackbase++;						/* nÑchste Koor */
            
            if (vneu)
            {
                if (signal>0) ret &= send_event (module, trackbase, akt_s->volume);
                send_variable(VAR_PUF_VOL0 + signal, akt_s->volume);
            } /* if */
        } /* if */
    } /* for */
    
    status->midi_new = FALSE;					/* Koor ausgegeben */
    return (ret);
} /* midi_out_ed4 */

PRIVATE BOOLEAN	send_event (RTMCLASSP module, INT miditrack, INT vel)
{
    /* Track 0 ..63 */
    /* Einen Event rausschicken */
#if OUTPUT_MODULE
#else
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
            /* Spur zurÅckrechnen (33..64->1..32) */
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
#endif /* OUTPUT_MODULE */
    return TRUE;
} /* send_event */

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
            Port (e) = var_get_value (var_module, VAR_CMI_PORT1);
            MidiSendIm (refNum, e);
            ret &= TRUE;
        } /* if */
        e = MidiNewEv (typeStop);
        if (e)
        {
            Port (e) = var_get_value (var_module, VAR_CMI_PORT2);
            MidiSendIm (refNum, e);
            ret &= TRUE;
        } /* if */
        /* if (!ret)	hndl_alert_obj (module, ERR_MIDISHAREFULL); */
    } /* if */
    return ret;
} /* send_stop */

PUBLIC PUF_INF *apply	(RTMCLASSP module, PUF_INF *event)
{
    STAT_P		status = module->status;
    RTMCLASSP 	man = status->manmodule;
    SO_P			header = status->cue_list, object;
    LONG			posit = status->posit, obj_quants;
    WORD			signal = 1, z_cursor = status->z_cursor, 
    x, y, z, obj_signal, volume,
    *input_ch;
    ED4POINT point;
    TRACK_SINGLE	*track 	= event->tracks->track;
    KOOR_SINGLE		*koor 	= event->koors->koor;
    VOL_SINGLE		*vol 		= event->volumes->volume;
    
    
    /* Modul-Manager aufrufen */	
    if (man>0)					/* MAN-Modul vorhanden ? */
        if (man->apply >0)	/* MAN apply-Funktion da? */
            event = man->apply(man, event);	/* Werte werden verÑndert */
    track = event->tracks->track;
    koor = event->koors->koor;
    vol = event->volumes->volume;
    
    /* Position des durchlaufenden Cursors:
     immer genau so viele Punkte weitergehen wie Speed vorgibt */
    z_cursor += status->speed.z;
    if (z_cursor > MAXKOOR) z_cursor = -MAXKOOR;
    if (z_cursor < -MAXKOOR) z_cursor = MAXKOOR;
    status->z_cursor = z_cursor;
    
    koor[0].koor.x = status->pos_x;
    koor[0].koor.y = status->pos_y;
    koor[0].koor.z = z_cursor;
    track[0] 		= -1;				/* Keine Ausgabe fÅr FÅhrungspunkt */
    
    send_variable(VAR_PUF_KOORX0, koor[0].koor.x);
    send_variable(VAR_PUF_KOORY0, koor[0].koor.y);
    send_variable(VAR_PUF_KOORZ0, koor[0].koor.z);
    
    /* Default: Anzeige aus */
    for (signal = 0; signal < MAXSIGNALS; signal++)
        status->anzeige[signal] = FALSE;
    
    signal = 1;
    /* Liste der Events durchgehen */
    object = header->next;
    while (object != header)
    {
        if ((object->entry_time <= posit) && (object->exit_time >= posit) &&
            (object->motion != ED4_MOTION_PATH || ed4_path_at (object->path, posit, &point)))
        {
            if ( !object->active)
            {
                /* Objekt aktivieren */
                object->active = TRUE;
                status->new = TRUE;
                status->midi_new  = TRUE;
                if (object->ev_vel > 0 && module->special > 0)
                {
                    MidiEvPtr note = MidiNewEv (typeNote);
                    if (note)
                    {
                        Port (note) = object->ev_port;
                        Chan (note) = object->ev_ch;
                        Pitch (note) = object->ev_key;
                        Vel (note) = object->ev_vel;
                        Dur (note) = QUANT;
                        MidiSendIm ((SHORT)module->special, note);
                    }
                }
            } /* if not active */
            
            /* Objekt-Position berechnen */
            if (object->motion == ED4_MOTION_PATH)
            {
                x = point.x; y = point.y; z = point.z; volume = point.volume;
            }
            else
            {
                obj_quants = (posit - object->cue_time) / QUANT;
                x = object->position[0].x + object->speed.x * obj_quants;
                y = object->position[0].y + object->speed.y * obj_quants;
                z = object->speed.z * obj_quants;
                volume = object->volume;
            }
            input_ch = object->input_ch;
            for (obj_signal = 0; obj_signal < MAXSIGNALS; obj_signal++)
            {
                
                /* Max. 8 Objekte gleichzeitig herstellen */
                if (signal < MAXSIGNALS)
                {
                    if (input_ch[obj_signal] > -1)
                    {
                        
                        status->anzeige[signal] = TRUE;						
                        
                        if (obj_signal == 0)
                        {
                            koor[signal].koor.x 	= x;
                            koor[signal].koor.y 	= y;
                            koor[signal].koor.z 	= z;
                        }
                        else
                        {
                            /* Offset fÅr jedes Signal zu Objekt-Koordinaten addieren */
                            koor[signal].koor.x 	= x + object->position[obj_signal].x;
                            koor[signal].koor.y 	= y + object->position[obj_signal].y;
                            koor[signal].koor.z 	= z + object->position[obj_signal].z;
                        }
                        if (object->motion == ED4_MOTION_PATH)
                        {
                            koor[signal].koor.x = max (-MAXKOOR, min (MAXKOOR, koor[signal].koor.x));
                            koor[signal].koor.y = max (-MAXKOOR, min (MAXKOOR, koor[signal].koor.y));
                            koor[signal].koor.z = max (-MAXKOOR, min (MAXKOOR, koor[signal].koor.z));
                        }
                        koor[signal].volume 	= volume;
                        vol[signal]				= volume;
                        track[signal]			= input_ch[obj_signal];
                        /* SignalzÑhler erhîhen */
                        signal++;
                    } /* if input_ch */
                } /* if MAXSIGNALS */
            } /* for obj_signal */
        } /* if entry_time and exit_time */
        else if (object->active)
        {
            /* Objekt deaktivieren */
            object->active = FALSE;
            for (obj_signal = 0; obj_signal < MAXSIGNALS; obj_signal++)
            {
                
                /* Max. 8 Objekte gleichzeitig herstellen */
                if (signal < MAXSIGNALS)
                {
                    if (object->input_ch[obj_signal] > -1)
                    {
                        koor[signal].koor.x 	= 0;
                        koor[signal].koor.y 	= 0;
                        koor[signal].koor.z 	= 0;
                        koor[signal].volume 	= 0;
                        vol[signal]				= 0;
                        track[signal]			= object->input_ch[obj_signal];
                        status->anzeige[signal] = TRUE;	
                        /* SignalzÑhler erhîhen */
                        signal++;
                    } /* if input_ch */
                } /* if MAXSIGNALS */
            } /* for obj_signal */
        } /* else if still active */
        
        
        object = NextSO (object);
    } /* while */
    
    return event;
} /* apply */

PUBLIC VOID		reset	(RTMCLASSP module)
{
    /* ZurÅcksetzen von Werten */
    STAT_P	status	= module->status;
    RTMCLASSP man = status->manmodule;
    WINDOWP	window = module->window;
    SO_P			header = status->cue_list, object;
    
    status->reset_flag = TRUE;
    status->new = TRUE;
    status->midi_new  = TRUE;
    if (window) window->milli = 1;
    
    /* Liste der Events durchgehen */
    object = NextSO(header);
    while (object != header)
    {
        /* Objekt aktivieren */
        object->active = FALSE;
        object = NextSO (object);
    } /* while */
    
    if (man>0)					/* MAN-Modul vorhanden ? */
        if (man->reset)		/* MAN reset-Funktion da? */
            man->reset(man);
    
} /* reset */

PUBLIC VOID		precalc	(RTMCLASSP module)
{
    /* Vorausberechnung */
    STAT_P	status	= module->status;
    SET_P setup = module->actual->setup;
    RTMCLASSP man = status->manmodule;
    WORD source = setup->input_source == ED4_INPUT_MAA ? VAR_MAAX : VAR_MAEX;
    
    /* Vorausberechnung */
    if (man>0)					/* MAN-Modul vorhanden ? */
        if (man->precalc >0)	/* MAN precalc-Funktion da? */
            (man->precalc)(man);
    
#if DIRECT_CONTROL
    status->pos_x 		= var_get_value(var_module, source)*MAXKOOR/MAXPERCENT;
    status->pos_y 		= -var_get_value(var_module, source + 2)*MAXKOOR/MAXPERCENT;
    status->speed.z	= var_get_value(var_module, source + 1)/3;
    status->volume 	= 127;
#else
    status->pos_x 		= var_get_value(var_module, VAR_VAR0+0)*MAXKOOR/MAXPERCENT;
    status->pos_y 		= var_get_value(var_module, VAR_VAR0+1)*MAXKOOR/MAXPERCENT;
    status->speed.x	= var_get_value(var_module, VAR_VAR0+2)- MAXPERCENT/2;
    status->speed.y	= var_get_value(var_module, VAR_VAR0+3)- MAXPERCENT/2;
    status->speed.z	= var_get_value(var_module, VAR_VAR0+4)- MAXPERCENT/2;
    status->volume 	= var_get_value(var_module, VAR_VAR0+6);
#endif
    
    send_variable(VAR_ED4_PRESEL_POSX, 	status->pos_x);
    send_variable(VAR_ED4_PRESEL_POSY, 	status->pos_y);
    send_variable(VAR_ED4_PRESEL_VOL,  	status->volume);
    send_variable(VAR_ED4_SPEED, 			status->speed.z);
    
} /* precalc */

/*****************************************************************************/

PRIVATE VOID    get_dbox	(RTMCLASSP module)
{
    SET_P	ed = module->edited->setup;
    STRING 	s;
    
    get_ptext (ed4_setup, ED4GRAFIKX, s);
    sscanf (s, "%hd", &ed->rot_x);
    get_ptext (ed4_setup, ED4GRAFIKY, s);
    sscanf (s, "%hd", &ed->rot_y);
    get_ptext (ed4_setup, ED4GRAFIKZ, s);
    sscanf (s, "%hd", &ed->rot_z);
    get_ptext (ed4_setup, ED4GRAFIKPERSP, s);
    sscanf (s, "%hd", &ed->persp);
    
    ed->innenraum = get_checkbox (ed4_setup, ED4INNENRAUM);
    ed->input_source = get_checkbox (ed4_setup, ED4INPUTMAA) ? ED4_INPUT_MAA : ED4_INPUT_MAE;
    
} /* get_dbox */

PRIVATE VOID    set_dbox	(RTMCLASSP module)
{
    ED_P		edited 	= module->edited;
    SET_P		ed = edited->setup;
    STRING 	s;
    
    sprintf (s, "%d", ed->rot_x);
    set_ptext (ed4_setup, ED4GRAFIKX, s);
    sprintf (s, "%d", ed->rot_y);
    set_ptext (ed4_setup, ED4GRAFIKY, s);
    sprintf (s, "%d", ed->rot_z);
    set_ptext (ed4_setup, ED4GRAFIKZ, s);
    sprintf (s, "%d", ed->persp);
    set_ptext (ed4_setup, ED4GRAFIKPERSP, s);
    
    set_checkbox (ed4_setup, ED4INNENRAUM, ed->innenraum);
    set_checkbox (ed4_setup, ED4AUSSENWELT, !(ed->innenraum));
    set_checkbox (ed4_setup, ED4INPUTMAE, ed->input_source != ED4_INPUT_MAA);
    set_checkbox (ed4_setup, ED4INPUTMAA, ed->input_source == ED4_INPUT_MAA);
    
    copy_icon (&ed4_setup[ED4RAUMFORM], &ed4_raum[ed->raumform+1]);  /* Holen der Iconstruktur aus MTR_EBENEN Popup */
    if (edited->modified)
        sprintf (s, "%ld*", edited->number);
    else
        sprintf (s, "%ld", edited->number);
    set_ptext (ed4_setup, ED4SETNR , s);
} /* set_dbox */

/*****************************************************************************/
PUBLIC VOID		message	(RTMCLASSP module, WORD type, VOID *msg)
{
    MidiEvPtr	myTask;
    UWORD		variable;
    LONG		value;
    LONG		posit 	= ((MSG_RTM_POSIT *)msg)->posit;
    SO_P		tmp,
    *in1 = &((ED4_MSG *)msg)->in1,
    *in2 = &((ED4_MSG *)msg)->in2,
    *out1 = &((ED4_MSG *)msg)->out1,
    *out2 = &((ED4_MSG *)msg)->out2;
    STAT_P	status	= module->status;
    SET_P		akt		= module->actual->setup;
    WINDOWP	window	= module->window;
    WORD		refNum = (WORD)module->special;
    RTMCLASSP	 man = module->status->manmodule;
    
    switch((UWORD)type)
    {
        case RTM_POSIT:
            if (status->sync)
            {
                status->posit 			= posit;
                status->new	  		= TRUE;
                status->midi_new  = TRUE;
                module->reset(module);
                window->milli = 1;
            } /* if */
            break;
        case RTM_CONT:
            if (status->sync)
            {
                status->posit 			= posit;
                status->play_generation++;
                status->play = TRUE;
                myTask = MidiTask(play_task_ed4, MidiGetTime(), refNum, (LONG)status->play_generation, 0, 0);
                window->milli = 1;
                status->new	  = TRUE;
                status->midi_new  = TRUE;
            } /* if */
            break;
        case RTM_STOP:
            if (status->sync)
            {
                status->play_generation++;
                status->posit 			= posit;
                module->reset(module);
                status->play = FALSE;
                window->milli = 1;
                status->new	  = TRUE;
                status->midi_new  = TRUE;
            } /* if */
            break;
        case SET_VAR:
            variable = ((MSG_SET_VAR *)msg)->variable;
            value		= ((MSG_SET_VAR *)msg)->value;
            switch (variable)
            {
                case VAR_SET_ED4:
                    /* module->set_setnr(module, value); */
                    break;
                case VAR_RECORD:
                    status->record		= status->sync && value;
                    break;
                case VAR_ED4_PLAY:
                    if (status->sync && !value)
                    {
                        status->play_generation++;
                        if (status->play)
                        {
                            status->play = FALSE;
                            send_stop (module);
                        }
                    }
                    status->sync = (BOOLEAN)value;
                    status->record = status->sync && var_get_value (var_module, VAR_RECORD);
                    break;
                case VAR_PUF_PAUSE:
                    status->pause		= (BOOLEAN)value;
                    break;
                case VAR_PUF_ZEITL:
                    status->zeitl		= (BOOLEAN)value;
                    break;
                default:
                    break;
            } /* switch */
            window->milli = 1;
            status->new	  = TRUE;
            status->midi_new  = TRUE;
            break;
        case GET_FIRST_EVENT:
            ((ED4_MSG *)msg)->out1 = status->cue_list;
            break;
        case GET_NEXT_EVENT:
            if (*in1 && (*in1)->sequence)
            {
                tmp = FindSOBySequence ((*in1)->sequence, status->cue_list);
                ((ED4_MSG *)msg)->out1 = tmp != status->cue_list ? NextSO (tmp) : status->cue_list;
            }
            else
                ((ED4_MSG *)msg)->out1 = status->cue_list->next;
            break;
        case GET_PREV_EVENT:
            if (*in1 && (*in1)->sequence)
            {
                tmp = FindSOBySequence ((*in1)->sequence, status->cue_list);
                ((ED4_MSG *)msg)->out1 = tmp != status->cue_list ? PrevSO (tmp) : status->cue_list;
            }
            else
                ((ED4_MSG *)msg)->out1 = status->cue_list->prev;
            break;
        case MODIFY_EVENT:
            /* Ersetze alten Event durch neuen */
            tmp = *in1 ? FindSOBySequence ((*in1)->sequence, status->cue_list) : status->cue_list;
            if (tmp == status->cue_list && *in1)
                tmp = FindSOByTime ((*in1)->cue_time, status->cue_list);
            if (tmp != status->cue_list && (tmp->sequence == (*in1)->sequence || tmp->cue_time == (*in1)->cue_time))
            {
                RemoveSO (tmp);
                CopySO (tmp, *in1);
                ComputeSOTimes (tmp);
                InsertSOByOwnTime (tmp, status->cue_list);
            }
            break;
        case INSERT_EVENT:
            if (*in1)
            {
                tmp = CreateCopySO (*in1);
                if (tmp) { tmp->sequence = 0; ComputeSOTimes (tmp); InsertSOByOwnTime(tmp, status->cue_list); }
            }
            break;
        case DELETE_EVENT:
            tmp = *in1 ? FindSOBySequence ((*in1)->sequence, status->cue_list) : status->cue_list;
            if (tmp == status->cue_list && *in1)
                tmp = FindSOByTime ((*in1)->cue_time, status->cue_list);
            if (tmp != status->cue_list && (tmp->sequence == (*in1)->sequence || tmp->cue_time == (*in1)->cue_time))
            {
                DestroySO(tmp);
            }
            break;
        case GET_NUM_EVENTS:
            ((ED4_MSG *)msg)->long_out = CountSO (status->cue_list);
            break;
    } /* switch */
} /* message */

PRIVATE VOID    send_messages	(RTMCLASSP module)
{
    ED_P		actual = module->actual;
    SET_P		akt = actual->setup;
    WORD 		signal;
    STAT_P	status	= module->status;
    
    send_variable(VAR_SET_ED4, actual->number);
    
} /* send_messages */

/*****************************************************************************/
/* Setup-Behandlung                                                          */
/*****************************************************************************/

PUBLIC VOID    send_messages_setup	(RTMCLASSP module)
{
    RTMCLASSP refmodule = module->status->refmodule;
    
    if (refmodule)
        if (refmodule->send_messages)
            (refmodule->send_messages) (refmodule); 
} /* send_messages */

LOCAL VOID click_setup (WINDOWP window, MKINFO *mk)
{
    RTMCLASSP	module = Module(window);
    ED_P			edited 	= module->edited;
    SET_P			ed  = edited->setup;
    STRING 		s;
    WORD 			signal, offset;
    WORD			i, item;
    static		LONG x = 0;	
    
    if (sel_window != window) unclick_window (sel_window); /* Deselektieren */
    switch (window->exit_obj)
    {
        case ED4SETINC:
            module->set_nr (window, edited->number+1);
            break;
        case ED4SETDEC:
            module->set_nr (window, edited->number-1);
            break;
        case ED4SETNR:
            ClickSetupField (window, window->exit_obj, mk);
            break;
        case ED4SETSTORE:
            module->set_store (window, edited->number);
            break;
        case ED4SETRECALL:
            module->set_recall (window, edited->number);
            break;
        case ED4OK   :
            module->set_ok (window);
            break;
        case ED4CANCEL:
            module->set_cancel (window);
            break;
        case ED4HELP :
            module->help (module);
            undo_state (window->object, window->exit_obj, SELECTED);
            draw_object (window, window->exit_obj);
            break;
        case ED4STANDARD:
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
                set_ptext (ed4_setup, ED4SETNR, s);
                draw_object(window, ED4SETNR);
            } /* if */
            switch (window->exit_obj)
            {
                case ED4INPUTMAE:
                case ED4INPUTMAET:
                case ED4INPUTMAA:
                case ED4INPUTMAAT:
                    ed->input_source = (window->exit_obj == ED4INPUTMAA || window->exit_obj == ED4INPUTMAAT) ?
                                       ED4_INPUT_MAA : ED4_INPUT_MAE;
                    set_checkbox (ed4_setup, ED4INPUTMAE, ed->input_source == ED4_INPUT_MAE);
                    set_checkbox (ed4_setup, ED4INPUTMAA, ed->input_source == ED4_INPUT_MAA);
                    undo_state (window->object, ED4INPUTMAET, SELECTED);
                    undo_state (window->object, ED4INPUTMAAT, SELECTED);
                    draw_object (window, ED4INPUT);
                    break;
#if false
                case ED4LINIEALL:
                    for (signal = 0; signal<MAXSIGNALS; signal++)
                    {
                        offset=(ED4LINIE1-ED4LINIE0)*signal;
                        ed->anzeige[signal] = !ed->anzeige[signal];
                        set_checkbox (ed4_setup, ED4LINIE0 + offset, ed->anzeige[signal]);
                        draw_object(window, ED4LINIE0 + offset);
                    } /* for */
                    undo_state (window->object, window->exit_obj, SELECTED);
                    draw_object(window, window->exit_obj);
                    break;
                case ED4FADENALL:
                    for (signal = 0; signal<MAXSIGNALS; signal++)
                    {
                        offset=(ED4FADEN1-ED4FADEN0)*signal;
                        ed->fadenkreuz[signal] = !ed->fadenkreuz[signal];
                        set_checkbox (ed4_setup, ED4FADEN0 + offset, ed->fadenkreuz[signal]);
                        draw_object(window, ED4FADEN0 + offset);
                    } /* for */
                    undo_state (window->object, window->exit_obj, SELECTED);
                    draw_object(window, window->exit_obj);
                    break;
#endif
                case ED4RAUMFORM:
                    i = ed->raumform +1;
                    item = popup_menu (ed4_raum, ROOT, 0, 0, i, TRUE, mk->momask);
                    if ((item != NIL) && (item != i))
                    {
                        ed->raumform = item-1;
                        /* Holen der Iconstruktur aus ED4_RAUMFORM Popup */
                        copy_icon (&ed4_setup[ED4RAUMFORM], &ed4_raum[ed->raumform+1]);
                    } /* if */
                    undo_state (window->object, window->exit_obj, SELECTED);
                    draw_object (window, ROOT);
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
    WINDOWP		window;
    WORD			ret;
    
    window = search_window_object (CLASS_DIALOG, SRCH_ANY, ed4_setup);
    
    if (window == NULL)
    {
        form_center (ed4_setup, &ret, &ret, &ret, &ret);
        
        window = crt_dialog (ed4_setup, NULL, ED4_SETUP, ed4_text [FED4SN].ob_spec.free_string, WI_MODELESS);
    } /* if */
    
    if (window != NULL)
    {
        if (window->opened == 0)
        {
            module = define_setup(window, (RTMCLASSP)refwindow->module); 
            window->edit_obj = find_flags (ed4_setup, ROOT, EDITABLE);
            window->edit_inx = NIL;
            
            module->set_edit (module);
            module->set_dbox (module);
            undo_state (window->object, ED4HELP, DISABLED);
            if (!open_window (window)) hndl_alert (ERR_NOOPEN);
        } /* if */
        else top_window (window);
        
    } /* if */
} /* dsetup */

PRIVATE RTMCLASSP define_setup (WINDOWP window, RTMCLASSP refmodule)
{
    window->click = click_setup;
    window->key = wi_key_obj;
    window->showinfo = info_mod;
    window->showhelp = showhelp_obj;
    window->module = (VOID *)refmodule;
    return refmodule;
} /* define_setup */

PUBLIC VOID    get_edit_setup	(RTMCLASSP module)
{
    RTMCLASSP refmodule = module->status->refmodule;
    
    get_edit_obj (module);
    refmodule->reset (refmodule);
    
} /* get_edit_obj */

PUBLIC BOOLEAN	set_setnr_setup	(RTMCLASSP module, LONG setupnr)
{
    RTMCLASSP refmodule = module->status->refmodule;
    BOOLEAN ret;
    
    ret = set_setnr_obj (module, setupnr);
    refmodule->reset (refmodule);
    return ret;
} /* set_setnr_setup */

PRIVATE VOID property_set (OBJECT *tree, SO_P event)
{
    WORD signal, offset = EC4SIG3 - EC4SIG2;
    WORD i;
    BOOLEAN draw = property_window && property_window->opened && property_window->object == tree;
    if (draw)
    {
        for (i = 0; i <= EC4CUEOK; i++)
        {
            property_before[i][0] = 0;
            if (OB_TYPE (tree, i) == G_FTEXT || OB_TYPE (tree, i) == G_FBOXTEXT ||
                OB_TYPE (tree, i) == G_TEXT || OB_TYPE (tree, i) == G_BOXTEXT)
                if (tree[i].ob_spec.tedinfo->te_ptext)
                    snprintf (property_before[i], sizeof (property_before[i]), "%s", tree[i].ob_spec.tedinfo->te_ptext);
        }
    }
    snprintf (sequence_label, sizeof (sequence_label), "%ld", event->sequence);
    set_ptext (tree, EC4CUEID, sequence_label);
    SetPTime (tree, EC4CUETIME, event->cue_time);
    SetPTime (tree, EC4ENTRYTIME, event->entry_time);
    SetPTime (tree, EC4EXITTIME, event->exit_time);
    SetPFloat (tree, EC4SPEEDX, event->speed.x);
    SetPFloat (tree, EC4SPEEDY, event->speed.y);
    SetPFloat (tree, EC4SPEEDZ, event->speed.z);
    SetPWord (tree, EC4VOLUME, event->volume);
    SetPWord (tree, EC4SIG1CHANNEL, event->input_ch[0] + 1);
    SetPFloat (tree, EC4POSX, event->position[0].x);
    SetPFloat (tree, EC4POSY, event->position[0].y);
    for (signal = 1; signal < MAXSIGNALS - 1; signal++)
    {
        SetPWord (tree, EC4SIG2CHANNEL + (signal - 1) * offset, event->input_ch[signal] + 1);
        SetPFloat (tree, EC4SIG2OFFX + (signal - 1) * offset, event->position[signal].x);
        SetPFloat (tree, EC4SIG2OFFY + (signal - 1) * offset, event->position[signal].y);
        SetPFloat (tree, EC4SIG2OFFZ + (signal - 1) * offset, event->position[signal].z);
    }
    SetPWord (tree, EC4KEY, event->ev_key);
    SetPWord (tree, EC4CHANNEL, event->ev_ch);
    SetPWord (tree, EC4VELOCITY, event->ev_vel);
    SetPWord (tree, EC4PORT, event->ev_port);
    property_path_show (tree);
    if (draw)
    {
        for (i = 0; i <= EC4CUEOK; i++)
            if ((OB_TYPE (tree, i) == G_FTEXT || OB_TYPE (tree, i) == G_FBOXTEXT ||
                 OB_TYPE (tree, i) == G_TEXT || OB_TYPE (tree, i) == G_BOXTEXT) &&
                tree[i].ob_spec.tedinfo->te_ptext &&
                strcmp (property_before[i], tree[i].ob_spec.tedinfo->te_ptext) != 0)
                draw_object (property_window, i);
        draw_object (property_window, ED4PATHBOX);
    }
}

PRIVATE VOID property_get (OBJECT *tree, SO_P event)
{
    WORD signal, offset = EC4SIG3 - EC4SIG2, value;
    GetPTime (tree, EC4CUETIME, &event->cue_time);
    GetPTime (tree, EC4ENTRYTIME, &event->entry_time);
    GetPTime (tree, EC4EXITTIME, &event->exit_time);
    GetPFloat (tree, EC4SPEEDX, &event->speed.x);
    GetPFloat (tree, EC4SPEEDY, &event->speed.y);
    GetPFloat (tree, EC4SPEEDZ, &event->speed.z);
    GetPWord (tree, EC4VOLUME, &event->volume);
    event->volume = max (0, min (127, event->volume));
    GetPWord (tree, EC4SIG1CHANNEL, &value);
    event->input_ch[0] = value > 0 && value <= 2 * MAXINPUTS ? value - 1 : -1;
    GetPFloat (tree, EC4POSX, &event->position[0].x);
    GetPFloat (tree, EC4POSY, &event->position[0].y);
    for (signal = 1; signal < MAXSIGNALS - 1; signal++)
    {
        GetPWord (tree, EC4SIG2CHANNEL + (signal - 1) * offset, &value);
        event->input_ch[signal] = value > 0 && value <= 2 * MAXINPUTS ? value - 1 : -1;
        GetPFloat (tree, EC4SIG2OFFX + (signal - 1) * offset, &event->position[signal].x);
        GetPFloat (tree, EC4SIG2OFFY + (signal - 1) * offset, &event->position[signal].y);
        GetPFloat (tree, EC4SIG2OFFZ + (signal - 1) * offset, &event->position[signal].z);
    }
    GetPWord (tree, EC4KEY, &event->ev_key);
    GetPWord (tree, EC4CHANNEL, &event->ev_ch);
    GetPWord (tree, EC4VELOCITY, &event->ev_vel);
    GetPWord (tree, EC4PORT, &event->ev_port);
    event->ev_key = max (0, min (127, event->ev_key));
    event->ev_ch = max (0, min (15, event->ev_ch));
    event->ev_vel = max (0, min (127, event->ev_vel));
    event->ev_port = max (0, min (255, event->ev_port));
    if (event->entry_time > event->exit_time)
    {
        LONG swap = event->entry_time;
        event->entry_time = event->exit_time;
        event->exit_time = swap;
    }
    if (path_mode == ED4_MOTION_PATH) property_path_get (tree);
}

PRIVATE VOID property_original_set (SO_P event)
{
	ed4_cue_copy (&property_original, event);
}

PRIVATE VOID property_path_default (SO_P event)
{
	ED4POINT *a = &path_draft[0], *b = &path_draft[1];
	LONG d;
	memset (path_draft, 0, sizeof (path_draft));
	a->time = event->entry_time >= 0 ? event->entry_time : 0;
	b->time = event->exit_time > a->time ? event->exit_time : a->time + ED4_PATH_OFFSET;
	d = (a->time - event->cue_time) / QUANT;
	a->x = max (-MAXKOOR, min (MAXKOOR, event->position[0].x + event->speed.x * d));
	a->y = max (-MAXKOOR, min (MAXKOOR, event->position[0].y + event->speed.y * d));
	a->z = max (-MAXKOOR, min (MAXKOOR, event->speed.z * d));
	d = (b->time - event->cue_time) / QUANT;
	b->x = max (-MAXKOOR, min (MAXKOOR, event->position[0].x + event->speed.x * d));
	b->y = max (-MAXKOOR, min (MAXKOOR, event->position[0].y + event->speed.y * d));
	b->z = max (-MAXKOOR, min (MAXKOOR, event->speed.z * d));
	a->volume = b->volume = max (0, min (127, event->volume));
	path_count = 2; path_selected = 0; path_start = 0; path_invalid = FALSE;
}

PRIVATE VOID property_path_load (SO_P event)
{
	path_mode = event->motion;
	path_count = event->path ? event->path->count : 0;
	path_selected = path_start = 0; path_invalid = FALSE;
	memset (path_draft, 0, sizeof (path_draft));
	if (path_count) memcpy (path_draft, event->path->points, path_count * sizeof (ED4POINT));
}

PRIVATE VOID property_path_show (OBJECT *tree)
{
	WORD i;
	if (!tree) return;
	undo_state (tree, ED4PATHSPEED, SELECTED);
	undo_state (tree, ED4PATHMODE, SELECTED);
	do_state (tree, path_mode == ED4_MOTION_PATH ? ED4PATHMODE : ED4PATHSPEED, SELECTED);
	if (path_mode == ED4_MOTION_PATH)
	{
		undo_state (tree, ED4PATHBOX, DISABLED);
		for (i = ED4PATHHEAD; i <= ED4PATHLAST; i++) undo_state (tree, i, DISABLED);
		for (i = EC4CUETIME; i <= EC4EXITTIME + 4; i++) do_state (tree, i, DISABLED);
		do_state (tree, EC4VOLUME, DISABLED);
		do_state (tree, EC4SPEEDX, DISABLED); do_state (tree, EC4SPEEDY, DISABLED); do_state (tree, EC4SPEEDZ, DISABLED);
	}
	else
	{
		for (i = ED4PATHHEAD; i <= ED4PATHLAST; i++) do_state (tree, i, DISABLED);
		for (i = EC4CUETIME; i <= EC4EXITTIME + 4; i++) undo_state (tree, i, DISABLED);
		undo_state (tree, EC4VOLUME, DISABLED);
		undo_state (tree, EC4SPEEDX, DISABLED); undo_state (tree, EC4SPEEDY, DISABLED); undo_state (tree, EC4SPEEDZ, DISABLED);
	}
	if (path_selected < path_start) path_start = path_selected;
	if (path_selected >= path_start+ED4_PATH_ROWS) path_start = path_selected-ED4_PATH_ROWS+1;
	property_path_list (tree, FALSE);
	property_path_fields (tree);
	property_path_preview (property_window, FALSE);
}

PRIVATE VOID property_path_fields (OBJECT *tree)
{
	ED4POINT *point = path_count ? &path_draft[path_selected] : NULL;
	if (!tree) return;
	if (point)
	{
		SetPTime (tree, ED4PATHTIME, point->time);
		SetPWord (tree, ED4PATHX, point->x); SetPWord (tree, ED4PATHY, point->y);
		SetPWord (tree, ED4PATHZ, point->z); SetPWord (tree, ED4PATHV, point->volume);
	}
	else
	{
		SetPTime (tree, ED4PATHTIME, 0);
		set_ptext (tree, ED4PATHX, ""); set_ptext (tree, ED4PATHY, "");
		set_ptext (tree, ED4PATHZ, ""); set_ptext (tree, ED4PATHV, "");
	}
}

PRIVATE BOOLEAN property_path_get (OBJECT *tree)
{
	ED4POINT *point;
	LONG time;
	WORD x, y, z, v;
	if (path_mode != ED4_MOTION_PATH || !path_count) return TRUE;
	point = &path_draft[path_selected];
	GetPTime (tree, ED4PATHTIME, &time);
	if (time < 0)
		{ path_invalid = TRUE; return FALSE; }
	GetPWord (tree, ED4PATHX, &x); GetPWord (tree, ED4PATHY, &y);
	GetPWord (tree, ED4PATHZ, &z); GetPWord (tree, ED4PATHV, &v);
	if (x < -MAXKOOR || x > MAXKOOR || y < -MAXKOOR || y > MAXKOOR ||
	    z < -MAXKOOR || z > MAXKOOR || v < 0 || v > 127)
		{ path_invalid = TRUE; return FALSE; }
	point->time = time;
	point->x = x; point->y = y; point->z = z; point->volume = v;
	path_invalid = FALSE;
	return TRUE;
}

PRIVATE BOOLEAN property_path_dirty (VOID)
{
	ED4PATH *path = property_event ? property_event->path : NULL;
	if (path_mode != (property_event ? property_event->motion : ED4_MOTION_SPEED) || path_invalid) return TRUE;
	if (path_mode != ED4_MOTION_PATH) return FALSE;
	return !path || path_count != path->count ||
	       (path_count && memcmp (path_draft, path->points, path_count * sizeof (ED4POINT)) != 0);
}

PRIVATE VOID property_select (SO_P event)
{
    if (!property_window || !event) return;
    if (property_event != event) cue_revision++;
    property_event = event;
    property_original_set (event);
    property_path_load (event);
    property_set (property_window->object, event);
}

PRIVATE LONG property_target_id (VOID)
{
    STRING text;
    CHAR *p;
    if (!property_window) return 0;
    get_ptext (property_window->object, EC4CUEID, text);
    p = strchr (text, ':');
    return atol (p ? p + 1 : (char *)text);
}

PRIVATE VOID property_set_id (LONG id)
{
    STRING text;
    if (!property_window) return;
    snprintf (text, sizeof (text), "%ld", id);
    set_ptext (property_window->object, EC4CUEID, text);
    if (property_window->opened) draw_object (property_window, EC4CUEID);
}

PRIVATE SO_P property_target (LONG id)
{
    STAT_P status = property_module ? property_module->status : NULL;
    return status && status->cue_list ? FindSOBySequence (id, status->cue_list) : NULL;
}

PRIVATE VOID property_jump (WORD direction)
{
    STAT_P status = property_module->status;
    SO_P event, found = NULL;
    LONG id = property_target_id ();
    if (!id && property_event) id = property_event->sequence;
    for (event = status->cue_list->next; event != status->cue_list; event = event->next)
        if ((direction < 0 && event->sequence < id && (!found || event->sequence > found->sequence)) ||
            (direction > 0 && event->sequence > id && (!found || event->sequence < found->sequence)))
            found = event;
    if (found) property_select (found);
}

PRIVATE VOID property_edge (BOOLEAN last)
{
    STAT_P status = property_module->status;
    SO_P event, found = NULL;
    for (event = status->cue_list->next; event != status->cue_list; event = event->next)
        if (!found || (last ? event->sequence > found->sequence : event->sequence < found->sequence))
            found = event;
    if (found) property_select (found);
}

PRIVATE VOID property_store (BOOLEAN recall)
{
    STAT_P status = property_module->status;
    SO_P target = property_target (property_target_id ());
    SOUNDOBJ data = {0};
    LONG sequence;
    ED4PATH *new_path = NULL;
    if (!target || target == status->cue_list || !property_event) return;
    if (target == property_event) { if (!recall) property_apply (); return; }
    if (recall)
    {
        data = *target;
        sequence = property_event->sequence;
        RemoveSO (property_event);
        CopySO (property_event, &data);
        property_event->sequence = sequence;
        InsertSOByOwnTime (property_event, status->cue_list);
        property_select (property_event);
        property_set_id (target->sequence);
    }
    else
    {
        data = *property_event;
        property_get (property_window->object, &data);
        if (path_mode == ED4_MOTION_PATH)
        {
            if (path_invalid || !ed4_path_valid (path_draft, path_count))
            {
                open_alert ("[1][ED4: Path needs 2-64 ordered points.][OK][0|1|0|0][]");
                return;
            }
            new_path = ed4_path_new (path_draft, path_count);
            if (!new_path) { hndl_alert (ERR_NOMEMORY); return; }
            data.path = new_path; data.motion = ED4_MOTION_PATH;
            data.cue_time = path_draft[0].time;
            data.entry_time = path_draft[0].time; data.exit_time = path_draft[path_count - 1].time;
        }
        else { data.path = NULL; data.motion = ED4_MOTION_SPEED; }
        sequence = target->sequence;
        RemoveSO (target);
        CopySO (target, &data);
        ed4_path_release (new_path);
        target->sequence = sequence;
        InsertSOByOwnTime (target, status->cue_list);
        cue_revision++;
    }
    status->new = status->midi_new = TRUE;
    if (property_module->window) property_module->window->milli = 1;
}

PRIVATE BOOLEAN property_dirty (VOID)
{
    SOUNDOBJ original = {0}, edited = {0};
    if (!property_window || !property_module || !property_event) return FALSE;
    ed4_cue_copy (&original, &property_original);
    ed4_cue_copy (&edited, property_event);
    property_get (property_window->object, &edited);
    original.next = original.prev = NULL;
    edited.next = edited.prev = NULL;
    original.active = edited.active = FALSE;
    {
        BOOLEAN dirty = memcmp (&original, &edited, ED4_CUE_V2_SIZE) != 0 || property_path_dirty ();
        ed4_path_release (original.path); ed4_path_release (edited.path);
        return dirty;
    }
}

PRIVATE BOOLEAN property_apply (VOID)
{
    SOUNDOBJ edited = {0}, old_times = {0};
    STAT_P status;
    ED4PATH *new_path = NULL;
    if (!property_module || !property_window || !property_event) return FALSE;
    status = property_module->status;
    if (property_event == status->cue_list) return FALSE;
    if (!property_dirty ()) return TRUE;
    ed4_cue_copy (&edited, property_event);
    property_get (property_window->object, &edited);
    ed4_cue_copy (&old_times, &property_original);
    ComputeSOTimes (&old_times);
    if (path_mode == ED4_MOTION_PATH)
    {
        if (path_invalid || !ed4_path_valid (path_draft, path_count))
        {
            open_alert ("[1][ED4: Path needs 2-64 ordered points.|Times must increase; X/Y/Z -63..63, volume 0..127.][OK][0|1|0|0][]");
            ed4_path_release (edited.path); ed4_path_release (old_times.path);
            return FALSE;
        }
        new_path = ed4_path_new (path_draft, path_count);
        if (!new_path)
        {
            hndl_alert (ERR_NOMEMORY);
            ed4_path_release (edited.path); ed4_path_release (old_times.path);
            return FALSE;
        }
        ed4_path_release (edited.path);
        edited.path = new_path;
        edited.motion = ED4_MOTION_PATH;
        edited.cue_time = path_draft[0].time;
        edited.entry_time = path_draft[0].time;
        edited.exit_time = path_draft[path_count - 1].time;
    }
    else
    {
        ed4_path_release (edited.path); edited.path = NULL; edited.motion = ED4_MOTION_SPEED;
    }
    if ((edited.cue_time != property_original.cue_time ||
         edited.speed.z != property_original.speed.z) &&
        edited.motion == ED4_MOTION_SPEED &&
        edited.entry_time == property_original.entry_time &&
        edited.exit_time == property_original.exit_time)
    {
        ComputeSOTimes (&edited);
    }
    RemoveSO (property_event);
    CopySO (property_event, &edited);
    InsertSOByOwnTime (property_event, status->cue_list);
    property_original_set (property_event);
    ed4_path_release (edited.path); ed4_path_release (old_times.path);
    cue_revision++;
    status->new = status->midi_new = TRUE;
    if (property_module->window) property_module->window->milli = 1;
    return TRUE;
}

PRIVATE BOOLEAN property_check_close (WINDOWP window, WORD action)
{
    WORD choice;
    if ((action & 0xff) != DO_CLOSE || !property_dirty ()) return TRUE;
    choice = open_alert ("[2][ED4: Sound object was changed.|Apply, discard or keep editing?]"
                         "[Apply&close|Discard|Keep editing][0|1|3|0][]");
    if (choice == 1) return property_apply ();
    else if (choice == 2)
    {
        property_path_load (&property_original);
        property_set (property_window->object, &property_original);
    }
    else return FALSE;
    return TRUE;
}

PRIVATE VOID property_close (WINDOWP window)
{
    STAT_P status = property_module ? property_module->status : NULL;
    if (status) status->property_open = FALSE;
    ed4_path_release (property_original.path);
    property_original.path = NULL;
    if (path_list) { lbox_delete (path_list); path_list = NULL; }
    if (path_preview) { path_preview->delete (path_preview); path_preview = NULL; }
    cue_revision++;
    if (property_close_previous) property_close_previous (window);
}

PRIVATE VOID property_test (VOID)
{
    SOUNDOBJ edited;
    MidiEvPtr event;
    SHORT ref;
    if (!property_module || !property_event) return;
    edited = *property_event;
    property_get (property_window->object, &edited);
    ref = (SHORT)property_module->special;
    if (ref <= 0 || !edited.ev_vel) return;
    event = MidiNewEv (typeNote);
    if (event)
    {
        Port (event) = edited.ev_port;
        Chan (event) = edited.ev_ch;
        Pitch (event) = edited.ev_key;
        Vel (event) = edited.ev_vel;
        Dur (event) = QUANT;
        MidiSendIm (ref, event);
    }
}

PRIVATE VOID property_click (WINDOWP window, MKINFO *mk)
{
    STAT_P status = property_module->status;
    SO_P next;
    WORD row, obj = window->exit_obj;
    row = property_path_row (obj);
    if (row >= 0 && path_mode == ED4_MOTION_PATH)
    {
        if (!property_path_get (window->object)) { beep (); return; }
        if (path_list)
        {
            lbox_do (path_list, ED4_PATH_ROW(row) | (mk->breturn == 2 ? 0x8000 : 0));
            path_start = lbox_get_afirst (path_list);
        }
        else if (path_start+row < path_count)
        {
            property_path_select (path_start+row);
            draw_object (window, ED4PATHBOX);
        }
        return;
    }
    if (obj >= ED4PATHUP && obj <= ED4PATHSLIDER && path_mode == ED4_MOTION_PATH)
    {
        if (path_list)
        {
            lbox_do (path_list, obj);
            path_start = lbox_get_afirst (path_list);
        }
        else if (obj == ED4PATHUP) property_path_scroll (window, path_start-1);
        else if (obj == ED4PATHDOWN) property_path_scroll (window, path_start+1);
        else if (obj == ED4PATHBACK)
        {
            RECT r;
            objc_rect (window->object, ED4PATHSLIDER, &r, FALSE);
            property_path_scroll (window, path_start + (mk->moy < r.y ? -ED4_PATH_ROWS : ED4_PATH_ROWS));
        }
        else if (obj == ED4PATHSLIDER)
            property_path_scroll (window, (LONG)max (0,path_count-ED4_PATH_ROWS) *
                                  graf_slidebox (window->object, ED4PATHBACK, ED4PATHSLIDER, 1) / 1000);
        return;
    }
    if (obj >= ED4PATHTIMEH && obj <= ED4PATHTIMEMS && path_mode == ED4_MOTION_PATH)
    {
        ClickTimeField (window, ED4PATHTIME, mk, 0, 0, property_path_time);
        return;
    }
    if (obj >= ED4PATHX && obj <= ED4PATHV && path_mode == ED4_MOTION_PATH)
    {
        ClickValueField (window, obj, mk, obj == ED4PATHV ? 0 : -MAXKOOR,
                         obj == ED4PATHV ? 127 : MAXKOOR, property_path_value);
        return;
    }
    switch (window->exit_obj)
    {
        case EC4CUEOK:
            if (!property_apply ()) break;
            window->flags &= ~WI_DLCLOSE;
            property_set (window->object, &property_original);
            break;
        case EC4CUECANCEL:
            property_path_load (&property_original);
            property_set (window->object, &property_original);
            window->flags &= ~WI_DLCLOSE;
            break;
        case EC4CUEPREVIOUS:
        case EC4CUENEXT:
            property_jump (window->exit_obj == EC4CUEPREVIOUS ? -1 : 1);
            break;
        case EC4CUESTORE: property_store (FALSE); break;
        case EC4CUERECALL: property_store (TRUE); break;
        case EC4CUELAST: property_edge (TRUE); break;
        case EC4CUEINSERT:
            if (!property_apply ()) break;
            next = CreateCopySO (property_event);
            if (next) { next->sequence = 0; InsertSOByOwnTime (next, status->cue_list); property_select (next); }
            break;
        case EC4CUEDELETE:
            if (property_event != status->cue_list)
            {
                next = NextSO (property_event);
                if (next == status->cue_list) next = PrevSO (property_event);
                DestroySO (property_event);
                if (next != status->cue_list) property_select (next);
                else close_window (window);
            }
            break;
        case EC4CUESTANDARD:
            property_edge (FALSE);
            break;
        case EC4TEST:
            property_test ();
            break;
        case ED4PATHSPEED:
        case ED4PATHMODE:
            if (path_mode == ED4_MOTION_PATH) property_path_get (window->object);
            path_mode = window->exit_obj == ED4PATHMODE ? ED4_MOTION_PATH : ED4_MOTION_SPEED;
            if (path_mode == ED4_MOTION_PATH && !path_count) property_path_default (property_event);
            property_path_show (window->object);
            break;
        case ED4PATHADD: case ED4PATHINSERT: case ED4PATHDELETE: case ED4PATHPREV: case ED4PATHNEXT:
            if (path_mode != ED4_MOTION_PATH) break;
            if (!property_path_get (window->object)) { beep (); break; }
            if (window->exit_obj == ED4PATHPREV && path_selected > 0) path_selected--;
            if (window->exit_obj == ED4PATHNEXT && path_selected + 1 < path_count) path_selected++;
            if (window->exit_obj == ED4PATHADD || window->exit_obj == ED4PATHINSERT)
            {
                WORD i, index = window->exit_obj == ED4PATHADD ? path_count : path_selected;
                LONG time, shift;
                if (path_count >= ED4_PATH_MAX) { beep (); break; }
                if (index == 0)
                {
                    time = path_count && path_draft[0].time >= ED4_PATH_OFFSET ?
                           path_draft[0].time - ED4_PATH_OFFSET : 0;
                    if (path_count && path_draft[0].time < ED4_PATH_OFFSET)
                    {
                        shift = ED4_PATH_OFFSET - path_draft[0].time;
                        for (i = 0; i < path_count; i++) path_draft[i].time += shift;
                    }
                }
                else if (index == path_count)
                    time = path_count ? path_draft[index - 1].time + ED4_PATH_OFFSET : 0;
                else
                {
                    time = path_draft[index - 1].time + ED4_PATH_OFFSET;
                    if (time >= path_draft[index].time)
                    {
                        shift = time + ED4_PATH_OFFSET - path_draft[index].time;
                        for (i = index; i < path_count; i++) path_draft[i].time += shift;
                    }
                }
                for (i = path_count; i > index; i--) path_draft[i] = path_draft[i - 1];
                if (path_count) path_draft[index] = path_draft[index ? index - 1 : 0];
                else memset (&path_draft[index], 0, sizeof (ED4POINT));
                path_draft[index].time = time;
                path_count++; path_selected = index;
            }
            if (window->exit_obj == ED4PATHDELETE && path_count > 2)
            {
                WORD i;
                for (i = path_selected; i + 1 < path_count; i++) path_draft[i] = path_draft[i + 1];
                path_count--;
                if (path_selected >= path_count) path_selected = path_count - 1;
            }
            property_path_show (window->object);
            break;
        default:
            if (window->edit_obj == EC4CUEID && mk->scan_code == RETURN)
            {
                next = property_target (property_target_id ());
                if (next && next != status->cue_list) property_select (next);
            }
            if (window->exit_obj >= EC4CUETIME && window->exit_obj <= EC4CUETIME + 4)
                ClickTimeField (window, EC4CUETIME, mk, 0, 0, UpdateTimeField);
            else if (window->exit_obj >= EC4ENTRYTIME && window->exit_obj <= EC4ENTRYTIME + 4)
                ClickTimeField (window, EC4ENTRYTIME, mk, 0, 0, UpdateTimeField);
            else if (window->exit_obj >= EC4EXITTIME && window->exit_obj <= EC4EXITTIME + 4)
                ClickTimeField (window, EC4EXITTIME, mk, 0, 0, UpdateTimeField);
            break;
    }
    if (window->opened > 0 && window->exit_obj > 0)
    {
        undo_state (window->object, window->exit_obj, SELECTED);
        if (window->exit_obj >= ED4PATHBOX && window->exit_obj <= ED4PATHLAST)
            draw_object (window, ED4PATHBOX);
        else draw_object (window, window->exit_obj);
    }
}

PRIVATE VOID property_open_at (WINDOWP refwindow, SO_P requested)
{
    RTMCLASSP module = Module(refwindow);
    STAT_P status = module->status;
    SO_P event;
    OBJECT *tree = ed4_property_tree ();
    WORD x, y, w, h;
    if (property_window && property_window->opened > 0)
    {
        top_window (property_window);
        if (requested && requested != property_event)
        {
            property_select (requested);
        }
        return;
    }
    if (status->cue_list->next == status->cue_list) CreateStandardEvent (module);
    event = FindSOByTime (status->posit, status->cue_list);
    if (event == status->cue_list) event = status->cue_list->next;
    if (event == status->cue_list) return;
    if (requested) event = requested;
    if (!property_window)
    {
        if (!property_fixed) { fix_objs (tree, TRUE); property_fixed = TRUE; }
        form_center (tree, &x, &y, &w, &h);
        property_window = crt_dialog (tree, NULL, CLASS_ED4, "ED4 Sound Object", WI_MODELESS);
        if (!property_window) return;
        property_window->click = property_click;
        property_window->draw = property_path_draw;
        property_window->test = property_check_close;
        property_window->showhelp = showhelp_obj;
        property_close_previous = property_window->close;
        property_window->close = property_close;
    }
    property_module = module;
    property_window->module = NULL;
    property_select (event);
    do_state (tree, EC4LEARN, DISABLED);
    do_flags (tree, EC4CUECANCEL, UNDO_FLAG);
    undo_flags (tree, EC4CUEOK, EXIT);
    undo_flags (tree, EC4CUECANCEL, EXIT);
    tree[EC4CUEOK].ob_spec.free_string = "Apply";
    tree[EC4CUECANCEL].ob_spec.free_string = "Undo";
    tree[EC4CUEOK].ob_type = (tree[EC4CUEOK].ob_type & 0xff) | (1 << 8);
    tree[EC4CUECANCEL].ob_type = (tree[EC4CUECANCEL].ob_type & 0xff) | (1 << 8);
    tree[EC4CUESTANDARD].ob_spec.free_string = "First";
    tree[EC4CUESTANDARD].ob_type = (tree[EC4CUESTANDARD].ob_type & 0xff) | (1 << 8);
    tree[EC4CUELAST].ob_spec.free_string = "Last";
    tree[EC4CUELAST].ob_type = (tree[EC4CUELAST].ob_type & 0xff) | (1 << 8);
    property_window->edit_obj = find_flags (tree, ROOT, EDITABLE);
    property_window->edit_inx = NIL;
    status->property_open = TRUE;
    if (!open_window (property_window)) hndl_alert (ERR_NOOPEN);
    property_path_list (tree, TRUE);
}

PRIVATE VOID property_open (WINDOWP refwindow) { property_open_at (refwindow, NULL); }

GLOBAL LONG ed4_cue_revision (VOID) { return cue_revision; }
GLOBAL LONG ed4_selected_cue (VOID)
{
    return property_window && property_window->opened && property_event ? property_event->sequence : 0;
}

GLOBAL VOID ed4_open_cue (SO_P event)
{
    STAT_P status;
    SO_P selected;
    if (!ed4_module || !ed4_module->window || !event) return;
    status = ed4_module->status;
    if (!status || !status->cue_list) return;
    selected = FindSOBySequence (event->sequence, status->cue_list);
    if (selected == status->cue_list) selected = FindSOByTime (event->cue_time, status->cue_list);
    if (selected == status->cue_list || (event->sequence && selected->sequence != event->sequence)) return;
    property_open_at (ed4_module->window, selected);
}

GLOBAL VOID ed4_event_action (RTMCLASSP module, WORD action, SO_P event)
{
    STAT_P status = module ? module->status : NULL;
    SO_P selected, next;
    if (!status || !status->cue_list) return;
    if (action == ED4_EVENT_NEW)
        CreateStandardEvent (module);
    else if (action == ED4_EVENT_EDIT)
    {
        if (event)
        {
            selected = event->sequence ? FindSOBySequence (event->sequence, status->cue_list) : FindSOByTime (event->cue_time, status->cue_list);
            if (selected != status->cue_list) property_open_at (module->window, selected);
        }
        else property_open (module->window);
    }
    else if (action == ED4_EVENT_DELETE)
    {
        selected = event ? (event->sequence ? FindSOBySequence (event->sequence, status->cue_list) :
                            FindSOByTime (event->cue_time, status->cue_list)) :
                            FindSOByTime (status->posit, status->cue_list);
        if (selected != status->cue_list)
        {
            next = NextSO (selected);
            if (next == status->cue_list) next = PrevSO (selected);
            if (property_event == selected && property_window && property_window->opened)
            {
                if (next != status->cue_list) property_select (next);
                else close_window (property_window);
            }
            DestroySO (selected);
        }
    }
    else if (action == ED4_EVENT_DELETE_ALL)
    {
        if (property_window && property_window->opened) close_window (property_window);
        while (status->cue_list->next != status->cue_list) DestroySO (status->cue_list->next);
    }
    status->new = TRUE;
    status->midi_new = TRUE;
    if (module->window) module->window->milli = 1;
}

/*****************************************************************************/
/* MenÅbehandlung                                                            */
/*****************************************************************************/

PRIVATE VOID update_menu_mod (WINDOWP window)
{
    SET_P		akt = Akt(window);
    
    /*
     menu_check(ed4_menu, MED4MONO, akt->modus == MONO);
     menu_check(ed4_menu, MED4STEREO, akt->modus == STEREO);
     menu_check(ed4_menu, MED4QUADRO, akt->modus == QUADRO);
     menu_check(ed4_menu, MED4OKTO, akt->modus == OKTO);
     menu_check(ed4_menu, MED4INNENRAUM, akt->innenraum);
     */
    menu_check(ed4_menu, MED4TETRAEDER, akt->raumform == TETRAEDER);
    menu_check(ed4_menu, MED4SECHSKANAL, akt->raumform == SECHSKANAL);
    menu_check(ed4_menu, MED4OKTAEDER, akt->raumform == OKTAEDER);
    menu_check(ed4_menu, MED4WUERFEL, akt->raumform == WUERFEL);
    menu_check(ed4_menu, MED4WUERFELLANG, akt->raumform == WUERFELLANG);
    menu_check(ed4_menu, MED4WUERFELHOCH, akt->raumform == WUERFELHOCH);
    menu_check(ed4_menu, MED4WUERFELMITTE, akt->raumform == WUERFELMITTE);
    menu_check(ed4_menu, MED4WUERFELDOPP, akt->raumform == WUERFELDOPP);
    menu_check(ed4_menu, MED4KREISFORM, akt->raumform == KREISFORM);
    menu_check(ed4_menu, MED4QUADROPHON, akt->raumform == QUADROPHON);
} /* update_menu_mod */

/*****************************************************************************/

PRIVATE VOID handle_menu_mod (WINDOWP window, WORD title, WORD item)

{
    SET_P		akt = Akt(window);
    STAT_P	status = Status(window);
    WORD		signal;
    
    if (window != NULL)
        menu_normal (window, title, FALSE);         /* Titel invers darstellen */
    
    switch (title)
    {
        case MED4INFO:
            switch (item)
            {
                case MED4SETUPS: dsetup(window); break;
                case MED4INFOANZEIG: info_mod(window, NIL);
                    break;
            } /* switch */
            break;
            
        case MED4EVENTS:
            switch (item)
            {
                case MED4NEW: ed4_event_action (Module(window), ED4_EVENT_NEW, NULL); break;
                case MED4EDIT: ed4_event_action (Module(window), ED4_EVENT_EDIT, NULL); break;
                case MED4DEL: ed4_event_action (Module(window), ED4_EVENT_DELETE, NULL); break;
                case MED4ALLDEL: ed4_event_action (Module(window), ED4_EVENT_DELETE_ALL, NULL); break;
            } /* switch */
            break;
            
        case MED4FORMS:
            switch (item)
            {
                case MED4TETRAEDER:		akt->raumform = TETRAEDER;		break;
                case MED4SECHSKANAL:		akt->raumform = SECHSKANAL;	break;
                case MED4OKTAEDER:		akt->raumform = OKTAEDER;		break;
                case MED4WUERFEL:			akt->raumform = WUERFEL;		break;
                case MED4WUERFELLANG:	akt->raumform = WUERFELLANG;	break;
                case MED4WUERFELHOCH:	akt->raumform = WUERFELHOCH;	break;
                case MED4WUERFELMITTE:	akt->raumform = WUERFELMITTE;	break;
                case MED4WUERFELDOPP:	akt->raumform = WUERFELDOPP;	break;
                case MED4QUADROPHON:		akt->raumform = QUADROPHON;	break;
                case MED4KREISFORM:		akt->raumform = KREISFORM;		break;
            } /* switch */
            status->new = TRUE;
            window->milli = 1;
            break;
        case MED4OPTIONS:
            switch (item)
            {
                case MED4INNENRAUM		:
                    akt->innenraum = !akt->innenraum;
                    window->milli = 1;
                    status->new = TRUE;
                    break;
                case MED4PERSPEKTIVE 	:
                    break;
            } /* switch */
    } /* switch */
    
    if (window != NULL)
        menu_normal (window, title, TRUE);          /* Titel wieder normal darstellen */
} /* handle_menu_mod */

/*****************************************************************************/
/* Taste fÅr Fenster                                                         */
/*****************************************************************************/

PRIVATE BOOLEAN wi_key_mod (WINDOWP window, MKINFO *mk)

{
    RTMCLASSP	module = Module(window);
    WORD			refNum = (WORD)module->special;
    STAT_P		status = module->status;
    BOOLEAN		ok = FALSE;
    
    switch (mk->scan_code)
    {
        case 0x12:
            if (mk->ctrl) { property_open (window); ok = TRUE; }
            break;
        case INSERT:
            handle_menu_mod (window, MED4EVENTS, MED4NEW);
            ok = TRUE;
            break;
        case DELETE:
            handle_menu_mod (window, MED4EVENTS, mk->ctrl ? MED4ALLDEL : MED4DEL);
            ok = TRUE;
            break;
    } /* switch scancode */
    
    ok |= (menu_key (window, mk));
    return (ok);
} /* wi_key_mod */

/*****************************************************************************/
/* Zeichne Fensterinhalt                                                     */
/*****************************************************************************/

PRIVATE VOID wi_draw_mod (WINDOWP window)

{	
    RTMCLASSP	module = Module(window);
    STAT_P		status = module->status;
    
    if (status->new)
    {
        clr_scroll (window);
    } /* if */
    
} /* wi_draw_mod */

/*****************************************************************************/
/* Vor zeichnen Status verÑndern                                             */
/*****************************************************************************/

PRIVATE VOID wi_start_mod (WINDOWP window)

{	
    RTMCLASSP	module = Module(window);
    STAT_P	status = Status(window);
    SET_P		akt = module->actual->setup;
    DISPOBJP	dispobj;
    LIST_P	header, element;
    BOOLEAN	new = status->new || (window->flags & WI_JUNK);
    BOOLEAN	newkoor = FALSE;
    KOOR_ALL	*koor;	
    POINT_3D	*point;
    POS_3D	position;
    WORD		index, x, obj_nr = 0;
    RECT		a;
    
    status->new = new;
    
    /* Alle Display-Objekt Parameter updaten */
    header = window->dispobjs;
    element = list_next(header);
    while (element != header) {
        dispobj = (DISPOBJP) element->key;
        if (new) {
            dispobj->new	= TRUE;
            /* Nur fÅr 3D-Anzeige */
            if (obj_nr == 0)
            {
                dispobj->set_uni  (dispobj, DOUniSpaceInside, akt->innenraum);
                dispobj->set_uni  (dispobj, DOUniSpaceArrows, akt->pfeile);
                dispobj->set_type (dispobj, DOTypeSpaceForm, akt->raumform);
                dispobj->set_type (dispobj, DOTypeSpaceMode, akt->modus);
                /* Hîhe fÅr Space korrigieren */
                a = window->scroll;
                a.h -= gl_hbox*2;
                dispobj->set_work (dispobj, &a);
                
                dispobj->set_uni  (dispobj, DOUniRotationX, akt->rot_x);
                dispobj->set_uni  (dispobj, DOUniRotationY, akt->rot_y);
                if (akt->rot_z !=0)
                    dispobj->set_uni  (dispobj, DOUniRotationZ, akt->rot_z);
                dispobj->set_uni  (dispobj, DOUniSpacePerspective, akt->persp);
                
                /* Compute and send bitflags for display and crosshair */
                x = 0;
                for (index = 1; index < MAXSIGNALS; index ++)
                    x = x | (status->anzeige[index] << index);
                dispobj->set_uni (dispobj, DOUniSpaceCrosshair, x);
                
                /* Fadenkreuz fÅr 0 bei Record anzeigen (durchl. Linien + Kreuz) */
                if (status->record)
                    dispobj->set_uni (dispobj, DOUniSpaceDisplay, 1);
                else
                    dispobj->set_uni (dispobj, DOUniSpaceDisplay, 0);
                
                dispobj->set_uni (dispobj, DOUniSpaceInputBase, 0);
            } /* if obj_nr == 0 */
            else
            {
                /* Hîhe fÅr Texte berechnen */
                ed4_text_work (window, &a);
                dispobj->set_work (dispobj, &a);
            } /* else */
            
            obj_nr++;
        } /* if new */
        
        if (status->reset_flag)
            if (dispobj->reset) (*dispobj->reset) (dispobj);
        element = list_next(element);
    } /* while */
    status->reset_flag = FALSE;	
} /* wi_start_mod */

/*****************************************************************************/
/* Nach zeichnen Status verÑndern                                            */
/*****************************************************************************/

PRIVATE VOID wi_finished_mod (WINDOWP window)

{	
    STAT_P	status = Status(window);
    
    /*	This handling is not necessary, as DISPOBJ take their data
     directly from the VAR's */
#if false
    /* Neue Koordinaten Åbernehmen */
    if (status->koor_stat1 == USED)
        mem_move(&status->koor_alt, &status->koor_akt1,(UWORD)sizeof(KOOR_ALL)); 
    else
        mem_move(&status->koor_alt, &status->koor_akt2,(UWORD)sizeof(KOOR_ALL)); 
    
    window->milli = 0; 			/* keine Timer-Funktion mehr bis
                                 zur nÑchsten énderung */
#endif
    status->new = FALSE;
} /* wi_finished_mod */

/*****************************************************************************/
/* Selektieren des Fensterinhalts                                            */
/*****************************************************************************/

PRIVATE VOID wi_click_mod (WINDOWP window, MKINFO *mk)
{
    RTMCLASSP	module = Module(window);
    STAT_P		status = module->status;
    BOOLEAN		new = status->new || (window->flags & WI_JUNK);
    
    /* Sicherheitshalber */
    status->new = new;
    
    window->milli = 1;
} /* wi_click_mod */

/*****************************************************************************/
/* Einrasten des Fensters                                                    */
/*****************************************************************************/

PRIVATE VOID wi_snap_mod (WINDOWP window, RECT *new, WORD mode)

{
    STAT_P		status = Status(window);
    wi_snap_obj (window, new, mode);
    status->new = TRUE;
    window->milli = 1; 						/* Updaten ! */
} /* wi_snap_mod */

/*****************************************************************************/
/* Zeitablauf fÅr Fenster                                                    */
/*****************************************************************************/

PRIVATE VOID wi_timer_mod (WINDOWP window)
{
    RTMCLASSP	module = Module (window);
    SHORT			refNum = (SHORT)module->special;
    STAT_P status = module->status;
    LONG			numtasks;		
    
    if (status->precalc_pending)
    {
        status->precalc_pending = FALSE;
        if (module->precalc) module->precalc (module);
    }
    if (refNum > 0)
    {
        LONG done = 0;
        for (numtasks = MidiCountDTasks (refNum); numtasks > 0 && done < 32; numtasks--, done++)
            MidiExec1DTask (refNum);
        if (MidiCountDTasks (refNum) > 0) window->milli = 1;
    }
    
    if (window->opened > 0 && (status->new || (window->flags & WI_JUNK) || status->play))
        redraw_window(window, &window->scroll);
    
    if (refNum <= 0 || !MidiCountDTasks (refNum)) window->milli = 0;
} /* wi_timer_mod */

/*****************************************************************************/
/* Kreieren eines Fensters                                                   */
/*****************************************************************************/

PUBLIC WINDOWP crt_mod (OBJECT *obj, OBJECT *menu, WORD icon)
{
    WINDOWP	window;
    WORD   	menu_height, inx;
    DISPOBJP	dispobj;
    
    inx    = num_windows (CLASS_ED4, SRCH_ANY, NULL);
    window = create_window_obj (KIND, CLASS_ED4);
    
    if (window != NULL)
    {
        WINDOW_INITWIN_OBJ
        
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
        window->mousenum  = THICK_CROSS;
        window->mouseform = NULL;
        window->milli     = MILLI;
        window->module    = 0;
        window->object    = 0;
        window->menu      = menu;
        window->hndl_menu = handle_menu_mod;
        window->updt_menu = update_menu_mod;
        window->key       = wi_key_mod;
        window->draw		= wi_draw_mod;
        window->snap      = wi_snap_mod;
        window->timer     = wi_timer_mod;
        window->showinfo  = info_mod;
        window->click		= wi_click_mod;
        window->start		= wi_start_mod;
        window->finished  = wi_finished_mod;
        
        /* Display-Objekte einklinken */
        create_displayobs (window);
        
        sprintf (window->name, ed4_text [FED4N].ob_spec.free_string, 0);
        sprintf (window->info, ed4_text [FED4I].ob_spec.free_string, 0);
    } /* if */
    
    return (window);                      /* Fenster zurÅckgeben */
} /* crt_mod */

PRIVATE VOID ed4_text_work (WINDOWP window, RECT *area)
{	
    WORD		w, h;
    TextCellSize (&w, &h);
    h++;
    area->x = 2;
    area->y = window->scroll.h - h - 1;
    area->h = h;
    area->w = window->scroll.w - 3;
}

PRIVATE VOID create_displayobs (WINDOWP window)
{
    DISPOBJP text;
    RECT		a;
    
    /* 3D-Raum */
    CrtED4SpaceDOInsert (window, WUERFEL, 0, &window->scroll);
    
    ed4_text_work (window, &a);
    text = CreateTextDispobj (window, TextNormal, TextClear | TextFrame | TextDividers, &a, VAR_ED4_PRESEL_INPUT, "Input: %ld");
    if (!text) return;
    text->set_text (text, 1, " X: %ld");
    text->set_var (text, 1, VAR_ED4_PRESEL_POSX, FALSE);
    text->set_text (text, 2, " Y: %ld");
    text->set_var (text, 2, VAR_ED4_PRESEL_POSY, FALSE);
    text->set_text (text, 3, " Vol: %ld");
    text->set_var (text, 3, VAR_ED4_PRESEL_VOL, FALSE);
    text->set_text (text, 4, " Usr-Spd: %ld");
    text->set_var (text, 4, VAR_ED4_SPEED, FALSE);
    text->set_text (text, 5, " Obj-Spd: %ld");
    text->set_var (text, 5, VAR_ED4_PRESEL_OBJSPD, FALSE);
    list_insert (window->dispobjs, list_new_el (text));
} /* create_displayobs */

/*****************************************************************************/
/* ôffnen des Objekts                                                        */
/*****************************************************************************/

PUBLIC BOOLEAN open_mod (WORD icon)
{
    BOOLEAN 	ok;
    WINDOWP 	window;
    
    /* Fenster suchen */
    window = search_window (CLASS_ED4, SRCH_ANY, icon);
    /* Wenn nicht gefunden */
    if (window == NULL)
    {
        create();	/* Neue Instanz */
        window = search_window (CLASS_ED4, SRCH_ANY, icon);
    } /* if */
    
    ok = window != NULL;
    
    if (ok)
    {
        if (window->opened) { top_window (window); ok = TRUE; }
        else ok = open_window (window);
    } /* if */
    
    return (ok);
} /* open_mod */

/*****************************************************************************/
/* Info des Objekts                                                          */
/*****************************************************************************/

PUBLIC BOOLEAN info_mod (WINDOWP window, WORD icon)
{
    RTMCLASSP	module = Module(window);
    WINDOWP		refwindow = window;
    WORD			ret;
    STRING		s;
    
    window = search_window (CLASS_DIALOG, SRCH_ANY, IED4);
    
    if (window == NULL)
    {
        form_center (ed4_info, &ret, &ret, &ret, &ret);
        window = crt_dialog (ed4_info, NULL, IED4, refwindow->name, WI_MODELESS);
    } /* if */
    
    if (window != NULL)
    {
        window->object = ed4_info;
        sprintf(s, "%-20s", ED4DATE);
        set_ptext (ed4_info, ED4IVERDA, s);
        sprintf(s, "%-20s", __DATE__);
        set_ptext (ed4_info, ED4COMPILE, s);
        sprintf(s, "%-20s",  ED4VERSION);
        set_ptext (ed4_info, ED4IVERNR, s);
        sprintf(s, "%-20ld", MAXSETUPS);
        set_ptext (ed4_info, ED4ISETUPS, s);
        if (module)
            sprintf(s, "%-20ld", module->actual->number);
        else
            sprintf(s, "(kein Modul selektiert)");
        set_ptext (ed4_info, ED4IAKT, s);
        
        if (! open_dialog (IED4)) hndl_alert (ERR_NOOPEN);
    } /* if */
    
    return (window != NULL);
} /* info_ed4 */

/*****************************************************************************/
PRIVATE	RTMCLASSP create (VOID)
{
    RTMCLASSP 	module;
    WINDOWP		window;
    STAT_P		status;
    SET_P			standard;
    FILE			*fp;
    WORD			signal;
    SHORT			refNum;
    SO_P			header;
    
    if (instance_count >= max_instances && ed4_module) return ed4_module;
    module = create_module (module_name, instance_count);
    
    if (module != NULL && instance_count < max_instances)
    {
        module->class_number		= CLASS_ED4;
        module->icon				= &ed4_desk[ED4ICON];
        module->icon_position 	= IED4;
        module->icon_number		= IED4;	/* Soll bei Init vergeben werden */
        module->menu_title		= MED4S;
        module->menu_position	= MED4;
        module->menu_item			= MED4;	/* Soll bei Init vergeben werden */
        module->multiple			= FALSE;
        
        module->crt					= crt_mod;
        module->open				= open_mod;
        module->info				= info_mod;
        module->init				= init_ed4;
        module->term				= term_mod;
        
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
        module->max_setups	 		= MAXSETUPS;
        module->standard				= (SET_P)mem_alloc(sizeof(SETUP));
        module->actual->setup		= (SET_P)mem_alloc(sizeof(SETUP));
        module->edited->setup		= (SET_P)mem_alloc(sizeof(SETUP));
        module->status 				= (STATUS *)mem_alloc (sizeof(STATUS));
        module->stat_alt 				= (STATUS *)mem_alloc (sizeof(STATUS));
        module->load					= load_ed4;
        module->save					= save_ed4;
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
        /* PrÅfen, ob DEFAULT-Datei vorhanden */
        if((fp=fopen(module->file_name, "rb"))!=0)
        {
            /* Wenn vorhanden, laden */
            fclose(fp);
            module->load(module, module->file_name, FALSE);
        } /* if */
        
        /* Status-Struktur initialisieren */
        status = module->status;
        mem_set(status, 0, (UWORD) sizeof(STATUS));
        status->speed.z	= 5;
        status->editing	= FALSE;
        status->play 		= FALSE;
        status->note_off 	= FALSE;
        status->volume 	= 127;
        status->input_ch  = 0;
        header 				= CreateSO();
        if (!header) return NULL;
        header->next 		= header;
        header->prev 		= header;
        status->cue_list 	= header;
        {
            STR128 cues;
            cue_filename (cues);
            load_cues (module, cues);
        }
        
        /* TemporÑrer Event */
        status->tmp_event.koors 	= &status->tmp_koors;
        status->tmp_event.tracks	= &status->tmp_tracks;
        status->tmp_event.volumes	= &status->tmp_vols;
        
        /* Old Event */
        status->old_event.koors 	= &status->old_koors;
        status->old_event.tracks	= &status->old_tracks;
        status->old_event.volumes	= &status->old_vols;
        
        /* Standard-Module */
        status->varmodule = var_module;
        status->manmodule = man_module;
        status->tramodule = tra_module; 
        
        init_standard (module);		
        /* Initialisierung auf erstes Setup */
        module->set_setnr(module, 0);		
        
        /* Fenster generieren */
        window = crt_mod (ed4_setup, ed4_menu, IED4);
        /* Modul-Struktur einbinden */
        window->module	= (VOID*) module;
        sprintf(window->name, " %s ", module->object_name);
        module->window		= window;
        module->status->refmodule = module;	
        module->status->refwindow = window;	
        add_rcv(VAR_SET_ED4,  module);	/* Message einklinken */
        var_set_max(var_module, VAR_SET_ED4, MAXSETUPS);
        refNum				= init_midishare();
        module->special	= (LONG) refNum;
        if (register_midi_module (modulep, refNum, module))
        {
            InstallFilter(refNum);
        }
        init_messages(module);
        
        ed4_module = module;	/* globaler Zeiger auf ED4-Modulparameter */
        instance_count++;
    } /* if */
    return module;
} /* create */

PRIVATE VOID init_standard (RTMCLASSP module)
{
    /* Setup-Strukturen initialisieren */
    SET_P			standard;
    
    standard = module->standard;
    mem_set(standard, 0, (UWORD) sizeof(SETUP));
    standard->modus			= MONO;
    standard->raumform		= WUERFEL;
    standard->innenraum		= FALSE;
    standard->input_source	= ED4_INPUT_MAE;
    
    /* Fluchtpunkt */
    standard->rot_x			= 60;
    standard->rot_y			= 50;
    standard->rot_z			= 100;
}
/*****************************************************************************/
/* Lîsche Objekt                                                            */
/*****************************************************************************/
PUBLIC VOID destroy_mod (RTMCLASSP module)
{
    STRING 	s;
    INT		refNum;
    STAT_P	status = module->status;
    STR128 cues;
    SO_P header;
    
    if (property_module == module && property_window && property_window->opened)
        close_window (property_window);
    if (property_module == module)
    {
        property_module = NULL;
        property_event = NULL;
    }
    if (status && status->cue_list)
    {
        cue_filename (cues);
        if (!save_cues (module, cues)) return;
        header = status->cue_list;
        while (header->next != header) DestroySO (header->next);
        DestroySO (header);
        status->cue_list = NULL;
    }
    if (msh_available)
    {
        refNum = (SHORT)module->special;
        if (unregister_midi_module (modulep, refNum, module))
        {
            refNums[1] = 0;
            MidiClose (refNum);				/* abmelden	*/
        } /* if */
        
    } /* if */
    if (instance_count > 0) instance_count--;
    if (ed4_module == module) ed4_module = NULL;
    destroy_obj (module);	/* weiter mit Standard-Routine */
} /* destroy_mod */

/*****************************************************************************/
/* MidiShare initialisieren                                                  */
/*****************************************************************************/

PRIVATE SHORT init_midishare (VOID)
{
    /* Meldet ein neues Modul bei MidiShare an und gibt die refNum zurÅck */
    SHORT		refNum = 0;			/* temporÑre Referenznummer */
    STRING	s;
    
    if (msh_available)
    {
        if (MidiShare())
        {
            if (instance_count <= max_instances)
            {
                sprintf (s, "ED4");
                refNum = MidiGetNamedAppl(s); /* Alte Applikation schliessen */
                if (refNum > 0) MidiClose(refNum);
                refNum = MidiOpen(s);				/* Applikation fÅr MidiShare îffnen	*/
            } /* if */
        } /* if */
        
        if (refNum == 0)
            hndl_alert (ERR_NOMIDISHARE);
        
        if (refNum == MIDIerrSpace)			/* PrÅfen genug Platz war */
        {
            hndl_alert (ERR_MIDISHAREFULL);
        } /* if */
        
        if (refNum > 0)							/* PrÅfen ob alles klar */
        {
            refNums[1] = refNum;				/* Merken fÔøΩr term_mod */
            MidiSetRcvAlarm(refNum, receive_evts_ed4);	/* Interrupt-Handler */		
            /* An alle anschlieûen */
            try_all_connect (refNum);
        } /* if */
    } /* if */
    
    return refNum;
    
} /* init_midishare */

PRIVATE VOID init_messages (RTMCLASSP module)
{
    WORD	signal;
    
    add_rcv(VAR_SET_ED4,  module);	/* Message einklinken */
    var_set_max(var_module, VAR_SET_ED4, MAXSETUPS);
    add_rcv(VAR_RECORD, module);	/* Message einklinken */
    
    add_rcv(VAR_ED4_PLAY, module);	/* Message einklinken */
    add_rcv(VAR_PUF_PAUSE, module);	/* Message einklinken */
    add_rcv(VAR_PUF_ZEITL, module);	/* Message einklinken */
    
    /* MAE-Sperre verhindern */
    send_variable(VAR_MAE_SPERRE_AUSSEN, FALSE);
} /* init_messages */

/*****************************************************************************/
/* Initialisieren des Moduls                                                 */
/*****************************************************************************/

PRIVATE BOOLEAN init_rsc (VOID)

{
    WORD   i, iconw, iconh, iconr;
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
    ed4_menu  = (OBJECT *)rs_trindex [ED4_MENU];  /* Adresse der ED4-MenÅzeile */
    ed4_setup = (OBJECT *)rs_trindex [ED4_SETUP]; /* Adresse der ED4-Parameter-Box */
    ed4_shelp = (OBJECT *)rs_trindex [ED4_SHELP];	/* Adresse der ED4-Parameter-Hilfe */
    ed4_help  = (OBJECT *)rs_trindex [ED4_HELP];	/* Adresse der ED4-Hilfe */
    ed4_desk  = (OBJECT *)rs_trindex [ED4_DESK];	/* Adresse des ED4-Desktops */
    ed4_text  = (OBJECT *)rs_trindex [ED4_TEXT];	/* Adresse der ED4-Texte */
    ed4_info 	= (OBJECT *)rs_trindex [ED4_INFO];	/* Adresse der ED4-Info-Anzeige */
    ed4_raum	= (OBJECT *)rs_trindex [ED4_RAUM];	/* Adresse der ED4-Info-Anzeige */
#else
    
    strcpy (rsc_name, MOD_RSC_NAME);                  /* Einsetzen des Modul-Resource-Namens */
    
    if (! rs_load (ed4_rsc_ptr, rsc_name))
    {
        strcpy (s, "[3][Resource-File|");
        strcat (s, rsc_name);
        strcat (s, "?][ EXIT ]");
        beep ();
        form_alert (1, s);
        if (! deskacc) return (FALSE);
        menu_unregister (gl_apid);                  /* Wieder abmelden */
        while (TRUE) evnt_timer (0, 1);             /* Lasse andere Prozesse ran */
    } /* if */
    
    rs_gaddr (ed4_rsc_ptr, R_TREE,  ED4_MENU,	&ed4_menu);    /* Adresse des ED4-MenÅs */
    rs_gaddr (ed4_rsc_ptr, R_TREE,  ED4_SETUP,	&ed4_setup);   /* Adresse der ED4-Parameter-Box */
    rs_gaddr (ed4_rsc_ptr, R_TREE,  ED4_SHELP,	&ed4_shelp);   /* Adresse der ED4-Parameter-Hilfe */
    rs_gaddr (ed4_rsc_ptr, R_TREE,  ED4_HELP,	&ed4_help);    /* Adresse der ED4-Hilfe */
    rs_gaddr (ed4_rsc_ptr, R_TREE,  ED4_DESK,	&ed4_desk);    /* Adresse des ED4-Desktop */
    rs_gaddr (ed4_rsc_ptr, R_TREE,  ED4_TEXT,	&ed4_text);    /* Adresse der ED4-Texte */
    rs_gaddr (ed4_rsc_ptr, R_TREE,  ED4_INFO,	&ed4_info);    /* Adresse der ED4-Info-Anzeige */
    rs_gaddr (ed4_rsc_ptr, R_TREE,  ED4_RAUM,	&ed4_raum);    /* Adresse der ED4-Info-Anzeige */
#endif
#if XRSC_CREATE
    
    for (i = 0; i < NUM_OBS; i++)
        xrsrc_obfix (&rs_object[i], 0);
    
#endif
    
    fix_objs (ed4_menu, TRUE);
    fix_objs (ed4_setup, TRUE); 
    fix_objs (ed4_shelp, TRUE);
    fix_objs (ed4_help, TRUE);
    fix_objs (ed4_desk, TRUE);
    fix_objs (ed4_text, TRUE);
    fix_objs (ed4_info, TRUE);
    fix_objs (ed4_raum, TRUE);
    
    
    do_flags (ed4_setup, ED4CANCEL, UNDO_FLAG);
    do_flags (ed4_setup, ED4HELP, HELP_FLAG);
    
    menu_enable(menu, MED4, TRUE);
    menu_enable(ed4_menu, MED4EDIT, TRUE);
    
    return (TRUE);
} /* init_rsc */

/*****************************************************************************/
/* RSC freigeben                                                      		  */
/*****************************************************************************/

PRIVATE BOOLEAN term_rsc (VOID)

{
    BOOLEAN ok;
    
    ok = TRUE;
    
#if ((XRSC_CREATE|RSC_CREATE) == 0)
    ok = rs_free (ed4_rsc_ptr) != 0;               /* Resourcen freigeben */
#endif
    
    return (ok);
} /* term_rsc */

/*****************************************************************************/
/* Initialisieren des Moduls                                                 */
/*****************************************************************************/

GLOBAL BOOLEAN init_ed4 (VOID)
{
    BOOLEAN	ok = TRUE;
    
    
    ok &= init_rsc ();
    instance_count = load_create_infos (create, module_name, max_instances);
    
    return (ok);
} /* init_ed4 */

/*****************************************************************************/
/* Terminieren des Moduls                                                    */
/*****************************************************************************/

PUBLIC BOOLEAN term_mod (VOID)
{
    return (term_rsc ());
} /* term_mod */
