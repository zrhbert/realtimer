/*****************************************************************************/
/*                                                                           */
/* Modul: MIDIKERN.C                                                         */
/*                                                                           */
/* Internal MIDI kernel: replaces the resident MidiShare kernel             */
/* (MIDSHARE.PRG) with an implementation of the API subset RTM uses,        */
/* linked into the program itself. External MIDI synchronisation (MTC/clock */
/* slaving) is not supported; the sync calls report internal sync.          */
/*                                                                           */
/* Services                                                                  */
/*   - millisecond timebase (MFP Timer A at ~1 kHz while active, 100 Hz idle) */
/*     ARAnyM never runs Timer A: there Timer C is raised to ~1 kHz instead */
/*     and the TOS 200 Hz handler is chained on every fifth tick            */
/*   - MidiTask scheduler running at interrupt level on a private stack     */
/*     (the small system supervisor stack overflowed with earlier tasks)    */
/*   - deferred tasks (MidiDTask) executed from the main loop               */
/*   - interrupt-safe 16-byte cell pool for events and tasks                */
/*   - event routing between the in-process clients (TRA/VAR/PUF/...) with  */
/*     MidiShare connection and filter semantics                            */
/*   - physical MIDI out/in on the ACIA 6850 at $FFFC04/06 (port 0); the    */
/*     output uses its transmit interrupt and input hooks the system midivec */
/*                                                                           */
/* Concurrency: the program runs in user mode and cannot mask interrupts,  */
/* so a busy/pending discipline is used instead. Every API call brackets    */
/* itself with mk_enter()/mk_leave() (an atomic counter). The timer         */
/* interrupt only touches the shared structures when the counter is zero;  */
/* otherwise it sets mk_pending and the work is run by mk_leave() in the    */
/* interrupted context. Byte rings to and from the ACIA are single-reader/ */
/* single-writer and need no locking.                                       */
/*                                                                           */
/*****************************************************************************/

#include <stddef.h>
#include <string.h>
#include <mint/osbind.h>

#include "import.h"
#include "msh_unit.h"

/****** TUNING ***************************************************************/

#define MK_CELLS      4096         /* 16-byte cells: events, tasks, sysex   */
#define MK_APPS       16           /* client slots incl. pseudo-app 0       */
#define MK_IRQ_STACK  8192         /* private supervisor stack for tasks    */
#define MK_STR_(x)    #x
#define MK_STR(x)     MK_STR_ (x)
#define MK_TXLEN      256          /* MIDI out ring (power of two)          */
#define MK_RXLEN      256          /* MIDI in ring (power of two)           */
#define MK_MAX_TASKS_PER_TICK 64   /* runaway brake                         */
#define MK_MAX_RX_PER_TICK    128
#define MK_SYSEX_MAX  256          /* longest accepted incoming sysex       */
#define MK_NOTE_OFFS 64

/* MFP Timer A: 2457600 / 10 / 246 = 999.024 Hz. The ~0.0976% shortfall is
	almost exactly 1/1024, so every 1024th tick advances the clock by 2 ms. */
#define MK_TIMER_CTRL 2            /* prescaler /10                         */
#define MK_TIMER_CTRL_IDLE 6       /* prescaler /100                        */
#define MK_TIMER_DATA 246
#define MK_MFP_TIMER_A 13          /* MFP interrupt number for Jenabint     */
#define MK_VEC_TIMER_A 0x4D        /* exception vector number (0x134/4)     */
#define MK_MFP_TACR (*(volatile unsigned char *) 0xFFFFFA19UL)
#define MK_MFP_TADR (*(volatile unsigned char *) 0xFFFFFA1FUL)

/* ARAnyM fallback: its MFP only raises Timer C, at the programmed rate, and
	queues every elapsed period of host time. A rate between 500 and 1000 Hz
	makes each Timer C interrupt one host millisecond: 2457600 / 64 / 39. */
#define MK_MCH_ARANYM 0x00050000L
#define MK_VEC_TIMER_C 0x45        /* exception vector number (0x114/4)     */
#define MK_MFP_TCDCR (*(volatile unsigned char *) 0xFFFFFA1DUL)
#define MK_MFP_TCDR  (*(volatile unsigned char *) 0xFFFFFA23UL)
#define MK_TIMERC_CTRL 0x50        /* prescaler /64 in the upper nibble     */
#define MK_TIMERC_DATA 39
#define MK_TIMERC_TOS_DATA 192     /* the system's 200 Hz                    */
#define MK_TIMERC_TOS_DIV 5        /* 1 ms ticks per system 5 ms tick        */

/* Standard Atari MIDI ACIA setup: Rx interrupt, /16 clock, 8N1. */
#define MK_ACIA_CTRL_RX  0x95
#define MK_ACIA_CTRL_TX  0xB5
#define MK_ACIA_IRQ       0x80
#define MK_ACIA_TX_IRQ_ENABLED 0x20

/****** HARDWARE *************************************************************/

/* Full 32-bit addresses: the TT decodes the whole bus, 0x00FFFC04 would
	bus-error. Only ever touched from interrupt context (supervisor mode);
	user-mode access to the I/O space is a bus error as well. */
#define ACIA_MIDI_CTRL (*(volatile unsigned char *) 0xFFFFFC04UL)
#define ACIA_MIDI_DATA (*(volatile unsigned char *) 0xFFFFFC06UL)
#define ACIA_TDRE      0x02

/****** TYPES ****************************************************************/

typedef union mkcell
{
	TMidiEv       ev;
	TMidiST       st;
	TMidiSEX      sex;
	union mkcell *next;
} MKCELL;

/* Header cell of a sysex/stream chain, viewed through info.linkSE */
typedef struct
{
	MidiSEXPtr first;              /* first data cell (12 bytes each)       */
	MidiSEXPtr last;               /* last data cell, for O(1) append       */
	long       count;              /* number of data bytes (fields)         */
	long       unused;
} MKSEXHEAD;

typedef struct
{
	Boolean         used;
	char            name [32];
	MkRcvAlarmPtr   rcvAlarm;
	MkApplAlarmPtr  applAlarm;
	FilterPtr       filter;
	unsigned short  dests;         /* bit per destination refNum            */
	MidiEvPtr       rxHead, rxTail;
	long            rxCount;
	MidiEvPtr       dtHead, dtTail;
	long            dtCount;
} MKAPP;

typedef struct
{
	unsigned long date;
	unsigned char status, pitch;
	Boolean active;
} MKNOTE;

/****** VARIABLES ************************************************************/

static MKCELL  mk_pool [MK_CELLS];
static MKCELL *mk_free;
static long    mk_freecount;

static MKAPP   mk_app [MK_APPS];

/* Not static where the timer interrupt's assembly fast path reads them. */
volatile long         mk_time;          /* milliseconds since start         */
unsigned short        mk_tickmod;       /* drift compensation counter       */
volatile short        mk_timer_slow;

volatile short        mk_busy;          /* main context inside the kernel   */
static volatile short mk_pending;       /* ISR deferred its service work    */
static volatile short mk_irq_depth;
static Boolean        mk_inited;

