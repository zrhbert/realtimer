# tools

## Off-screen frame debugging

Realtimer selects EdDI bitmap drawing (`A`), native TT logical-screen
redirection (`B`), or direct drawing (`C`). Put a single `A`, `B` or `C` in
`FRAME.CFG` next to the guest program to force a method; unsupported methods
fall back to `C`. Automatic EdDI bitmap selection is available at all valid
depths if the bitmap probe passes. If direct fills fail, a raster-copy probe
can keep EdDI active on xVDI; if both fail, direct drawing is used.
Each process replaces `FRAME.LOG` beside the application, or in the current
directory when the application path is unknown. It records configuration
source and method, EdDI and native-screen probe results, the active global
method, and per-window bitmap fallbacks; log writes are flushed immediately.
The regression suite prints the selected method, VDI
dimensions/plane count, machine, native mode and probe result. The native
screen probe is disabled on ST, MiNT and MagiC and when VDI geometry differs
from TT hardware. NVDI 4.11 is available locally: pass `--nvdi DIR` to
`tools/test_regressions.py` with a directory containing `AUTO/NVDI.PRG`,
`ASSIGN.SYS`, `NVDI.INF` and `GEMSYS` drivers. The helper copies the matching
`NVDIDRV4.SYS` (colour) or `NVDIDRVH.SYS` (TT mono) as `SCREEN.SYS` because
the supplied `ASSIGN.SYS` references that name. It also copies the off-screen
`OFF*.NOD` drivers and fonts. Use `--tos /path/to/tos306us.img` to test TOS
3.06. NVDI 4.11 R7 was verified in TT colour and mono (EdDI method A);
plain EmuTOS 1.4 and TOS 3.06 select method B on native TT video. The
local xVDI archive targets the ATW800 card and is not installed for native TT.
Saved CMO instances open their exact window: CMO 1 uses system 1 and CMO 2
uses system 2. The manual Alt+Y shortcut still opens the next closed instance.
Classic GEM keeps the eight-window limit; MiNT, MagiC, N.AES/Geneva and
ARAnyM's NatFeat environment allow up to 32 Realtimer windows.

For interactive Hatari, use `--nvdi` to install the local package in an
isolated GEMDOS drive and start Realtimer there:

```sh
tools/hatari_control.py --machine tt --nvdi --vdi-width 800 --vdi-height 600 --vdi-planes 4
```

This selects 800x600/16 colours and detaches the saved SCSI disk to avoid
WDIALOG conflicts. The default drive is `build/hatari-nvdi`; it is ignored
by Git and retains setup changes between runs. `--nvdi DIR` selects another
package; `--nvdi-drive DIR` selects another drive. Without extended VDI,
`--nvdi` uses native TT monochrome unless `--color` is given.
Repeated launches repair missing or damaged font copies without overwriting
valid ones; macOS compressed destination files are replaced atomically.

## ShirazMCP — Hatari debugging in VS Code

The workspace's `.mcp.json` registers ShirazMCP for Copilot sessions in VS
Code. It expects the release build of ShirazMCP, a local Hatari build, and the
TT EmuTOS image at the paths in that file. The local Hatari build uses the
Atari ST Dev SDK's SDL and PNG frameworks; the SDK's own Hatari executable
did not enter the debugger correctly during testing. Adjust the absolute paths
if they are installed elsewhere. Do not use `${HOME}` in these paths: the
server's `HOME` is overridden to isolate Hatari's configuration, and MCP path
expansion can use that overridden value. In a trusted workspace, open **Chat: Open
Customizations > MCP Servers** to manage the server. Ask Copilot to use the
`shirazMcp` `status` tool to check the connection; before starting Hatari,
the state should be `stopped`.

The server stores its Hatari configuration, logs and screenshots in
`build/shiraz-mcp/`, separately from the user's normal Hatari configuration.
Only one ShirazMCP Hatari session should use this directory at a time.
Starting the server does not boot Realtimer: call `start` with an isolated
copy of a Realtimer drive, including its program, resources and setups. For
example, use `machine: "tt"`, `memsize_mb: 14`, `tt_ram_mb: 20`, `addr24: false`,
`cpu_level: 3`, `cpu_clock: 32`, `fpu: "68882"`, `monitor: "mono"`,
`gemdos_drive: "C"`, `harddrive` set to the copied drive, and
`auto_run: "realtim5.prg"`. Use a copy so that the emulated program cannot
change the working tree's setup files. Hatari may take time to reach the
application after `start` returns. Stop the MCP session when finished.

