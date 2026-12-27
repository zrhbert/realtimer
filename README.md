# Realtimer

Realtimer is a GEM application for generating, recording and controlling
three-dimensional movement in real time on Atari systems. It combines a
transport, a sequencer, position generators, MIDI routing and several visual
views. The project is developed for the Atari TT (68030/68882), with a plain
68000 ST build also available.

## Intended use

Use Realtimer to create and rehearse movement for sound spatialization or
other MIDI-controlled systems. The transport and PUF sequencer coordinate
playback and recording; MAN determines which input, calculation and output
modules run. CMI and CMO handle the Cybermove MIDI mapping, while A3D, KOO
and EC4 provide different views of positions and cue data.

## Module help

[Module documentation](docs/modules.md) is available as Markdown and as an
interactive [ST-Guide hypertext](HELP/REALTIM5.HYP). Run EHypView
to open a module's help page from its Help button or the Help menu. The
ARAnyM launcher installs it as `ST-GUIDE.ACC` for single-tasking TOS; use
`--ehypview` with the Hatari launcher to install it in the GEMDOS workspace.
Module requests send `REALTIM5.HYP` followed by a separate node name (for
example `REALTIM5.HYP LFO`). The plain
[ST-Guide source](HELP/REALTIM5.STG) is generated alongside the binary.
Regenerate both with `python3 tools/build_help.py`; check them with `make help-docs`.

## Flicker-free displays

A3D, CMO and PUF use an EdDI bitmap when available and a test fill reaches it,
including in 8-bit and higher colour modes. If ordinary fills fail, a second
probe checks whether raster copies can paint the bitmap; xVDI can then keep
using off-screen drawing. If both probes fail, they use direct drawing.
Without EdDI, they try a probed logical-screen buffer on native TT video and
otherwise fall back to direct drawing.
To force a method, put `A`, `B` or `C` in `FRAME.CFG` beside the program
(or set `RTM_FRAME` if the host supplies an environment). The file is
ignored by Git. `A` explicitly requests EdDI; `B` requires native TT video
and a successful redirection probe; `C` explicitly uses direct drawing.
Unavailable methods and EdDI bitmaps with invalid geometry fall back to `C`.
Each run writes `FRAME.LOG` beside the application (or in the current directory
if no application path is known). It records the requested/default method and
its source, probe results, and the active method, plus any window-specific
fallbacks. The next run replaces the log.

## Modules

| Module | Basic function |
| --- | --- |
| TRA | Transport, locators, recording, cycle, metronome and tempo |
| PUF | Position buffer/sequencer with an editable timeline |
| MAN | Module manager and processing order |
| VAR | Shared system variables and MIDI/controller mappings |
| GEN / GMI | Numbered general setups / compact setup controls |
| CMI | Cybermove MIDI inputs and signal/channel/port assignment |
| CMO | Cybermove MIDI output and position/volume overview |
| KOO | Numeric coordinates, signal assignments and related values |
| A3D | 3D position display, including an X/Z top view |
| ED4 | 4D sound-object editor and cue playback |
| EC4 | Cue-list view; opens a selected cue in ED4 |
| MAA / MAE | Atari mouse / external serial mouse input |
| MTR | Multi-rotation movement generator |
| LFO | Oscillator movement generators |
| SPG / SPO / SPS | Rotation, offsets and mirroring |
| SYN | Synchronization controls |
| PAR | Parameter field |
| EFF | Effects-device module |

The menu also contains placeholders for unimplemented modules. For example,
COI is not implemented, and POW/BIG are not included in the standard build.
ED4 and EC4 share cue data; EC4 is a separate list view, not an independent
sequencer. ED4 objects are snapshots of the preset position, speed and
volume, not recorded movements; Z is computed from speed and cue time. See
[ED4 sound objects](docs/modules.md#ed4obj---ed4-sound-objects).

## Running and building

On macOS, use the Atari ST Dev SDK. The default build targets the TT and
uses native 68882 floating-point instructions:

```sh
make
make st
make test
make test-tt
```

The build creates `realtim5.prg`; `make st` creates `rt5st.prg`.
The default Hatari tools use EmuTOS 1.4. For an interactive Hatari session:

```sh
python3 tools/hatari_control.py --keep-open
```

To run in MacAranym, see [the emulator tooling](tools/README.md). It also
documents isolated SCSI/NVDI benchmarking, PUF editing, ED4, A3D and CMO.

## Performance considerations

- The TT build is faster than the plain ST build; use `make st` when
  targeting a machine without the 68882.
- Use NVDI or xVDI for representative drawing performance; EmuTOS drawing
  costs are not representative of the target setup.
- The benchmark supports A3D/CMO windows and an isolated clone of the saved
  NVDI SCSI boot disk. See [bench.py](tools/README.md#benchpy--tt-performance-benchmark-with-cpu-profile).
- PUF's timeline uses a nominal 125 ms sample grid. The transport tempo
  scales playback time; it does not change the stored sample positions.
- `INFOS` and setup-dialog `.SIF` files are runtime data and are ignored
  by Git. `SETUPS` contains module presets and ED4 cue data.