MidiEvPtr             mk_tasks;         /* pending MidiTasks, sorted by date */

/* MIDI out/in byte rings (single producer/single consumer each) */
static volatile unsigned char  mk_tx [MK_TXLEN];
volatile unsigned short        mk_txw, mk_txr;
static volatile unsigned char  mk_rx [MK_RXLEN];
volatile unsigned short        mk_rxw, mk_rxr;
static volatile short mk_tx_irq_enabled;
static MKNOTE mk_notes [MK_NOTE_OFFS];
static volatile short mk_note_count;
static volatile unsigned long mk_note_due;

_Static_assert (offsetof (TMidiEv, date) == 4, "ISR fast path reads date at 4");

/* MIDI input parser state */
static unsigned char mk_in_status;      /* running status                   */
static unsigned char mk_in_data [2];
static short         mk_in_have, mk_in_need;
static MidiEvPtr     mk_in_sysex;       /* sysex being accumulated          */

/* saved system state */
static long  mk_old_timer_vec;
static Boolean mk_timerc_mode;          /* ARAnyM: Timer C drives the clock */
long         mk_old_timerc_vec;         /* chained by mk_timerc_isr         */
unsigned short mk_timerc_div;
static unsigned char mk_old_tcdcr;
static void *mk_old_midivec;
static long (*mk_old_midisys) (void);
static _KBDVECS *mk_kbdvecs;

/* referenced from the assembly stubs */
long          mk_saved_sp;
unsigned char mk_irq_stack [MK_IRQ_STACK];

static void mk_service (void);
static void mk_set_timer_rate_sup (short slow);
static void mk_update_timer_rate_sup (void);
static long mk_set_timer_fast_sup (void);
static long mk_kick_tx_sup (void);
static long mk_stop_tx_sup (void);

/****** ATOMIC BRACKETS ******************************************************/

static void mk_enter (void)
{
	__asm__ volatile ("addq.w #1,%0" : "+m" (mk_busy));
} /* mk_enter */

static void mk_leave (void)
{
	for (;;)
	{
		__asm__ volatile ("subq.w #1,%0" : "+m" (mk_busy));
		if (mk_busy != 0 || !mk_pending)
			return;
		mk_pending = 0;                 /* run the deferred interrupt work  */
		__asm__ volatile ("addq.w #1,%0" : "+m" (mk_busy));
		mk_service ();
	} /* for */
} /* mk_leave */

/****** CELL POOL ************************************************************/

static MKCELL *mk_alloc (void)
{
	MKCELL *c = mk_free;
	if (c)
	{
		mk_free = c->next;
		mk_freecount--;
		memset (c, 0, sizeof (MKCELL));
	} /* if */
	return c;
} /* mk_alloc */

static void mk_release (MKCELL *c)
{
	c->next = mk_free;
	mk_free = c;
	mk_freecount++;
} /* mk_release */

/****** EVENTS ***************************************************************/

#define MK_IS_PRIVATE(t) (((t) >= typePrivate && (t) < 128) || (t) == typeProcess || (t) == typeDProcess)
#define MK_IS_SEX(t)     ((t) == typeSysEx || (t) == typeStream)

static MidiEvPtr mk_new_ev (short type)
{
	MKCELL *c = mk_alloc ();
	MidiEvPtr e;

	if (!c) return NULL;
	e = &c->ev;
	e->evType = (Byte) type;
	e->date   = mk_time;
	if (MK_IS_PRIVATE (type))
	{
		MKCELL *st = mk_alloc ();
		if (!st) { mk_release (c); return NULL; }
		e->info.linkST = &st->st;
	} /* if */
	else if (MK_IS_SEX (type))
	{
		MKCELL *h = mk_alloc ();
		if (!h) { mk_release (c); return NULL; }
		e->info.linkSE = (MidiSEXPtr) h;    /* MKSEXHEAD, zeroed            */
	} /* else if */
	return e;
} /* mk_new_ev */

static void mk_free_ev (MidiEvPtr e)
{
	if (!e) return;
	if (MK_IS_PRIVATE (e->evType))
	{
		if (e->info.linkST) mk_release ((MKCELL *) e->info.linkST);
	} /* if */
	else if (MK_IS_SEX (e->evType))
	{
		MKSEXHEAD *h = (MKSEXHEAD *) e->info.linkSE;
		if (h)
		{
			MidiSEXPtr s = h->first, n;
			while (s) { n = s->link; mk_release ((MKCELL *) s); s = n; }
			mk_release ((MKCELL *) h);
		} /* if */
	} /* else if */
	mk_release ((MKCELL *) e);
} /* mk_free_ev */

static void mk_add_field (MidiEvPtr e, long v)
{
	if (MK_IS_SEX (e->evType))
	{
		MKSEXHEAD *h = (MKSEXHEAD *) e->info.linkSE;
		short fill = (short) (h->count % 12);
		if (fill == 0)
		{
			MKCELL *c = mk_alloc ();
			if (!c) return;                  /* pool exhausted: drop byte   */
			if (h->last) h->last->link = &c->sex; else h->first = &c->sex;
			h->last = &c->sex;
		} /* if */
		h->last->data [fill] = (Byte) v;
		h->count++;
	} /* if */
	else if (MK_IS_PRIVATE (e->evType))
	{
		/* not used by RTM for private events; keep fields 0..3 reachable */
	} /* else if */
} /* mk_add_field */

static MidiEvPtr mk_copy_ev (MidiEvPtr e)
{
	MidiEvPtr c;

	if (!e) return NULL;
	c = mk_new_ev (e->evType);
	if (!c) return NULL;
	c->date = e->date;
	c->refNum = e->refNum;
	c->port = e->port;
	c->chan = e->chan;
	if (MK_IS_PRIVATE (e->evType))
		*c->info.linkST = *e->info.linkST;
	else if (MK_IS_SEX (e->evType))
	{
		MKSEXHEAD *h = (MKSEXHEAD *) e->info.linkSE;
		MidiSEXPtr s;
		long n;
		for (s = h->first, n = h->count; s && n > 0; s = s->link)
		{
			short i, lim = (short) (n > 12 ? 12 : n);
			for (i = 0; i < lim; i++) mk_add_field (c, s->data [i]);
			n -= lim;
		} /* for */
	} /* else if */
	else
		c->info = e->info;
	return c;
} /* mk_copy_ev */

/****** MIDI OUT (serializer + ACIA ring) ************************************/

static short mk_tx_room (void)
{
	return (short) (MK_TXLEN - 1 - ((mk_txw - mk_txr) & (MK_TXLEN - 1)));
} /* mk_tx_room */

static void mk_tx_put (unsigned char b)
{
	mk_tx [mk_txw & (MK_TXLEN - 1)] = b;
	mk_txw++;
} /* mk_tx_put */

