# Realtimer module help

Realtimer controls three-dimensional movement and MIDI. Open a module from
the main menu; its Help button or the Help menu opens the matching page.
Use the links below to move between modules.

## TRA - Transport

TRA controls playback, recording, locators, cycle mode and the metronome.
Open the transport window "TRA Transportleiste" with Control > TRA
Transportleiste (Alt+T). TRA has no setup window and no setups: there is
no TRA setup dialog, and VAR_SET_TRA has the maximum 0. Only one TRA can
exist. The controls work directly in the transport window:

- Rew, Stop, Play, Rec, Ffwd: transport buttons (VAR_TRA_REW,
  VAR_TRA_STOP, VAR_TRA_PLAY, VAR_RECORD, VAR_TRA_FFWD). Stop while
  playing stops; pressed again it goes to the left locator, and once more
  to 0. Rew and Ffwd move the position by 125 ms.
- POS: current position (VAR_SMPTE).
- IN and OUT (locators): left and right locator, the cycle boundaries
  (VAR_CYCLE_START, VAR_CYCLE_STOP). CYCLE switches cycle mode
  (VAR_CYCLE).
- IN and OUT (punch): punch-in and punch-out times (VAR_PUF_PUNCH_IN,
  VAR_PUF_PUNCH_OUT).
- OFF: time offset (VAR_PUF_OFFSET); TRA uses it as the MTC send and
  receive offset.
- Time fields: click the hours, minutes, seconds or milliseconds part.
  The left button decreases, the right button increases. Shift steps x10,
  Ctrl x100, Alt steps 125 ms. Double-click opens the time editor.
- BPM: tempo 20-300, default 120 (VAR_TRA_TEMPO). Type a value and press
  Return, or double-click for the "Tempo BPM" number editor. TRA and
  synchronized PUF playback share the tempo.
- CLICK: metronome on the Atari speaker (VAR_TRA_CLICK), 4 beats per bar
  with a higher downbeat. Key C toggles it.
- ED4, PUF, BIG: enable these modules for synchronized recording and
  playback (VAR_ED4_PLAY, VAR_PUF_PLAY, VAR_BIG_PLAY). They are saved in
  TRA.STATE on exit and restored on the next launch; all start enabled on
  a first launch.
- SYN O: send sync (VAR_SYNC_OUT), on at startup (port 1, 25 fps).
  SYN I: receive sync (VAR_SYNC_IN), key M. LOCK shows that incoming sync
  is locked (VAR_SYNC_IN_LOCKED); it is a display only.

Keys: Ctrl+Space toggles play/stop, Ctrl+R toggles recording. While TRA
is the top window the numeric keypad works. Without Ctrl or Alt: Enter =
Play, 0 = Stop, ( = Rew, ) = Ffwd, / = Cycle, * = Rec. Keypad 1-8
toggle the output of signals 1-8 (VAR_PUF_PLAY_SIG0 + n); with Alt they
toggle PUF recording
(VAR_PUF_REC_SIG0 + n), with Shift MTR on (VAR_MTR_ON0 + n), with Ctrl
LFA on (VAR_LFA_ON1 + n - 1). Ctrl+1 to Ctrl+9 set the MTR speed of all
signals to 100-900 %, Ctrl+0 sets it to 0. Ctrl+F1 to Ctrl+F9 set the LFA
speed to 100-900 %, Ctrl+F10 to 0. Ctrl+u and Ctrl+U toggle VAR_MTR_UMK
and VAR_LFA_UMK, Ctrl+p and Ctrl+P toggle VAR_MTR_PAUSE and
VAR_LFA_PAUSE.

