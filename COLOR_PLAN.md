# Signal colour plan

## Goal

Give Realtimer signal displays colours similar to Cybermove: eight repeating
colours based on signal identity, consistent across graphics modes and
displays. This is not a redesign of GEM dialogs and menus.

## Approach

1. Start with CMO. Add coloured signal markers and volume bars while keeping
   connecting lines neutral. Track each signal's index within its system
   independently of its position in a cube, so its colour stays stable
   across graphics modes and both systems.
2. Adapt the display-object drawing in `src/dispobj.c` for reliable colour
   updates. The current 3D and top-view paths use XOR to erase old graphics;
   investigate a colour-safe redraw strategy that handles overlaps, clipping,
   window exposure and resizing without leaving trails.
3. Extend the scheme to A3D and KOO. Determine and document how their local
   signal numbers correspond to CMO's MIDI inputs before sharing colours;
   these modules do not necessarily display the same data source.
4. Detect the available display colours and approximate Cybermove's hues
   using existing VDI palette entries. Avoid changing the system-wide palette.
   Preserve the existing monochrome rendering on monochrome displays.

## Validation

- Check colour identity across CMO modes, cube groupings and both systems.
- Exercise movement, overlapping signals and windows, clipping, exposure,
  resizing and repeated redraws; check for trails and corrupted graphics.
- Test monochrome and colour modes, including limited palettes.
- Run the existing ST and TT regression tests, then measure redraw cost and
  MIDI responsiveness under emulation and on a physical TT.

A tested CMO-first version was roughly estimated at a few days; A3D/KOO and
physical-hardware tuning are additional. Reassess after prototyping the redraw
strategy.
