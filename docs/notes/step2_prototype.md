# Step 2 – 6/8 viewport prototype: final report (2 Nov 2026)

Main 4.0.1 (BID 158C0C73...), exlaunch module `subsdk9` (src/program/main.cpp), tested in Eden v0.2.0 docked.
Build: `MK8DX_VIEWS=8|6|4 scripts/build.sh` (4 = reference: same hooks, no extra view).

## Outcome
| criterion | status | evidence |
|---|---|---|
| 8 correct views in race | OK: 4x2 grid, world drawn in all, cells 5-8 follow CPU karts | screenshot_2c_8v_ok.png, run7 |
| 6 correct views in race | OK: 3x2 grid, cells 5-6 follow CPU karts | screenshot_2c_6v_ok.png, run8 |
| aligned to the layout | 3D yes (exact cells); HUD/minimap NO (they stay at 4P, see "what is broken") | screenshot_2c_8v_prio.png |
| no crash in a complete race | OK (8 views): complete 4P race up to the results at 55-60 frames/s (run12, screenshot_2c_8v_fine_gara.png); then race -> type 4 -> race transitions (renderer reused) and race -> type 5 -> new race (renderer destroyed and recreated, layers reconnected 4..7) repeated without crash (run13). 6 views: partial race only | log run12, run13 (0 ExceptionRaised) |
| FPS / memory vs 4P | see below (unreliable measurement: host in power-saving mode for part of the tests) | measurement: in the logs |
| map +0xcc to the layouts rc_RaceView_6P_Ml / 8P_Ml | NOT done: deferred to the HUD step (the split mode stays 2 = 4P; the 8-player HUD needs new pages anyway) | – |

All tests are 4P races (4 humans) with forced split: views 5..8 are CPU karts (kart indices 4..7).

## What the prototype does [VERIFIED in Eden]
1. **Extra 3D layers**: 2 or 4 `gsys::Layer3D` (alloc 0x5faba8(0x1090, current heap), ctor 0x68d0e4) registered with
   0x667a94 in slots 14..17 (layerSystem capacity 32; the LayerHeap is full, hence heap nullptr from here), with their own
   LookAtCamera and projection (copies of mgr+0x1d8 / mgr+0x238) in layer+0x68 / +0x70.
2. **"Main" scene renderer with N views**: hook 0x6a8f10(name, arg, heap): in the race scene (type 3 passed to
   SceneInit 0x7e7950) arg.numViews 4 -> N; R+0xf0 = N. Hook 0x3cce58(mgr, R): after Orig, setter
   0x68d4f4(layerExtra, R) -> view indices 4..N-1 (log "collega ... -> indice 4..7").
3. **Models with N views**: hook 0x69bb0c(model, arg, heap): arg+0x8 4 -> N (always active). Without it, with views 4..7
   the per-view data model+0x60 (4 x 0x58) are read past the end and the shapes get corrupted -> crash in the
   render thread (PC=4/5, 0x6e1524/0x6e223c <- 0x721450): run4, run6; bisection run5 (R at 8 + layers connected but off: OK).
   Report: step2_crash8v.md.
4. **Per-frame grid** (after 0x3cc218): sub3d[0..3] -> cells 0..3, extra j -> cell 4+j; rect in 1280x720
   units with **y=0 at the bottom** (grid row 0 = y 360..720). 8 views: cells 320x360; 6 views: 426.67x360.
   Projection aspect updated ([proj]+0xb0, flag [proj]+0x8 = 1).
5. **CPU kart cameras**: the director descriptor for the CPUs stays fixed (type 1, pos 0,0,10: KartCamUnit
   with +0xc8 = 0 for the CPUs, step2_extraviews.md §2). The camera is rebuilt from the kart pose
   P = [[[e0-8+0xb0]+8]+0x28]+8 (X side, U up, F forward, T position; verified orthonormal: X=-1,0,0 U=0,1,0
   F=0,0,-1) by reapplying player 1's camera offset in the frame of its kart (eye ~ +24 up, ~49 behind).
   Then 0x619a08(cam, cam+8) (doUpdateMatrix).
6. Activation only in race with split mode >= 2 and layers connected to the current renderer; shutdown before the
   renderer is recreated.

