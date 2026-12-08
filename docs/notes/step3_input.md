# Step 3 – 8-controller input: report (2 Nov 2026)

Static plan: step3_input_plan.md (input architecture, corrections to step 1, applet). Here: what was
implemented and verified in Eden. Code: src/program/main.cpp (namespace input, NpadInit/Pim*/ControllerMgrCalc hooks).

## Outcome
| criterion | state | evidence |
|---|---|---|
| 8 controllers recognised | OK: NpadDevice queries 8 pads + handheld; 10 controllers in the list (pad 0..3, handheld, misc, **pad 4..7**) | log "input: controller list 10/12", "input: pads polled=8" |
| distinct inputs for indices 0..7 | OK: key `N` -> X (`00000008`) only on npad slot N-1 and only on the matching game controller | eden_log_3a_raw8 (hid level), eden_log_3b_ctrl8 + 3c (game level, npad 7 in 3c) |
| 1P regression | OK: 1P race at 60 frames/s, normal driving | eden_log_3b_ctrl8 |
| 4P regression | OK: applet min=max=4, then UI pads 1..3 ready, race started | eden_log_3d_4p_applet |
| assignment to 8 local players | NOT yet: the input players (PIM+0x50) stay 4 (step 3b of the plan: G1-G8), needed with the menu (step 4) | step3_input_plan.md §2c |
| applet (count,count) for 5-8 | analysed, not implemented: the loop depends on 0x8be248 (`cmp #3` on the UI pad index), to be fixed with the menu flow (step 4) | step3_input_plan.md §3 |

Verified map (game level, sead::ControllerMgr+0x188):
| position | controller | npad | state |
|---|---|---|---|
| 0..3 | NpadController (original) | 0..3 | connected |
| 4 | NpadController handheld | 8 | unchanged (order 4 = handheld used as a constant by the game) |
| 5 | Misc (id 0x12) | – | unchanged |
| 6..9 | **new NpadControllers** | 4..7 | connected, distinct holds |

## Changes
| # | type | offset | effect |
|---|---|---|---|
| P1 | patch `bl` -> `nop` | 0x7c54ac | no longer reduces the supported npads to 5: the 9-id set of the NpadDevice ctor (0x5fbdc8) remains |
| P2 | `orr w1,#4` -> `#8` | 0x7c54b0 | NpadDevice queries pads 0..7 |
| P3 | `orr w8,#7` -> `mov w8,#12` | 0x7e4468 | controller list capacity 7 -> 12 |
| P4a-c | `new[]` sizes | 0x7c5dc0 / 0x7c5dcc / 0x7c5ddc | PIM per-position tables +0x98/+0xa0/+0xa8 from 7 to 16 entries |
| H1 | trampoline | 0x7c53ec | creates NpadControllers 4..7 (same body as the loop 0x7c54e4-0x7c5590) and appends them (positions 6..9) |
| H3 | trampolines | 0x7c5d88 (after), 0x7c58d0 and 0x7c5794 (before), 0x7c4e50 (after) | initialisation and per-frame handling of entries 7..15 of the PIM tables |
| H2 | trampoline (log) | 0x6192a4 | logs NpadDevice slot 0..8 changes and the game controllers' hold |
| diag | trampolines (log) | 0x8be248, 0x49ea60 | UI pad ready / applet calls |
The patches verify the original word; H1/H3 are installed only if P3 and P4 succeeded.

## Eden with more than 4 controllers (documentation)
- Eden emulates 8 Pro Controllers + handheld: `qt-config.ini` section `[Controls]`, keys `player_N_connected`,
  `player_N_type` (0 = Pro Controller) and the mappings `player_N_button_*` / `player_N_lstick` for N = 0..7
  (player_8 = handheld). To enable an option also set `<key>\default=false`.
- A pad is visible to the game only if the game declares its id: without P1 MK8D declares 5 ids
  {0,1,2,3,handheld} and Eden's players 5..8 do not reach the NpadDevice slot.
- Configuration used for the test (backup `eden/user/config/qt-config.ini.bak-step3`): players 1..8 connected,
  same shared keyboard mapping, plus a different X for each: keys `1`..`8` (Qt codes 49..56).
  With the shared mapping all karts/cursors receive the same direction input (expected).
- Eden's controller applet frontend takes `max_players` from the header without limiting it to 4
  (applet_controller.cpp:37-38, step3_input_plan.md §3).

## Notes / open issues
1. In one session (eden_log_3c) the 4P game started without the applet: no call to 0x49ea60 could be recorded
   (the diagnostic log was not there yet). With a clean start (3d) the applet appears as before the mod.
   Hypothesis: in 3c the user had pressed keys on the pads at the title and the players were already paired.
   To be re-checked in step 4 with the diagnostic log active.
2. Vibration: controllers 4..7 are not connected to the vibration targets (already 9 in the game).
3. Real console [HYPOTHESIS]: the game's applet arg is the 4-player version (0x21c B); for 5-8 the new
   0x430 B arg might be needed.
4. In one Eden session it closed by itself during shader loading (3-4 s, before the game modules,
   no error in the log): not attributable to the mod.
