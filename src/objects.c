/*****************************************************************************/
/*                                                                           */
/* Modul: OBJECTS.C                                                          */
/* Datum: 02.02.95                                                           */
/*                                                                           */
/* Objekt- und Klassen-Routinen                                              */
/*                                                                           */
/*****************************************************************************/

/*****************************************************************************
- speicher mit mem_lset gelöscht in set_setnr_obj, 02.02.95
- load_obj und save_obj ohne ftell und relativen seek, 24.01.95
- get/set_setnr_obj vor Überlauf auch bei SETUPS_EXTERN geschützt, 18.01.95
- Fehler-Meldungen auf ERR_Mxxx umgestellt in get/set_setnr_obj sowie load_obj und save_obj, 18.01.95
28.11.94
- EC4 eingebaut
- ED4 eingebaut
- mem_lset für rtmmodule initialisierung in init_modules
24.08.94
- CMO ans Ende der Initialisierung
03.05.94
- gmi eingebaut
- load/save_info_obj eingebaut und abgeschaltet
22.02.94
- LFO in Initialisierung nach hinten gelegt, wg. MAN Reihenfolge
- neue Fehler-Meldungen ERR_MOPEN, ERR_MFREAD, ERR_MWRITE
- CMO-Modul eingebaut
- Standard-Funktionen in module_create
- test umgebaut
- destroy_obj mit mem_free für Datenstruktur-Pointer
- create_window_obj eingebaut
- save_obj ohne set_dakstat(0)
- showhelp_obj und help_obj getrennt
24.06.93
- RTMCLASS Manipulation eingebaut
- copy_icon bei init eingebaut
- help_obj mit NULL-Überprüfung
17.04.93
- MSH als eigenständiges Modul, übernimmt MidiShare Start und Initialisierung
*****************************************************************************/

#include "import.h"
#include <errno.h>
#include "global.h"
#include "windows.h"
#include "desktop.h"
#include "dialog.h"
#include "initerm.h"						/* wegen alert_msgs */
#include "errors.h"

#include "realtim5.h"
#include "realtspc.h"
#include <msh_unit.h>					/* Deklarationen für MidiShare */

#include "var.h"

#include "a3d.h"
#include "cmi.h"
#include "cmo.h"
#include "eff.h"
#include "gen.h"
#include "gmi.h"
#include "koo.h"
#include "lfo.h"
#include "maa.h"
#include "mae.h"
#include "man.h"
#include "msh.h"
#include "mtr.h"
#include "par.h"
#include "puf.h"
#include "spg.h"
#include "spo.h"
#include "sps.h"
#include "syn.h"
#include "tra.h"

#if INCLUDE_RTM_UNUSED_MODULES
#include "big.h"
#include "ed4.h"
#include "pow.h"
#endif /* INCLUDE_RTM_UNUSED_MODULES */

#include "export.h"
#include "objects.h"

/****** DEFINES **************************************************************/
/* Macro für Setup Addressierung, ersetzt setup[setupnr] */
#define Setup(setupnr) (VOID *)((BYTE *)module->setups + (module->setup_length * setupnr))

/****** TYPES ****************************************************************/
typedef struct setup
{
	VOID *dummy;
} SETUP;				/* Dummy Definition */

typedef struct status
{
	VOID *dummy;
} STATUS;			/* Dummy Definition */

enum { DIALOG_UNCHANGED, DIALOG_DIRECT, DIALOG_REGION };

typedef struct
{
	OBJECT object;
	TEDINFO ted;
	CHAR *text;
	RECT area;
	BOOL has_ted;
	WORD redraw;
} DIALOG_SNAPSHOT;

typedef struct
{
	WORD object;
	CHAR *text;
} SETUP_FIELD;

typedef struct
{
	WORD count;
	VOID *setup;
	SETUP_FIELD field[1];
} SETUP_BASELINE;

/****** VARIABLES ************************************************************/

/****** FUNCTIONS ************************************************************/
LOCAL WORD find_moduleslot	_((RTMCLASSP module));
LOCAL VOID box 				_((WINDOWP window, BOOLEAN grow));
PRIVATE VOID update_setup_dialog_at (RTMCLASSP module, WINDOWP window);

/****** FUNCTIONS ************************************************************/
PRIVATE TEDINFO *dialog_ted (CONST OBJECT *object)
{
	switch (object->ob_type & 0xff)
	{
		case G_TEXT:
		case G_BOXTEXT:
		case G_FTEXT:
		case G_FBOXTEXT:
			return object->ob_spec.tedinfo;
		default:
			return NULL;
	}
}

PRIVATE CHAR *dialog_text (CONST OBJECT *object)
{
	TEDINFO *ted = dialog_ted (object);

	if (ted) return ted->te_ptext;
	switch (object->ob_type & 0xff)
	{
		case G_STRING:
		case G_BUTTON:
		case G_TITLE:
			return object->ob_spec.free_string;
		default:
			return NULL;
	}
}

GLOBAL BOOLEAN setup_dialog_window (WINDOWP window)
{
	RTMCLASSP module = Module(window);
	return window && (window->flags & (WI_MODAL | WI_MODELESS)) &&
	       window->object && module && module->actual && module->edited &&
	       module->get_dbox && module->set_dbox && window->class != CLASS_GMI;
}

PRIVATE BOOLEAN setup_position_window (WINDOWP window)
{
	return setup_dialog_window (window) && window->class == CLASS_DIALOG &&
	       Module(window)->info_name[0];
}

PRIVATE BOOLEAN setup_position_filename (WINDOWP window, STR128 filename)
{
	return setup_position_window (window) &&
	       file_sibling (Module(window)->info_name, filename, sizeof (STR128), ".SIF");
}

GLOBAL VOID load_setup_dialog_position (WINDOWP window)
{
	STR128 filename, setup_name;
	LONG setup_nr;
	RECT position;
	BOOL opened;
	WORD dx, dy;
	if (!setup_position_filename (window, filename) ||
	    !load_info_obj (filename, setup_name, &setup_nr, &position, &opened))
		return;
	dx = window->scroll.x - window->work.x;
	dy = window->scroll.y - window->work.y;
	window->scroll.x = position.x;
	window->scroll.y = position.y;
	window->work.x = position.x - dx;
	window->work.y = position.y - dy;
}

GLOBAL VOID save_setup_dialog_position (WINDOWP window)
{
	STR128 filename;
	RTMCLASSP module = Module(window);
	if (setup_position_filename (window, filename))
		save_info_obj (filename, module->file_name, module->actual->number,
		               &window->scroll, FALSE);
}

PRIVATE BOOLEAN setup_button (OBJECT *object, CONST CHAR *label)
{
	CHAR *text;
	if (OB_TYPE (object, 0) != G_BUTTON || !(object->ob_flags & SELECTABLE)) return FALSE;
	text = object->ob_spec.free_string;
	if (text && *text == '~') text++;
	return text && strcmp (text, label) == 0;
}

GLOBAL BOOLEAN setup_dialog_action (WINDOWP window, WORD object)
{
	OBJECT *item;
	if (!setup_dialog_window (window) || object <= 0) return FALSE;
	item = &window->object[object];
	return setup_button (item, "OK") || setup_button (item, "Apply") ||
	       setup_button (item, "Abbruch") || setup_button (item, "Undo");
}

PRIVATE VOID setup_dialog_labels (WINDOWP window)
{
	OBJECT *item;
	WORD i, last;
	if (!setup_dialog_window (window)) return;
	last = find_flags (window->object, ROOT, LASTOB);
	for (i = 1; i <= last; i++)
	{
		item = &window->object[i];
		if (setup_button (item, "OK") || setup_button (item, "Apply"))
			item->ob_spec.free_string = "Apply";
		else if (setup_button (item, "Abbruch") || setup_button (item, "Undo"))
			item->ob_spec.free_string = "Undo";
		else continue;
		item->ob_type = (item->ob_type & 0xff) | (1 << 8);
	}
}

GLOBAL VOID setup_dialog_free (WINDOWP window)
{
	if (window && window->setup_baseline)
	{
		if (((SETUP_BASELINE *)window->setup_baseline)->setup)
			mem_free (((SETUP_BASELINE *)window->setup_baseline)->setup);
		mem_free (window->setup_baseline);
		window->setup_baseline = NULL;
	}
}

