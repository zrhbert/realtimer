#ifndef __WIN__
#define __WIN__

#define WIN_LAYOUTS 8
#define WIN_NAME_LEN 60
#define WIN_WINDOWS 50

typedef struct
{
	CHAR name[16];
	RECT scroll;
	WORD opened;
} WIN_POSITION;

typedef struct
{
	CHAR name[WIN_NAME_LEN + 1];
	WORD count;
	WIN_POSITION positions[WIN_WINDOWS];
} WIN_LAYOUT;

GLOBAL VOID win_capture (WIN_LAYOUT *layout);
GLOBAL BOOLEAN win_apply (CONST WIN_LAYOUT *layout);
GLOBAL WORD win_find (CONST WIN_LAYOUT *layouts, WORD count, CONST CHAR *name);
GLOBAL BOOLEAN win_save (WIN_LAYOUT *layouts, WORD *count, CONST WIN_LAYOUT *layout);
GLOBAL BOOLEAN win_delete (WIN_LAYOUT *layouts, WORD *count, WORD index);
GLOBAL BOOLEAN win_load (CONST CHAR *filename, WIN_LAYOUT *layouts, WORD *count);
GLOBAL BOOLEAN win_write (CONST CHAR *filename, CONST WIN_LAYOUT *layouts, WORD count);
GLOBAL VOID win_open (VOID);

#endif