static void mk_set_timer_rate_sup (short slow)
{
	short sr;

	if (mk_timerc_mode) return;          /* Timer C keeps its 1 ms rate      */
	__asm__ volatile ("move.w %%sr,%0\n\tori.w #0x0600,%%sr"
	                  : "=d" (sr) : : "cc", "memory");
	if (slow && (mk_busy || mk_pending || mk_tasks || mk_note_count ||
	             mk_rxr != mk_rxw))
		slow = FALSE;
	if (mk_timer_slow != slow)
	{
		MK_MFP_TACR = 0;              /* stop Timer A while changing its divisor */
		MK_MFP_TADR = MK_TIMER_DATA;
		MK_MFP_TACR = slow ? MK_TIMER_CTRL_IDLE : MK_TIMER_CTRL;
		mk_timer_slow = slow;
	} /* if */
	__asm__ volatile ("move.w %0,%%sr" : : "d" (sr) : "cc", "memory");
} /* mk_set_timer_rate_sup */

static void mk_update_timer_rate_sup (void)
{
	short slow = !mk_busy && !mk_pending && !mk_tasks && !mk_note_count &&
	             mk_rxr == mk_rxw;
	mk_set_timer_rate_sup (slow);
} /* mk_update_timer_rate_sup */

static long mk_set_timer_fast_sup (void)
{
	mk_set_timer_rate_sup (FALSE);
	return 0;
} /* mk_set_timer_fast_sup */

static long mk_kick_tx_sup (void)
{
	if (mk_timerc_mode)
	{
		/* ARAnyM's ACIA is always ready and never raises a transmit
			interrupt: send the ring now. IPL 6 keeps this single-reader. */
		short sr;
		__asm__ volatile ("move.w %%sr,%0\n\tori.w #0x0600,%%sr"
		                  : "=d" (sr) : : "cc", "memory");
		while (mk_txr != mk_txw && (ACIA_MIDI_CTRL & ACIA_TDRE))
		{
			ACIA_MIDI_DATA = mk_tx [mk_txr & (MK_TXLEN - 1)];
			mk_txr++;
		} /* while */
		__asm__ volatile ("move.w %0,%%sr" : : "d" (sr) : "cc", "memory");
		return 0;
	} /* if */
	if (mk_txr != mk_txw && !mk_tx_irq_enabled)
	{
		mk_tx_irq_enabled = TRUE;
		ACIA_MIDI_CTRL = MK_ACIA_CTRL_TX;
	} /* if */
	return 0;
} /* mk_kick_tx_sup */

static void mk_kick_tx (void)
{
	if (mk_txr == mk_txw) return;
	if (mk_irq_depth)
		mk_kick_tx_sup ();
	else
		Supexec (mk_kick_tx_sup);
} /* mk_kick_tx */

static long mk_stop_tx_sup (void)
{
	mk_tx_irq_enabled = FALSE;
	ACIA_MIDI_CTRL = MK_ACIA_CTRL_RX;
	return 0;
} /* mk_stop_tx_sup */

/* The system ACIA handler calls midisys for both MIDI and IKBD interrupts.
   Service one transmit-ready byte, then chain the original routine so MIDI
   input and keyboard data keep using the OS's normal handling. */
static long mk_midisys (void)
{
	unsigned char status;

	mk_irq_depth++;
	status = ACIA_MIDI_CTRL;
	if (mk_tx_irq_enabled && (status & (MK_ACIA_IRQ | ACIA_TDRE)) ==
	                         (MK_ACIA_IRQ | ACIA_TDRE))
	{
		if (mk_txr != mk_txw)
		{
			ACIA_MIDI_DATA = mk_tx [mk_txr & (MK_TXLEN - 1)];
			mk_txr++;
		} /* if */
		if (mk_txr == mk_txw)
		{
			mk_tx_irq_enabled = FALSE;
			ACIA_MIDI_CTRL = MK_ACIA_CTRL_RX;
		} /* if */
	} /* if */

	if (mk_old_midisys) mk_old_midisys ();
	mk_update_timer_rate_sup ();
	mk_irq_depth--;
	return 0;
} /* mk_midisys */

static Boolean mk_schedule_note_off (MidiEvPtr e)
{
	short i;
	unsigned long date = (unsigned long) mk_time + (e->info.note.dur > 0 ? e->info.note.dur : 0);
	if (!e->info.note.vel) return TRUE;
	for (i = 0; i < MK_NOTE_OFFS; i++)
		if (!mk_notes[i].active)
		{
			mk_notes[i].date = date;
			mk_notes[i].status = 0x80 | (e->chan & 15);
			mk_notes[i].pitch = e->info.note.pitch;
			mk_notes[i].active = TRUE;
			if (!mk_note_count || date < mk_note_due) mk_note_due = date;
			mk_note_count++;
			if (mk_timer_slow)
			{
				if (mk_irq_depth) mk_set_timer_fast_sup ();
				else Supexec (mk_set_timer_fast_sup);
			}
			return TRUE;
		}
	return FALSE;
}

static void mk_note_service (void)
{
	short i;
	unsigned long due = 0;
	Boolean pending = FALSE;
	if (!mk_note_count || mk_note_due > (unsigned long) mk_time) return;
	for (i = 0; i < MK_NOTE_OFFS; i++)
	{
		MKNOTE *note = &mk_notes[i];
		if (!note->active) continue;
		if (note->date <= (unsigned long) mk_time && mk_tx_room () >= 3)
		{
			mk_tx_put (note->status);
			mk_tx_put (note->pitch);
			mk_tx_put (0);
			note->active = FALSE;
			mk_note_count--;
		}
		else if (!pending || note->date < due)
		{
			pending = TRUE;
			due = note->date;
		}
	}
	if (pending) mk_note_due = due;
}

