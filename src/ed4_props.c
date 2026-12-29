#include "import.h"
#include "global.h"
#include "resource.h"
#include "xrsrc.h"
#include "ec4_mod.rsh"
#include "ec4_mod.rh"
#include "ed4_props.h"

static OBJECT path_tree[ED4PATHLAST + 1];
static TEDINFO path_ted[8];
static TEDINFO path_cell_ted[ED4_PATH_ROWS][ED4_PATH_COLS];
static CHAR path_text[8][16], path_cells[ED4_PATH_ROWS][ED4_PATH_COLS][16];
static CHAR path_header[40];
static const CHAR *path_templates[] = {"__:", "__:", "__:", "___", "____", "____", "____", "____"};
static const CHAR *path_validation[] = {"99", "99", "99", "999", "XXXX", "XXXX", "XXXX", "9999"};

GLOBAL OBJECT *ed4_property_tree (VOID)
{
	static BOOLEAN fixed;
	WORD i, j, x, y, w, h, width, height, oldw, oldh, below, old_wbox = gl_wbox, old_hbox = gl_hbox;
	WORD columns[ED4_PATH_COLS] = {3, 13, 5, 5, 5, 8};
	if (!fixed)
	{
		if (!gl_wbox) gl_wbox = 8;
		if (!gl_hbox) gl_hbox = 8;
		for (i = 0; i < NUM_OBS; i++) xrsrc_obfix (&rs_object[i], 0);
		memcpy (path_tree, rs_trindex[EC4_CUE], (EC4CUELAST + 1) * sizeof (OBJECT));
		memset (&path_tree[ED4PATHBOX], 0, (ED4PATHLAST - ED4PATHBOX + 1) * sizeof (OBJECT));
		oldw = path_tree[ROOT].ob_width; oldh = path_tree[ROOT].ob_height;
		width = 43 * gl_wbox; height = 16 * gl_hbox;
		below = desk.w < oldw + width + 2 * gl_wbox;
		x = below ? 0 : oldw + gl_wbox; y = below ? oldh + gl_hbox : 0;
		path_tree[ROOT].ob_width = below ? max (oldw, width) : x + width;
		path_tree[ROOT].ob_height = below ? y + height : max (oldh, height);
		path_tree[EC4CUERECALL].ob_next = ED4PATHCUBE;
		path_tree[EC4CUELAST].ob_flags &= ~LASTOB;
		path_tree[EC4CUELAST].ob_next = 0;
		path_tree[ED4PATHBOX] = (OBJECT){EC4CUELAST, ED4PATHLABEL, ED4PATHV, G_BOX, NONE, NORMAL,
			(LONG)0x00011101L, x, y, width, height};
		path_tree[ED4PATHLABEL] = (OBJECT){ED4PATHSPEED,-1,-1,G_STRING,NONE,NORMAL,(LONG)"Path points (max 64)",gl_wbox,0,30*gl_wbox,gl_hbox};
		path_tree[ED4PATHSPEED] = (OBJECT){ED4PATHMODE,-1,-1,G_BUTTON,SELECTABLE|RBUTTON,NORMAL,(LONG)"Speed",gl_wbox,gl_hbox,8*gl_wbox,2*gl_hbox};
		path_tree[ED4PATHMODE] = (OBJECT){ED4PATHHEAD,-1,-1,G_BUTTON,SELECTABLE|RBUTTON,NORMAL,(LONG)"Path",10*gl_wbox,gl_hbox,8*gl_wbox,2*gl_hbox};
		memset (path_header, ' ', sizeof (path_header)-1);
		path_header[0] = '#'; memcpy (path_header+3, "Time", 4);
		path_header[20] = 'X'; path_header[25] = 'Y'; path_header[30] = 'Z'; path_header[38] = 'V';
		path_header[39] = 0;
		path_tree[ED4PATHHEAD] = (OBJECT){ED4PATHLIST,-1,-1,G_STRING,NONE,NORMAL,(LONG)path_header,gl_wbox,3*gl_hbox,39*gl_wbox,gl_hbox};
		path_tree[ED4PATHLIST] = (OBJECT){ED4PATHUP,ED4PATHROW0,ED4PATHROW5,G_BOX,NONE,NORMAL,
			(LONG)0x00FF1100L,gl_wbox,4*gl_hbox,39*gl_wbox,6*gl_hbox};
		for (i = 0; i < ED4_PATH_ROWS; i++)
		{
			WORD row = ED4_PATH_ROW(i), pos = 0;
			path_tree[row] = (OBJECT){i+1<ED4_PATH_ROWS ? ED4_PATH_ROW(i+1) : ED4PATHLIST,
				ED4_PATH_CELL(i,0),ED4_PATH_CELL(i,5),G_IBOX,SELECTABLE,NORMAL,0,0,i*gl_hbox,39*gl_wbox,gl_hbox};
			for (j = 0; j < ED4_PATH_COLS; j++)
			{
				WORD cell = ED4_PATH_CELL(i,j);
				TEDINFO *ted = &path_cell_ted[i][j];
				ted->te_ptext = path_cells[i][j]; ted->te_ptmplt = ""; ted->te_pvalid = "";
				ted->te_font = IBM; ted->te_just = j < 2 ? TE_LEFT : TE_RIGHT;
				ted->te_color = 0x1100; ted->te_txtlen = sizeof (path_cells[i][j]); ted->te_tmplen = 1;
				path_tree[cell] = (OBJECT){j+1<ED4_PATH_COLS ? ED4_PATH_CELL(i,j+1) : row,-1,-1,G_BOXTEXT,NONE,NORMAL,
					(LONG)ted,pos*gl_wbox,0,columns[j]*gl_wbox,gl_hbox};
				pos += columns[j];
			}
		}
		path_tree[ED4PATHUP] = (OBJECT){ED4PATHBACK,-1,-1,G_BOXCHAR,TOUCHEXIT,NORMAL,(LONG)'\001'<<24|0x00FF1100L,40*gl_wbox,4*gl_hbox,2*gl_wbox,gl_hbox};
		path_tree[ED4PATHBACK] = (OBJECT){ED4PATHDOWN,ED4PATHSLIDER,ED4PATHSLIDER,G_BOX,NONE,NORMAL,0x00001111L,40*gl_wbox,5*gl_hbox,2*gl_wbox,4*gl_hbox};
		path_tree[ED4PATHSLIDER] = (OBJECT){ED4PATHBACK,-1,-1,G_BOX,NONE,NORMAL,0x00FF1101L,0,0,2*gl_wbox,gl_hbox};
		path_tree[ED4PATHDOWN] = (OBJECT){ED4PATHADD,-1,-1,G_BOXCHAR,TOUCHEXIT,NORMAL,(LONG)'\002'<<24|0x00FF1100L,40*gl_wbox,9*gl_hbox,2*gl_wbox,gl_hbox};
		w = 7*gl_wbox; h = 2*gl_hbox;
		path_tree[ED4PATHADD] = (OBJECT){ED4PATHINSERT,-1,-1,G_BUTTON,SELECTABLE,NORMAL,(LONG)"Add",gl_wbox,11*gl_hbox,w,h};
		path_tree[ED4PATHINSERT] = (OBJECT){ED4PATHDELETE,-1,-1,G_BUTTON,SELECTABLE,NORMAL,(LONG)"Insert",9*gl_wbox,11*gl_hbox,w,h};
		path_tree[ED4PATHDELETE] = (OBJECT){ED4PATHPREV,-1,-1,G_BUTTON,SELECTABLE,NORMAL,(LONG)"Delete",17*gl_wbox,11*gl_hbox,w,h};
		path_tree[ED4PATHPREV] = (OBJECT){ED4PATHNEXT,-1,-1,G_BUTTON,SELECTABLE,NORMAL,(LONG)"Prev",25*gl_wbox,11*gl_hbox,w,h};
		path_tree[ED4PATHNEXT] = (OBJECT){ED4PATHFIELDS,-1,-1,G_BUTTON,SELECTABLE,NORMAL,(LONG)"Next",33*gl_wbox,11*gl_hbox,w,h};
		path_tree[ED4PATHFIELDS] = (OBJECT){ED4PATHTIME,-1,-1,G_STRING,NONE,NORMAL,(LONG)"Time               X    Y    Z    V",gl_wbox,13*gl_hbox,40*gl_wbox,gl_hbox};
		path_tree[ED4PATHTIME] = (OBJECT){ED4PATHX,ED4PATHTIMEH,ED4PATHTIMEMS,G_BOX,NONE,NORMAL,0x00FF1101L,gl_wbox,14*gl_hbox,12*gl_wbox,gl_hbox};
		for (i = 0; i < 4; i++)
		{
			path_ted[i].te_ptext = path_text[i]; path_ted[i].te_ptmplt = (CHAR *)path_templates[i];
			path_ted[i].te_pvalid = (CHAR *)path_validation[i]; path_ted[i].te_font = IBM;
			path_ted[i].te_just = TE_CNTR; path_ted[i].te_color = 0x1100;
			path_ted[i].te_txtlen = i == 3 ? 4 : 3; path_ted[i].te_tmplen = strlen(path_templates[i])+1;
			path_tree[ED4PATHTIMEH+i] = (OBJECT){i<3 ? ED4PATHTIMEH+i+1 : ED4PATHTIME,-1,-1,G_FBOXTEXT,EDITABLE,NORMAL,
				(LONG)&path_ted[i],i*3*gl_wbox,0,3*gl_wbox,gl_hbox};
		}
		for (i = 4; i < 8; i++)
		{
			path_ted[i].te_ptext = path_text[i];
			path_ted[i].te_ptmplt = (CHAR *)path_templates[i];
			path_ted[i].te_pvalid = (CHAR *)path_validation[i];
			path_ted[i].te_font = IBM; path_ted[i].te_just = TE_LEFT;
			path_ted[i].te_color = 0x1180; path_ted[i].te_txtlen = sizeof (path_text[i]);
			path_ted[i].te_tmplen = strlen (path_templates[i]) + 1;
			path_tree[ED4PATHX+i-4] = (OBJECT){ED4PATHX+i-3,-1,-1,G_FTEXT,EDITABLE,NORMAL,
				(LONG)&path_ted[i],(20+(i-4)*5)*gl_wbox,14*gl_hbox,4*gl_wbox,gl_hbox};
		}
		path_tree[ED4PATHV].ob_next = ED4PATHBOX;
		path_tree[ED4PATHLAST] = path_tree[ED4PATHV];
		path_tree[ED4PATHLAST].ob_flags = LASTOB;
		path_tree[ED4PATHLAST].ob_next = 0;
		path_tree[ED4PATHV].ob_flags = EDITABLE;
		path_tree[ED4PATHLAST].ob_type = G_STRING;
		path_tree[ED4PATHLAST].ob_spec.free_string = "";
		path_tree[ED4PATHLAST].ob_width = 0;
		path_tree[ED4PATHCUBE] = (OBJECT){ED4PATHBOX,-1,-1,G_BOX,NONE,NORMAL,0x00FF1100L,
			oldw-13*gl_wbox,gl_hbox,11*gl_wbox,6*gl_hbox};
		fixed = TRUE;
		gl_wbox = old_wbox; gl_hbox = old_hbox;
	}
	return path_tree;
}
