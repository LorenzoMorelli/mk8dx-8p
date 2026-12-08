# Step 6 – race with 8 locals: interim report (2 Nov 2026, evening)

Static plans: step6_plan_A.md (kart manager M), step6_plan_B.md (views/HUD/cameras), step6_plan_C.md (drawing
order). Code: src/program/main.cpp (namespace kart8, view8, hud8; hooks 6A, N1-N3, H1, H2, 6C). Filtered logs and
screenshots in step6_data/ (eden_log_6*.txt, eden_6*.png).

## Result [VERIFIED in Eden, 8g]
| criterion | state | evidence |
|---|---|---|
| the race with 8 locals starts | OK (before: jump to PC=0 in 0xaa16c because of the array K*[4] of M+0xa0 filled to 8) | gdb_crash1_race8.txt, eden_log_6b |
| 8 views, each with the camera of its own kart | OK: coherent 4P Scene (locals 0..3 → vp 0..3) + extra views with the real camera descriptor of karts 4..7; 60 frames/s | eden_6c_race8_views.png |
| each player controls their own kart | OK: 8 GamePlayers in state 4 bound to npad 0..7, input filtered for all | diag8 in eden_log_6e |
| HUD in cells 1-4 | OK with layout `rc_RaceView_8P_Ml` (position, item, coins, laps) | eden_6d/6f |
| HUD in cells 5-8 | PARTIAL: RaceView4..7 pages created and opened (coins/laps visible) but **red tint and no position number** | eden_6l_race8_hud58.png |
| full-screen 2D (map, 3-2-1, standings, menu) | pause and results OK (extra layers hidden in capture); **in the race map and 3-2-1 stay covered by cells 5-8** | eden_6h_pause_ok.png, eden_6m |
| complete race → results → next race | OK (the Grand Prix continues) | eden_log_6g |
| pause / results at 8 | 4P layout (pause) and 4P standings: step 7 | eden_6h |
| 1-4P regression | 4g menu OK; **complete 1P/4P race with the mod not yet redone** | – |

## Changes (all with verification of the original word / of the prologues; all-or-nothing groups)
| group | type | sites | effect |
|---|---|---|---|
| 6A | 15 imm patches + trampolines 0xa8c00, 0xac290 | 0x9c190 (new M 0x2978→0x3080), 0xac360, 0xaa1b0, 0xaaa24, 0xab4d0, 0xaad58, 0xaad7c, 0xaae30, 0xb2070, 0xb2094, 0xac374, 0xac380, 0xaa9e4, 0xaa9f0, 0xaad9c | array of the locals of the kart manager M: K*[8] at +0x3000, s32[8] at +0x3040 |
| N1 | extended SceneInitRaceHook 0x7e76b8 | – | with n>4: coherent 4P Scene, `view8::split` 6/8, `kartOf[8]`, `extraVp[4]` |
| N2/N3 | proto::PerFrame | – | extra views only with split; cells from split; real camera (desc type 1/2: pos/at/up/fovy) with fallback to the pose |
| H1 | REPLACE 0x54798c/0x548d20, trampoline 0x536a10 | – | 6P/8P layout (Front_6P), partitions y3/y4 (found, set, but not visible), 2D layers Sub0..3 on the cells with camera ×2 |
| H2 | trampolines 0x53186c, 0x406870, 0x8b21dc; inline 0x547d5c; trampolines 0x86eb84, 0x86eb1c; 4 Layer2D (slots 18..21) | – | RaceView4..7 pages (id 0x12/0x1d/0x43/0x5b), objects per viewport 5..8 (race+0x358 at 9), opening like the game |
| 6C | copy of bit 0x2/0x4 of layer+0xde4 from Sub0; trampoline 0x683ecc | – | extras hidden in capture mode (pause/results OK); extras drawn in the job of Sub0 (no effect in the race) |
| diag | CharselProfileHook 0x4b7218 (clamp N to 4), page id dump, diag8, R groups | – | no null reads in the selection; data for H2 |