Related: [PUF](#puf), [VAR](#var), [SYN](#syn).

## PUF - Position buffer

PUF stores and edits movement on a timeline. It records and plays the
positions and volume of signals 0-8. The timeline uses a nominal 125 ms
sample grid; TRA tempo scales playback time, not stored positions. PUF
records the MAN chain, not ED4's cue output; see [PUFED4](#pufed4). The
3D position markers and signal numbers use the same colours as A3D;
signal 0 is the reference point. The window has a maximize button. The
PUF and BIG synchronization switches are in TRA.

Open the PUF window "PUF Puffer-Sequenzer" with PUF-Mod > PUF Puffer Seq.
(Alt+P). Open its setup window "PUF-Setups" with the window's own menu
Info > Setups (Alt+S). The module keeps 20 setups (0-19), stored in the
PUF setup file; VAR_SET_PUF selects the active one. The + and - keys in
the PUF window double or halve the event width (1-16) and write it into
the active setup.

Datei > Puffer laden..., Puffer speichern and Puffer speichern als...
load or save the recorded timeline separately from the PUF setups (`*.PFB`).
Save writes to the selected file and updates the automatic snapshot in
`INFOS\PUF.PFB`; the next start restores it. Quit asks whether to save,
discard or cancel when the buffer changed. Loading over unsaved changes asks
the same question. The file keeps the 125 ms grid, X/Y/Z, signal volume,
tracks and general volume for signals 0-8; a file larger than available
memory is rejected without replacing the current buffer. `PFB1` stores the
grid and count in a 16-byte header, followed by six big-endian 16-bit words
per signal and event (X, Y, Z, volume, track, general volume).

Setup fields:

- PUF-Nr, - and +: number of the setup being edited (0-19). An asterisk
  after the number means the setup was changed but not yet applied.
- Anzeige, An 0-8: show the track of this signal. All switches all on,
  or all off if all are already on.
- Anzeige, Koord. x, y, z, v: show the X, Y, Z and volume lanes. Alle
  works like All.
- Reihenfolge, Signale or Koord.: stored in the setup but not used.
- Größe B: event width in pixels, 1-16. Standard: 1.
- Größe H: lane height in pixels, at most 64. The minimum is 10 with the
  small font, otherwise the character height + 4 (at least 10). Standard:
  18.
- Aufnahme, An 0-8: when not recording, a signal whose box is on plays
  from the buffer; when off, it starts neutral (0, 0, 0, volume 127). When
  recording, only signals with An and Ausg both on are written. Sent as
  VAR_PUF_REC_SIG0 + signal.
- Aufnahme, L-R, O-U, V-H, Vol 0-8: which values of a recorded signal are
  written: X, Y, Z and volume.
- Aufnahme, Dub 0-8: overdub. When recording, a signal with Dub and Ausg
  on starts from the buffer contents instead of neutral. Standard: off.
- Ausg 0-8: signal output for recording (see An and Dub). Sent as
  VAR_PUF_PLAY_SIG0 + signal. Outside recording PUF does not read it.
- All (beside each Aufnahme row and Ausg): inverts every box of the row.
- Standard: loads setup 0 (all boxes on except Dub, B 1, H 18,
  Reihenfolge Signale).
- Store, Recall: save the dialog to a setup number or load one. Setup 0
  cannot be overwritten.
- OK applies the changes, Abbruch discards them, Hilfe shows help.

Each event passes through the MAN chain before it is written or sent.
PUF publishes the played positions as VAR_PUF_KOORX0, VAR_PUF_KOORY0,
VAR_PUF_KOORZ0 and VAR_PUF_VOL0 + signal and sends MIDI for signals 1-8.
It receives VAR_SET_PUF, VAR_PUF_REC_SIG0/VAR_PUF_PLAY_SIG0 + signal
(updating the setup), VAR_TRA_TEMPO, VAR_RECORD, VAR_PUF_PLAY,
VAR_PUF_PAUSE and VAR_PUF_ZEITL.

Related: [TRA](#tra), [MAN](#man), [ED4](#ed4), [PUFED4](#pufed4).

## MAN - Module manager

MAN selects the input, calculation, control and output modules used by
the processing chain. Open its setup window "MAN-Setups" with Control >
MAN Modul-Manager (Alt+N). Only one MAN can exist. The chain runs Input,
then Calc, then Control, then Output; Input and Calc run only while
recording (VAR_RECORD), Control and Output always. Only ticked modules are
called. LFO is initialized after its dependent modules and MAN is
initialized last, so its setup can reference the other modules.

Setup fields:

- MAN-Nr, - and +: number of the setup. MAN keeps only one setup, setup
  0, so the number always returns to 0 and Store cannot save anything.
- Input, Calc, Control, Output: up to 10 boxes per column, one per
  module of that kind, labelled with the module name in creation order.
  Unused rows are blank. A ticked module takes part in the chain.
  Clicking a box updates the asterisk after MAN-Nr.
- Standard: all modules on except the MAA and POW inputs. The standard is
  rebuilt from the current modules each time.
- Store, Recall, OK, Abbruch, Hilfe: as in all setup windows.

MAN receives VAR_SET_MAN (setup number) and VAR_RECORD and sends
VAR_SET_MAN.

Related: [VAR](#var), [LFO](#lfo), [CMI](#cmi), [CMO](#cmo).

## VAR - Variables

VAR holds the shared system variables and distributes changed values to
the modules that registered for them. It also turns incoming MIDI
controller messages into the variables Ctrl 0-127. Open its setup window
"VAR-Setups" with Control > VAR Variablen (Alt+V). The module keeps 201
setups (0-200); VAR_SET_VAR selects the active one. Only one VAR can
exist.

The setup has 40 slots, the variables VAR 0-39. Each slot names a source
system variable (0-998) and then mirrors that source's value, range and
type. A source passes its value to only one slot. If several slots name
the same source, only the slot assigned last is updated.

Setup fields:

- VAR-Nr, - and +: number of the setup being edited (0-200). An asterisk
  after the number means the setup was changed but not yet applied.
- Nr: the slot, shown as 1-40 in four columns of 10. Nr 1 is VAR 0, Nr 40
  is VAR 39.
- Qul: number of the source variable, 0-998. Click with the left button
  to decrease or the right button to increase; holding the button
  repeats. The value wraps around. 0 is "(leer)", no source.
- Name: name of the source variable, for example "Ctrl  7" or "Pi-Bend".
  It follows Qul and cannot be edited.
- Standard: loads setup 0: VAR 0 empty, VAR 1-32 MIDI controllers 0-31,
  VAR 33 pitch bend, VAR 34-36 MAE X/Y/Z, VAR 37-39 POW X/Y/Z.
- Store, Recall: save the dialog to a setup number or load one. Setup 0
  cannot be overwritten.
- OK applies the changes, Abbruch discards them, Hilfe shows help.

Other modules read the slots as inputs. For example, ED4 takes the
preset position, speed and volume for new sound objects from VAR 0-4
and VAR 6, and LFO can use the slots as sources. KOO shows all 40 values in its SysVAR
grid. Values outside a variable's range are ignored.

Related: [MAN](#man), [LFO](#lfo), [CMI](#cmi), [CMO](#cmo), [KOO](#koo).

## GEN - General setups

GEN stores general setups: each one is a set of setup numbers for other
modules. Applying a GEN setup selects all of them at once. Open its setup
window "GEN-Setups" with PUF-Mod > GEN General-Setups (Alt+G). The module
keeps 50000 setups (0-49999) in the GEN setup file; VAR_SET_GEN selects
the active one. Only one GEN can exist. The selected setup is part of the
module state, not a sound-object cue.

Setup fields (Setup is a setup number, Prop. a proportional factor in %):

- GEN-Nr, - and +: number of the setup being edited (0-49999). An
  asterisk after the number means the setup was changed but not yet
  applied.
- LFA, LFB, MAA, MAE, MTR, SPG, SPO, SPS, Setup: setup number for that
  module, sent as VAR_SET_LFA, VAR_SET_LFB and so on.
- LFA, LFB, MAA, MAE, MTR, SPG, SPO, SPS, Prop.: sent as VAR_PROP_LFA,
  VAR_PROP_LFB and so on. Standard: 100. The percentage applies to every
  value whose P (proportional) box is ticked in that module's setup, so
  one GEN setup can scale many values at once. Only LFA, LFB, MTR, SPG
  and SPO use it; MAA, MAE and SPS ignore it.
- MAN: MAN setup number, sent as VAR_SET_MAN.
- VAR: VAR setup number, sent as VAR_SET_VAR.
- GEP Setup and ROT: sent as VAR_SET_GEP and VAR_SET_ROT, but no module
  uses them.
- GEP X, Y, Z and Learn: not used.
- MTR-LFO and Zoom: stored in the setup but not used. Standard: 0 and
  100.
- Standard: loads setup 0 (all setup numbers 0, all Prop. 100).
- Store, Recall: save the dialog to a setup number or load one. Setup 0
  cannot be overwritten.
- OK applies the changes, Abbruch discards them, Hilfe shows help.

When the LFA, LFB, MAA, MAE, MTR, SPG, SPO or SPS setup is changed
elsewhere, GEN writes the new number into its active setup and marks it
as changed.

Related: [GMI](#gmi), [MAN](#man).

## GMI - General setup controls

GMI is a compact control window "GEN-Mini" that shows and changes the
active setup numbers. Open it with PUF-Mod > GMI GEN-Mini-Box (Alt+I).
GMI has no setups of its own and no setup buttons. Only one GMI can
exist.

Fields:

- GEN, LF1, LF2, MAA, MAE, MTR, SPG, SPO, SPS, MAN, ROT, VAR: the active
  setup number of GEN, LFA, LFB and the other modules (VAR_SET_GEN,
  VAR_SET_LFA, VAR_SET_LFB, VAR_SET_MAA and so on). They follow changes
  made elsewhere.
- Click a number with the left button to decrease or the right button to
  increase it. Alt, Shift and Ctrl each multiply the step by 10; holding
  the button repeats. Or type a number and press Return; the + and - keys
  step by 1. The new number is sent at once.
- Click a label to open that module's window: GEN, LF1 (LFO), MAA, MAE,
  MTR, SPG, SPO, SPS, VAR. ROT has no module to open.

When more windows were open at the last exit than GEM allows (8 under
classic TOS and EmuTOS), GMI is not reopened at startup. Open it from the
menu after closing another window.

Related: [GEN](#gen).

## WIN - Window setups

WIN saves and restores named window layouts. Open it with Optionen > WIN
Window-Setups (Alt+D). WIN is a dialog "WIN - Window setups", not a setup
window; it has no numbered setups and no variables. Up to eight layouts
are stored in SETUPS\WINDOWS.WIN in the application directory, even if
another module selected a different setup directory. Layouts are written
immediately when Save or Delete is confirmed, not on exit.

Fields and buttons:

- Name: name of the layout, 1-60 characters. Leading and trailing spaces
  are removed.
- Layout list: the eight layouts. Click one to select it and copy its name
  into Name. Double-click applies it and closes WIN. With a layout
  selected, Return chooses Apply & Close; otherwise Return chooses Save.
- Save: stores the position and open/closed state of all module windows
  under Name. The same name (upper and lower case are equal) replaces
  that layout. With eight layouts and a new name, it reports "No free
  window setup".
- Apply: restores the selected layout and leaves WIN open. Windows that
  were closed are closed, the others are positioned and opened. Missing
  A3D or CMO instances are created. Positions are kept within the current
  desktop. Windows not in the layout are left alone.
- Apply & Close: as Apply, then closes WIN.
- Delete: removes the selected layout after confirmation.
- Help: shows this help. Close: closes WIN.

Window redraws finish before WIN returns to the foreground.

Related: [A3D](#a3d), [CMO](#cmo).

## CMI - Cybermove MIDI input

CMI assigns MIDI inputs to Cybermove signals. Its signal/channel/port
settings determine which incoming values affect positions and volume.
Open the "CMI-Setups" window with Calc > CMI Cybermove Inputs (Alt+C);
the menu opens the setup dialog directly. Only one CMI exists. The module
keeps 200 setups (0-199); VAR_SET_CMI selects the active one. RTM3 .EXP
files can be imported with Datei > Import.

Each of the local signals 1-8 is connected to one of 64 Cybermove inputs:
inputs 1-32 belong to system 1 (CM 1), inputs 33-64 to system 2 (CM 2).
PUF sends every input as four MIDI notes on the system's channel and port:
note 4 x (input - 1) + 0 for X, + 1 for Y, + 2 for Z and + 3 for volume;
the velocity carries the value. ED4 uses the same channels and ports.
The default preset maps local signals 1-8 to system 1 inputs 1-8. Preset 8
maps them to system 2 inputs 57-64; choose the matching CMO system to see
PUF's MIDI output. See the colour mapping in [CMO](#cmo).

Setup fields:

- Signal 1-8: radio buttons that select the signal being edited. The input
  of the selected signal is shown selected in the input field.
- Input boxes 1-32 (CM 1) and 33-64 (CM 2): clicking a box assigns that
  input to the selected signal. Inputs used by other signals are shown
  grey. If no box is selected, the signal gets input 1.
- CM 1 Ch: and Po:, CM 2 Ch: and Po:: MIDI channel and port of the two
  Cybermove systems, with - and + buttons. Typed values are limited to
  channel 1-16 and port 1-32; the - and + buttons do not check the limits.
  Defaults: CM 1 channel 16, port 1; CM 2 channel 15, port 2. These values
  are global and are not stored in the setup. With MidiShare, a port that
  is not open is replaced by port 1 when notes are sent.
- CMI-Nr, -, +, Store, Recall, OK, Abbruch, Hilfe: as in all setup
  windows. Any change marks the number with an asterisk. Standard loads
  setup 0, which connects signal n to input n (1-8).

CMI sends VAR_SET_CMI, VAR_CMI_CHANNEL1/2, VAR_CMI_PORT1/2 and
VAR_CMI_SIGNAL1 to VAR_CMI_SIGNAL8 (input of each signal). It receives
VAR_SET_CMI; the channel and port variables are received but ignored. PUF
and ED4 read the channels and ports, CMO reads channels, ports and
signals, and KOO shows the signal inputs.

Related: [CMO](#cmo), [KOO](#koo), [PUF](#puf), [ED4](#ed4), [VAR](#var).

## CMO - Cybermove MIDI output

CMO shows Cybermove MIDI positions and volumes. The first instance listens
to system 1 (MIDI inputs 1-32); the second listens to system 2 (inputs
33-64). Output > CMO 1 Cybermove Out (Alt+Y) and CMO 2 Cybermove Out
(Alt+J) open or bring forward their respective windows. Selecting CMO 2
creates it if needed. The window title shows the system, for example
"CM 1 (1-32)". Use Optionen > CM
System 1 (Alt+6) or CM System 2 (Alt+5) to change the selected window.
CMO receives MIDI notes on the channel and port that CMI sets for that
system and decodes input = note / 4 and type = note mod 4 (X, Y, Z,
volume). A MIDI stop or a sync stop resets the display; so does Esc in the
window and Aktionen > Reset (Alt+Esc).

With CMI preset 8, PUF sends local signals 1-8 to system 2 inputs 57-64;
the system 1 display is not updated by those events. ED4 can send to
separate inputs configured in its cues, so a cue ending does not mean PUF
or CMO has stopped. KOO and A3D read PUF's local positions directly and
can continue even when the selected CMO system is different. Signal
identity is stable across cube groupings. Only inputs assigned to enabled
PUF output signals are highlighted; their colour follows the PUF signal,
not the cube number. Unassigned inputs stay black. If several signals share
an input, the lowest PUF signal determines its colour.

Window menu: Info > Info anzeigen (Ctrl+I) and Setups (Alt+S); Modus >
Mono, Stereo, Quadro, Okto (Alt+1, 2, 4, 8); Raumform with Alt shortcuts
T, R, O, W, L, H, M, D, Q and K; Optionen > nur Innenraum (Alt+I).
Optionen > Perspektive is disabled. Aktionen > Master /2, -1, +1, *2,
Kreisen, Stereo Preset and Okto Preset are not used.

The module keeps 100 setups. Open the setup window "CMO_n Setups" with
Info > Setups (Alt+S).

Setup fields:

- Perspektive, LR-Rot: and OU-Rot:: viewing angles in degrees. Depth (Z)
  shifts the drawing sideways and up by Z x sin(angle).
- Perspektive, VH-Rot:: shown disabled. The value is stored but the
  drawing does not use it.
- Perspektive, Wirkung:: strength of the perspective. Points are scaled
  by (50 + Z x Wirkung / 128) / 128, so 0 gives no depth scaling.
- Grafikmodus Mono, Stereo, Quadro, Okto: Mono shows 32 small rooms with
  one input each (crosshair, no lines); Stereo 16 rooms with 2 inputs,
  Quadro 8 rooms with 4, Okto 4 rooms with 8, joined by lines.
- Ansicht Innenraum / Aussenwelt: Innenraum shows only the inner room,
  zoomed by 3; Aussenwelt shows the whole room.
- Raumform: click the icon to choose the room shape from a popup. The
  icons labelled "Kreisform" and "Quadrophonic" select Quadrophon and
  Kreisform respectively (the labels are swapped).
- Master Level:: sent as VAR_CM_MASTER1 (system 1) or VAR_CM_MASTER2
  (system 2). No module reads these variables.
- CMO-Nr, -, +, Store, Recall, OK, Abbruch, Hilfe: as in all setup
  windows. Standard loads setup 0: Mono, Würfel, Innenraum, Master 100,
  rotations 30/20/200, Wirkung 0.

The system (1 or 2) is stored with the setup but can only be changed with
the Optionen menu. CMO sends VAR_SET_CMO and receives VAR_SET_CMO,
VAR_CMI_SIGNAL1 to VAR_CMI_SIGNAL8 and VAR_PUF_PLAY_SIG; it reads
VAR_CMI_CHANNEL1/2 and VAR_CMI_PORT1/2.

Related: [CMI](#cmi), [A3D](#a3d), [KOO](#koo).

## KOO - Coordinates

KOO is a numeric view of PUF positions, zoom, volume, MTR values and CMI
assignments. Open it with Output > KOO Koordinaten (Alt+K); the window is
called "KOO Koordinaten-Anzeige". KOO has no setup dialog and no window
menu; clicking the window only redraws it. The setup tree in its resource
file is a leftover and is not used.

The rows use local signal numbers 0-8; signal 0 is the guide point and is
not a CMO MIDI input. CMI signal 1-8 maps to KOO rows 1-8 and to the
inputs selected in CMI; their CMO system can differ from the default
system 1. The columns are:

- Sig: signal number, in the signal colour.
- X, Y, Z: position (VAR_PUF_KOORX0, VAR_PUF_KOORY0, VAR_PUF_KOORZ0 +
  signal).
- Zoom: LFA zoom (VAR_LFA_ZOOM0 + signal); LFB is not shown.
- VOL: volume (VAR_PUF_VOL0 + signal).
- Spd: MTR speed (VAR_MTR_ACC0 + signal).
- Pos: MTR position (VAR_MTR0 + signal).
- CMI: CMI input of the signal (VAR_CMI_SIGNAL1 to 8), rows 1-8 only.

KOO switches to the small font when its window cannot fit the full table
vertically with the large font, and switches back when made taller. Thin
frames group the numeric cells; column headings and row labels stay unframed.
Signal IDs have extra space on both sides, and SysVAR values use balanced
horizontal padding.

Below the signal table, KOO shows the PanBr and PanPos rows (channel pairs
1-2 to 7-8) and the QuadBr and QuadPos rows (channel groups 1-4 and 5-8).
They come from LFA (VAR_LFA_PANBREITE1, VAR_LFA_PANPOS1,
VAR_LFA_QUADBREITE1, VAR_LFA_QUADPOS1 and following).
The SysVAR block shows all 40 VAR setup slots as four rows of ten: VAR 0-9,
10-19, 20-29 and 30-39. The row labels are the starting slot; add the
column header to get the VAR number. Values come from VAR's source
variables, such as MIDI controllers, pitch bend and mouse axes. KOO does
not compute them. Values outside -999 to 9999 are shown as `****`.
See [VAR](#var) for the slot sources. KOO sends VAR_SET_KOO.

Related: [CMI](#cmi), [CMO](#cmo), [A3D](#a3d), [PUF](#puf), [VAR](#var).

## A3D - 3D position display

A3D draws PUF positions and offers several room shapes and modes, including
an X/Z top view. It reads the local positions VAR_PUF_KOORX0/Y0/Z0 +
signal, not CMO MIDI events. Signal 0 is the guide point; signals 1-8
share the identity of KOO rows 1-8 and the corresponding CMI inputs. In
the top view, negative Z is at the top and positive Z is at the bottom;
the Y gauge keeps its existing direction.

Open A3D with Output > A3D 3-D Anzeige (Alt+3). Each choice opens a closed
A3D window or creates a new one, up to 20 windows. The module keeps 100
setups. A3D registers for VAR_SET_A3D but ignores it and sends no
variables.

Window menu: Info > Info anzeigen (Ctrl+I) and Setups (Alt+S); Modus >
Mono, Stereo, Quadro, Okto (Alt+1, 2, 4, 8); Raumform (no shortcuts);
Optionen > nur Innenraum, Draufsicht X/Z (top view) and Signalnummern.
Signalnummern switches the signal numbers on or off and is only
available in Draufsicht. Raumform > 5 Ch Pyramide and 16 Ch Würfel
diagonal and Optionen > Perspektive are not used.

Open the setup window "A3D Setups" with Info > Setups (Alt+S).

Setup fields:

- Linie 0-8: show signal 1-8 in the drawing (lines or point). Linie 0 has
  no effect. Alle inverts all nine boxes. Standard: all on.
- Fadenk. 0-8: crosshair for a signal. In the 3D views crosshairs are
  drawn for signals 0-7 only; Fadenk. 8 shows signal 8 only in the top
  view and as a colour marker. Alle inverts all nine boxes. Standard:
  only 0 on.
- Perspektive LR-Rot:, OU-Rot:, Wirkung:: as in [CMO](#cmo). VH-Rot: is
  disabled and not used.
- Grafikmodus Mono, Stereo, Quadro, Okto: how signals 1-8 are joined.
  Mono draws a line from the centre to each signal, Stereo joins pairs
  (1-2, 3-4, ...), Quadro groups of four, Okto all eight.
- Ansicht Innenraum / Aussenwelt: Innenraum shows only the inner room,
  zoomed by 3.
- Raumform: click the icon to choose from a popup. As in CMO, the
  "Kreisform" and "Quadrophonic" icons select Quadrophon and Kreisform,
  and "16 W diago" selects Würfel doppelt. The second "4 Tetraeder" icon
  and "16 Ch doppel" do not select a valid room shape. "Drauf XZ" selects
  the top view.
- A3D-Nr, -, +, Store, Recall, OK, Abbruch, Hilfe: as in all setup
  windows. Standard loads setup 0: Stereo, Würfel, Aussenwelt, rotations
  60/50/100, Wirkung 0.

Related: [KOO](#koo), [CMO](#cmo), [PUF](#puf).

## ED4 - 4D sound-object editor

ED4 plays a list of sound objects (cues) that move through the room. Open
it with ED4-Mod > ED4 4D Editor (Ctrl+J); only one ED4 exists. The window
shows the room with a crosshair for each active object signal; while TRA
record is on, the running guide point is shown as well. The bottom line
shows the presets for the next object: Input, X, Y, Vol, Usr-Spd and
Obj-Spd, grouped in a thin frame with dividers between fields. ED4 does not
update Input and Obj-Spd.

Event > Neu or Insert creates a sound object at the current transport
position. Delete removes the latest object at or before that position;
Ctrl+Delete clears the list (the menu shows Alt+Delete). Edit (Ctrl+E)
opens the sound object editor "ED4 Sound Object". Apply saves changes
without closing; Undo restores the last applied values. The closer asks
before discarding edits. The editor shows cue (Cue:), entry (Eintritt:)
and exit (Austritt:) times, Speed-X/Y/Z, Volume (0-127), the CMI input
(Ch:, 1-64, other values switch the signal off) with start X/Y for Sig 1
and offsets XO/YO/ZO for Sig 2-8, and the trigger note Chan (0-15), Port
(0-255), Key and Vel (0-127). Test sends the trigger note; Learn is
disabled. Minus/plus, First/Last and the ID field navigate; Store copies
values to the indicated ID and Recall copies from it; Insert adds a copy
and Delete removes the object. ED4 runs beside PUF rather than feeding
it; see [PUFED4](#pufed4). How objects are created and moved is described
in [ED4OBJ](#ed4obj).

Motion can be Speed (the default) or Path. The path panel beside the
editor, or below it on smaller screens, has a point list and Time/X/Y/Z/V
fields; Add, Insert, Delete, Previous and Next edit the points. Apply saves
the whole object. A path has 2-64 points with increasing times. Add and
Insert default to one second after the previous point; Insert makes room
when needed by shifting later times. Manually duplicated times are rejected
without discarding edits. The first and last times become Entry and Exit;
the trigger fires at the first point.
The list shows separate columns and scrolls; WDIALOG supplies the native
listbox when available, with a built-in fallback. Click the time's hour,
minute, second or millisecond field like TRA's Pos: left decreases, right
increases, and double-click opens the time editor. X/Y/Z and volume use
the same left/right click behavior as GMI values. The cube beside the
MIDI controls shows the selected point's XYZ crosshairs and volume line.

Window menu: Info > Setups (Alt+S) and Info anzeigen (Ctrl+I); Event >
Neu, Edit, Löschen, Alle löschen; Raumform with Alt shortcuts T, R, O, W,
L, H, M, D, Q and K; Optionen > nur Innenraum (Alt+I). Raumform > 5 Ch
Pyramide and 16 Ch Würfel diagonal and Optionen > Perspektive are not
used.

The module keeps 100 setups. Open the setup window "ED4-Setup" with Info >
Setups (Alt+S).

Setup fields:

- Input MAE / MAA: source of the presets. X position = mouse X, Y
  position = minus mouse Z, Z speed = mouse Y / 3 (VAR_MAEX/Y/Z or
  VAR_MAAX/Y/Z). Standard: MAE.
- Ansicht Innenraum / Aussenwelt: Innenraum shows only the inner room,
  zoomed by 3. Standard: Aussenwelt.
- Perspektive X-Rot:, Y-Rot:, Wirkung:: as LR-Rot, OU-Rot and Wirkung in
  [CMO](#cmo). Z-Rot: is disabled and not used.
- Raumform: click the icon to choose from a popup. The icon labels are
  the same as in [A3D](#a3d), without "Drauf XZ"; the same swaps apply
  and the last two icons do not select a valid room shape.
- ED4-Nr, -, +, Store, Recall, OK, Abbruch, Hilfe: as in all setup
  windows. Standard loads setup 0: Würfel, Aussenwelt, MAE, rotations
  60/50/100, Wirkung 0.

ED4 sends the object positions to the CMI inputs on the CMI channels and
ports (VAR_CMI_CHANNEL1/2, VAR_CMI_PORT1/2) and also as VAR_PUF_KOORX0,
Y0, Z0 and VAR_PUF_VOL0 + signal. It sends VAR_SET_ED4,
VAR_ED4_PRESEL_POSX, VAR_ED4_PRESEL_POSY, VAR_ED4_PRESEL_VOL and
VAR_ED4_SPEED, and sets VAR_MAE_SPERRE_AUSSEN to 0 at start. It receives
VAR_ED4_PLAY (sync with TRA), VAR_RECORD, VAR_PUF_PAUSE and
VAR_PUF_ZEITL. VAR_SET_ED4 is received but ignored.

Related: [EC4](#ec4), [ED4OBJ](#ed4obj), [PUF](#puf), [CMI](#cmi),
[PUFED4](#pufed4).

## EC4 - Cue list

EC4 lists ED4 sound objects by cue time and shows stable cue IDs. Open it
with ED4-Mod > EC4 4D Cue-List (Alt+Z); the window is called "EC4
Cue-List-Editor". EC4 is a view of ED4's cue data, not a separate
sequencer. It has no setup dialog: the setup tree in its resource file
(Anzeige: Cue, Start, Stop, Ch, Vol, Spd, MKey, MVel, MCha, MPo) and the
Konfigurieren > Reihenfolge entry are not used.

The heading above the rows shows the columns:

- ID: cue ID.
- Cue-Time, Entry-Time, Exit-Time: times as hours:minutes:seconds:ms.
- Spd: Z speed.
- Ch: CMI input of Sig 1.
- Vol: volume.
- X, Y: start position of Sig 1.

Click a row to select it; double-click to open it in the shared ED4
editor (only when ED4 exists). The current selection is highlighted. The
list is refreshed when the cue data changes. Path cues show their point
count; selecting one displays its points below the list. Up/Down scrolls
the point list; double-click opens the editor.

Window menu: Info > Info anzeigen (Ctrl+I); Event > Neu (Insert), Edit
(Ctrl+E), Löschen (Delete) and Alle löschen (the menu shows Alt+Delete;
Ctrl+Delete also works). These are the same actions as in ED4. Edit and
Löschen act on the selected row; without a selection they use the object
at the current transport position. The editable fields are explained in
[ED4OBJ](#ed4obj). The menu is above the column headings.

EC4 sends VAR_SET_EC4 and receives no variables.

Related: [ED4](#ed4), [ED4OBJ](#ed4obj), [TRA](#tra).

## ED4OBJ - ED4 sound objects

An ED4 sound object is a snapshot, not a recording. Event > Neu or Insert
copies ED4's current presets into a new object; later movement of the
input is not stored. The TRA record switch does not write into ED4.

Presets: the ED4 setup selects MAE (default) or MAA as input. Two mouse
axes set the X/Y start position; the third sets the Z speed (divided by
3; 0 becomes 1). Volume is 127. A new object uses two CMI inputs, the
current preset input and the next one, with the second signal 30 units to
the right; the preset input then advances by one. Other signals are off.

Times: the cue time is when the object crosses Z = 0. A new object gets
cue = now + 63 / |Z speed| steps (1 step = 125 ms), so it enters the room
about now. Entry and exit are half the crossing time before and after
the cue, so the object is active while it crosses the room.

Z: no start Z is stored. While active, at each step:

- Z = Z speed x steps since cue
- X = start X + X speed x steps since cue
- Y = start Y + Y speed x steps since cue

Positive Z speed runs from about -63 to +63, negative from +63 to -63.
Steps are whole numbers, so the ends are rounded toward 0 to a multiple of
the speed (speed 5 runs from -60 to +60). Other signals add their X/Y/Z
offsets. At most 8 signals are output at once across all active objects.
When an object becomes active it sends its trigger note if velocity > 0.

Editing in EC4 or ED4 changes these stored values: cue, entry and exit
time, X/Y/Z speed, volume, CMI input and offset per signal, and the
trigger key/velocity/channel/port. Moving the cue moves the Z = 0
crossing; editing entry/exit shortens or extends the active stretch
without changing Z at a given time. Objects are re-sorted by cue time.
To capture a live gesture over time, record it in [PUF](#puf).

Path mode instead stores explicit XYZ and volume points. It interpolates
linearly between points on the 125 ms playback grid; an off-grid point is
evaluated at the next tick. The object is inactive before the first and
after the last point. X/Y/Z and volume are clipped to -63..63 and 0..127;
signal 2-8 offsets still apply. A new path starts from the existing speed
trajectory. Cue files retain V1/V2 compatibility and use V3 for paths.

Related: [ED4](#ed4), [EC4](#ec4), [MAE](#mae), [MAA](#maa), [PUFED4](#pufed4).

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
MAE. Open its setup window "MAA-Setups" (dialog
"Atari-Maus-Setup") with Input > MAA Atari Maus
(no shortcut). MAA takes the absolute mouse pointer position on the
desktop: left/right becomes X, up/down becomes Z, and the mouse buttons
move Y. The result is added to all 9 signals and published as VAR_MAAX,
VAR_MAAY and VAR_MAAZ. The module keeps 200 setups; VAR_SET_MAA selects
the active one.

Setup fields:

- MAA-Nr, - and +: number of the setup being edited (0-199). An asterisk
  after the number means the setup was changed but not yet applied.
- Zoom: scale in percent. X = Zoom * pointer X / 100, Z = Zoom * pointer
  Y / 100, measured from the centre of the desktop. Standard: 40.
- O-U-Speed: up/down speed. While the right mouse button is held, Y grows
  by this amount per processing cycle; the left button lowers it. Standard:
  desktop height / 10.
- Sperre aussen: outer limit. All three coordinates are clipped to plus or
  minus this value (at most 100). Standard: half the desktop width. The
  value is sent as VAR_MAA_SPERRE_AUSSEN; receiving a non-zero value
  switches the limit on, 0 switches it off.
- Sperre innen: inner limit value, sent as VAR_MAA_SPERRE_INNEN. It has no
  effect on the movement in MAA.
- an (next to Sperre aussen and Sperre innen): not used. MAA does not read
  these boxes.
- Achsen-Drehung Winkel in ° X/Y/Z, Ebenen-Drehung Winkel in ° XY/XZ/YZ and
  their P (proportional) boxes: not used.
- Standard: loads setup 0 (values above, everything else 0).
- Store, Recall: save the dialog to a setup number or load one. Setup 0
  cannot be overwritten.
- OK applies the changes, Abbruch discards them, Hilfe shows help.

All coordinates are clipped to plus or minus 100. VAR_PROP_MAA is received
but not used.

Related: [MAE](#mae), [ED4](#ed4), [MAN](#man).

## MAE - External serial mouse

MAE is enabled at startup and reads an external serial mouse. It is ED4's
default live X/Y/Z input source. Select MAA in ED4 setup to switch to the
Atari mouse instead. Open its setup window "MAE-Setups"
(dialog "Extern-Maus-Setup") with
Input > MAE Externe Maus (Alt+X). The mouse must use the Mouse Systems
5-byte protocol; the port is set to 1200 baud without handshake. Mouse
movement is summed to a position: left/right becomes X, forward/back
becomes Z, and the buttons move Y. The result is added to all 9 signals
and published as VAR_MAEX, VAR_MAEY and VAR_MAEZ. The module keeps 500
setups; the active one is sent and received as VAR_SET_MAE. Only one MAE
can exist.

Setup fields:

- MAE-Nr, - and +: number of the setup being edited (0-499).
- Port-Nr, - and +: serial port 1-4 (wraps around), default 2. With
  Bconmap (Mega STE, TT, Falcon) port n is BIOS device n + 5; on a plain
  ST the modem port (AUX) is used. The port is not stored in the setup and
  is opened again when OK is pressed or the setup changes.
- Zoom: scale in percent. X = Zoom * mouse X / 100, Z = Zoom * mouse Y /
  100. Standard: 40.
- O-U-Speed: up/down speed. Right button: Y grows by this amount per
  processing cycle; left button: Y falls; with the middle button also held
  the speed is doubled. Standard: 10.
- Sperre aussen, an: outer limit. When on, the X/Z distance from the
  centre is limited to this radius and Y to plus or minus the radius. A
  radius of 0 locks all coordinates to 0. The on/off state is sent and
  received as VAR_MAE_SPERRE_AUSSEN. Standard: on, radius 0.
- Sperre innen, an: inner limit. When on, the X/Z distance from the
  centre is pushed out to at least this radius. The on/off state is sent
  and received as VAR_MAE_SPERRE_INNEN.
- Achsen-Drehung Winkel in ° X/Y/Z, Ebenen-Drehung Winkel in ° XY/XZ/YZ and
  their P boxes: stored in the setup but not used.
- Standard, Store, Recall, OK, Abbruch, Hilfe: as in all setup windows.
  Setup 0 cannot be overwritten.

Because the Standard setup (0) has the outer limit on with radius 0, MAE
produces no movement until another setup is selected or the limit is
changed. All coordinates are clipped to plus or minus 100. VAR_PROP_MAE is
not used.

Related: [MAA](#maa), [ED4](#ed4), [MAN](#man).

## MTR - Multi-rotation

MTR generates movement using rotations. It exposes acceleration and position
values through VAR and KOO. Use its setup controls to select a preset and
configure the generator. Open the "MTR-Setups" window with Calc > MTR
Multi-Rotation (Alt+M). Each of the 9 signals (rows 0-8) can move on its
own circle or path; the result is added to the signal coordinates. The
module keeps 2001 setups (0-2000). RTM3 .EXP files can be imported with
Datei > Import. Only one MTR can exist.

Setup fields (one row per signal):

- Ebene: plane of the movement, chosen from a popup: Vorne (front),
  Rechts (right), Hinten (back), Links (left), Oben (top), Unten (bottom),
  the diagonal planes "6 7 4 1", "8 5 2 3", "7 8 1 2", "5 6 3 4",
  "1 5 7 3", "2 6 8 4" (named by loudspeaker numbers) and the centre planes
  "L O R U", "L V R H", "V O H U". The wall planes lie on the room wall
  (offset 21); the centre planes pass through the centre.
- Richt: direction. L = counter-clockwise, middle = stop, R = clockwise.
  A row is "on" (VAR_MTR_ON0 + signal) when it is not stopped.
- Modus: A = Autostop (stops when the position passes Winkel), P = Pendel
  (swings back and forth over Winkel, centred on Phase), D = Durchlauf
  (runs on; the position wraps at Winkel).
- Winkel (P): angle range in degrees used by the mode.
- Zeit/U (P): time per revolution. The step per processing cycle is 9000 /
  Zeit/U degrees, so larger values are slower; 0 = no movement.
- U/Sek: not used.
- Phase (P): start angle in degrees added to the position.
- Rad X (P), Rad Y (P): radius of the path in the two directions of the
  plane, in coordinate units. Different values give an ellipse.
- Kreise / Kanten: waveform for all rows, circular path or edge
  (square) path.
- CTRL-Po: and Ch: MIDI controller output port (1-32) and channel (1-16).
  Not used: the controller output is disabled in the code and the values
  are not stored in the setup.
- MTR-Nr, -, +, Std., Store, Recall, OK, Abbr., Hilfe: as in all setup
  windows (Abbr. = Abbruch). Std. loads setup 0, where every row is
  stopped.

P boxes: a ticked P box multiplies its value by the MTR Prop. percentage
set in [GEN](#gen) (VAR_PROP_MTR, standard 100) and divides by 100: Winkel
and Phase in degrees, the Zeit/U step and both radii. An unticked value is
used as entered. MTR receives
VAR_SET_MTR (setup), VAR_MTR_UMK (reverse direction), VAR_MTR_PAUSE,
VAR_MTR_ON0 + signal (on/off) and VAR_MTR_ACC0 + signal (speed in percent,
100 after a reset). LFA and LFB add VAR_LFA_MTR_POS0 / VAR_LFB_MTR_POS0 +
signal to the position. MTR sends VAR_SET_MTR, VAR_MTR_ON0 + signal and the
current position as VAR_MTR0 + signal.

Related: [KOO](#koo), [PUF](#puf), [MAN](#man).

## LFO - Oscillators

LFO provides oscillator movement generators. Its zoom, pan width and pan
position values are visible in KOO. LFO depends on the module initialization
order and is configured by MAN.

Realtimer runs two independent LFO instances, LFA and LFB. Open them with
Calc > LFO Oszillatoren 1 (Alt+L) and LFO Oszillatoren 2 (Alt+Ö). Each has
its own "LFA-Setups"/"LFB-Setups" window and setup selection (VAR_SET_LFA
and VAR_SET_LFB). Both use the shared DEFAULT.LFO setup file. Each instance
publishes and receives only its own variables: on/acc, zoom, sign, pan and
quad width/position, MTR position, and pause. Both are created at startup,
so MAN lists both in the processing chain. Setup 0 is neutral (all LFOs
stopped).

MTR adds the LFA and LFB position offsets together, so a stopped LFB does not
cancel LFA. Only LFA sets the MTR speed. The PAUSE variables from PAR and TRA
pause the respective instance.

Each instance has 12 LFOs (numbered 1-12, shown in two blocks of 6) and
keeps 2001 setups (0-2000). RTM3 .EXP files can be imported with Datei >
Import.

Setup fields per LFO (one row each):

- Art: waveform, chosen from a popup: STOP, Sinus (sine), Rechteck
  (square), Dreieck (triangle), VAR Syst (system variable), Saeg.auf (saw
  up), Random, Saeg.ab (saw down).
- VAR: clicking sets Art to VAR and asks for a system variable number
  (0-999); its name is shown next to it. The LFO then follows the
  variable's value (0-100 percent of its range) times Ampl / 100.
- Spd (P): speed as time per cycle. The step per processing cycle is
  9000 / Spd degrees, so larger values are slower; 0 = no movement.
- Pha (P): phase offset in degrees.
- Ampl (P): amplitude. The waveform swings from -Ampl/2 to +Ampl/2.
  Random needs Ampl greater than 0.
- 0-Pu (P): zero point, a constant added to the output.
- P (arrow up) (P): pause at the top of the wave, same units as Spd;
  0 = no pause.
- P (arrow down) (P): pause at the bottom of the wave; 0 = no pause.

P boxes: each value marked (P) has a P (proportional) box. When it is
ticked, the value is multiplied by the LFA or LFB Prop. percentage set in
[GEN](#gen) (VAR_PROP_LFA / VAR_PROP_LFB, standard 100) and divided by
100. At 50 % a ticked Ampl swings half as far; at 200 % a ticked pause
lasts twice as long. An unticked value is used as entered, and at 100 %
ticking makes no difference. Known bug: for Spd the percentage is rounded
down to a whole multiple of 100 first, so 100-199 % act as 100 % and
anything below 100 % stops the LFO.

Signal patch rows (columns Signal 0-8). Clicking a cell opens a popup to
choose LFO 1-12 or "0 - Aus - 0" (off). Several LFOs in a row are added:

- Vol: published as VAR_LFA_VOLUME0 / VAR_LFB_VOLUME0 + signal only; it
  does not change the signal.
- Zoom: when set, the coordinates are multiplied by value / 127 (127 =
  100 percent). Published as VAR_LFx_ZOOM0 + signal.
- L->R, U->O, H->V: added to X (left-right), Y (down-up) and Z (back-front),
  clipped to plus or minus 63.
- MTR Pos: published as VAR_LFx_MTR_POS0 + signal; MTR adds it to its
  position.
- MTR Spd: sent to VAR_MTR_ACC0 + signal (speed percent of MTR), by LFA
  only.
- V+Z: published as VAR_LFx_VORZUR0 + signal (forward/back read position).

Pan rows (one LFO per cell, its value is used directly):

- PanBr, PanPos for the pairs "12 34 56 78" (signals 1-2, 3-4, 5-6, 7-8):
  width in percent (100 = unchanged, 0 = both signals at one point) and
  position (shifts the pair by this percent of its distance).
- QuadBr, QuadPos for "1234 5678": the same for the pairs 1/3 and 2/4, and
  5/7 and 6/8.

Other fields:

- Ctrl-Out Port: and Ch:: not used (controller output is disabled).
- LFO-Nr, -, +, Store, Recall, OK, Abbruch, Hilfe: as in all setup
  windows. Standard loads setup 0 (all LFOs STOP).

Each instance receives VAR_LFx_ON1 + n (on/off), VAR_LFx_ACC1 + n (speed in
percent, 100 after reset), VAR_LFx_UMK (reverse), VAR_LFx_PAUSE, the
setup number and VAR_PROP_LFx (percent for the P boxes). It publishes the
current phase of each LFO as VAR_LFx1 + n, plus the patch values above.

Related: [MAN](#man), [KOO](#koo), [MTR](#mtr).

## SPG - Rotation

SPG is a rotation module in the movement processing chain. Configure its
setup and use MAN to decide when it participates. Open the "SPG-Setups"
window (dialog "SPG Grad") with Calc > SPG Grad-Drehung (Alt+R). For
each signal (rows 0-8) SPG turns the point around the centre of the
room and keeps its distance. The module keeps 1000 setups; the setup
number is sent and received as VAR_SET_SPG. RTM3 .EXP files can be imported.

Setup fields (one row per signal, 4-digit values with P boxes):

- Achsen-Drehung, Y: rotation in degrees around the vertical Y axis
  (turns the point left or right around the listener).
- Ebenen-Drehung Winkel in °, XZ: elevation in degrees, raises or lowers
  the point against the horizontal XZ plane.
- Achsen-Drehung X and Z, Ebenen-Drehung XY and YZ: not used.
- P boxes: when ticked, the angle is multiplied by the SPG Prop.
  percentage set in [GEN](#gen) (VAR_PROP_SPG, standard 100) and divided
  by 100; unticked, it is used as entered. Only the Y and XZ boxes have
  an effect.
- SPG-Nr, -, +, Standard, Store, Recall, OK, Abbruch, Hilfe: as in all
  setup windows. Standard (setup 0) is all zero (no rotation).

A signal is changed only when its Y rotation or XZ angle is not 0.

Related: [MAN](#man), [SPO](#spo), [SPS](#sps).

## SPO - Offsets

SPO applies offsets in the movement processing chain. Its setup is selected
through the standard module setup dialog. Open the "SPO-Setups" window with
Calc > SPO Offsets (Alt+O). For each signal (rows 0-8) SPO adds a fixed
shift to the X, Y and Z coordinates. The module keeps 1000 setups; the
setup number is sent and received as VAR_SET_SPO.

Setup fields (one row per signal):

- X, Y, Z: offset added to the coordinate (4 digits). The result is
  clipped to the room limits.
- P boxes: when ticked, the offset is multiplied by the SPO Prop.
  percentage set in [GEN](#gen) (VAR_PROP_SPO, standard 100) and divided
  by 100; unticked, it is used as entered. At 50 % a ticked offset of 20
  shifts by 10.
- Lernen (learn): not used.
- SPO-Nr, -, +, Standard, Store, Recall, OK, Abbruch, Hilfe: as in all
  setup windows. Standard (setup 0) is all zero (no shift).

Related: [MAN](#man), [SPG](#spg), [SPS](#sps).

## SPS - Mirroring

SPS provides mirroring in the movement processing chain. Configure it in
its setup dialog and select its processing position in MAN. Open the
"SPS-Setups" window with Calc > SPS Spiegelungen (Alt+S). For each signal
(rows 0-8) SPS can mirror and swap the coordinates. The module keeps 1000
setups; the setup number is sent and received as VAR_SET_SPS. RTM3 .EXP
files can be imported.

Setup fields (one row per signal):

- Spieg X, Y, Z: mirror the coordinate (change its sign).
- Tausch XY, XZ, YZ: swap two coordinates. Swaps are done after
  mirroring, in the order XY, XZ, YZ.
- Setup, - and +: the same row as one number 0-63 (1 = mirror X, 2 =
  mirror Y, 4 = mirror Z, 8 = swap XY, 16 = swap XZ, 32 = swap YZ, added
  together). Typing a number or using - and + (wraps around) sets the
  boxes.
- SPS-Nr, -, +, Standard, Store, Recall, OK, Abbruch, Hilfe: as in all
  setup windows. Standard (setup 0) is all off.

VAR_PROP_SPS is received but not used.

Related: [MAN](#man), [SPG](#spg), [SPO](#spo).

## SYN - Synchronization

SYN provides synchronization controls for MIDI Time Code (MTC). Open it
with Control > SYN Synchron (Alt+Q). SYN has a single setup and one
window ("SYN Synchronisation"). TRA exposes the related sync-input and
sync-output switches and lock status; PUF can follow transport playback.

Setup fields:

- MTC-In, Input: MIDI input port for MTC (3 digits). The value is only
  passed to the MIDI kernel's sync-mode call, which does nothing in the
  internal MIDI kernel, so it has no effect. It is not shown again when
  the dialog is reopened.
- Alle Inp.: accept sync on any input. Like Input it has no effect.
- MTC-In, Frames 24 / 25 / 30 / 30df: display only, not selectable.
  Shows the frame rate of the received MTC (VAR_SYNC_IN_FRAMES, set by
  TRA).
- Start, Stop: time fields (hh:mm:ss:ms), sent as VAR_PUF_START and
  VAR_PUF_STOP. No module reads these variables: not used.
- Offset: time field, sent as VAR_PUF_OFFSET. TRA uses it as the offset
  for both received and sent MTC and also shows it in its offset field.
- MTC Out, Frames 24 / 25 / 30 / 30df: frame rate of the MTC sent by
  TRA (VAR_SYNC_OUT_FRAMES; 30df is 30 fps drop-frame). TRA starts with
  25 fps.
- Ports 1-4: MIDI output ports that receive the MTC quarter-frames
  (VAR_SYNC_OUT_PORTS, a bitmask). TRA starts with port 1. If no port is
  checked, no MTC is sent.
- Hilfe, Abbr., OK, Stand.: help, discard changes, apply the dialog,
  recall the standard setup.

Time fields: left click decreases and right click increases the clicked
part (hours, minutes, seconds, milliseconds); holding the button
repeats. Shift steps by 10, Control by 100, Alternate by one
quantization step. Double-click to type a value. The setup number is
sent as VAR_SET_SYN.

Related: [TRA](#tra), [PUF](#puf), [MAN](#man).

## PAR - Parameters

PAR provides a parameter field for module values: a window of live
switches for the LFO, MTR, PUF and MAE on/off parameters. Open it with
PUF-Mod > PAR Parameter-Feld (Alt+A). Each box shows the current value
of a system variable; clicking it toggles that variable directly, and
the box follows changes made elsewhere (for example from TRA keys).
There is no OK/Abbruch step. The setup number is sent as VAR_SET_PAR;
other setup values are not used.

The column header numbers the boxes: signals 0-8 for MTR, REC and PLAY,
and sources 1-12 for the LFO rows. "<->" marks the reverse column and
"->|" the pause column.

Setup fields:

- LFO 1: 12 boxes switch the LFA sources 1-12 on or off
  (VAR_LFA_ON1-12). Umk reverses the LFA direction (VAR_LFA_UMK); Paus
  stops all LFA movement (VAR_LFA_PAUSE).
- LFO 2: the same for LFB (VAR_LFB_ON1-12, VAR_LFB_UMK, VAR_LFB_PAUSE).
- MTR: signals 0-8 on or off (VAR_MTR_ON0-8; MTR pauses a signal that
  is off). Umk reverses MTR (VAR_MTR_UMK); Paus pauses MTR
  (VAR_MTR_PAUSE).
- REC: PUF record enable per signal 0-8 (VAR_PUF_REC_SIG0-8).
- PUF: the label has no function. Zeitl (slow motion) is disabled and
  its variable is not read by PUF: not used. Pause switches
  VAR_PUF_PAUSE (read by PUF and ED4).
- PLAY: PUF output per signal 0-8 (VAR_PUF_PLAY_SIG0-8; also used by
  CMO).
- MAE: SpIn and SpOu switch the MAE inner and outer limits
  (VAR_MAE_SPERRE_INNEN, VAR_MAE_SPERRE_AUSSEN). The radii are set in
  the MAE setup. The MAE label has no function.

TRA also offers keys for these switches: keypad 1-8 toggles PLAY for
signals 1-8; with Alternate it toggles REC, with Shift MTR on, with
Control LFO 1 sources 1-8. Control+u / Control+U toggle MTR / LFO 1
reverse, Control+p / Control+P toggle MTR / LFO 1 pause.

Related: [VAR](#var), [MAN](#man).

## SPC - Special dialogs

SPC is not a module. The resource spc_mod.rsh holds the general dialogs
used by all modules; their code is in realtspc.c, part of the standard
build. There is no menu entry or desktop icon for SPC.

Dialogs:

- ZAHL: number entry, used when you double-click a setup-number field.
  The window title names the value.
- ZEIT: time entry in the form HH:MM:SS:LLL (hours, minutes, seconds,
  milliseconds), used when you double-click a time field.
- AKTSTAT: progress window shown during longer actions such as module
  start-up or file import. It shows the action text, a 0%-100% bar, the
  elapsed time and the expected time (hh:mm:ss), and has an Abbruch
  button.
- SAVE: see [SPEICHERN](#speichern).
- LOGIN: see [LOGIN](#login).
- DPARAM (parameter entry with -/+ and a value range -1000 to +1000)
  and DTEXT (Texteingabe, text entry): present in the resource but not
  used by the code.

Related: [LOGIN](#login), [SPEICHERN](#speichern), [MAN](#man).

## SPD - Speed display

SPD ("Speed-Anzeige", version 0.01) is present in the source tree
(spd.c) but is not included in the standard build and is not listed in
the Makefile. It has no menu entry; the desktop resource contains a
disabled "SPD Speed" icon.

spd.c is an early copy of PAR and cannot be compiled as it stands: the
resource header lacks the check-box objects the code uses, and its
setup dialog is empty. It also sends VAR_SET_PAR instead of
VAR_SET_SPD. There are no setup fields to document.

Related: [PAR](#par), [VAR](#var).

## EFF - Effects device

EFF is the effects-device module, intended to control an external
effects unit. It is compiled in the standard build; its setup is
available through the module's normal setup dialog. Open it with
Output > EFF Effektgerät (Alt+E). EFF has 200 setups and up to 20
windows can be open.

Setup fields:

- EFF-Nr: setup number. Left click -1, right click +1; Alternate,
  Shift and Control each multiply the step by 10; double-click to type.
- Minus and plus buttons: previous / next setup.
- Store, Recall: store the edited setup under a number, or load one.
- Standard: recall setup 0.
- Abbruch: discard changes. OK: apply the setup.
- Help: not selectable in the resource.
- Gruppe, Port, Channel, Control, Stärke: show fixed text (31-32,
  Midi 1, 16, 1, 1). They cannot be edited and are not read by the
  code: not used. Clicking them only marks the setup as changed (*).

Note: EFF does not send any MIDI yet. Its only output is the setup
number, sent as VAR_SET_EFF.

Related: [MAN](#man), [VAR](#var).

## COI - Not implemented

COI is a menu placeholder. It has no compiled module implementation in
the standard build. The menu entry Input > COI Controller In and the
desktop icon stay disabled, and no module source exists.

MIDI controller input is handled by VAR. Incoming controllers become
the system variables Ctrl 0-127, and the standard VAR setup routes
controllers 0-31 to VAR 1-32.

Related: [COO](#coo), [VAR](#var).

## COO - Not implemented

COO (Controller Out) is the output counterpart of COI. Its menu entry
(Output > COO Controller Out) and desktop icon are disabled
placeholders, and no module source exists.

Controller output is currently provided by LFO, which has a controller
output port and channel, and by CMO, which sends MIDI.

Related: [COI](#coi), [LFO](#lfo), [CMO](#cmo).

## POW - Not in standard build

POW is present in the source tree but is not included in the standard
build. It is not available from the default menu: the entry Input >
POW Powerglove (Alt+W) and the desktop icon stay disabled. pow.c also
needs Power Glove driver headers that are not in the source tree.

POW (Powerglove driver, version 1.02) reads a Mattel Power Glove on a
serial port and sends its position as POW X, Y and Z (VAR_POWX/Y/Z). It
adds the glove position as an offset to all signals, limited by the
outer limit when that is switched on.

Setup fields (dialog "Powerglove-Setup", 500 setups):

- Achsen-Drehung Winkel in ° X / Y / Z: axis rotation angles, each with
  a P (proportional) box. Stored but not used in the calculation.
- Ebenen-Drehung Winkel in ° XY / XZ / YZ: plane rotation angles with
  P boxes. Stored but not used.
- Zoom (in %): zoom factor, standard 40. Stored but not used.
- Sperre aussen, an: outer limit and its on switch; standard on, with a
  radius of one third of the maximum. Positions are clipped to it. The
  switch is sent as VAR_POW_SPERRE_AUSSEN.
- Sperre innen, an: inner limit. Stored and sent as
  VAR_POW_SPERRE_INNEN but not used in the calculation.
- Port-Nr with - and +: serial port 1-4 (wraps), standard 3.
- POW-Nr, Store, Recall, Standard, OK, Abbruch, Hilfe: setup number and
  the usual setup buttons.

Glove keys: 1 switches deglitching on, 2 switches it off.

Related: [VAR](#var), [MAE](#mae).

## BIG - Not in standard build

BIG is present in the source tree but is not included in the standard
build. TRA and PUF retain synchronization controls for it.

BIG ("Big Sequencer") is a timeline window with locators that follows
TRA playback through VAR_BIG_PLAY (the BIG switch in TRA, variable "BIG
Sync"). It has no setup dialog and needs menu resources that are not in
the main resource. Its window menu has Info > Info anzeigen (Control+I),
Edit > Volume (Alt+O), BIG -> PUF (Alt+C) and PUF -> BIG (Alt+V), and
Anzeigen > Info (Alt+I), which shows or hides the info column. The Edit
items have no code behind them.

Related: [TRA](#tra), [PUF](#puf).

## LOGIN - Password dialog

Enter the requested username and password; Help explains the login
dialog. This is a general application dialog, not a movement module.

Setup fields:

- Username: user name, up to 8 characters.
- Passwort: password, up to 8 characters, not shown while typing.
- Löschen: clears both fields.
- OK: checks the entry. The check is provisional: the login is accepted
  when the username equals the password. After 3 failed tries the login
  fails.
- Abbruch: cancels; the login fails.
- Hilfe: shows this page.

Note: the call to the login dialog at program start is disabled in the
source, so the standard build never shows it.

Related: [SPC](#spc).

## SPEICHERN - Save dialog

The save dialog asks what to do with a changed setup file. It shows
"Die Datei <name> wurde geändert aber noch nicht gespeichert." (the file
was changed but not yet saved) and has the module name as window title.

Setup fields:

- Speichern: save the module's current setups to the file shown.
- Speichern unter ...: save under another filename chosen in the file
  selector.
- Abbruch: do not save.
- Hilfe: shows this page.

Note: in the current source no function opens this dialog. When a
module with unsaved internal setups is closed, a standard alert asks
whether to save instead. Datei > Speichern (Control+S) and Speichern
als... (Control+M) save the
top module's setups directly.

Related: [SPC](#spc), [MAN](#man).

## REALTIMER - Overview

Realtimer combines transport, sequencing, movement generators, MIDI and
visual displays. Start with TRA, PUF, MAN and the input/output modules.
Use the module links to find the corresponding controls.

Related: [TRA](#tra), [PUF](#puf), [MAN](#man), [CMI](#cmi), [CMO](#cmo).
