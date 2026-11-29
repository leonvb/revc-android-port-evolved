# Platform, input, UI, audio and persistence

## Platform and input

The platform skeleton receives window, keyboard, mouse and controller events,
translates them to `Rs` events and game pad/controller state, and drives the
frame loop. SDL's event polling and controller capture are in
[sdl2.cpp](../../src/skel/sdl2/sdl2.cpp); other shells are in
[src/skel](../../src/skel). `CPad::UpdatePads` in
[Pad.cpp](../../src/core/Pad.cpp) maintains old/new state and maps it to
logical actions; [ControllerConfig.cpp](../../src/core/ControllerConfig.cpp)
contains binding and translation logic. Edge-triggered “just down” checks need
both old and new state: injecting a press at the wrong point can miss a frame.
The modern gamepad mapping has its own conditional logic; use
[plan 07](../07-controls-camera-autosave-ragdoll-plan.md) and source to identify
its activation and Classic fallback.

## Android activity and touch path

[GameActivity.java](../../android/launcher/app/src/main/java/com/revc/game/GameActivity.java)
hosts SDL, storage checks and the overlay;
[TouchControlsView.java](../../android/launcher/app/src/main/java/com/revc/game/TouchControlsView.java)
draws the controls, context layouts, gestures and editor. The activity checks
for game data under the visible internal-storage `reVC` folder and copies
bundled supplemental assets; it does not supply the original commercial game.
Android permission and storage behavior differs by OS version; see the manifest
and activity rather than assuming arbitrary filesystem access.

Touch path for the ordinary virtual gamepad:

```text
Java view touch -> nativeSetStick / nativeSetButton (JNI)
 -> g_TouchState -> SDL CaptureTouchPad on game thread
 -> ControlsManager / CPad -> menu or gameplay action
```

The JNI bridge is [TouchControls.cpp](../../src/skel/android/TouchControls.cpp);
button constants must match the Java view. Menu touch has separate mouse
coordinates/state. Skip-cutscene calls a native path directly (with a finale
exception), rather than relying on a synthetic just-down button. Native code
reports context to Java; gamepad connection can hide the touch overlay.
Layout editing and persistence are Java-side, separate from game save blocks.
See [mobile UI notes](../mobile-touch-ui.md). Do not assume input has been
validated across all devices, cutouts or controllers merely because it compiles.

## Front end, HUD and localization

[Frontend.cpp](../../src/core/Frontend.cpp) and menu definitions manage menus,
preferences, focus and activation. HUD, radar, text and sprites have their own
render passes (see [renderer](renderer.md)); Android's touch overlay is drawn
by a Java view above the native game surface. Text lookup and GXT language
resources are in [src/text](../../src/text), with source tables in
[utils/gxt](../../utils/gxt). Translation files are intentional game assets;
English repository documentation does not imply that in-game translations can
be removed. Custom frontend fallback has host tests but does not establish
correct font rendering for every language.

## Audio

`DMAudio.Service` is called from the frame loop. [src/audio](../../src/audio)
contains the game-facing audio manager, collision audio, script audio and music
management. Sample-manager backends include OpenAL (`sampman_oal.cpp`), Miles
(`sampman_miles.cpp`, Windows option) and null variants, selected by build
configuration. Streaming/decoding libraries and game audio data must be
available; listener, camera, mission and pause state affect what is heard.
Do not conflate audio service timing with the renderer's present call. Check
backend selection and asset paths first when debugging silence.

## Saves, settings and restart

[CGenericGameStorage](../../src/save/GenericGameStorage.cpp) writes and reads
ordered blocks for game/script state and subsystem data, including pools,
garages, paths, pickups, radar, zones, stats and streaming. Matching block
order, sizes, format/compatibility flags, pool references and checksum/error
handling are crucial. `PCSave.cpp` and `MemoryCard.cpp` handle surrounding
platform/save concerns. Load is not merely deserializing bytes: systems and
pools must be reconstructed and the appropriate world scene/collision streamed.
Back up existing saves before testing modifications; binary compatibility with
every mod, platform and save version is not established by a source guide.

Settings are distinct from game saves. Modern defaults, preset application,
normalization and runtime gates are in
[ModernConfig.cpp](../../src/core/ModernConfig.cpp); frontend/INI handling is
in [src/extras](../../src/extras) and game menu code. `CIniFile` in
[IniFile.cpp](../../src/core/IniFile.cpp) also reads a separate `gta3.ini` for
population multipliers; it is not the whole `reVC.ini` implementation. On
Android writable root and `userfiles` initialization matter for saves/settings.
Autosave behavior and compatibility constraints are feature-specific; consult
[plan 07](../07-controls-camera-autosave-ragdoll-plan.md) and its tests rather
than assuming that every proposed checkpoint system is implemented.