## Findings
- The crash was the array `M+0xa0` K*[4] (M = G+0x850, 0x2978 B): the registration 0xac290 fills it with index M+0x104
  without limit; locals 4..7 ended up on +0xc0..+0xd8 (other members). With 0x3cd194 and 0x7e76b8 read in full, the
  Scene (0x128 B) cannot be enlarged: chosen the coherent 4P Scene + table of the module.
- The RaceView0..3 pages (id 0x65..0x68) and Front (0x6a..0x6d) are opened by 0x8b21dc(&id, flag) (update list
  0x8bd18c + 0x8bbef4 + 0x8bb3e0); the Race page (0x69) by 0x8b208c.
- Drawing order: pause/results work because 0x703738 (capture) hides with bit 0x2 of +0xde4 the layers
  with a slot lower than the capture layer; ours (slots 14..17) stayed outside → copy of the bit. In the race the map and the
  3-2-1 (2D Main) stay covered even drawing the extras inside the Draw job of Sub0 (6C) and configuring the R groups
  4..7 like 0..3 (+0x409 = 1; groups 4..7 have +0x408 = 0 and +0x409 = 0xff): the cause is NOT the priority/order of the
  jobs nor the group configuration. Residual hypotheses: the 2D Main is drawn before the 3D and protected by
  depth/stencil that the extra views do not respect (e.g. depth clear on the cell rect in the FinalImage of R for
  views 4..7), or the 2D Main is on a different target composed earlier. To be verified with the job log (plan C §6 L2)
  or with a GPU capture of Eden.
- In 4P the two lower views of the game have priority 5 in some frames (dump run11) → probable alternating rendering
  (30 Hz per view) in vanilla 4P.

## Known issues (observed by the user on 2 Nov 2026, to be tackled in steps 6b/7)
1. **Map and 3-2-1 countdown cut off** by cells 5-8 in the race (see above).
2. **HUD cells 5-8**: red numbers and **position number missing** (the RaceView4..7 pages use slots 4..7 in per-player
   tables with 4 entries: colours, rank; 0x50efa8(obj, slot), 0x547f78).
3. **Flash of the 4 lower views** at loading, before the intro movie of the track (the extra views turn on
   as soon as `split` and the renderer are ready: gate to be tied to the race/intro state).
4. **Intro and start**: the Lakitu with the traffic light and the camera that turns around the kart are only in the 4 top cells;
   in cells 5-8 the camera stays fixed (Lakitu per view 0x7e9b04 `cmp #4`; intro camera per viewport of the director).
5. **Pause at 4** (layout `rc_Page_RacePause_SgOunce` with `L_SwitchBtns8pl_00..07` planned in step 7) and **results
   standings in 4P format** (3D previews of the karts only for 4).
6. Partitions `P_Partition_x/y4l/y4r`: panes found and set visible but not visible (covered by the same layers).
7. Results page: confirmation with A applies to pads 0..3; players 5-8 must not confirm (0x49c938 checks
   only 0..3): it works, but without visual feedback for 5-8.
8. In the logs sporadic reads at null addresses remain in the selection (Read64 @0x1d0/@0x258) with N>4: Eden
   tolerates them, a console does not (0x4b7218 now limited to 4; other sites to be found with the GDB stub, which stops on each).

## Proposed next steps
- 6b: 2D/3D drawing order in the race (L2 log of the jobs of a frame; test: extra layers without depth clear, or
  move the 2D Main/Front to a layer with priority above queue 0); HUD 5-8 (colours/rank for slots ≥4); gate of the
  extra views at the intro; Lakitu and intro camera for views 5-8.
- Complete 1P and 4P race regression (slot map +0x19c and M at 0x3080 are always active).
- Step 7: 8P pause (`rc_Page_RacePause_SgOunce`), results/standings at 8, complete Grand Prix.
