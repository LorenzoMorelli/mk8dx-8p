# Step 4 – 5-8 player menu flow: report (2 Nov 2026)

Static plan: step4_menu_plan.md. Code: src/program/main.cpp (namespace menu8, PadReadyHook, patch P5a/P5b).

## Result [VERIFIED in Eden]
| criterion | status | evidence |
|---|---|---|
| 5-8 lead to the next screen instead of the dialog | OK: 8p and 5p -> Multi mode choice -> character selection (4 seats, expected: step 5) | eden_log_4a_menu58 |
| correct number stored | OK: 8p -> cfg+0x1fa4=8, 5p -> 5; mode cfg+0x1fa8=3 (Multi) | "step4: pulsante" lines |
| no applet loop | OK: 0x49ea60(min=8, max=8, 1, 0) called once (from main+4baa70), then UI pads 1..4 ready | "applet:" lines |
| 4P regression | OK: 4p -> applet min=max=4 once -> race (58.8 frames/s) | eden_log_4b_regr4p |
After 8p, going back and choosing 5p the applet does not appear: the 8 controllers were already associated and the UI pads
are ready (same behaviour as the original game when going from 4 to fewer players).

## Changes
| # | type | offset | effect |
|---|---|---|---|
| P5a | `b.hi` -> `b` (54001708 -> 140000b8) | 0x4d9468 | 5p-8p do not open the "Switch 2 required" dialog (= ips_v2) |
| P5b | `b.gt` -> `nop` (5400048c -> d503201f) | 0x4d9898 | count>4 block (new in 4.0.1): 5-8 follow the 3/4P branch (mode 3, audio argument 4 instead of 0 -> out-of-table read at 0x13e59c) |
| H4 | trampoline | 0x8be248 | UI pad 4 ("special", rejected by `cmp #3`) ready for N>4 if npads 4..N-1 are connected: leaves the applet loop. N<=4: Orig |
| log | trampolines | 0x4d92e8 (confirm 2p-8p), 0x49ea60 (caller, LOOP!) | acceptance |

## Open for step 5/6 (details in step4_menu_plan.md §5 and step4_data/sites_step5.txt)
1. raceMgr+0x178 (n locals) stays 4 and +0x17c {0,1,2,3}: 0x869180 does not carry N to the race manager; the table
   +0x17c is int[4] and unbounded filling would overflow into +0x18c with N>4 (relocation to 8).
2. Real UI pads 4..7 (the special one from 4 to 8), `cmp #3` -> `#7` at 12 sites 0x8be040..0x8beb90 and 0x86ec08.
3. PIM input players 4..7 (G1-G8 of step3_input_plan.md) and 0x86a594 (GamePlayer only for 0..3).
4. Character selection with 6/8 seats; race page 0x49c938; audio 0x13e59c; applet arg of 0x430 B per console.