static void mk_wire_out (MidiEvPtr e)
{
	unsigned char status = 0, d [2];
	short ndata = 0;
	unsigned char chan = (unsigned char) (e->chan & 15);

	switch (e->evType)
	{
		case typeNote:
		case typeKeyOn:      status = 0x90 | chan; d[0] = e->info.note.pitch; d[1] = e->info.note.vel; ndata = 2; break;
		case typeKeyOff:     status = 0x80 | chan; d[0] = e->info.note.pitch; d[1] = e->info.note.vel; ndata = 2; break;
		case typeKeyPress:   status = 0xA0 | chan; d[0] = e->info.data[0]; d[1] = e->info.data[1]; ndata = 2; break;
		case typeCtrlChange: status = 0xB0 | chan; d[0] = e->info.data[0]; d[1] = e->info.data[1]; ndata = 2; break;
		case typeProgChange: status = 0xC0 | chan; d[0] = e->info.data[0]; ndata = 1; break;
		case typeChanPress:  status = 0xD0 | chan; d[0] = e->info.data[0]; ndata = 1; break;
		case typePitchWheel: status = 0xE0 | chan; d[0] = e->info.data[0]; d[1] = e->info.data[1]; ndata = 2; break;
		case typeSongPos:    status = 0xF2; d[0] = e->info.data[0]; d[1] = e->info.data[1]; ndata = 2; break;
		case typeSongSel:    status = 0xF3; d[0] = e->info.data[0]; ndata = 1; break;
		case typeClock:      status = 0xF8; break;
		case typeStart:      status = 0xFA; break;
		case typeContinue:   status = 0xFB; break;
		case typeStop:       status = 0xFC; break;
		case typeTune:       status = 0xF6; break;
		case typeActiveSens: status = 0xFE; break;
		case typeReset:      status = 0xFF; break;
		case typeQuarterFrame:
			status = 0xF1;
			d[0] = (unsigned char) (((e->info.note.pitch & 7) << 4) | (e->info.note.vel & 15));
			ndata = 1;
			break;
		case typeSysEx:
		case typeStream:
		{
			MKSEXHEAD *h = (MKSEXHEAD *) e->info.linkSE;
			MidiSEXPtr s;
			long n;
			short framed = (e->evType == typeSysEx);
			if (!h || mk_tx_room () < h->count + 2) return;   /* all or nothing */
			if (framed) mk_tx_put (0xF0);
			for (s = h->first, n = h->count; s && n > 0; s = s->link)
			{
				short i, lim = (short) (n > 12 ? 12 : n);
				for (i = 0; i < lim; i++) mk_tx_put (s->data [i]);
				n -= lim;
			} /* for */
			if (framed) mk_tx_put (0xF7);
			return;
		}
		default:
			return;                          /* internal event: not wire data */
	} /* switch */

	if (mk_tx_room () < 1 + ndata) return;
	if (e->evType == typeNote && !mk_schedule_note_off (e)) return;
	mk_tx_put (status);
	if (ndata > 0) mk_tx_put (d[0]);
	if (ndata > 1) mk_tx_put (d[1]);
} /* mk_wire_out */

/****** ROUTING **************************************************************/

static Boolean mk_filter_ok (MKAPP *a, MidiEvPtr e)
{
	if (!a->filter) return TRUE;
	if (!IsAcceptedBit (a->filter->evType, (unsigned char) e->evType)) return FALSE;
	if (!IsAcceptedBit (a->filter->port, e->port)) return FALSE;
	if (e->evType < typeSongPos &&
	    !IsAcceptedBit (a->filter->channel, e->chan & 15)) return FALSE;
	return TRUE;
} /* mk_filter_ok */

/* Route one event from refNum to its destinations; consumes the event.
	Receive alarms fire synchronously, exactly like the resident kernel. */
static void mk_deliver (short refNum, MidiEvPtr e)
{
	unsigned short dests;
	unsigned short alarms = 0;
	short d;

	if (refNum < 0 || refNum >= MK_APPS || !mk_app [refNum].used)
	{
		mk_free_ev (e);
		return;
	} /* if */
	e->refNum = (Byte) refNum;
	dests = mk_app [refNum].dests;

	if (dests & 1)
		mk_wire_out (e);                     /* destination 0: the MIDI port */

	/* Which applications accept the event? The last one gets the original
		instead of a copy: most RTM traffic has exactly one receiver, so
		this saves the copy and the free on the hot path. */
	{
		unsigned short accept = 0;
		short last = 0;
		for (d = 1; d < MK_APPS; d++)
		{
			MKAPP *a = &mk_app [d];
			if (!(dests & (1 << d)) || !a->used) continue;
			if (!mk_filter_ok (a, e)) continue;
			accept |= (1 << d);
			last = d;
		} /* for */

		for (d = 1; d < MK_APPS; d++)
		{
			MKAPP *a = &mk_app [d];
			MidiEvPtr c;
			if (!(accept & (1 << d))) continue;
			c = (d == last) ? e : mk_copy_ev (e);
			if (!c) continue;                /* pool exhausted               */
			c->link = NULL;
			if (a->rxTail) a->rxTail->link = c; else a->rxHead = c;
			a->rxTail = c;
			a->rxCount++;
			if (a->rcvAlarm) alarms |= (1 << d);
		} /* for */
		if (!last)
			mk_free_ev (e);                  /* nobody listening             */
	}

	for (d = 1; d < MK_APPS; d++)
		if (alarms & (1 << d))
			mk_app [d].rcvAlarm ((short) d);
} /* mk_deliver */

/****** MIDI IN (parser) *****************************************************/

static void mk_in_event (MidiEvPtr e)
{
	if (e) mk_deliver (0, e);                /* from the port, app 0         */
} /* mk_in_event */

static void mk_in_voice (void)
{
	unsigned char st = mk_in_status;
	MidiEvPtr e = NULL;

	switch (st & 0xF0)
	{
		case 0x80: e = mk_new_ev (typeKeyOff); break;
		case 0x90: e = mk_new_ev (typeKeyOn); break;
		case 0xA0: e = mk_new_ev (typeKeyPress); break;
		case 0xB0: e = mk_new_ev (typeCtrlChange); break;
		case 0xC0: e = mk_new_ev (typeProgChange); break;
		case 0xD0: e = mk_new_ev (typeChanPress); break;
		case 0xE0: e = mk_new_ev (typePitchWheel); break;
	} /* switch */
	if (!e) return;
	e->chan = st & 0x0F;
	e->info.data [0] = mk_in_data [0];
	e->info.data [1] = (mk_in_need > 1) ? mk_in_data [1] : 0;
	mk_in_event (e);
} /* mk_in_voice */

static void mk_in_byte_parse (unsigned char b)
{
	if (b >= 0xF8)                           /* realtime, may interleave     */
	{
		MidiEvPtr e = NULL;
		switch (b)
		{
			case 0xF8: e = mk_new_ev (typeClock); break;
			case 0xFA: e = mk_new_ev (typeStart); break;
			case 0xFB: e = mk_new_ev (typeContinue); break;
			case 0xFC: e = mk_new_ev (typeStop); break;
			case 0xFE: e = mk_new_ev (typeActiveSens); break;
			case 0xFF: e = mk_new_ev (typeReset); break;
		} /* switch */
		mk_in_event (e);
		return;
	} /* if */

	if (b & 0x80)                            /* new status byte              */
	{
		if (mk_in_sysex) { mk_in_event (mk_in_sysex); mk_in_sysex = NULL; }
		mk_in_status = b;
		mk_in_have = 0;
		switch (b & 0xF0)
		{
			case 0xC0: case 0xD0: mk_in_need = 1; break;
			case 0xF0:
				switch (b)
				{
					case 0xF0: mk_in_sysex = mk_new_ev (typeSysEx); mk_in_status = 0; break;
					case 0xF1: mk_in_need = 1; break;
					case 0xF2: mk_in_need = 2; break;
					case 0xF3: mk_in_need = 1; break;
					case 0xF7: mk_in_status = 0; break;
					default:   mk_in_status = 0; break;
				} /* switch */
				break;
			default: mk_in_need = 2; break;
		} /* switch */
		return;
	} /* if */

	if (mk_in_sysex)                         /* sysex data byte              */
	{
		MKSEXHEAD *h = (MKSEXHEAD *) mk_in_sysex->info.linkSE;
		if (h->count < MK_SYSEX_MAX)
			mk_add_field (mk_in_sysex, b);
		return;
	} /* if */

	if (!mk_in_status) return;               /* data without status: drop    */
	mk_in_data [mk_in_have++] = b;
	if (mk_in_have < mk_in_need) return;
	mk_in_have = 0;

	if (mk_in_status < 0xF0)
		mk_in_voice ();                      /* running status stays armed   */
	else
	{
		MidiEvPtr e = NULL;
		switch (mk_in_status)
		{
			case 0xF1:
				e = mk_new_ev (typeQuarterFrame);
				if (e)
				{
					e->info.note.pitch = (mk_in_data [0] >> 4) & 7;
					e->info.note.vel = mk_in_data [0] & 15;
				} /* if */
				break;
			case 0xF2:
				e = mk_new_ev (typeSongPos);
				if (e) { e->info.data [0] = mk_in_data [0]; e->info.data [1] = mk_in_data [1]; }
				break;
			case 0xF3:
				e = mk_new_ev (typeSongSel);
				if (e) e->info.data [0] = mk_in_data [0];
				break;
		} /* switch */
		mk_in_event (e);
		mk_in_status = 0;
	} /* else */
} /* mk_in_byte_parse */

