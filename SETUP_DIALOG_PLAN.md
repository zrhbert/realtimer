# Setup dialog Apply and Undo plan

## Scope and behaviour

Change module setup windows, not unrelated alerts and confirmation dialogs:

- Rename OK to Apply. Apply the edited settings using the existing module
  hooks and leave the window open.
- Replace Abbruch with Undo. Restore the current active settings into the
  editor, refresh the controls and leave the window open. Undo discards
  unapplied edits; it does not reverse an already applied change. No separate
  last-applied snapshot is needed.
- Recall continues to load settings and update the dialog. After Apply, Undo
  or Recall, the dialog should not warn on close unless there are subsequent
  unapplied edits.

## Closing with unapplied edits

When a setup window is closed with unapplied edits, show a warning offering:

1. **Apply and close**: apply the edits, then close.
2. **Discard**: close without applying the edits.
3. **Keep editing**: cancel the close.

Detect changes against the current active settings, including text in the
currently edited field. The existing modified flag alone is insufficient:
an applied setup may still be marked modified relative to its stored preset.
Avoid losing entered text or causing module side effects when checking for
changes.

Apply the warning to all relevant close paths. When closing all windows or
quitting, Keep editing must safely abort the operation rather than repeatedly
attempting to close the same window. Account for any work already performed
by the shutdown sequence.

## Implementation and validation

- Reuse the shared setup handlers in `src/objects.c` where appropriate; audit
  module-specific hooks, reset and notification behaviour.
- Update button labels, sizing, keyboard shortcuts and relevant help text.
- Test Apply, Undo, Recall and Store, including typed fields, toggles, external
  changes to active settings, and each close-warning choice.
- Test title-bar close, close-all and quit, including cancellation, and verify
  that unrelated dialogs keep their existing behaviour.
- Run the existing ST and TT regression tests and exercise representative
  setup windows in an emulator.