GLOBAL VOID setup_dialog_snapshot (WINDOWP window)
{
	SETUP_BASELINE *baseline;
	RTMCLASSP module = Module(window);
	CHAR *next, *text;
	LONG size;
	WORD i, last, count = 0;
	if (!setup_dialog_window (window)) return;
	setup_dialog_labels (window);
	setup_dialog_free (window);
	last = find_flags (window->object, ROOT, LASTOB);
	size = sizeof (SETUP_BASELINE);
	for (i = 1; i <= last; i++)
		if ((window->object[i].ob_flags & EDITABLE) &&
		    (text = dialog_text (&window->object[i])) != NULL)
		{
			count++;
			size += sizeof (SETUP_FIELD) + strlen (text) + 1;
		}
	baseline = mem_alloc (size);
	if (!baseline) return;
	baseline->count = count;
	baseline->setup = NULL;
	if (module->setup_length && module->edited->setup)
	{
		baseline->setup = mem_alloc (module->setup_length);
		if (baseline->setup) memcpy (baseline->setup, module->edited->setup, module->setup_length);
	}
	next = (CHAR *)(baseline->field + count);
	count = 0;
	for (i = 1; i <= last; i++)
		if ((window->object[i].ob_flags & EDITABLE) &&
		    (text = dialog_text (&window->object[i])) != NULL)
		{
			baseline->field[count].object = i;
			baseline->field[count].text = next;
			strcpy (next, text);
			next += strlen (text) + 1;
			count++;
		}
	window->setup_baseline = baseline;
}

PRIVATE BOOLEAN setup_dialog_dirty (WINDOWP window)
{
	RTMCLASSP module = Module(window);
	SETUP_BASELINE *baseline;
	CHAR *text;
	WORD i;
	if (!setup_dialog_window (window)) return FALSE;
	baseline = window->setup_baseline;
	if (module->setup_length && module->actual->setup && module->edited->setup)
	{
		CONST VOID *previous = baseline && baseline->setup ? baseline->setup : module->actual->setup;
		if (memcmp (previous, module->edited->setup, module->setup_length) != 0) return TRUE;
	}
	if (baseline)
		for (i = 0; i < baseline->count; i++)
		{
			text = dialog_text (&window->object[baseline->field[i].object]);
			if (!text) return TRUE;
			if (numeric_field_text (window->object, baseline->field[i].object))
			{
				CHAR a[128], b[128];
				numeric_field_normalize (text, a, sizeof (a));
				numeric_field_normalize (baseline->field[i].text, b, sizeof (b));
				if (strcmp (a, b) != 0) return TRUE;
			}
			else if (strcmp (text, baseline->field[i].text) != 0) return TRUE;
		}
	return FALSE;
}

GLOBAL BOOLEAN setup_dialog_close (WINDOWP window)
{
	RTMCLASSP module = Module(window);
	WORD choice;
	LONGSTR message;
	if (!setup_dialog_dirty (window)) return TRUE;
	sprintf (message, "[2][%.15s: Setup wurde ge\204ndert.|Apply, discard or keep editing?]"
	                  "[Apply&close|Discard|Keep editing][0|1|3|0][]", module->object_name);
	choice = open_alert (message);
	if (choice == 1)
	{
		if (module->get_dbox) module->get_dbox (module);
		if (module->get_edit) module->get_edit (module);
	}
	else if (choice == 2)
	{
		if (module->set_edit) module->set_edit (module);
	}
	else return FALSE;
	update_setup_dialog_at (module, window);
	return TRUE;
}

PRIVATE BOOL merge_setup_areas (RECT *area, CONST RECT *other)
{
	if ((area->y == other->y && area->h == other->h &&
	     (LONG)area->x <= (LONG)other->x + other->w &&
	     (LONG)other->x <= (LONG)area->x + area->w) ||
	    (area->x == other->x && area->w == other->w &&
	     (LONG)area->y <= (LONG)other->y + other->h &&
	     (LONG)other->y <= (LONG)area->y + area->h))
	{
		rc_union (other, area);
		return TRUE;
	}
	return FALSE;
}

PRIVATE BOOL setup_area_contains (CONST RECT *outer, CONST RECT *inner)
{
	return (LONG)inner->x >= outer->x && (LONG)inner->y >= outer->y &&
	       (LONG)inner->x + inner->w <= (LONG)outer->x + outer->w &&
	       (LONG)inner->y + inner->h <= (LONG)outer->y + outer->h;
}

PRIVATE VOID add_setup_region (DIALOG_SNAPSHOT *snapshot, WORD object, RECT *area)
{
	WORD i;
	for (i = 0; i < object; i++)
		if (snapshot[i].redraw == DIALOG_REGION)
		{
			if (setup_area_contains (&snapshot[i].area, area)) return;
			if (setup_area_contains (area, &snapshot[i].area) ||
			    merge_setup_areas (area, &snapshot[i].area))
			{
				snapshot[i].redraw = DIALOG_UNCHANGED;
				i = NIL;
			}
		}
	snapshot[object].area = *area;
	snapshot[object].redraw = DIALOG_REGION;
}

PRIVATE VOID update_setup_dialog_at (RTMCLASSP module, WINDOWP window)
{
	OBJECT *tree = window ? window->object : NULL;
	DIALOG_SNAPSHOT *snapshot = NULL;
	TEDINFO *ted;
	CHAR *text, *next;
	LONG size;
	WORD last = NIL, i, j;
	BOOL full_redraw = FALSE, changed;
	RECT area;

	if (window && window->opened > 0 && tree)
	{
		last = find_flags (tree, ROOT, LASTOB);
		size = (LONG)(last + 1) * sizeof (*snapshot);
		for (i = 0; i <= last; i++)
		{
			if (tree[i].ob_flags & INDIRECT) full_redraw = TRUE;
			else if ((text = dialog_text (&tree[i])) != NULL)
				size += strlen (text) + 1;
		}
		if (!full_redraw) snapshot = mem_alloc (size);
		if (snapshot)
		{
			next = (CHAR *)(snapshot + last + 1);
			for (i = 0; i <= last; i++)
			{
				snapshot[i].object = tree[i];
				snapshot[i].redraw = DIALOG_UNCHANGED;
				ted = dialog_ted (&tree[i]);
				snapshot[i].has_ted = ted != NULL;
				if (ted) snapshot[i].ted = *ted;
				text = dialog_text (&tree[i]);
				snapshot[i].text = NULL;
				if (text)
				{
					snapshot[i].text = next;
					strcpy (next, text);
					next += strlen (text) + 1;
				}
			}
		}
		else
			full_redraw = TRUE;
	}

	/* Compare the final state: setters may temporarily clear and reselect controls. */
	if (module->set_edit) module->set_edit (module);
	if (module->set_dbox) module->set_dbox (module);

	if (snapshot && window->object != tree) full_redraw = TRUE;
	if (snapshot && !full_redraw)
	{
		for (i = 0; i <= last; i++)
		{
			OBJECT *old = &snapshot[i].object, *now = &tree[i];
			if (old->ob_next != now->ob_next || old->ob_head != now->ob_head ||
			    old->ob_tail != now->ob_tail || old->ob_type != now->ob_type ||
			    old->ob_flags != now->ob_flags || old->ob_x != now->ob_x ||
			    old->ob_y != now->ob_y || old->ob_width != now->ob_width ||
			    old->ob_height != now->ob_height)
			{
				full_redraw = TRUE;
				break;
			}
		}
	}
	if (snapshot && !full_redraw)
	{
		for (i = 0; i <= last; i++)
		{
			OBJECT *old = &snapshot[i].object, *now = &tree[i];
			ted = dialog_ted (now);
			text = dialog_text (now);
			changed = old->ob_state != now->ob_state ||
			          old->ob_spec.index != now->ob_spec.index ||
			          snapshot[i].has_ted != (ted != NULL) ||
			          (ted && snapshot[i].has_ted &&
			           memcmp (&snapshot[i].ted, ted, sizeof (*ted)) != 0) ||
			          (snapshot[i].text == NULL) != (text == NULL) ||
			          (snapshot[i].text && text && strcmp (snapshot[i].text, text) != 0);
			if (!changed) continue;
			if (i == ROOT)
			{
				full_redraw = TRUE;
				break;
			}
			/* Restore backgrounds and overlapping borders in tree order. */
			if (numeric_field_text (tree, i))
			{
				WORD parent = field_draw_parent (tree, i);
				get_border (window, parent, &area);
				add_setup_region (snapshot, i, &area);
			}
			else if (OB_TYPE (tree, i) == G_ICON || OB_TYPE (tree, i) == G_CICON ||
			    OB_TYPE (tree, i) == G_IMAGE || OB_TYPE (tree, i) == G_STRING ||
			    OB_TYPE (tree, i) == G_TITLE || OB_TYPE (tree, i) == G_BOXTEXT ||
			    OB_TYPE (tree, i) == G_FBOXTEXT ||
			    ((OB_TYPE (tree, i) == G_TEXT || OB_TYPE (tree, i) == G_FTEXT) &&
			     ted && (!snapshot[i].has_ted || !(ted->te_color & 0x80) ||
			             !(snapshot[i].ted.te_color & 0x80))))
			{
				get_border (window, i, &area);
				add_setup_region (snapshot, i, &area);
			}
			else
				snapshot[i].redraw = DIALOG_DIRECT;
		}
	}
	if (full_redraw) draw_object (window, ROOT);
	else if (snapshot)
	{
		for (i = 0; i <= last; i++)
			if (snapshot[i].redraw == DIALOG_DIRECT)
			{
				get_border (window, i, &area);
				for (j = 0; j <= last; j++)
					if (snapshot[j].redraw == DIALOG_REGION &&
					    setup_area_contains (&snapshot[j].area, &area))
						break;
				if (j > last) draw_object (window, i);
			}
		for (i = 0; i <= last; i++)
			if (snapshot[i].redraw == DIALOG_REGION)
				redraw_window (window, &snapshot[i].area);
	}
	if (snapshot) mem_free (snapshot);
	setup_dialog_snapshot (window);
}