static void mk_parse_input (void)
{
	short n = MK_MAX_RX_PER_TICK;
	while (mk_rxr != mk_rxw && n-- > 0)
	{
		unsigned char b = mk_rx [mk_rxr & (MK_RXLEN - 1)];
		mk_rxr++;
		mk_in_byte_parse (b);
	} /* while */
} /* mk_parse_input */

/****** TASKS ****************************************************************/

/* A task is an event cell (date, refNum) with an ST cell holding
	proc, a1, a2, a3. */

static void mk_run_tasks (void)
{
	short n = MK_MAX_TASKS_PER_TICK;

	while (mk_tasks && mk_tasks->date <= (unsigned long) mk_time && n-- > 0)
	{
		MidiEvPtr t = mk_tasks;
		TMidiST *st = t->info.linkST;
		MkTaskPtr proc = (MkTaskPtr) st->ptr1;
		long date = (long) t->date;
		short ref = (short) t->refNum;
		long a1 = (long) st->ptr2, a2 = (long) st->ptr3, a3 = (long) st->ptr4;

		mk_tasks = t->link;
		mk_release ((MKCELL *) st);
		mk_release ((MKCELL *) t);
		proc (date, ref, a1, a2, a3);
	} /* while */
} /* mk_run_tasks */

static void mk_service (void)
{
	/* mk_service also runs in user mode (deferred work in mk_leave); ACIA
		transmit is handled separately by the system's MIDI interrupt. */
	mk_run_tasks ();
	mk_parse_input ();
	mk_note_service ();
	mk_kick_tx ();
} /* mk_service */

/****** TIMER INTERRUPT ******************************************************/

/* C part of the Timer A interrupt, entered on the private stack after the
	assembly entry has advanced mk_time and found work to do. */
void mk_timer_tick (void)
{
	mk_irq_depth++;

	if (mk_busy)
		mk_pending = 1;                      /* main is inside: defer        */
	else
		mk_service ();

	mk_update_timer_rate_sup ();
	mk_irq_depth--;
} /* mk_timer_tick */

#if defined(__HAVE_68881__)
/* Only the version byte is defined in a null FSAVE frame. */
#define MK_ISR_FSAVE \
	"fsave -(%sp)\n\t" \
	"move.l %sp,%a0\n\t" \
	"tst.b (%a0)\n\t" \
	"beq.s 1f\n\t" \
	"fmovem.l %fpcr/%fpsr/%fpiar,-(%sp)\n\t" \
	"fmovem.x %fp0-%fp7,-(%sp)\n" \
	"1:\n\t" \
	"fmove.l #0,%fpcr\n\t" \
	"move.l %a0,-(%sp)\n\t"
#define MK_ISR_FRESTORE \
	"move.l (%sp)+,%a0\n\t" \
	"tst.b (%a0)\n\t" \
	"beq.s 2f\n\t" \
	"fmovem.x (%sp)+,%fp0-%fp7\n\t" \
	"fmovem.l (%sp)+,%fpcr/%fpsr/%fpiar\n" \
	"2:\n\t" \
	"frestore (%sp)+\n\t"
#else
#define MK_ISR_FSAVE
#define MK_ISR_FRESTORE
#endif

/* Interrupt tail shared by the Timer A and Timer C entries, from label 3.
	Both timers use bit 5 of their MFP in-service (isr) and mask (imr)
	registers; idle is the code for a tick with nothing to do, which either
	branches to 5 or falls through to return at 6.
	The tail saves registers and uses a private stack for the tasks.
	It masks the timer and acknowledges it before lowering the CPU interrupt
	level, so keyboard/MIDI interrupts can run during long callbacks without
	the timer re-entering and overwriting the saved stack pointer.
	FSAVE also preserves an interrupted FPU operation; a null frame has
	no floating-point registers to save. Run the callback with the default
	FPU control mode, not a temporary rounding mode from interrupted code.
	The interrupt returns without the register, FPU and stack switch unless
	MIDI input or a scheduled task needs service. */
#define MK_ISR_TAIL(isr, imr, idle) \
	"3:\n\t" \
	"tst.w mk_busy\n\t" \
	"bne.s 4f\n\t" \
	"move.l %d0,-(%sp)\n\t" \
	"move.w mk_rxr,%d0\n\t" \
	"cmp.w mk_rxw,%d0\n\t" \
	"bne.s 5f\n\t" \
	"tst.w mk_note_count\n\t" \
	"beq.s 10f\n\t" \
	"move.l mk_note_due,%d0\n\t" \
	"cmp.l mk_time,%d0\n\t" \
	"bls.s 5f\n" \
	"10:\n\t" \
	"move.l mk_tasks,%d0\n\t" \
	"beq.s 9f\n\t" \
	"move.l %a0,-(%sp)\n\t" \
	"move.l %d0,%a0\n\t" \
	"move.l 4(%a0),%d0\n\t"                 /* mk_tasks->date */ \
	"move.l (%sp)+,%a0\n\t" \
	"cmp.l mk_time,%d0\n\t" \
	"bhi.s 6f\n\t" \
	"bra.s 5f\n" \
	"9:\n" \
	idle \
	"6:\n\t" \
	"move.l (%sp)+,%d0\n\t" \
	"bclr #5," isr "\n\t" \
	"rte\n" \
	"5:\n\t" \
	"move.l (%sp)+,%d0\n" \
	"4:\n\t" \
	"movem.l %d0-%d7/%a0-%a6,-(%sp)\n\t" \
	"move.l %sp,mk_saved_sp\n\t" \
	"lea mk_irq_stack+" MK_STR (MK_IRQ_STACK) "-4,%sp\n\t" \
	MK_ISR_FSAVE \
	"bclr #5," imr "\n\t" \
	"bclr #5," isr "\n\t" \
	"move.w #0x2500,%sr\n\t" \
	"jsr mk_timer_tick\n\t" \
	"move.w #0x2600,%sr\n\t" \
	MK_ISR_FRESTORE \
	"move.l mk_saved_sp,%sp\n\t" \
	"movem.l (%sp)+,%d0-%d7/%a0-%a6\n\t" \
	"bset #5," imr "\n\t" \
	"rte\n"