## aranym_run.py — run Realtimer in MacAranym

Builds Realtimer (unless `--no-build`), updates a FAT16 disk image and starts
MacAranym (ARAnyM 1.1.0 for macOS, found in `/Applications`) with EmuTOS and
a generated configuration. Everything lives in `build/aranym/`: `config`,
`drive_c.img` (64 MB, IDE0, boot drive C:), `aranym.log` (ARAnyM output,
including NatFeats `NF_STDERR`) and `midi-out.bin` (raw MIDI output). Your
own ARAnyM configuration in `~/Documents/aranym_files` is not changed.
MacAranym still keeps its NVRAM there.

    python3 tools/aranym_run.py              # make, sync, run
    python3 tools/aranym_run.py --no-build   # run the current realtim5.prg
    python3 tools/aranym_run.py --reset      # recreate the image
    python3 tools/aranym_run.py --sync-only  # update the image only

The sync only copies from the working tree to the image. It copies the
program and resources every time. It copies `SETUPS` and `INFOS` only when it
creates the image, so setups saved in the emulator survive later runs; use
`--reset` to discard them. `--prg` runs another program as
`C:\REALTIM5.PRG`. `--fast-ram` sets FastRAM in MB, `--emutos` selects a
different ROM, and `--app` selects a different MacAranym bundle.

`C:\EHYPVIEW\EHYPVIEW.PRG` is EHypView 2.18;
`C:\HELP\REALTIM5.HYP` is the module guide. The guide is also copied to
`C:\GEMSYS\GUIDES`. It is installed as `ST-GUIDE.ACC` by default so
single-tasking TOS can use it from Help. `--no-ehypview-accessory` opts out.
`--ehypview DIR`
selects a checkout or extracted EHypView release; otherwise the launcher
downloads v2.18. Quit ARAnyM before syncing its image.

Screen size: EmuTOS itself only offers 640×480 on ARAnyM. By default the
launcher therefore also installs fVDI with ARAnyM's NatFeat screen driver
(`AUTO\FVDI.PRG`, `GEMSYS\ARANYM.SYS` and a generated `FVDI.SYS`). The screen
then fills the Mac's usable screen area: the main display's size minus the
menu bar, the Dock and the window title bar, rounded down to multiples of 16.
The window opens at the top left. Use `--screen 1600x1000` for a fixed size
or `--screen vga` for EmuTOS's 640×480 mono mode without fVDI. The driver
has no monochrome mode, so the large screen uses 256 colours. The fVDI files
are copied from `--drivers` (default `~/Documents/aranym_files/drive_c`,
which has `auto/fvdi.prg` and `gemsys/aranym.sys`); without them the
launcher falls back to 640×480.

Refresh rate: ARAnyM's VBL is fixed at 50 Hz, and it repaints the host window
(including the fVDI screen) every `VidelRefresh` VBLs. ARAnyM's default of
2 gives 25 Hz; the launcher sets 1 (50 Hz, the maximum). `--refresh N`
chooses another divider, e.g. `--refresh 2` to save host CPU.

Running from the workspace: with `--hostfs`, Realtimer runs from the working
tree instead of from a copy, like the GEMDOS drive under Hatari:

    python3 tools/aranym_run.py --hostfs

EmuTOS cannot read host folders itself, so the image remains the boot drive
C:. It gets BetaDOS and ARAnyM's `hostfs.dos` in `AUTO` (also from
`--drivers`) and an `AUTO\BDCONFIG.SYS` that mounts ARAnyM's `[HOSTFS] H`
(the workspace) as drive H:. The desktop then starts `H:\REALTIM5.PRG`. A new
build is used at the next start without syncing, and `--prg` must name a
file inside the workspace. Realtimer keeps its setup files open for writing
and saves to `SETUPS` and `INFOS` in the working tree. Only the clipboard
(`C:\CLIPBRD`) stays on the image. Without `--hostfs`, the launcher removes
BetaDOS from the image again.

Notes:

- `[IDE0] ByteSwap = Yes` is needed for this PC-format image. With `No`,
  ARAnyM emulates the Falcon's byte-swapped IDE bus. EmuTOS then mounts the
  drive, but cannot read files from it.