PRIVATE VOID update_setup_dialog (RTMCLASSP module)
{
	update_setup_dialog_at (module, Window(module));
}

PRIVATE VOID release_setup_button (WINDOWP window)
{
	WORD object = window->exit_obj;
	BOOL selected = is_state (window->object, object, SELECTED);
	RECT area;

	undo_state (window->object, object, SELECTED);
	if (selected)
	{
		get_border (window, object, &area);
		redraw_window (window, &area);
	}
}

GLOBAL VOID    get_edit_obj	(RTMCLASSP module)
{
	ED_P		actual = module->actual;
	ED_P		edited = module->edited;

	/* Daten zur aktuellen Verwendung kopieren */
	mem_lmove(actual->setup, edited->setup, module->setup_length);
	actual->modified		= edited->modified;
	actual->number			= edited->number;

	if (module->send_messages) module->send_messages(module);
	if (module->reset) module->reset(module);
} /* get_edit_obj */

GLOBAL VOID	set_edit_obj		(RTMCLASSP module)
{
	ED_P	actual = module->actual;
	ED_P	edited = module->edited;

	mem_lmove(edited->setup, actual->setup, module->setup_length);
	edited->modified	= actual->modified;
	edited->number		= actual->number;
} /* set_edit_obj */

PRIVATE BOOLEAN setup_file_open (RTMCLASSP module)
{
	FILE *file;
	STR128 header;
	LONG i;
	if (module->file_status & FILE_OPENED)
		return module->file_pointer != NULL;
	file = fopen (module->file_name, "r+b");
	if (!file)
	{
		file = fopen (module->file_name, "w+b");
		if (!file) { hndl_alert_obj (module, ERR_MFOPEN); return FALSE; }
		if (fputs (module->file_version, file) == EOF) goto failure;
		for (i = 0; i < module->max_setups; i++)
			if (fwrite (module->standard, module->setup_length, 1, file) != 1) goto failure;
		if (fflush (file) != 0) goto failure;
		rewind (file);
	}
	if (!fgets (header, sizeof (header), file) || strcmp (header, module->file_version) != 0)
	{
		fclose (file);
		hndl_alert_obj (module, ERR_FILEFORMAT);
		return FALSE;
	}
	module->file_header_len = strlen (header);
	module->file_pointer = file;
	module->file_status |= FILE_OPENED;
	return TRUE;
failure:
	fclose (file);
	module->file_pointer = NULL;
	hndl_alert_obj (module, ERR_MFWRITE);
	return FALSE;
}

GLOBAL BOOLEAN file_sibling (CONST CHAR *filename, CHAR *sibling, WORD size, CONST CHAR *extension)
{
	CONST CHAR *base = filename, *p, *dot;
	LONG prefix;
	for (p = filename; *p; p++)
		if (*p == '\\' || *p == '/') base = p + 1;
	dot = strrchr (base, '.');
	prefix = dot ? dot - filename : strlen (filename);
	if (prefix + strlen (extension) >= size) return FALSE;
	memcpy (sibling, filename, prefix);
	strcpy (sibling + prefix, extension);
	return TRUE;
}

GLOBAL BOOLEAN replace_file (CONST CHAR *filename, CONST CHAR *temporary)
{
	STR128 backup;
	FILE *existing;
	BOOLEAN had_original = FALSE;
	if (!file_sibling (filename, backup, sizeof (backup), ".BAK")) return FALSE;
	existing = fopen (filename, "rb");
	if (existing) { fclose (existing); had_original = TRUE; }
	else if (errno != ENOENT) return FALSE;
	if (had_original)
	{
		if (remove (backup) != 0 && errno != ENOENT) return FALSE;
		if (rename (filename, backup) != 0) return FALSE;
	}
	if (rename (temporary, filename) != 0)
	{
		if (had_original) rename (backup, filename);
		return FALSE;
	}
	if (had_original && remove (backup) != 0 && errno != ENOENT) return FALSE;
	return TRUE;
}

PRIVATE BOOLEAN setup_file_copy (RTMCLASSP module, CONST CHAR *filename)
{
	FILE *source, *dest;
	CHAR buffer[512];
	LONG count;
	BOOLEAN ok = TRUE;
	if (!(module->file_status & FILE_OPENED) || !module->file_pointer)
		return TRUE;
	source = module->file_pointer;
	if (fflush (source) != 0 || fseek (source, 0, SEEK_SET) != 0) ok = FALSE;
	dest = fopen (filename, "w+b");
	if (!dest) ok = FALSE;
	if (ok)
	{
		while ((count = fread (buffer, 1, sizeof (buffer), source)) > 0)
			if (fwrite (buffer, 1, count, dest) != count) { ok = FALSE; break; }
		if (ferror (source) || fflush (dest) != 0) ok = FALSE;
	}
	if (dest) fclose (dest);
	if (!ok) { hndl_alert_obj (module, ERR_MFWRITE); return FALSE; }
	fclose (source);
	module->file_pointer = NULL;
	module->file_status &= ~FILE_OPENED;
	return TRUE;
}

GLOBAL BOOLEAN	get_setnr_obj	(RTMCLASSP module, LONG setupnr)
{
	/* Setup-Speicher auf Platte / im RAM mit neuer Einstellung füllen */
	/* akt->setups[] , bzw. akt->Datei */
	
	ED_P		actual = module->actual;
	VOID		*akt = actual->setup;
	LONG		position, file_pos;
	BOOLEAN	ok = TRUE;
	
	if (setupnr>0)
	{
		minmaxsetup(&setupnr, module->max_setups);
		switch (module->location)
		{
			case SETUPS_INTERN:
				mem_lmove(Setup(setupnr), actual->setup, module->setup_length);
				module->ram_modified |= TRUE;
				break;
			case SETUPS_EXTERN:
				/* Hier speichern in Datei */
				if (setup_file_open (module))
				{
					position = module->file_header_len + module->setup_length * setupnr;
#if true
					/* Versuchsweise direkt */
					ok = ! fseek (module->file_pointer, position, SEEK_SET);
#else
					file_pos = ftell (module->file_pointer);
					if (file_pos < position)
					{
						ok = ! fseek (module->file_pointer, position-file_pos, SEEK_CUR);
					} /* else */
					else
					{
						ok = ! fseek (module->file_pointer, position, SEEK_SET);
					} /* else */
#endif
					if (ok)
					{
						/* fwrite liefert Anzhal der geschriebenen Records zurück */
						ok =  fwrite(akt, module->setup_length, 1, module->file_pointer);
						if (ok) ok = fflush (module->file_pointer) == 0;
						if (ok)
						{
							actual->number		= setupnr;
							actual->modified	= FALSE;
						} /* if */
					} /* if */
					if (!ok)	 hndl_alert_obj (module, ERR_MFWRITE);
				} /* if */
				else
				{
					ok = FALSE;
				} /* else */
		} /* switch */
	} /* if */
	else
	{
		/* Standard-Setup ist unveränderlich */
		ok = FALSE;
		hndl_alert_obj (module, ERR_STANDARD);
	} /* else */
	return ok;
} /* get_setnr_obj */

