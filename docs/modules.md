# Realtimer module help

Realtimer controls three-dimensional movement and MIDI. Open a module from
the main menu; its Help button or the Help menu opens the matching page.
Use the links below to move between modules.

## TRA - Transport

TRA controls playback, recording, locators, cycle mode and the metronome.
Ctrl+Space toggles play/stop; Ctrl+R toggles recording. The C shortcut toggles
the Atari speaker click. BPM is editable from 20 to 300; double-click opens
the numeric editor. The default is 120. TRA and synchronized PUF playback
share tempo. The left and right locators define the cycle boundaries.

Related: [PUF](#puf), [VAR](#var), [SYN](#syn).

## PUF - Position buffer

PUF stores and edits movement on a timeline. It can record and play positions,
volume and speed. The timeline uses a nominal 125 ms sample grid; TRA tempo
scales playback time, not stored positions. The setup dialog changes the
visible rows, zoom and recording options. The PUF and BIG synchronization
controls are in TRA. PUF records the MAN chain, not ED4's cue output; see
[PUFED4](#pufed4).

Related: [TRA](#tra), [MAN](#man), [ED4](#ed4), [PUFED4](#pufed4).

## MAN - Module manager

MAN selects the input, calculation and output modules used by the processing
chain. The order matters: calculations should see inputs that have already
been processed. LFO is initialized after its dependent modules and MAN is
initialized last, so its setup can reference the other modules.

Related: [VAR](#var), [LFO](#lfo), [CMI](#cmi), [CMO](#cmo).

## VAR - Variables

VAR exposes the shared system variables and their MIDI/controller mappings.
The setup number selects a preset. Use the module's setup controls to assign
variables; changed values are distributed to registered modules.

Related: [MAN](#man), [CMI](#cmi), [CMO](#cmo), [KOO](#koo).

## GEN - General setups

GEN selects numbered general setups. The setup controls and compact GMI
window provide different access to the same setup concept. The selected
setup is part of the module state, not a sound-object cue.

Related: [GMI](#gmi), [MAN](#man).

## GMI - General setup controls

GMI is a compact control window for general setups. It can be deferred at
startup if all eight GEM window slots are already needed; open it from the
menu after closing another window.

Related: [GEN](#gen).

## WIN - Window setups

Open Optionen > WIN Window-Setups (Alt+D) to save and restore named window
layouts. Enter a name of up to 60 characters and choose Save; saving the same
name replaces that layout. Select a name and choose Apply to restore its
window positions and open/closed states. Delete removes the selected layout.
Up to eight layouts are stored in `SETUPS\WINDOWS.WIN`. Positions are kept
within the current desktop; windows not present in a layout are left alone.

## CMI - Cybermove MIDI input

CMI assigns MIDI inputs to Cybermove signals. Its signal/channel/port
settings determine which incoming values affect positions and volume.
The default preset maps local signals 1-8 to system 1 inputs 1-8. Preset 8
maps them to system 2 inputs 57-64; choose the matching CMO system to see
PUF's MIDI output. See the colour mapping in [CMO](#cmo).

Related: [CMO](#cmo), [KOO](#koo), [VAR](#var).

## CMO - Cybermove MIDI output

CMO shows Cybermove MIDI positions and volumes. The first instance listens
to system 1 (MIDI inputs 1-32); the second listens to system 2 (inputs
33-64). Open another CMO with Alt+Y, or use Optionen > CM System 1/2
to change the selected window. With CMI preset 8, PUF sends local signals
1-8 to system 2 inputs 57-64; the system 1 display is not updated by those
events. ED4 can send to separate inputs configured in its cues, so a cue
ending does not mean PUF or CMO has stopped. KOO and A3D read PUF's local
positions directly and can continue even when the selected CMO system is
different. The display can be mono, stereo, quadro or okto. Signal identity
is stable across cube groupings. Only inputs assigned to enabled PUF output
signals are highlighted; their colour follows the PUF signal, not the cube
number. Unassigned inputs stay black. If several signals share an input, the
lowest PUF signal determines its colour.

Related: [CMI](#cmi), [A3D](#a3d), [KOO](#koo).

## KOO - Coordinates

KOO is a numeric view of PUF positions, zoom, volume, MTR values and CMI
assignments. The rows use local signal numbers 0-8; signal 0 is the guide
point and is not a CMO MIDI input. CMI signal 1-8 maps to KOO rows 1-8
and to the inputs selected in CMI; their CMO system can differ from the
default system 1.

Related: [CMI](#cmi), [CMO](#cmo), [A3D](#a3d), [PUF](#puf).

## A3D - 3D position display

A3D draws PUF positions and offers several room shapes and modes, including
an X/Z top view. The setup controls visibility and crosshairs for local
signals 0-8. Signal 0 is the guide point; signals 1-8 share the identity
of KOO rows 1-8 and the corresponding CMI inputs. It reads local PUF
positions, not CMO MIDI events.

Related: [KOO](#koo), [CMO](#cmo), [PUF](#puf).

## ED4 - 4D sound-object editor

Open ED4 with Ctrl+J. Event > Neu or Insert creates a sound object at the
current transport position. Delete removes the latest object at or before
that position; Ctrl+Delete clears the list. Edit (Ctrl+E) opens the sound
object editor. Apply saves changes without closing; Undo restores the last
applied values. The closer asks before discarding edits. The editor shows
cue, entry and exit times, speed, volume, CMI inputs/offsets and MIDI
key/channel/velocity/port. Minus/plus, First/Last and the ID field navigate;
Store copies values to the indicated ID and Recall copies from it.
ED4 runs beside PUF rather than feeding it; see [PUFED4](#pufed4).

Related: [EC4](#ec4), [PUF](#puf), [CMI](#cmi), [PUFED4](#pufed4).

## EC4 - Cue list

EC4 lists ED4 sound objects by cue time and shows stable cue IDs. Click a row
to open the shared ED4 editor. The current editor cue is highlighted. EC4
is a view of ED4's cue data, not a separate sequencer.

Related: [ED4](#ed4), [TRA](#tra).

## PUFED4 - PUF and ED4 together

PUF and ED4 are parallel timelines. Neither feeds the other: ED4 does not
write into PUF's buffer, and PUF does not read ED4's cue list. Both follow
TRA's transport and record switch, and both start their own playback task
when PUF Play is synchronized to TRA.

Recording: PUF stores the result of the MAN chain (enabled input, calc,
control and output modules) at each 125 ms step. ED4 is not a MAN input,
so its cue objects are not recorded into PUF. ED4 only notes the record
state, for example in its display. To capture an ED4 movement in PUF, ED4
would have to be made a MAN input module.

Playback: PUF replays its buffer; ED4 computes its active sound objects
from the cue list at the transport position. Both send MIDI through the
CMI port/channel settings and both update the shared PUF position and
volume variables read by KOO and A3D. There is no merge or priority
step: if both drive the same local signal or CMI input, the most recent
update wins. Assign ED4 cues to separate CMI inputs to keep them apart.

Related: [PUF](#puf), [ED4](#ed4), [MAN](#man), [TRA](#tra), [CMI](#cmi).

## MAA - Atari mouse

MAA reads the Atari mouse as a movement input. It can be selected as ED4's
input source in the ED4 setup dialog. MAA is a separate input module from
MAE.

Related: [MAE](#mae), [ED4](#ed4), [MAN](#man).

## MAE - External serial mouse

MAE is enabled at startup and reads an external serial mouse. It is ED4's
default live X/Y/Z input source. Select MAA in ED4 setup to switch to the
Atari mouse instead.

Related: [MAA](#maa), [ED4](#ed4), [MAN](#man).

## MTR - Multi-rotation

MTR generates movement using rotations. It exposes acceleration and position
values through VAR and KOO. Use its setup controls to select a preset and
configure the generator.

Related: [KOO](#koo), [PUF](#puf), [MAN](#man).

## LFO - Oscillators

LFO provides oscillator movement generators. Its zoom, pan width and pan
position values are visible in KOO. LFO depends on the module initialization
order and is configured by MAN.

Related: [MAN](#man), [KOO](#koo), [MTR](#mtr).

## SPG - Rotation

SPG is a rotation module in the movement processing chain. Configure its
setup and use MAN to decide when it participates.

Related: [MAN](#man), [SPO](#spo), [SPS](#sps).

## SPO - Offsets

SPO applies offsets in the movement processing chain. Its setup is selected
through the standard module setup dialog.

Related: [MAN](#man), [SPG](#spg), [SPS](#sps).

## SPS - Mirroring

SPS provides mirroring in the movement processing chain. Configure it in
its setup dialog and select its processing position in MAN.

Related: [MAN](#man), [SPG](#spg), [SPO](#spo).

## SYN - Synchronization

SYN provides synchronization controls. TRA exposes the related sync-input
and sync-output switches and lock status; PUF can follow transport playback.

Related: [TRA](#tra), [PUF](#puf), [MAN](#man).

## PAR - Parameters

PAR provides a parameter field for module values. Use its setup controls
to select and edit parameters.

Related: [VAR](#var), [MAN](#man).

## EFF - Effects device

EFF is the effects-device module. It is compiled in the standard build;
its setup is available through the module's normal setup dialog.

Related: [MAN](#man), [VAR](#var).

## COI - Not implemented

COI is a menu placeholder. It has no compiled module implementation in
the standard build.

## POW - Not in standard build

POW is present in the source tree but is not included in the standard
build. It is not available from the default menu.

## BIG - Not in standard build

BIG is present in the source tree but is not included in the standard
build. TRA and PUF retain synchronization controls for it.

## LOGIN - Password dialog

Enter the requested username and password; Help explains the login dialog.
This is a general application dialog, not a movement module.

## SPEICHERN - Save dialog

Use the save dialog to choose a setup filename. Save writes the module's
current setup; Save As lets you choose another filename.

## REALTIMER - Overview

Realtimer combines transport, sequencing, movement generators, MIDI and
visual displays. Start with TRA, PUF, MAN and the input/output modules.
Use the module links to find the corresponding controls.

Related: [TRA](#tra), [PUF](#puf), [MAN](#man), [CMI](#cmi), [CMO](#cmo).