## Geometry (docked 1920x1080; internal units 1280x720, scale mgr+0xbdc = 1.0)
| mode | cells | cell size (px) | order |
|---|---|---|---|
| 1P | 1 | 1920x1080 | – |
| 2P (game) | 2 side by side | 960x1080 | left, right |
| 4P (game) | 4 quadrants | 960x540 | P1 top-left, P2 top-right, P3 bottom-left, P4 bottom-right |
| 6 views (mod) | 3x2 | 640x540 | top row P1..P3; bottom row P4, CPU 5, CPU 6 |
| 8 views (mod) | 4x2 | 480x540 | top row P1..P4; bottom row CPU 5..8 |
NVN viewports observed in 8 views: x = 0/480/960/1440, y = 0/540, w=480 h=540 (log run4 "nvnSetViewport new rect").

## Performance and memory
| build | host conditions | race frames/s (module log) | Eden |
|---|---|---|---|
| original 4P (2A, run3 before the 8 mod) | normal | 60 | 60 FPS |
| 8 views (run7) | normal | 58.1 (55.7-60) | 57 FPS |
| 6 views (run8) | after restart, cold shader cache | 32-39 | 29 FPS |
| 4-view reference (run9) | power saving | 19-23 | – |
| 8 views (run11) | power saving | 35.7 | 34 FPS |
| 8 views, complete race (run12) | normal | 56-60 (almost always 60.0) | 60 FPS |
Measurements with the host in power-saving mode are not comparable with each other (run9 4P is slower than run11 8P):
the comparable figure is run7 (8 views 58 vs 60 in 4P). In Eden the host GPU cost dominates; on a real Switch
the CPU/GPU cost of 8 views must be measured again.
Memory: `svcGetInfo(UsedMemorySize)` stays at 3213352-3213356 KiB / 3363840 KiB in all builds (the game heaps are
preallocated, so it does not measure real consumption). No failed allocation: 0x6a8f10 returns a valid
R, 0x69bb0c ret=1 for all ~6400 extended models, no abort. Estimated cost [HYPOTHESIS]: per model
+(N-4) x (0x58 B + g3d per-view data), plus N-4 views of 0x3e0 B + 0x1450 B in R.

## What is broken / limits
1. **HUD**: the 4 2D pages of the 4P stay, positioned at the 960x540 quadrants (2D Sub0..3 slots 6..9, quadrant
   rects). In 8 views (screenshot_2c_8v_prio.png) the HUD appears only in cells 1 and 4: cell 1 = player 1's HUD
   (bottom-left corner of the top-left quadrant), cell 4 = **player 2**'s HUD (bottom-right corner of the top-right
   quadrant), hence wrongly attributed. Cells 2 and 3 (players 2 and 3) have no HUD; the HUDs of
   players 3 and 4 (bottom quadrants) are covered by the extra views. In 6 views same pattern (cells 1, 3, 4).
   No HUD for views 5..8 (the RaceView pages are fixed at 4+4, step 1).
2. **Minimap and 2D in cells 5..8**: the lower half of the minimap (2D Main, slot 10) and the HUD of the
   bottom quadrants are not visible above the extra views. It is not the priority of the jobs (dump run11: Sub0/1 = 546,
   Sub2/3 = 5, extra = 544, 2D = 10, bucket threshold ls+0x50c = 10; the Sub0..3 cells show the 2D on top
   with both 546 and 5). Hypothesis: the composition of views 4..7 happens in a later pass of the
   scene renderer; to be investigated (report step2_draworder.md, dump in eden_log_2c_run11_8v_layers.txt).
3. **CPU cameras**: they copy player 1's camera offset (no own Lakitu/reverse/look-back,
   no start/arrival transitions). Kart 0 is assumed = player 1.
4. End-of-race screen: the 2D menu ("Next race", "Highlights") is covered in the bottom row like
   the minimap. 1P regression not run (the user took it as good); 6 views not tried on a complete race.
5. The game's split mode stays 2 (4P): pause, results, per-view effects and per-view audio stay at 4.
6. The extra views follow fixed kart indices 4..7, not human players (human players 5-8 are later steps).

## Data
step2_data (unpublished data): filtered logs eden_log_2c_run1..11 (*.txt; raw *.raw.txt and screenshots *.png only
local, excluded from git), analysis ev_*.asm, vm_*.txt. Related reports: step2_renderlayers.md,
step2_viewmatrix.md, step2_extraviews.md, step2_crash8v.md, step2_draworder.md.