GLOBAL BOOLEAN	set_setnr_obj	(RTMCLASSP module, LONG setupnr)
{
	/* Akt. Setup von Platte / aus RAM mit neuer Einstellung füllen */
	/* setups[]->akt , bzw. Datei->akt */
	
	ED_P	actual = module->actual;
	ED_P	edited = module->edited;
	BOOL	update_edit = !edited->modified;
	LONG	position, file_pos;
	VOID	*akt = actual->setup;
	BOOLEAN	ok = TRUE;
	
	if (setupnr>0)
	{
		minmaxsetup(&setupnr, module->max_setups);
		switch (module->location)
		{
			case SETUPS_INTERN:
				/* Daten in Setup-Array kopieren */
				mem_lmove(actual->setup, Setup(setupnr), module->setup_length);
				actual->number		= setupnr;
				actual->modified	= FALSE;
				break;
			case SETUPS_EXTERN:
				/* Hier laden aus Datei */
				if (setup_file_open (module))
				{
					position = module->file_header_len + module->setup_length * setupnr;
#if true
					/* Versuchsweise direkt */
					ok = ! fseek (module->file_pointer, position, SEEK_SET);
#else
					file_pos = ftell (module->file_pointer);
					if (file_pos < position)
					{
						ok = ! fseek (module->file_pointer, position-file_pos, SEEK_CUR);
					} /* else */
					else
					{
						ok = ! fseek (module->file_pointer, position, SEEK_SET);
					} /* else */
#endif
					if (ok)
					{
						/* Vorsichtshalber Speicherbereich löschen */
						mem_lset(actual->setup, 0, module->setup_length);
						/* fread liefert Anzahl der geschriebenen Records zurück */
						ok =  fread(akt, module->setup_length, 1, module->file_pointer);
						if (ok)
						{
							actual->number		= setupnr;
							actual->modified	= FALSE;
						} /* if */
					} /* if */
					if (!ok) hndl_alert_obj (module, ERR_MFREAD);
				} /* if */
				else
				{
					ok = FALSE;
				} /* else */
				break;
		} /* switch */
	} /* if */
	else
	{
		/* 0-Setup wird ersetzt durch Standard-Setup */
		mem_lmove(actual->setup, module->standard, module->setup_length);
		setupnr = 0;
		actual->number		= setupnr;
		actual->modified	= FALSE;
	} /* else */

	/* Nur wenn nicht gerade importiert wird */
	if (!(module->flags & FLAG_IMPORTING))
	{
		/* Editor updaten */
		if (update_edit)
		{
			update_setup_dialog (module);
		} /* if update_edit */
				
		if (module->send_messages) module->send_messages(module);
		if (module->reset) module->reset(module);
	} /* if */
	return ok;
} /* set_setnr_obj */

GLOBAL VOID set_nr_obj (WINDOWP window, LONG setupnr)
{
	RTMCLASSP	module = window->module;
	ED_P	edited = module->edited;
	BOOL	update_edit = edited->modified;
	
	release_setup_button (window);
	module->set_setnr(module, setupnr);
	if (update_edit || Window(module) != window)
	{
		update_setup_dialog_at (module, window);
		if (Window(module) != window && window->opened > 0)
			redraw_window (window, &window->scroll);
	}
} /* set_nr_obj */

PRIVATE VOID setup_number_position (WINDOWP window, WORD *x, WORD *y)
{
	OBJECT *tree = window->object;
	WORD i, last = find_flags (tree, ROOT, LASTOB);
	RECT field;
	for (i = window->exit_obj + 1; i <= last && i <= window->exit_obj + 4; i++)
		if (OB_TYPE (tree, i) == G_FTEXT && (tree[i].ob_flags & EDITABLE))
		{
			objc_rect (tree, i, &field, FALSE);
			*x = field.x; *y = field.y;
			return;
		}
	*x = window->work.x; *y = window->work.y;
}

GLOBAL VOID set_store_obj (WINDOWP window, LONG setupnr)
{
	RTMCLASSP	module = window->module;
	STRING		title;
	WORD x, y;
	
	release_setup_button (window);

	sprintf (title, "%s-Setup", module->object_name); 
	setup_number_position (window, &x, &y);
	dzahl(&setupnr, x, y, title);
	
	module->get_dbox(module);
	module->get_edit(module);
	module->get_setnr(module, setupnr);
	module->set_setnr(module, setupnr);
	update_setup_dialog_at (module, window);
} /* set_store_obj */

GLOBAL VOID set_recall_obj (WINDOWP window, LONG setupnr)
{
	RTMCLASSP	module = window->module;
	STRING		title;
	WORD x, y;
	
	release_setup_button (window);

	sprintf (title, "%s-Setup", module->object_name); 
	setup_number_position (window, &x, &y);
	dzahl(&setupnr, x, y, title);

	module->set_setnr(module, setupnr);
	update_setup_dialog_at (module, window);
} /* set_recall_obj */

GLOBAL VOID set_ok_obj (WINDOWP window)
{
	RTMCLASSP	module = window->module;

	release_setup_button (window);

	module->get_dbox(module);
	module->get_edit(module);
	update_setup_dialog_at (module, window);
} /* set_ok_obj */

GLOBAL VOID set_cancel_obj (WINDOWP window)
{
	RTMCLASSP	module = window->module;

	release_setup_button (window);
	update_setup_dialog_at (module, window);
} /* set_cancel_obj */

GLOBAL VOID set_standard_obj (WINDOWP window)
{
	RTMCLASSP	module = window->module;

	release_setup_button (window);

	module->set_setnr(module, 0);
	update_setup_dialog_at (module, window);
} /* set_standard_obj */