- The EmuTOS AES only searches the first 300 bytes of `EMUDESK.INF` for the
  autorun line, so the launcher puts `#Z 01 C:\REALTIM5.PRG@` first.
- ARAnyM does not implement MFP Timer A. Under ARAnyM (`_MCH` = Falcon
  emulator) the MIDI kernel uses a 1 kHz Timer C clock instead, and calls
  the TOS 200 Hz handler on every fifth tick.
- There is no MIDI input. MIDI output goes to `midi-out.bin`.
- Cmd+Q quits, Cmd+, opens the setup, and Shift+Cmd+M releases the mouse.

## PUF timeline prototype

Open the PUF window to inspect its buffer. Each track shows its signal number,
a wireframe position preview, X/Y/Z/V values and four value curves. Signal 0 is
the lead position. The ruler is in minutes, seconds and milliseconds; samples
are spaced 125 ms apart. Each value lane uses 16 plotted rows for the normal
coordinate range (-63 to 63) or volume range (0 to 127). During recording the
cube and numerical values show the most recently recorded sample. The numerical
values use the native small system font when available to avoid overlap.
Changed cube positions use incremental crosshair redraws; the wireframe is
redrawn only when the preview itself needs a full redraw.
KOO and PUF use native-font text display objects with dirty-value updates.
PUF supplies explicit buffer values rather than KOO's variables, and its
objects clear padded cells so changed text does not redraw the window. During
playback the cursor uses XOR; only recording or a page change redraws a
timeline strip. Recording at the same position does not repaint it. AES
redraws preserve the outer window-rectangle iterator so overlapping windows
cannot leave exposed portions of PUF stale. Partial redraws format only ruler
labels that intersect the exposed area.
In the PUF setup, Anzeige 0–8 hides or shows individual signal tracks; hidden
tracks are omitted from the display and from track-range deletion; ruler
selection still applies to all signals. The x/y/z/v
checkboxes control their numerical text only; the curves remain visible.
Größe B sets pixels per sample (1–16), and H sets pixels per value lane
(18–64; larger system fonts may require a higher minimum). The `+` / `-`
keys update B as well.

Use the window sliders to scroll, and `+` / `-` to zoom horizontally; the
current pixels per sample appear above the position previews. The
signal number, cube and values remain fixed during horizontal scrolling.
During playback the view follows the play position by pages, including after
manual scrolling away from it. The buffer has no recorded-length marker, so
the display includes unrecorded capacity. Drag horizontally in a signal track
to select samples, or vertically across tracks to select several signals.
Drag from the ruler to select all signals. Delete removes the selected time
and shifts later samples earlier for the selected signals; the vacated tail
is cleared. Escape clears the selection. Editing is available while stopped.
The Commands menu also offers deletion from the current position or of all
samples; these commands affect all signals.

## scsi2pi_image.py — bootable disk image for a real Atari

Builds Realtimer (unless `--no-build`) and writes `build/scsi2pi/realtimer.hds`,
a 50 MB SCSI hard disk image that boots with HDDRIVER, for SCSI2Pi (or any
other SCSI/ACSI emulator that takes raw images). It needs your HDDRIVER
distribution, by default `../GEMDOS_Disks/INST/hddr1302` (`--hddriver`).

    python3 tools/scsi2pi_image.py               # make, write the image
    python3 tools/scsi2pi_image.py --no-build    # use the current realtim5.prg
    python3 tools/scsi2pi_image.py --size 100    # 8 to 512 MB

The image extends HDDRIVER's own bootable `hddr*_scsi.img`: its root sector
with the boot loader and the partition's boot code are kept, and only the
sizes and BPBs are changed. Like that image it is TOS/Windows-compatible: the
single FAT16 partition C: has a DOS boot sector (sector 32, 512-byte sectors)
for macOS and an Atari boot sector (sector 33) that describes the same file
system with the larger logical sectors TOS needs above 32 MB (1 KB at 50 MB).
The script mounts the DOS view on the Mac to copy the files:

- `HDDRIVER.SYS` (the distribution's `AUTO\HDDRIVER.PRG`) and the HDDRIVER
  tools in `C:\HDDR1302`, e.g. `HDDRUTIL.APP` to configure the driver.
- `C:\REALTIM5\`: `REALTIM5.PRG` (the TT build, `--prg` for another one),
  the resources, `realtim5.err`, `INTRFACE.INF`, `SETUPS`, `INFOS` and an
  empty `CLIPBRD`.

Nothing is started automatically; open `C:\REALTIM5\REALTIM5.PRG` from the
desktop. The image can also be mounted on the Mac (`hdiutil attach -imagekey
diskimage-class=CRawDiskImage realtimer.hds`) to exchange files. Booting it
was tested in Hatari as a TT with TOS 3.06 (`--scsi 0=realtimer.hds`).

On SCSI2Pi, copy the image to the Pi's image folder and attach it as a hard
disk, e.g. `s2p -i 0 realtimer.hds`; the `.hds` extension selects a SCSI hard
disk. On a TT or Falcon the NVRAM boot preference should be TOS. HDDRIVER is
commercial software: the image contains your copy, so do not share it.

## hatari_control.py — drive Realtimer in Hatari without touching its window

An optional debugging aid. It launches Hatari the same way the VS Code
tasks do (workspace mounted as drive C:, `realtim5.prg` auto-started,
EmuTOS, mono, fast-forward) and keeps Hatari's *control socket* open, so
the running emulator can be fed simulated key presses and mouse buttons,
asked for screenshots, paused, or handed debugger commands. Useful for
reproducing a problem step by step, for before/after screenshots of a
fix, and for quick smoke tests after a build.

Requirements: Python 3 (no extra packages) and the Hatari bundled with the
*Atari ST Dev* VS Code extension. Nothing has to be installed in the
emulated system.

`make help-docs` checks the Markdown-derived ST-Guide source and compiled
hypertext in `HELP/`. `make test-color` runs the TT regressions in colour
mode; `tools/bench.py --color --open cmo a3d` profiles colour drawing.

### Running it

```sh
tools/hatari_control.py                                   # interactive prompt
tools/hatari_control.py --script tools/smoke.hatari       # scripted session
tools/hatari_control.py -c "wait 20; screenshot a; key F8; wait 2; screenshot b; quit"
tools/hatari_control.py --machine tt --color              # TT medium, 640x480/16 colours (VGA monitor)
tools/hatari_control.py --machine tt --vdi-width 896 --vdi-height 672 --vdi-planes 4
tools/hatari_control.py --prg rt5run.prg --no-fast        # stripped PRG, normal speed
```

`--machine tt --color` selects the native TT medium resolution (640x480,
16 colours). For a larger extended VDI screen, use `--vdi` alone for
896x672/4 planes, or set `--vdi-width`, `--vdi-height` and `--vdi-planes`
explicitly. Any of those options enables VDI; widths are 321-2048 and
heights 201-1280. Hatari limits the framebuffer to 300 KB: 1280x960 is
available with 2 planes (4 colours), not 4 planes (16 colours). For 16
colours use 896x672 or smaller. The raw `--hatari-opts` form remains supported.
Extended VDI also detaches the saved SCSI boot disk by default to avoid
WDIALOG/NVDI startup conflicts; use `--hatari-opts '--scsi 0=path.img'`
only if you explicitly want that disk.

To read module help directly, open `HELP/REALTIM5.HYP` in EHypView.
For Hatari, use `--ehypview` to install EHypView in the workspace, then
start `C:\EHYPVIEW\EHYPVIEW.PRG`. It also installs `ST-GUIDE.ACC` in the
workspace root; if Hatari boots from a different disk, copy the accessory
to that boot disk's root. The workspace is the GEMDOS C: drive when launched with
`--hatari-opts '--gemdos-drive C --scsi 0=none'`; the file is then
`C:\HELP\REALTIM5.HYP`. In ARAnyM it is synced to `C:\HELP\REALTIM5.HYP`;
with `--hostfs` it is `H:\HELP\REALTIM5.HYP`. The module Help buttons send
the matching node to EHypView when it is running, as a separate argument
after the file path: `C:\HELP\REALTIM5.HYP LFO`.

From VS Code: task **Hatari: control session** (builds first, then opens
the prompt in the terminal) or **Hatari: smoke test** (runs
`tools/smoke.hatari`).

Screenshots land in `build/hatari-shots/`, Hatari's own output in
`build/hatari.log`; both are ignored by git.

### Commands

| Command | Effect |
|---|---|
| `wait SECONDS` | pause the script; the emulation keeps running |
| `screenshot [NAME]` | PNG of the emulated screen, optionally renamed to `NAME.png` |
| `key NAME ...` | press and release keys, e.g. `key F8`, `key ctrl+c`, `key shift+F1 Return` |
| `keydown NAME`, `keyup NAME` | hold / release a key |
| `type TEXT` | type text; upper case and US punctuation get Shift automatically |
| `doubleclick` | left double click at the current pointer position |
| `rightclick`, `rightdown`, `rightup` | right mouse button |
| `debug COMMAND` | Hatari debugger command, output goes to the log (`debug r`, `debug m $1000`) |
| `shortcut NAME` | Hatari shortcut: `screenshot`, `warmreset`, `coldreset`, `mousegrab`, `quit`, ... |
| `option ARGS` | change Hatari command line options at run time |
| `stop`, `cont` | freeze / resume the emulation |
| `raw LINE` | send a line verbatim to the control socket |
| `log [N]` | show the last N lines of Hatari's output |
| `help` | command list and all key names |
| `quit` | quit Hatari (no confirmation) and end the session |

Key names are the ST key cap names: letters, digits, `F1`..`F10`,
`Return`, `Esc`, `Tab`, `Space`, `Backspace`, `Delete`, `Insert`, `Home`,
`Undo`, `Help`, `Up`/`Down`/`Left`/`Right`, `kp0`..`kp9`, `kpenter`, and
the modifiers `shift`, `ctrl`, `alt`. A bare number is taken as a raw ST
scancode (`key 28` is Return). Positions follow the US layout of the
bundled `etos512us.img`. The default for both ST and TT is now the local
EmuTOS 1.4 1024k image; use `--tos` to override it.

### Driving the transport

The transport bar buttons need the mouse, so the TRA window also reacts
to **Ctrl+Space** (play / stop) and **Ctrl+R** (record on / off), which
the tool can send: `key ctrl+space`. The internal MIDI kernel supplies the
playback clock; a resident MidiShare program is not required.
MIDI quarter-frame messages are passed through, and timed notes emit a Note
Off at the end of their duration.

The transport's **C** shortcut toggles the Atari speaker click. It sounds
while playing in 4/4, with a higher first beat. Edit **120 BPM** at the
right end of the transport (20–300 BPM); double-click opens the numeric
dialog. The default
is 120; TRA and synchronized PUF playback share the same tempo. The PUF
timeline keeps its nominal 125 ms sample grid and scales playback time.
The transport keeps the minimum width needed by its controls; only its
position is restored from saved window geometry.
The click uses
the system PSG sound sequence, so it can interrupt other PSG sounds. Modal
dialogs that stop timer events pause the click; missed beats are not replayed.

Setup dialogs remember their own positions separately from their module windows.
Startup progress stays in one window and reports completion across modules
from 0 to 100%. Elapsed and estimated remaining time update only when the
displayed second changes; unchanged status text and percentage do not redraw.

### ED4 4D editor

Open **Output > ED4 4D Editor** (Ctrl+J). **Event > Neu** or Insert creates a
sound object at the current transport position. **Löschen** or Delete removes
the latest object at or before that position; **Alle löschen** or Ctrl+Delete
clears the cue list. **Edit** (Ctrl+E) opens the sound-object property editor:
cue/entry/exit time, X/Y/Z speed, volume, CMI inputs and offsets, and MIDI
key/channel/velocity/port. **Apply** saves without closing; **Undo** restores
the last applied values without closing. The closer asks whether to apply,
discard or keep editing if there are pending changes.
Previous/Next navigate objects, Insert duplicates the selected object, Delete
removes it, and First selects the first object. The editor shows a stable
cue ID. Learn and Help are disabled.
Playback updates pause while the property editor is open. The EC4 cue-list API
remains compatible and returns the header sentinel as its first event.
**Output > EC4 4D Cue-List** (Alt+Z) opens a separate list of ED4 cues.
Click a cue to edit it in the shared ED4 property editor; cue changes
refresh the list without periodically repainting unchanged rows. The list
is sorted by cue time and shows each cue's stable ID. The current editor
cue is highlighted. The editor's minus/plus, Store/Recall, First and Last
controls navigate or copy cues by ID; Store copies current values to the
indicated cue and Recall copies that cue into the current one.

ED4's setup dialog uses **Apply** to update the running settings without closing
and **Undo** to restore them; closing with pending edits asks whether to apply,
discard or keep editing. The **Input** radio group switches between MAE (the
default) and MAA; Apply activates the selected source and it is saved in the
setup preset. ED4 setup presets use `SETUPS/DEFAULT.ED4`.
The cue list is stored separately
in `SETUPS/ED4.CUE`, loaded at startup when present and saved on normal exit
or through the module's Save command. Cue and RAM-backed setup saves replace
the previous file only after writing successfully. MIDI output follows the configured CMI
ports/channels and transport synchronization follows the PUF/TRA toggle.
The V2 cue format stores stable IDs; existing V1 cue files are read and
assigned IDs automatically.
MAE is enabled at startup and supplies ED4's live X/Y/Z controls from its
configured serial mouse port.

### A3D top view

Open **Output > A3D Anzeige**, then select **Raumform > Draufsicht X/Z**.
The same view is available from the Raumform icon in the A3D setup dialog
and can be stored in a numbered setup. The plot shows X increasing to the
right and Z increasing upwards; the gauge to its right shows Y increasing
upwards. Signal 0 is the lead position. The setup's **Fadenk.** switches
select crosshairs, and **Linie** enables the markers for signals 1-8. In
**Modus**, Mono shows only individual markers; Stereo connects 1-2, 3-4,
5-6, and 7-8; Quadro and Okto connect 1-2-3-4 and 5-6-7-8. A disabled
**Linie** breaks the connection at that signal. Connections are drawn only
in the X/Z plot. The Y gauge still marks signals enabled by either switch.

**Optionen > Signalnummern** toggles the signal numbers in both areas for
the current A3D window. Coincident markers share a label, and very small
windows omit numbers automatically. **nur Innenraum** zooms by three and
clamps positions at the plot and gauge boundaries. Rotation and perspective
affect the 3D forms, not this fixed top view.

### CMO position overview

Open **Output > CMO 1 Cybermove Out** (Alt+Y) or **CMO 2 Cybermove Out**
(Alt+J) to open or top that instance; CMO 2 is created on first use if needed.
The CMO desktop icon still opens a closed instance or tops an open one.
Each window shows the 32 inputs of the selected system; use **Optionen > CM System 1/2**
to choose inputs 1-32 or 33-64. The first window defaults to System 1 and
the second to System 2; each title identifies its current input range.
The line below each cube shows volume; zero volume appears as a dot.
MIDI position updates are coalesced on the 100 ms window timer, displaying
the latest values. Ordinary updates redraw only changed display objects;
resizing, changing views, and resets still request an immediate full refresh.
The display follows the MIDI channel and port configured in CMI. If both
systems use the same channel and port, their events are indistinguishable
and appear in both views. A window opened during playback receives a fresh
position update on the next PUF tick. This refresh also resends the current
PUF positions to its connected MIDI outputs once.

KOO lists the current CMI assignment for signals 1-8, while playback uses
the assignments recorded in PUF. Signal 0 is the lead position and has no
CMI output. Select **Optionen > nur Innenraum** to toggle the zoomed-in view.
CMO resets its positions when the transport stops; KOO retains its last values.
On colour screens, CMO markers and volume bars, A3D markers and labels, and
KOO signal IDs share eight repeating identities. CMO inputs 1-8 and 33-40
map to A3D/KOO signals 1-8; signal 0 is neutral. The palette is not changed.
See [signal colours](../COLOR_PLAN.md) for the mapping and redraw strategy.

CMO is an overview only: the original ROM-port mixer output is disabled,
as are its master controls and unfinished preset actions. Numbered setups
require an existing CMO setup file; without one, the default setup is still
available but numbered setup operations report a missing file.

### Limits

Hatari's control socket cannot move the mouse pointer, only press buttons
where it is, so dialogs are best driven with keyboard shortcuts and
function keys. The `debug` command needs no special Hatari build, but
its output appears only in the log, not in the Hatari window.

### Checkbox and radio-button regression checks

`fix_objs()` converts resource `G_BOX` objects marked `CROSSED` to
`G_USERDEF`, including in GCC builds. The callbacks use the original
`USERIMG` checkbox and round radio-button bitmaps; `SELECTED` remains
the stored value. Do not replace this with drawing over AES-selected boxes:
that changes the artwork and draws outside AES's mouse-cursor protection.

In Hatari, open Settings with Ctrl+C and a module setup dialog with radio
buttons (for example A3D). Check box clicks, label clicks, Alt shortcuts,
and selecting another radio button. Click a box and move the pointer away:
there should be no stale pixels. Also check press-drag-release and redraw
after moving or uncovering the dialog. Repeat in monochrome and colour
modes to exercise both high- and low-height bitmaps.

### Setup-dialog refresh

Changing a setup redraws changed fields and combines adjacent dirty regions.
Fields sharing an enclosing box repaint it once; covered child draws are
skipped, preserving overlapping borders and backgrounds without repeated
paints. Changes to the object tree's layout fall back to a full redraw.

### Module help

Bundled module help opens in EHypView/ST-Guide when available. Other help
keywords fall back to the optional PC_HELP accessory; without it, a help
request displays one unavailable-help message. The bundled module help
trees contain placeholder text and are not used as a fallback.

## Regression tests

Module setup dialogs now use **Apply** to apply settings without closing and
**Undo** to restore the active settings without closing. Closing with unapplied
changes offers **Apply and close**, **Discard** and **Keep editing**; this also
applies when quitting. The warning compares active and edited settings and
tracks editable text independently of the stored-preset modified flag.
External setup files are created from the module's standard preset when first
stored or recalled if no default file exists; Store/Recall and Save/Load use
the same open file handle.

Run `make test` to build and execute the
variable-dispatch, synchronized PUF position, transport-click, A3D view
selection and redraw, CMI and LFO setup, CMO routing, 3D projection,
initialization-window lifetime, help-dispatch/message, and MIDI timer
keyboard-interrupt checks in a headless Hatari ST. The timer check requests
an IKBD clock response during a scheduled callback and verifies that the
reply arrives before it ends.
CMO checks cover redraw coalescing, urgent redraws, and updates received
while a redraw is in progress. Setup checks cover changed and unchanged
fields, adjacent regions, button release, and layout-change fallback.
The tests need Python 3, Hatari, and the local EmuTOS 1.4 1024k image; set
`ATARIST_TOOLS` if the SDK cannot be found automatically.

The Makefile uses `/opt/cross-mint` when installed, otherwise the compiler in
the Atari ST Dev extension through `~/.atari-sdk`. `tools/atari_sdk_link.sh`
points that per-machine link at the installed SDK matching the Mac's CPU (x64
on Intel, arm64 on Apple Silicon), so the iCloud-shared checkout builds on
both. Pass `TOOLCHAIN=/path/to/cross-mint` to use another compiler.

Run `make test-tt` to run the same regressions
with the TT build and test floating-point state across MIDI timer interrupts.

## bench.py — TT performance benchmark with CPU profile

`tools/bench.py [TAG]` runs the fixed benchmark scenario (record + play
for a 4200-VBL window, ~59 s, on an emulated TT at normal speed) with
Hatari's cycle-exact CPU profiler, and prints the top functions by
exclusive cycles (program, EmuTOS ROM and other-RAM shares separated).
Use `--open a3d cmo puf ed4` to include those module windows before measurement.
The report also prints PUF timeline callbacks/s and shared display-object
callbacks/s when those functions execute in the measured window.
Use `--nvdi` to clone the saved Hatari SCSI boot disk (which installs NVDI)
and mount an isolated copy of the program and its saved GEN setup/window
layout as G:. This matches the interactive Hatari configuration instead of
forcing GEMDOS to C: or detaching SCSI, and does not lock the original disk
while an interactive session is running. The copy cannot write to the checkout.
Hatari explicitly autostarts `G:\REALTIM5.PRG`, avoiding the saved disk's
unrelated `C:\REALTIM5.PRG` startup alert. A saved layout above the
eight-window limit is acknowledged automatically before measurement.
Results land in `build/bench-TAG.log` and `build/profile-TAG.txt`.
Compare two runs by tag to judge an optimization. See the module
docstring for the Hatari quirks the script works around. Set
`BENCH_VBL_WINDOW=1000` for a shorter roughly 14-second comparison.
