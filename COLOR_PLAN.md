# Signal colours

## Goal

Give Realtimer signal displays colours similar to Cybermove: eight repeating
colours based on signal identity, consistent across graphics modes and
displays. This is not a redesign of GEM dialogs and menus.

## Mapping

| Identity | CMO system 1 | CMO system 2 | A3D / KOO |
| --- | --- | --- | --- |
| Guide | none | none | signal 0, black |
| 1 | input 1 | input 33 | signal 1 |
| 2 | input 2 | input 34 | signal 2 |
| 3 | input 3 | input 35 | signal 3 |
| 4 | input 4 | input 36 | signal 4 |
| 5 | input 5 | input 37 | signal 5 |
| 6 | input 6 | input 38 | signal 6 |
| 7 | input 7 | input 39 | signal 7 |
| 8 | input 8 | input 40 | signal 8 |

The eight identities repeat: CMO input `n` uses `(n - 1) % 8`.
CMO's two systems therefore repeat the same palette; cube grouping and
graphic mode do not change it. A3D and KOO display PUF variables and
not necessarily the same MIDI source as CMO, so their mapping is by local
signal identity, not by incoming MIDI port/channel.

CMO uses coloured signal markers and volume bars; connecting lines remain
neutral. Only CMI inputs assigned to enabled PUF output signals are
highlighted in CMO; unassigned inputs stay black. If several PUF signals
share an input, the lowest local signal determines its colour. A3D uses
coloured markers, top-view labels and gauges; KOO colours
its signal ID. Overlapping 3D markers use a small offset cluster. The existing
VDI palette is queried, not changed: the nearest available entry is selected
for each hue; limited palettes repeat colours and monochrome stays black.

Colour redraws clear and repaint the affected work rectangle in replace
mode, rather than XOR-erasing old coloured pixels. The existing AES clipping
and rectangle-list paths are retained; monochrome retains the original XOR
path. Unchanged positions and volumes skip incremental colour redraws.

## Validation

- Check colour identity across CMO modes, cube groupings and both systems.
- Exercise movement, overlapping signals and windows, clipping, exposure,
  resizing and repeated redraws; check for trails and corrupted graphics.
- Test monochrome and colour modes, including limited palettes.
- Run `make test`, `make test-tt` and `make test-color`. The colour target
  exercises TT 16-colour mode and the existing CMO/A3D redraw and clipping
  regressions; the ST and TT mono targets retain XOR rendering.
- `python3 tools/bench.py issue19-color-vga --color --open cmo a3d` measures a
  4,200-VBL TT colour window with both displays open. The selected function
  report includes CMO MIDI handling and display redraws.
- Physical TT hardware was not available in this session; MIDI latency and
  redraw cost on real hardware remain unverified.

Measured in Hatari (TT VGA, 640x480/16 colours, EmuTOS, 4,200 VBLs)
against the same build in TT monochrome (1280x960): 68.84 versus 57.67
seconds of attributed CPU time; the colour VBL rate is lower. Program
cycles were 956,361,984 versus 822,331,328 (+16.3% for the longer window,
about -2.6% after normalizing to time). `DrawSpace` rose from 615,240 to
4,067,648 cycles (about 5.5x per second); `update_dispobjs` rose from
8,470,556 to 21,079,560 (about 2.1x per second). `VolSpace` fell from
561,460 to 399,096 (about -40% per second). `receive_evts_cmo`,
`MidiTask` and `MidiSendIm` were within 0.3% per second of monochrome.
These are CPU attribution figures, not end-to-end MIDI latency.