GLOBAL BOOLEAN	load_obj	(RTMCLASSP module, STR128 filename, BOOLEAN fileselect)
{
	BOOLEAN	ok = TRUE; 
	FILE		*in;
	STR128	s, title, filter, header, ext;
	LONG		x, max_setups = module->max_setups, setup_length = module->setup_length;
	LONG		number;
	BYTE		*setups, *buffer = NULL;
				
	if (filename == NULL)
	{
		filename = s;
		strcpy (filename, module->file_name);
	} /* if */

	if (fileselect)
	{
		if (module->location == SETUPS_EXTERN && !(module->file_status & FILE_OPENED))
		{
			FILE *existing = fopen (module->file_name, "rb");
			if (existing) fclose (existing);
			else if (!setup_file_open (module)) return FALSE;
		}
		file_split (module->file_name, NULL, setup_path, filename, NULL);
		strcpy(ext, module->file_extension);
		sprintf (filter, "*.%s", ext);
		sprintf (title, "%s-Datei laden", module->object_name);
		ok = select_file (filename, setup_path, filter, title, filename);
	} /* if */

	if (ok)
	{
		if (filename != module->file_name && strcmp (filename, module->file_name) != 0)
			strcpy (module->file_name, filename);
		/* Alte Datei schliessen,  wenn nötig */
		if (module->file_status & FILE_OPENED)
		{
			module->file_status &= ~FILE_OPENED;
			fclose (module->file_pointer);
			module->file_pointer = NULL;
		} /* if */

		/* Datei öffnen für lesen+schreiben, wenn vorhanden */
		in = fopen(module->file_name, "r+b");
		if(in == 0)
		{	
			switch (module->location)
			{
				case SETUPS_INTERN:
		      	hndl_alert_obj (module, ERR_MFOPEN);
		      	ok = FALSE;
		      	break;
		      case SETUPS_EXTERN:
				if (!fileselect) return setup_file_open (module);
		      	switch (hndl_alert_obj (module, ERR_NOEXTERN))
		      	{
		      		case 1:	/* Neue Datei erstellen */
							sprintf (title, "%s-Datei wird erstellt", module->object_name);
							daktstatus (title, module->file_name);
							module->file_pointer = fopen(module->file_name, "w+b");
							if (!module->file_pointer)
							{
								hndl_alert_obj (module, ERR_MFOPEN);
								close_daktstat ();
								return FALSE;
							}
							if (fputs (module->file_version, module->file_pointer) == EOF)
							{
								hndl_alert_obj (module, ERR_MFWRITE);
								ok = FALSE;
							}
		      			for (x = 0; ok && x < max_setups; x++)
		      			{
								if (fwrite(module->standard, setup_length, 1, module->file_pointer) != 1)
								{
									hndl_alert_obj (module, ERR_FWRITE);
									ok = FALSE;
								} /* if */
								if (x % 100 == 0)
									set_daktstat((WORD)(x*100/max_setups));
							} /* for */
							/* Datei schliessen, Schutz vor Abstürzen */
							if (fclose (module->file_pointer) != 0) ok = FALSE;
							module->file_pointer = NULL;
							if (ok)
								set_daktstat(100);
							else
							{
								remove (module->file_name);
								hndl_alert_obj (module, ERR_MFWRITE);
							}
							close_daktstat();
							if (ok) in = fopen(module->file_name, "r+b");
		      			break;
		      		case 2:
		      			module->location = SETUPS_INTERN;
		      			break;
		      	} /* switch */
		      	break;
      	} /* switch */
		} /* if */
		
		if(in != 0)
		{
			if (!fgets(header, (INT) sizeof(header), in) ||
			    strcmp(header, module->file_version) != 0)
			{
				if (feof (in))
		      	hndl_alert_obj (module, ERR_MFREAD);
		      else
		      	hndl_alert_obj (module, ERR_FILEFORMAT);
				fclose(in);
				module->file_pointer = NULL;
				module->file_status &= ~FILE_OPENED;
				ok = FALSE;
			} /* if */
			else
			{
				module->file_status |= FILE_OPENED;
				switch (module->location)
				{
					case SETUPS_INTERN:
						if (max_setups > 0)
						{
							sprintf (title, "%s-Datei wird geladen", module->object_name);
							daktstatus (title, module->file_name);
							setups = (BYTE*)module->setups;
							if (!setups || setup_length <= 0 ||
							    !(buffer = mem_alloc (max_setups * setup_length)))
								ok = FALSE;
							for (x = 0; x < max_setups; x+=20)
							{
								set_daktstat((WORD)(x*100/max_setups));
								number = min(20, max_setups-x);
								if (!ok || fread(buffer + x * setup_length, setup_length, number, in) != number)
								{ ok = FALSE; break; }
							} /* for */
							if (ok)
							{
								mem_lmove (setups, buffer, max_setups * setup_length);
								set_daktstat(100);
							}
							else hndl_alert_obj (module, ERR_MFREAD);
							if (buffer) mem_free (buffer);
						} /* if */
						if (ok) module->ram_modified = FALSE;
						fclose(in);
						module->file_status &= ~FILE_OPENED;
						close_daktstat();
						break;
					case SETUPS_EXTERN:
						sprintf (title, "%s-Datei wird geoeffnet", module->object_name);
						daktstatus (title, module->file_name);
						module->file_pointer = in;			/* Filepointer merken */
						module->file_header_len = strlen(header);	/* Vorspann */
						/* module->file_max = */
						set_daktstat(100);
						close_daktstat();
						break;
				} /* switch */
			} /* else */
		} /* if */
	} /* if */

	if (ok && module->location == SETUPS_EXTERN && !in)
	{
		hndl_alert_obj (module, ERR_MFOPEN);
		ok = FALSE;
	}
	return (ok);
} /* load_obj */

GLOBAL BOOLEAN	save_obj	(RTMCLASSP module, STR128 filename, BOOLEAN fileselect)
{
	BOOLEAN	ok = TRUE; 
	FILE		*out;
	STR128	s, title, filter, ext, old_name, temporary;
	LONG		x, max_setups = module->max_setups, setup_length = module->setup_length;
	LONG		number;
	BYTE		*setups;

	if (filename == NULL)
	{
		filename = s;
		strcpy (filename, module->file_name);
	} /* if */
	strcpy (old_name, module->file_name);

	if (fileselect)
	{
		file_split (module->file_name, NULL, setup_path, filename, NULL);
		strncpy(ext, module->object_name, 3);	/* Erste 3 Zeichen */
		sprintf (title, "%s-Datei speichern", module->object_name);
		sprintf (filter, "*.%s", ext);
		ok = select_file (filename, setup_path, filter, title, filename);
	} /* if */

	if (ok)
	{
		if (filename != module->file_name && strcmp (filename, module->file_name) != 0)
		{
			if (module->location == SETUPS_EXTERN && !setup_file_copy (module, filename))
				return FALSE;
			strcpy (module->file_name, filename);
		}
		if (strcmp (old_name, module->file_name) != 0 && module->location == SETUPS_EXTERN &&
		    !(module->file_status & FILE_OPENED))
			ok = setup_file_open (module);
		switch (module->location)
		{
			case SETUPS_INTERN:
				if (!file_sibling (module->file_name, temporary, sizeof (temporary), ".TMP"))
				{ hndl_alert_obj (module, ERR_MFOPEN); ok = FALSE; break; }
				if (max_setups > 0 && (!module->setups || setup_length <= 0))
				{ hndl_alert_obj (module, ERR_MFWRITE); ok = FALSE; break; }
				out = fopen(temporary, "w+b");
				if(out != 0)
				{
					sprintf (title, "%s-Datei wird gespeichert ...", module->object_name);
					daktstatus (title, module->file_name);
					if (fputs(module->file_version, out) == EOF) ok = FALSE;
					setups = (BYTE*)module->setups;
					for (x = 0; ok && x < max_setups; x+=20)
					{
						set_daktstat((WORD)(x*100/max_setups));
						number = min(20, max_setups-x);
						if (fwrite(setups + x * setup_length, setup_length, number, out) != number)
							ok = FALSE;
					} /* for */
					if (fclose(out) != 0) ok = FALSE;
					if (ok && !replace_file (module->file_name, temporary)) ok = FALSE;
					if (ok)
					{
						set_daktstat(100);
						module->ram_modified = FALSE;
					}
					else
					{
						remove (temporary);
						hndl_alert_obj (module, ERR_MFWRITE);
					}
					close_daktstat();
				} /* if */
				else
				{
		      	hndl_alert_obj (module, ERR_MFOPEN);
		      	ok = FALSE;
		      } /* else */	
				break;
			case SETUPS_EXTERN:
				if (setup_file_open (module))
				{
					if (fflush (module->file_pointer) != 0)
					{
						hndl_alert_obj (module, ERR_MFWRITE);
						ok = FALSE;
					}
				} /* if */
				else ok = FALSE;
				break;
		} /* switch */
	} /* if */
	return (ok);
} /* save_obj */

GLOBAL BOOLEAN	test_obj		(RTMCLASSP module, WORD action)
{
	switch (action)
	{
		case DO_DELETE:
			/* Prüfung vor DELETE des Modules */
			switch (module->location)
			{
				case SETUPS_INTERN:
					if (module->ram_modified)
					{
						switch (hndl_alert_obj (module, ERR_NOTSAVED))
						{
							case 1:
								module->save (module, module->file_name, FALSE);
								break;
							case 2:
								break;
						} /* switch */ 
					} /* if */
					break;
				case SETUPS_EXTERN:
					module->save (module, module->file_name, FALSE);
					break;
			} /* switch */ 
			if (module->import_status & FILE_OPENED) {
				 fclose (module->import_pointer);
				 module->import_status |= ~ FILE_OPENED;
			} /* if */
			if (module->export_status & FILE_OPENED) {
				 fclose (module->export_pointer);
				 module->export_status |= ~ FILE_OPENED;
			} /* if */
			break;
		} /* switch */
	return TRUE;
} /* test_obj */