/* Timer A entry. Most ticks have nothing to do: while active the clock is
	advanced first (999.024 Hz, every 1024th tick adds the lost ms), and
	idle Timer A runs at about 100 Hz. An idle tick at the active rate takes
	the full path, so mk_timer_tick can switch to the idle rate. */
__asm__ (
	".text\n\t.even\n"
	".globl mk_timer_isr\n"
	"mk_timer_isr:\n\t"
	"tst.w mk_timer_slow\n\t"
	"beq.s 7f\n\t"
	"add.l #10,mk_time\n\t"
	"bra.s 8f\n"
	"7:\n\t"
	"addq.l #1,mk_time\n"
	"8:\n\t"
	"addq.w #1,mk_tickmod\n\t"
	"cmp.w #1024,mk_tickmod\n\t"
	"bcs.s 3f\n\t"
	"clr.w mk_tickmod\n\t"
	"addq.l #1,mk_time\n"
	MK_ISR_TAIL ("0xfffffa0f", "0xfffffa13",
	             "\ttst.w mk_timer_slow\n\t" "beq.s 5f\n"));
extern void mk_timer_isr (void);

/* Timer C entry for ARAnyM: one tick per host millisecond, with no idle
	rate. Every fifth tick first runs the system's 200 Hz handler through
	a format-0 exception frame (ARAnyM is always a 68040); that handler
	acknowledges Timer C itself and returns here with RTE. */
__asm__ (
	".text\n\t.even\n"
	".globl mk_timerc_isr\n"
	"mk_timerc_isr:\n\t"
	"addq.l #1,mk_time\n\t"
	"subq.w #1,mk_timerc_div\n\t"
	"bne.s 3f\n\t"
	"move.w #" MK_STR (MK_TIMERC_TOS_DIV) ",mk_timerc_div\n\t"
	"move.w #0x0114,-(%sp)\n\t"
	"pea 3f(%pc)\n\t"
	"move.w %sr,-(%sp)\n\t"
	"move.l mk_old_timerc_vec,-(%sp)\n\t"
	"rts\n"
	MK_ISR_TAIL ("0xfffffa11", "0xfffffa15", ""));
extern void mk_timerc_isr (void);

/* midivec hook: the system keyboard/MIDI interrupt calls this with the
	received byte in d0. Push it into the ring; parsing happens later. */
void mk_midi_in_byte (long b)
{
	if (((mk_rxw - mk_rxr) & (MK_RXLEN - 1)) < MK_RXLEN - 1)
	{
		mk_rx [mk_rxw & (MK_RXLEN - 1)] = (unsigned char) b;
		mk_rxw++;
		mk_set_timer_rate_sup (FALSE);
	} /* if */
} /* mk_midi_in_byte */

__asm__ (
	".text\n\t.even\n"
	".globl mk_midivec\n"
	"mk_midivec:\n\t"
	"movem.l %d0-%d1/%a0-%a1,-(%sp)\n\t"
	"and.l #0xff,%d0\n\t"
	"move.l %d0,-(%sp)\n\t"
	"jsr mk_midi_in_byte\n\t"
	"addq.l #4,%sp\n\t"
	"movem.l (%sp)+,%d0-%d1/%a0-%a1\n\t"
	"rts\n");
extern void mk_midivec (void);

/****** API: ENVIRONMENT *****************************************************/

Boolean MidiShare (void)
{
	return mk_inited;
} /* MidiShare */

short MidiGetVersion (void)
{
	return 0x0100;                           /* internal kernel              */
} /* MidiGetVersion */

short MidiOpen (const char *name)
{
	short ref, d;

	if (!mk_inited) return MIDIerrSpace;
	mk_enter ();
	for (ref = 1; ref < MK_APPS; ref++)
		if (!mk_app [ref].used)
			break;
	if (ref >= MK_APPS) { mk_leave (); return MIDIerrSpace; }
	memset (&mk_app [ref], 0, sizeof (MKAPP));
	mk_app [ref].used = TRUE;
	strncpy (mk_app [ref].name, name ? name : "", 31);
	mk_leave ();

	for (d = 1; d < MK_APPS; d++)            /* tell the others              */
		if (d != ref && mk_app [d].used && mk_app [d].applAlarm)
			mk_app [d].applAlarm (d, ((long) ref << 16) | MIDIOpenAppl);
	return ref;
} /* MidiOpen */

void MidiClose (short refNum)
{
	short d;

	if (refNum <= 0 || refNum >= MK_APPS || !mk_app [refNum].used) return;
	mk_enter ();
	MidiFlushEvs (refNum);
	MidiFlushDTasks (refNum);
	mk_app [refNum].used = FALSE;
	for (d = 0; d < MK_APPS; d++)
		mk_app [d].dests &= ~(1 << refNum);
	mk_leave ();

	for (d = 1; d < MK_APPS; d++)
		if (mk_app [d].used && mk_app [d].applAlarm)
			mk_app [d].applAlarm (d, ((long) refNum << 16) | MIDICloseAppl);
} /* MidiClose */

short MidiGetNamedAppl (const char *name)
{
	short ref;

	for (ref = 1; ref < MK_APPS; ref++)
		if (mk_app [ref].used && strcmp (mk_app [ref].name, name) == 0)
			return ref;
	return MIDIerrIndex;
} /* MidiGetNamedAppl */

void MidiConnect (short src, short dest, Boolean state)
{
	if (src < 0 || src >= MK_APPS || dest < 0 || dest >= MK_APPS) return;
	if (state)
		mk_app [src].dests |= (1 << dest);
	else
		mk_app [src].dests &= ~(1 << dest);
} /* MidiConnect */

void MidiSetRcvAlarm (short refNum, MkRcvAlarmPtr alarm)
{
	if (refNum > 0 && refNum < MK_APPS) mk_app [refNum].rcvAlarm = alarm;
} /* MidiSetRcvAlarm */

void MidiSetApplAlarm (short refNum, MkApplAlarmPtr alarm)
{
	if (refNum > 0 && refNum < MK_APPS) mk_app [refNum].applAlarm = alarm;
} /* MidiSetApplAlarm */

void MidiSetFilter (short refNum, FilterPtr filter)
{
	if (refNum > 0 && refNum < MK_APPS) mk_app [refNum].filter = filter;
} /* MidiSetFilter */

Boolean MidiGetPortState (short port)
{
	return (port == 0);                      /* one hardware MIDI port       */
} /* MidiGetPortState */

long MidiFreeSpace (void)
{
	return mk_freecount * (long) sizeof (MKCELL);
} /* MidiFreeSpace */

