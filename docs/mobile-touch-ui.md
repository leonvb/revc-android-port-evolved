# Android touch overlay refresh

The Android touch overlay uses English action labels and a darker translucent
surface with light outlines, pressed-state feedback and fitted multi-line text.
The existing action icons are retained. This is a visual and text refresh of
the overlay, **not** a redesign of the native in-game menus or a new input
scheme. Existing control IDs, placement, safe-area calculations, hit areas,
context switching, controller hiding and saved layouts are unchanged. Spanish
and other game-language assets remain available for players who select them.

The source-level checks can be run with:

```sh
python3 tests/test_mobile_ui_contract.py
```

These checks do not render the overlay or simulate Android touch events. Before
considering the refresh visually validated, test on an Android device with game
assets in both landscape orientations:

- Check menu, on-foot, vehicle and cutscene controls on bright and dark scenes;
  verify English labels are legible at default and minimum editor size.
- Press and release each control, including multitouch, and verify the visible
  pressed feedback, aiming, shoulder swap in Modern aim mode, look-behind,
  drive-by look, pause and cutscene skip.
- Use the gear, drag/resize/reset controls, restart the app and verify existing
  saved layouts persist. Check left and right camera cutouts and a tablet or
  unusually wide screen.
- Connect and disconnect a physical controller; verify touch controls hide and
  return. Check the storage-permission message and missing-game-files dialog.

No Android device visual, accessibility, performance or gameplay testing has
been performed for this refresh. It does not add screen-reader semantics or
claim accessibility compliance; the canvas overlay still needs a separate
accessibility review.
