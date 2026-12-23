# PAL English 1.0 implementation continuation

> **Historical plan.** Superseded; kept as a record. Its constraints and unchecked items are not current instructions.

Original project work: djultra64. Implements the approved design and the user's
explicit selection of PAL English. Continue reversible local work autonomously;
parallel agents are authorized. Keep historical US inputs, generated code and
saves intact. No public release upload, game execution or Windows action now.

1. Pin the PAL revision, validate byte order/digest/checksums, and make analysis
   tools select it explicitly. Require exact identity at every mapping boundary.
2. Recover original PAL resident/overlay code and verified SDK/device bindings.
   Generate native CPU/audio code with unknown calls fatal. Preserve uniquely
   retained original filesystem bodies with source/ROM provenance checks.
3. Integrate a separate PAL native build with revision-specific hooks, private
   data/save namespace, English selection and PAL guest/VI/audio timing. Never
   use a US fallback address. Compile before any gameplay claim.
4. Complete logical-action remapping and active-family prompts throughout PAL
   menus, retaining original actions and optional manual family selection.
5. Port verified projection/culling/2D handling to PAL; retain 4:3 comparison and
   resolution profiles from 720p through 2160p. Check generated dimensions.
6. Complete transform identity/lifetime/task synchronization and reset epochs for
   camera cuts, menus, goals, replays and substitutions. Interpolate presentation
   independently of PAL simulation. Distinct intermediate frames are required.
7. Validate original modes, especially Career progression and save/restart, in
   later visible runs; capture authentic images and pacing/timing evidence.
   Physical controller/rumble checks require available hardware. A 60 Hz display
   does not establish measured 120 Hz presentation.
8. Prepare clean portable Linux and Windows folders locally, with first-run ROM
   import and portable persistence, correct dependency notices and input-testing
   disabled. Perform Windows build/package/test only at this final stage using
   the Windows-machine skill. Do not label an unverified package 1.0.

Future roster compatibility: document PAL table/texture/save ownership and a
versioned pack boundary, preserving Original and independent save namespaces.
No unsafe live swap or unverified cross-region conversion is part of 1.0.

## Verification

Run meaningful regression checks for changed host behavior and static identity
integration checks with the private inputs. Run the full unittest suite after
integration; report skipped runtime/ROM checks explicitly. Build the actual PAL
native target. Later executable/graphics acceptance must follow the user's
visible-run requirement, never substitute diagnostics or an FPS setting.