GLOBAL WORD hndl_alert_obj (RTMCLASSP module, WORD alert_id)
{
	WORD		button;
	BYTE		*errstr = alert_msgs [alert_id];
	LONGSTR	alertstr;
	
	button = NIL;
	
	if (alert_msgs != NULL) 
	{
		switch (alert_id)
		{
			case ERR_NOEXTERN:
				sprintf(alertstr, errstr, module->object_name);
				break;
			case ERR_NOTSAVED:
				sprintf(alertstr, errstr, module->object_name, module->file_name);
				break;
			case ERR_SETCHANGE:
				sprintf(alertstr, errstr, module->object_name, module->file_name);
				break;
			case ERR_FILEFORMAT:
				sprintf(alertstr, errstr, module->object_name, module->file_name);
				break;
			case ERR_FIMPORTOPEN:
				sprintf(alertstr, errstr, module->object_name, module->file_name);
				break;
			case ERR_MFOPEN:
				sprintf(alertstr, errstr, module->object_name, module->file_name);
				break;
			case ERR_MFREAD:
				sprintf(alertstr, errstr, module->object_name, module->file_name);
				break;
			case ERR_MFWRITE:
				sprintf(alertstr, errstr, module->object_name, module->file_name);
				break;
			default:
                sprintf(alertstr, "%s", errstr);		/* Standard-Fehler */
		} /* switch */
		button = open_alert (alertstr);
	} /* if */
	return (button);
} /* hndl_alert_obj */

/*****************************************************************************/
/* Menübehandlung                                                            */
/*****************************************************************************/

GLOBAL VOID update_menu_obj (WINDOWP window)

{
} /* update_menu_obj */

/*****************************************************************************/

GLOBAL VOID handle_menu_obj (WINDOWP window, WORD title, WORD item)

{
  if (window != NULL)
    menu_normal (window, title, FALSE);         /* Titel invers darstellen */
/*
	switch (title)
	{
		case MCMIINFO:	switch(item)
			{
				case MCMIINFOANZEIG: info_obj(window, NIL);
							break;
			}
			break;
	}
*/
  if (window != NULL)
    menu_normal (window, title, TRUE);          /* Titel wieder normal darstellen */
} /* handle_menu_obj */

/*****************************************************************************/
/* Box zeichnen                                                              */
/*****************************************************************************/

GLOBAL VOID box_obj (WINDOWP window, BOOLEAN grow)
{
  RECT l, b;

  get_dxywh (window->icon, &l);

  wind_calc (WC_BORDER, window->kind,       /* Rand berechnen */
             window->work.x, window->work.y, window->work.w, window->work.h,
             &b.x, &b.y, &b.w, &b.h);

  if (grow)
    growbox (&l, &b);
  else
    shrinkbox (&l, &b);
} /* box_obj */

/*****************************************************************************/
/* Teste Fenster                                                             */
/*****************************************************************************/

GLOBAL BOOLEAN wi_test_obj (WINDOWP window, WORD action)

{
  BOOLEAN ret, ext;
  RTMCLASSP	module = Module(window);

  ret = TRUE;
  ext = (action & DO_EXTERNAL) != 0;

  switch (action & 0x00FF)
  {
    case DO_UNDO   : break;
    case DO_CUT    : break;
    case DO_COPY   : break;
    case DO_PASTE  : break;
    case DO_CLEAR  : break;
    case DO_SELALL : break;
    case DO_CLOSE  : /* Sicherheitsabfrage */ break;
    case DO_DELETE  :  break;
  } /* switch */

  return (ret);
} /* wi_test_obj */

/*****************************************************************************/
/* Öffne Fenster                                                             */
/*****************************************************************************/

GLOBAL VOID wi_open_obj (WINDOWP window)

{
  box (window, TRUE);
} /* wi_open_obj */

/*****************************************************************************/
/* Schließe Fenster                                                          */
/*****************************************************************************/

GLOBAL VOID wi_close_obj (WINDOWP window)
{
  box (window, FALSE);
} /* wi_close_obj */

/*****************************************************************************/
/* Lösche Fenster                                                            */
/*****************************************************************************/

GLOBAL VOID wi_delete_obj (WINDOWP window)
{
} /* wi_delete_obj */

/*****************************************************************************/
/* Zeichne Fensterinhalt                                                     */
/*****************************************************************************/

GLOBAL VOID wi_draw_obj (WINDOWP window)
{
  /* clr_scroll (window); */
} /* wi_draw_obj */

/*****************************************************************************/
/* Reagiere auf Pfeile                                                       */
/*****************************************************************************/

GLOBAL VOID wi_arrow_obj (WINDOWP window, WORD dir, LONG oldpos, LONG newpos)

{
  WORD w, h;
  LONG delta;

  w     = window->scroll.w / window->xfac;      /* Breite in Zeichen */
  h     = window->scroll.h / window->yfac;      /* Höhe in Zeichen */
  delta = newpos - oldpos;

  if (dir & HORIZONTAL)         /* Horizontale Pfeile und Schieber */
  {
    if (delta != 0)                                    /* Scrolling nötkg */
    {
      if (delta > 0)                                   /* Links-Scrolling */
      {
      } /* if */
      else                                             /* Rechts-Scrolling */
      {
      } /* else */

      window->doc.x = newpos;                          /* Neue Position */

      set_sliders (window, HORIZONTAL, SLPOS);         /* Schieber setzen */
      scroll_window (window, HORIZONTAL, delta * window->xfac);
    } /* if */
  } /* if */
  else                          /* Vertikale Pfeile und Schieber */
  {
    if (delta != 0)                                    /* Scrolling nötig */
    {
      if (delta > 0)                                   /* Aufwärts-Scrolling */
      {
      } /* if */
      else                                             /* Abwärts-Scrolling */
      {
      } /* else */

      window->doc.y = newpos;                          /* Neue Position */

      set_sliders (window, VERTICAL, SLPOS);           /* Schieber setzen */
      scroll_window (window, VERTICAL, delta * window->yfac);
    } /* if */
  } /* else */
} /* wi_arrow_obj */

/*****************************************************************************/
/* Einrasten des Fensters                                                    */
/*****************************************************************************/

GLOBAL VOID wi_snap_obj (WINDOWP window, RECT *new, WORD mode)

{
	RECT r, diff;
	WORD wbox, hbox;
	LONG max_xdoc, max_ydoc;
	
	wind_get (window->handle, WF_CURRXYWH, &r.x, &r.y, &r.w, &r.h);
	
	wbox   = window->xfac;
	hbox   = window->yfac;
	/* Only resizing uses resource dimensions; moving must retain the AES border. */
	if (window->object && (mode & SIZED))
	{
		/*
		r.w = min(window->object->ob_width, desk.w - 2*gl_wbox);
		r.h = min(window->object->ob_height, desk.h - 2*gl_hbox);
		*/
		new->w = window->object->ob_width;
		new->h = window->object->ob_height + hbox;
	} /* if */
	diff.x = (new->x - r.x) / wbox * wbox;        /* Differenz berechnen */
	diff.y = (new->y - r.y) & 0xFFFE;
	diff.w = (new->w - r.w) / wbox * wbox;
	diff.h = (new->h - r.h) / hbox * hbox;
	
	if (!window->object) 
	{
		if (wbox == 8) new->x = r.x + diff.x;         /* Schnelle Position */
		new->y = r.y + diff.y;                        /* Y immer gerade */
		new->w = r.w + diff.w;                        /* Arbeitsbereich einrasten */
		new->h = r.h + diff.h;
	} /* if */
	
	if (mode & SIZED)
	{
		if (window->object == NULL)
		{
			r.w      = (window->scroll.w + diff.w) / wbox; /* Neuer Scrollbereich */
			max_xdoc = window->doc.w - r.w;
			r.h      = (window->scroll.h + diff.h) / hbox;
			max_ydoc = window->doc.h - r.h;
			
			if (max_xdoc < 0) max_xdoc = 0;
			if (max_ydoc < 0) max_ydoc = 0;
			
			if (window->doc.x > max_xdoc)               /* Jenseits rechter Bereich */
			window->doc.x = max_xdoc;
			
			if (window->doc.y > max_ydoc)               /* Jenseits unterer Bereich */
			window->doc.y = max_ydoc;
		} /* if */
	} /* if */
} /* wi_snap_obj */

/*****************************************************************************/
/* Objektoperationen von Fenster                                             */
/*****************************************************************************/

GLOBAL VOID wi_objop_obj (WINDOWP window, SET objs, WORD action)

{
} /* wi_objop_obj */

/*****************************************************************************/
/* Ziehen in das Fenster                                                     */
/*****************************************************************************/

GLOBAL WORD wi_drag_obj (WINDOWP src_window, WORD src_obj, WINDOWP dest_window, WORD dest_obj)

{
  if (src_window->handle == dest_window->handle) return (DRAG_SWIND); /* Im gleichen Fenster */
  if (src_window->class == dest_window->class) return (DRAG_SCLASS);  /* Gleiche Fensterart */

  return (DRAG_NOACTN);
} /* wi_drag_obj */
/*****************************************************************************/