long MidiTotalSpace (void)
{
	return (long) MK_CELLS * (long) sizeof (MKCELL);
} /* MidiTotalSpace */

/****** API: EVENTS **********************************************************/

MidiEvPtr MidiNewEv (short type)
{
	MidiEvPtr e;
	mk_enter ();
	e = mk_new_ev (type);
	mk_leave ();
	return e;
} /* MidiNewEv */

MidiEvPtr MidiCopyEv (void *ev)
{
	MidiEvPtr e = (MidiEvPtr) ev;
	MidiEvPtr c;
	mk_enter ();
	c = mk_copy_ev (e);
	mk_leave ();
	return c;
} /* MidiCopyEv */

void MidiFreeEv (void *ev)
{
	MidiEvPtr e = (MidiEvPtr) ev;
	mk_enter ();
	mk_free_ev (e);
	mk_leave ();
} /* MidiFreeEv */

void MidiSetField (void *ev, long f, long v)
{
	MidiEvPtr e = (MidiEvPtr) ev;
	if (!e || f < 0) return;
	if (MK_IS_PRIVATE (e->evType))
	{
		if (f < 4) ((long *) e->info.linkST) [f] = v;
	} /* if */
	else if (MK_IS_SEX (e->evType))
	{
		MKSEXHEAD *h = (MKSEXHEAD *) e->info.linkSE;
		MidiSEXPtr s = h->first;
		long i = f;
		if (f >= h->count) return;
		while (i >= 12 && s) { s = s->link; i -= 12; }
		if (s) s->data [i] = (Byte) v;
	} /* else if */
	else if (f < 4)
		e->info.data [f] = (Byte) v;
} /* MidiSetField */

long MidiGetField (void *ev, long f)
{
	MidiEvPtr e = (MidiEvPtr) ev;
	if (!e || f < 0) return 0;
	if (MK_IS_PRIVATE (e->evType))
		return (f < 4) ? ((long *) e->info.linkST) [f] : 0;
	if (MK_IS_SEX (e->evType))
	{
		MKSEXHEAD *h = (MKSEXHEAD *) e->info.linkSE;
		MidiSEXPtr s = h->first;
		long i = f;
		if (f >= h->count) return 0;
		while (i >= 12 && s) { s = s->link; i -= 12; }
		return s ? (long) (unsigned char) s->data [i] : 0;
	} /* if */
	return (f < 4) ? (long) (unsigned char) e->info.data [f] : 0;
} /* MidiGetField */

void MidiAddField (void *ev, long v)
{
	MidiEvPtr e = (MidiEvPtr) ev;
	if (!e) return;
	mk_enter ();
	mk_add_field (e, v);
	mk_leave ();
} /* MidiAddField */

long MidiCountFields (void *ev)
{
	MidiEvPtr e = (MidiEvPtr) ev;
	if (!e) return 0;
	if (MK_IS_SEX (e->evType))
		return ((MKSEXHEAD *) e->info.linkSE)->count;
	if (MK_IS_PRIVATE (e->evType)) return 4;
	return 2;
} /* MidiCountFields */

/****** API: TIME ************************************************************/

long MidiGetTime (void)
{
	return mk_time;
} /* MidiGetTime */

/****** API: SEND / RECEIVE **************************************************/

void MidiSendIm (short refNum, void *ev)
{
	MidiEvPtr e = (MidiEvPtr) ev;
	if (!e) return;
	mk_enter ();
	mk_deliver (refNum, e);
	mk_leave ();
	mk_kick_tx ();
} /* MidiSendIm */

long MidiCountEvs (short refNum)
{
	if (refNum <= 0 || refNum >= MK_APPS) return 0;
	return mk_app [refNum].rxCount;
} /* MidiCountEvs */

MidiEvPtr MidiGetEv (short refNum)
{
	MidiEvPtr e = NULL;
	MKAPP *a;

	if (refNum <= 0 || refNum >= MK_APPS) return NULL;
	a = &mk_app [refNum];
	mk_enter ();
	e = a->rxHead;
	if (e)
	{
		a->rxHead = e->link;
		if (!a->rxHead) a->rxTail = NULL;
		a->rxCount--;
		e->link = NULL;
	} /* if */
	mk_leave ();
	return e;
} /* MidiGetEv */

void MidiFlushEvs (short refNum)
{
	MidiEvPtr e;
	while ((e = MidiGetEv (refNum)) != NULL)
		MidiFreeEv (e);
} /* MidiFlushEvs */

/****** API: TASKS ***********************************************************/

static MidiEvPtr mk_make_task (MkTaskPtr proc, long date, short refNum,
                               long a1, long a2, long a3, Byte type)
{
	MKCELL *c = mk_alloc (), *st;
	MidiEvPtr t;

	if (!c) return NULL;
	st = mk_alloc ();
	if (!st) { mk_release (c); return NULL; }
	t = &c->ev;
	t->evType = type;
	t->date = date;
	t->refNum = (Byte) refNum;
	t->info.linkST = &st->st;
	st->st.ptr1 = (Ptr) proc;
	st->st.ptr2 = (Ptr) a1;
	st->st.ptr3 = (Ptr) a2;
	st->st.ptr4 = (Ptr) a3;
	return t;
} /* mk_make_task */

MidiEvPtr MidiTask (MkTaskPtr proc, long date, short refNum, long a1, long a2, long a3)
{
	MidiEvPtr t, p;

	mk_enter ();
	t = mk_make_task (proc, date, refNum, a1, a2, a3, typeProcess);
	if (t)
	{
		if (!mk_tasks || mk_tasks->date > t->date)
		{
			t->link = mk_tasks;
			mk_tasks = t;
		} /* if */
		else
		{
			p = mk_tasks;                    /* insert after equal dates     */
			while (p->link && p->link->date <= t->date) p = p->link;
			t->link = p->link;
			p->link = t;
		} /* else */
	} /* if */
	mk_leave ();
	if (t)
	{
		if (mk_irq_depth)
			mk_set_timer_fast_sup ();
		else if (mk_timer_slow)
			Supexec (mk_set_timer_fast_sup);
	} /* if */
	return t;
} /* MidiTask */

MidiEvPtr MidiDTask (MkTaskPtr proc, long date, short refNum, long a1, long a2, long a3)
{
	MidiEvPtr t = NULL;
	MKAPP *a;

	if (refNum <= 0 || refNum >= MK_APPS) return NULL;
	a = &mk_app [refNum];
	mk_enter ();
	t = mk_make_task (proc, date, refNum, a1, a2, a3, typeDProcess);
	if (t)
	{
		t->link = NULL;
		if (a->dtTail) a->dtTail->link = t; else a->dtHead = t;
		a->dtTail = t;
		a->dtCount++;
	} /* if */
	mk_leave ();
	return t;
} /* MidiDTask */

long MidiCountDTasks (short refNum)
{
	if (refNum <= 0 || refNum >= MK_APPS) return 0;
	return mk_app [refNum].dtCount;
} /* MidiCountDTasks */