GLOBAL VOID wi_click_obj (WINDOWP window, MKINFO *mk)
{
} /* wi_click_obj */

/*****************************************************************************/

GLOBAL VOID wi_unclick_obj (WINDOWP window)

{
} /* wi_unclick_obj */

/*****************************************************************************/
/* Taste für Fenster                                                         */
/*****************************************************************************/

GLOBAL BOOLEAN wi_key_obj (WINDOWP window, MKINFO *mk)

{
  if (menu_key (window, mk)) return (TRUE);

  return (FALSE);
} /* wi_key_obj */

/*****************************************************************************/
/* Zeitablauf für Fenster                                                    */
/*****************************************************************************/

GLOBAL VOID wi_timer_obj (WINDOWP window)

{
} /* wi_timer_obj */

/*****************************************************************************/
/* Fenster nach oben gebracht                                                */
/*****************************************************************************/

GLOBAL VOID wi_top_obj (WINDOWP window)

{
} /* wi_top_obj */

/*****************************************************************************/
/* Fenster nach unten gebracht                                               */
/*****************************************************************************/

GLOBAL VOID wi_untop_obj (WINDOWP window)

{
} /* wi_untop_obj */

/*****************************************************************************/
/* Cut/Copy/Paste für Fenster                                                */
/*****************************************************************************/

GLOBAL VOID wi_edit_obj (WINDOWP window, WORD action)

{
  BOOLEAN ext;

  ext = (action & DO_EXTERNAL) != 0;

  switch (action & 0x00FF)
  {
    case DO_UNDO   : break;
    case DO_CUT    : break;
    case DO_COPY   : break;
    case DO_PASTE  : break;
    case DO_CLEAR  : break;
    case DO_SELALL : break;
  } /* switch */
} /* wi_edit_obj */

/*****************************************************************************/
/* Iconbehandlung                                                            */
/*****************************************************************************/

GLOBAL BOOLEAN icons_obj (WORD src_obj, WORD dest_obj)

{
  BOOLEAN result;
  WINDOWP window;

  result = FALSE;

  switch (src_obj)
  {
    case ICMI : window = search_window (CLASS_CMI, SRCH_ANY, src_obj);
                   switch (dest_obj)
                   {
                     case ITRASH   : break;
                     case IDISK    : break;
                     case IPRINTER : break;
                     case ICLIPBRD : break;
                   } /* switch */

                   result = TRUE;
                   break;
  } /* switch */

  return (result);
} /* icons_obj */

/*****************************************************************************/
/* Hilfen des Objekts                                                        */
/*****************************************************************************/

GLOBAL BOOLEAN showhelp_obj (WINDOWP window, WORD icon)
{
	RTMCLASSP	module;
	STRING		name;
	CHAR			*c;
	INT			i;
	BOOLEAN		ret = FALSE;
	
	if (window)
	{
		module = window->module;
		if (module && module->object_name[0])
			ret = help_rtm (module->object_name);
		else
		{
			for (i = 0; window->name[i] == ' '; i++);
			strcpy (name, window->name+i);
			c = strchr (name, ' ');
			if (c) *c = 0;
			if (*name) ret = help_rtm (name);
		} /* else */
	} /* if */
	return (ret);
} /* showhelp_obj */

GLOBAL BOOLEAN help_obj (RTMCLASSP module)
{
	BOOLEAN		ret = FALSE;
	
	if (module)
	{
		if (module->window)
			ret = showhelp_obj (module->window, NIL);
		else
			ret = help_rtm (module->object_name);
	} /* if */
	if (!ret) hndl_alert (ERR_NOHELP);
	return (ret);
} /* help_obj */

/*****************************************************************************/
/* Box zeichnen                                                              */
/*****************************************************************************/

PRIVATE VOID box (WINDOWP window, BOOLEAN grow)

{
  RECT l, b;

  get_dxywh (window->icon, &l);

  wind_calc (WC_BORDER, window->kind,       /* Rand berechnen */
             window->work.x, window->work.y, window->work.w, window->work.h,
             &b.x, &b.y, &b.w, &b.h);

  if (grow)
    growbox (&l, &b);
  else
    shrinkbox (&l, &b);
} /* box */

/*****************************************************************************/
/* Suche Slot einer Klasse                                                   */
/*****************************************************************************/

GLOBAL WORD find_classlot (INT rtmclass)
{
	INT slot;
	
	/* ... den passenden Modulzeiger finden ... */
	for (slot = 0; slot < rtmtop; slot++)
	{
		if(rtmclass == rtmmodules [slot]->class_number)
			return (slot);
	} /* for */
	
	return (FAILURE);
} /* find_classlot */

/*****************************************************************************/
/* Suche Slot von Modul                                                      */
/*****************************************************************************/

LOCAL WORD find_moduleslot (RTMCLASSP module)
{
  REG WORD slot;

  for (slot = 0; slot < rtmtop; slot++)
    if (rtmmodules [slot] == module) return (slot);

  return (FAILURE);
} /* find_moduleslot */

/*****************************************************************************/
/* Kreire Objekt                                                             */
/*****************************************************************************/
GLOBAL WINDOWP create_window_obj (UWORD kind, WORD class)
{
	WINDOWP	window;
	window = create_window (kind, class);
	if (window)
	{
		/* Standard-Bindings */
		window->hndl_menu = handle_menu_obj;
		window->updt_menu = update_menu_obj;
		window->test      = wi_test_obj;
		window->open      = wi_open_obj;
		window->close     = wi_close_obj;
		window->delete    = wi_delete_obj;
		window->draw      = wi_draw_obj;
		window->arrow     = wi_arrow_obj;
		window->snap      = wi_snap_obj;
		window->objop     = wi_objop_obj;
		window->drag      = wi_drag_obj;
		window->click     = wi_click_obj;
		window->unclick   = wi_unclick_obj;
		window->key       = wi_key_obj;
		window->timer     = wi_timer_obj;
		window->top       = wi_top_obj;
		window->untop     = wi_untop_obj;
		window->edit      = wi_edit_obj;
		window->showhelp  = showhelp_obj;
	} /* if */
	return window;
} /* create_window_obj */

/*****************************************************************************/
/* Lösche Objekt                                                            */
/*****************************************************************************/
GLOBAL VOID destroy_obj (RTMCLASSP module)
{
	if (module)
	{
		mem_free(module->setups);
		mem_free(module->standard);
		if (module->edited) mem_free(module->edited->setup);
		mem_free(module->edited);
		if (module->actual) mem_free(module->actual->setup);
		mem_free(module->actual);
		mem_free(module->status);
		mem_free(module->stat_alt);
	} /* if */
} /* destroy_obj */

/*****************************************************************************/
/* Kreiere Modul                                                           */
/*****************************************************************************/

GLOBAL RTMCLASSP create_module (CHAR *module_name, WORD instance_count)

{
	/* REG */ RTMCLASSP module;
	/* REG */ WORD i;
	
	module = NULL;                /* Zunächst kein Modul zur Verfügung */
	
	for (i = 0; (i < max_rtmmodules) && setin (used_rtmmodules, i); i++);
	
	if (i == max_rtmmodules)
	{
		if (nortmmodules >= 0) error (1, nortmmodules, NIL, NULL);
	} /* if */
	else
	{
		setincl (used_rtmmodules, i);  /* Setze Modul als benutzt */
		module = &rtmmrec [i];      /* Merke Adresse */
		
		mem_set (module, 0, (UWORD)sizeof (RTMCLASS));

		rtmmodules [rtmtop++]		= module; /* Neues Modul in Keller */
		sprintf(module->object_name, "%s_%d", module_name, instance_count+1);
		sprintf(module->menu_text, "%s", module_name);
		sprintf(module->file_name, 		"%sDEFAULT.%s", setup_path, module_name);
		sprintf(module->file_extension,	"%s", module_name);
		sprintf(module->file_version,		"%s V 1.00\n", module_name);
		sprintf(module->import_name, 		"%s%s.EXP", import_path, module_name);
		sprintf(module->export_name, 		"%s%s.EXP", export_path, module_name);
		sprintf(module->info_name, 		"%s%s_%d.INF", info_path, module_name, instance_count+1);
		module->actual 			= mem_alloc (sizeof(EDIT));
		module->edited 			= mem_alloc (sizeof(EDIT));
		module->get_edit			= get_edit_obj;
		module->set_edit			= set_edit_obj;
		module->get_setnr			= get_setnr_obj;
		module->set_setnr			= set_setnr_obj;
		module->set_nr				= set_nr_obj;
		module->set_store			= set_store_obj;
		module->set_recall		= set_recall_obj;
		module->set_ok				= set_ok_obj;
		module->set_cancel		= set_cancel_obj;
		module->set_standard		= set_standard_obj;
		module->load				= load_obj;
		module->save				= save_obj;
		module->test				= test_obj;
		module->destroy			= destroy_obj;
		module->icons				= icons_obj;
		module->help				= help_obj;
	} /* else */
	
	return (module);              /* Gib kreiertes Modul zurück */
} /* create_module */

/*****************************************************************************/
/* Lösche Modul                                                            */
/*****************************************************************************/

GLOBAL VOID delete_module (RTMCLASSP module)

{
  WORD    slot, i;
  BOOLEAN cont;

  if (module != NULL)
  {
    cont = (module->test != NULL) ? (*module->test) (module, DO_DELETE) : TRUE;

    if (cont)
    {

        /* close_rtmmodule (module); */                  /* Schließe Modul */

      slot = find_moduleslot (module);               /* Nicht nur oberstes Modul kann gelöscht werden */

      for (i = slot + 1; i < rtmtop; i++) rtmmodules [i - 1] = rtmmodules [i];

      slot = (WORD)(module - rtmmrec);          /* Zeiger Arithmetik */
      setexcl (used_rtmmodules, slot);             /* Modul freigeben */
      rtmtop--;                                    /* Slot freigeben */
    } /* if */
  } /* if */
} /* delete_module */


/*****************************************************************************/
/* Terminieren des Moduls                                                    */
/*****************************************************************************/

GLOBAL VOID save_infos_obj (VOID)

{
	/* Write the .INF file of every module that owns a window. Must run
		while the modules are still alive, i.e. before term_modules()
		destroys them; the windows themselves are closed later. */
	REG WORD			i;
	REG RTMCLASSP	module;
	WINDOWP			window;

	if (rtmmodules == NULL) return;

	for (i = 0; i < max_rtmmodules; i++)
	{
		module = rtmmodules [i];
		window = Window(module);
		if (module && window && module->actual && module->info_name[0] &&
		    !setup_position_window (window))
			save_info_obj (module->info_name, module->file_name, module->actual->number,
			               &window->scroll, window->opened > 0 && window->handle != NO_HANDLE);
	} /* for */
	save_setup_dialog_positions ();
} /* save_infos_obj */

GLOBAL BOOLEAN term_modules (VOID)

{
	BOOLEAN ok = TRUE;
	REG WORD i;
	REG RTMCLASSP module;
	WINDOWP window;

	save_infos_obj ();					/* Einstellungen sichern, solange die Module noch leben */
	term_msh ();						/* Stop interrupts before destroying their modules. */
	
	for (i = 0; i < max_rtmmodules; i++)         	/* Untersuche alle Module */
	{
		module = rtmmodules [i];
		if (module)								/* Modul vorhanden? */
		{
			if (module->test != 0)       	/* Test vorhanden? */
				ok &= (module->test) (module, DO_DELETE);	/* Beenden vorbereiten */
			/* Fenster des Moduls jetzt schließen und löschen, solange Modul,
				Resourcen und Objektbäume noch existieren. term_windows() würde
				es sonst später über dann ungültige Zeiger abräumen. */
			window = Window(module);
			if (window_exists (window))
				delete_window (window);
			module->window = NULL;
			if (module->term != 0)       	/* Term vorhanden? */
				ok &= (module->term) ();	/* Modul beenden */
			if (module->destroy)
				module->destroy(module);	/* Komplett löschen */
		} /* if */
	} /* for */

	if (rtmmrec != NULL) mem_free (rtmmrec); /* Speicher freigeben */
	if (rtmmodules != NULL) mem_free (rtmmodules); /* Speicher freigeben */
	rtmmrec    = NULL;						/* Module sind weg: keine Zugriffe mehr */
	rtmmodules = NULL;
	return ( ok );
} /* term_modules */

GLOBAL BOOL load_info_obj (CONST CHAR *file_name, CHAR *setup_name, LONG *setup_nr, RECT *scroll, BOOL *opened)
{
	/* Open an info file, read in the data and assign it to the 
		pointer-parameters */
		
	FILE		*info;

	*opened = FALSE;
	info = fopen(file_name, "r"); 
	if (info)
	{
		if (setup_name == NULL)
			setup_name = (CHAR*)new(STRING);
		
		if (fscanf (info, "%s", setup_name) != 1 ||
		    fscanf (info, "%ld", setup_nr) != 1 ||
		    fscanf (info, "%hd %hd %hd %hd", &scroll->x, &scroll->y, &scroll->w, &scroll->h) != 4)
		{ fclose (info); return FALSE; }
		fscanf (info, "%hd",	opened);

		fclose (info);
		return TRUE;
	} /* if */

	return FALSE;
} /* load_info_obj */

GLOBAL BOOL save_info_obj (CONST CHAR *file_name, CONST CHAR *setup_name, CONST LONG setup_nr, CONST RECT *scroll, BOOL opened)
{
	/* Open an info file, write in the data and assign it to the 
		pointer-parameters */
		
	FILE		*info;

	info = fopen(file_name, "w"); 
	if (info)
	{
		fprintf (info, "%s\n",	setup_name);
		fprintf (info, "%ld\n",		setup_nr);
		fprintf (info, "%d %d %d %d\n", scroll->x, scroll->y, scroll->w, scroll->h);
		fprintf (info, "%d",	opened);
		
		fclose (info);
		return TRUE;
	} /* if */
	
	return FALSE;
} /* save_info_obj */

GLOBAL WORD load_create_infos (CreateFn *create, CONST CHAR *type, CONST WORD max_instances)
{
	/* Go through all info files of a type and create instances for them */
	WORD			instance;
	BOOL			opened = FALSE;
	LONGSTR		file_name, setup_name;
	LONG			setup_nr = 0L;
	RECT			scroll;
	RTMCLASSP	module;
	WINDOWP		window;
	
	for (instance = 1; instance <= max_instances; instance++)
	{
		opened = FALSE;
		winit.x = winit.y = winit.w = winit.h = 0;
		sprintf (file_name, "%s%s_%d.INF", info_path, type, instance);

		if (load_info_obj (file_name, setup_name, &setup_nr, &winit, &opened))
		{
			module = create ();
			strcpy (module->info_name, file_name);
			module->set_setnr (module, setup_nr);
			window= Window(module);
			module->start_open = opened;
		} /* if load */
		else 
		{
			/* Stop iteration, no more .INF available */
			/* Create at least one module, for compatibility */
			winit.x = 0;
			winit.y = 0;
			winit.w = 0;
			winit.h = 0;
			if (instance == 1)
			{
				module = create ();
				strcpy (module->info_name, file_name);
				return 1;
			} /* if */
			else
				/* Return the number of the valid instances */
				return instance-1;	
		} /* else */
	} /* for */
	
	/* All .INF have been created */
	return instance-1;	
} /* load_create_infos */

GLOBAL BOOLEAN open_module_windows (VOID)
{
	BOOLEAN ok = TRUE;
	REG WORD i, saved = 0;
	REG RTMCLASSP module;
	WORD limit = gem_window_limit ();
	close_daktstat_now ();
	
	for (i = 0; i < max_rtmmodules; i++)
		if ((module = rtmmodules[i]) && module->start_open) saved++;
	for (i = 0; i < max_rtmmodules; i++)         	/* Untersuche alle Module */
	{
		module = rtmmodules [i];
		
		if (module)
			if (module->start_open)
			{
				if (saved > limit && module->class_number == CLASS_GMI)
				{ module->start_open = FALSE; continue; }
				if (gem_window_count () >= limit ||
				    !(module->open_instance ? module->open_instance (module) : module->open (module->icon_number)) ||
				    (module->window && (module->window->opened <= 0 || module->window->handle == NO_HANDLE)))
				{
					module->start_open = FALSE;
					if (module->window && module->window->handle == NO_HANDLE) module->window->opened = 0;
					ok = FALSE;
				}
			}
	} /* for */
	return ok;
} /* open_module_windows */