void MidiExec1DTask (short refNum)
{
	MidiEvPtr t = NULL;
	MKAPP *a;
	MkTaskPtr proc = NULL;
	long date = 0, a1 = 0, a2 = 0, a3 = 0;

	if (refNum <= 0 || refNum >= MK_APPS) return;
	a = &mk_app [refNum];
	mk_enter ();
	t = a->dtHead;
	if (t)
	{
		TMidiST *st = t->info.linkST;
		a->dtHead = t->link;
		if (!a->dtHead) a->dtTail = NULL;
		a->dtCount--;
		proc = (MkTaskPtr) st->ptr1;
		date = (long) t->date;
		a1 = (long) st->ptr2; a2 = (long) st->ptr3; a3 = (long) st->ptr4;
		mk_release ((MKCELL *) st);
		mk_release ((MKCELL *) t);
	} /* if */
	mk_leave ();
	if (proc) proc (date, refNum, a1, a2, a3);
} /* MidiExec1DTask */

void MidiFlushDTasks (short refNum)
{
	MKAPP *a;

	if (refNum <= 0 || refNum >= MK_APPS) return;
	a = &mk_app [refNum];
	mk_enter ();
	while (a->dtHead)
	{
		MidiEvPtr t = a->dtHead;
		a->dtHead = t->link;
		mk_release ((MKCELL *) t->info.linkST);
		mk_release ((MKCELL *) t);
	} /* while */
	a->dtTail = NULL;
	a->dtCount = 0;
	mk_leave ();
} /* MidiFlushDTasks */

/****** API: SYNC (internal only) ********************************************/

void MidiGetSyncInfo (SyncInfoPtr p)
{
	memset (p, 0, sizeof (TSyncInfo));
	p->time = mk_time;
	p->syncMode = MIDISyncInternal;
} /* MidiGetSyncInfo */

void MidiSetSyncMode (unsigned short mode)
{
	(void) mode;                             /* external sync not supported  */
} /* MidiSetSyncMode */

long MidiGetExtTime (void)
{
	return mk_time;                          /* internal sync: same clock    */
} /* MidiGetExtTime */

/****** LIFECYCLE ************************************************************/

static long mk_install_sup (void)
{
	long *jar = *(long **) 0x5A0L;

	mk_old_timer_vec = *(volatile long *) (MK_VEC_TIMER_A * 4L);
	mk_timerc_mode = FALSE;
	for (; jar && jar [0]; jar += 2)
		if (jar [0] == 0x5F4D4348L)          /* '_MCH' */
		{
			mk_timerc_mode = (jar [1] == MK_MCH_ARANYM);
			break;
		} /* if */
	return 0;
} /* mk_install_sup */

static long mk_install_timerc_sup (void)
{
	short sr;

	__asm__ volatile ("move.w %%sr,%0\n\tori.w #0x0700,%%sr"
	                  : "=d" (sr) : : "cc", "memory");
	mk_old_timerc_vec = *(volatile long *) (MK_VEC_TIMER_C * 4L);
	mk_timerc_div = MK_TIMERC_TOS_DIV;
	*(volatile long *) (MK_VEC_TIMER_C * 4L) = (long) mk_timerc_isr;
	mk_old_tcdcr = MK_MFP_TCDCR;
	MK_MFP_TCDR = MK_TIMERC_DATA;
	MK_MFP_TCDCR = (unsigned char) (MK_TIMERC_CTRL | (mk_old_tcdcr & 0x0F));
	__asm__ volatile ("move.w %0,%%sr" : : "d" (sr) : "cc", "memory");
	return 0;
} /* mk_install_timerc_sup */

static long mk_remove_timerc_sup (void)
{
	short sr;

	__asm__ volatile ("move.w %%sr,%0\n\tori.w #0x0700,%%sr"
	                  : "=d" (sr) : : "cc", "memory");
	MK_MFP_TCDR = MK_TIMERC_TOS_DATA;
	MK_MFP_TCDCR = mk_old_tcdcr;
	*(volatile long *) (MK_VEC_TIMER_C * 4L) = mk_old_timerc_vec;
	__asm__ volatile ("move.w %0,%%sr" : : "d" (sr) : "cc", "memory");
	return 0;
} /* mk_remove_timerc_sup */

short MidiInternalStart (void)
{
	long i;

	if (mk_inited) return TRUE;

	/* cell pool */
	mk_free = NULL;
	for (i = MK_CELLS - 1; i >= 0; i--)
	{
		mk_pool [i].next = mk_free;
		mk_free = &mk_pool [i];
	} /* for */
	mk_freecount = MK_CELLS;

	memset (mk_app, 0, sizeof (mk_app));
	mk_app [0].used = TRUE;                  /* pseudo-app 0: the MIDI port  */
	strcpy (mk_app [0].name, "MidiShare");

	mk_time = 0;
	mk_tickmod = 0;
	mk_timer_slow = FALSE;
	mk_tasks = NULL;
	mk_busy = mk_pending = 0;
	mk_irq_depth = 0;
	mk_tx_irq_enabled = FALSE;
	mk_txw = mk_txr = mk_rxw = mk_rxr = 0;
	memset (mk_notes, 0, sizeof (mk_notes));
	mk_note_count = 0;
	mk_note_due = 0;
	mk_in_status = 0; mk_in_have = mk_in_need = 0; mk_in_sysex = NULL;

	/* MIDI input: hook the system midivec */
	mk_kbdvecs = Kbdvbase ();
	mk_old_midivec = (void *) mk_kbdvecs->midivec;
	mk_old_midisys = mk_kbdvecs->midisys;
	mk_kbdvecs->midivec = (void (*) (void)) mk_midivec;
	mk_kbdvecs->midisys = mk_midisys;

	/* timebase: MFP Timer A at ~1 kHz, or Timer C on ARAnyM */
	Supexec (mk_install_sup);
	Supexec (mk_stop_tx_sup);
	if (mk_timerc_mode)
		Supexec (mk_install_timerc_sup);
	else
	{
		Xbtimer (0 /* Timer A */, MK_TIMER_CTRL, MK_TIMER_DATA, mk_timer_isr);
		Jenabint (MK_MFP_TIMER_A);
	} /* else */

	mk_inited = TRUE;
	return TRUE;
} /* MidiInternalStart */

static long mk_remove_sup (void)
{
	*(volatile long *) (MK_VEC_TIMER_A * 4L) = mk_old_timer_vec;
	return 0;
} /* mk_remove_sup */

void MidiInternalStop (void)
{
	if (!mk_inited) return;
	Supexec (mk_stop_tx_sup);
	if (mk_timerc_mode)
		Supexec (mk_remove_timerc_sup);
	else
	{
		Jdisint (MK_MFP_TIMER_A);
		Supexec (mk_remove_sup);
	} /* else */
	if (mk_kbdvecs)
	{
		mk_kbdvecs->midivec = (void (*) (void)) mk_old_midivec;
		mk_kbdvecs->midisys = mk_old_midisys;
	} /* if */
	mk_inited = FALSE;
} /* MidiInternalStop */
