# Step 5 – character selection for 5-8 players: report (2 Nov 2026)

Plan: step5_plan.md (summary) + step5_plan_A1/A2/B/C.md (static analyses). Code: src/program/main.cpp
(namespace race8 / padui / sel8, hooks S5.1-S5.4). Filtered logs in step5_data/eden_log_5*.txt, screenshot 5c.

## Outcome [VERIFIED in Eden, N = 8]
| criterion | status | evidence |
|---|---|---|
| raceMgr with 8 locals | OK: `race+0x178=8`, `+0x17c={0..7}`, slot→entry map at +0x19c `{0..7,-1×4}`; entries 4..7 with GamePlayer 4..7 (before they became CPUs) | eden_log_5a |
| input players 4..7 | OK: PIM 8/8 (child list 9/9); after the applet locals 4..7 are rebound to the controllers of order 5..8 (npad 4..7) | eden_log_5a "rebind local", "bind local" |
| UI pads 4..7 | OK: `active8` with N>4, `UI pad 4..7 ready=1` through the real chain (H4 disabled), keys 5..8 → distinct UI pads 4..7 | eden_log_5b |
| applet | a single call (8,8); with 4p it returns min=max=4 | eden_log_5b |
| accesses to null addresses in the menu | 0 (step 4: 35) thanks to H-A2-0 | eden_log_5a/5b |
| 6pl/8pl layout | loadable (build option `MK8DX_LYT8=8`): 8 L_Name panels, part and layout ≠ 0, no crash; but the 3D previews stay in the 4 Multi positions and panels 4..7 are not driven → **disabled by default** | eden_log_5c, eden_5c_lyt8pl.png |
| 5-8 choose character and kart independently | OK with **two rounds** (4 cursors): characters e0..e7 = 39, 0, 1, 2, 35, 1, 2, 3; karts of locals 4..7 written in round 2; `sB+0x180=8 +0x184=8` | eden_log_5d "A2 kart Multi -> next" |
| the selection reaches the race | OK up to the race scene init (`SceneInitRace n_locals=8`, 8-view renderer, extra views active); then **jump to PC=0** at race start (no backtrace from Eden) → step 6 | eden_log_5d tail |
| 1-4P regression | 4p: `+0x178=4`, slot map `{0..3}`, applet (4,4), normal cursors, `active8 -> 0`. **Complete 4P race not yet redone** with the moved slot map (to do at the start of step 6) | eden_log_5a/5b |
| 8 simultaneous cursors / 8 active slots in the 8pl layout | **NOT reached**: see step5_blocker.md | – |

## Why two rounds
The menu cursor framework is structurally sized for 4 players (0xb8 B selector with 4 states,
19 clamps `cmp #4`, PageMgr+0xc68[4], cursor memory [0x88][4], graphic objects [4], CharaWin pages 0x28..0x2b with
17 sites `0x28+i`, kart page +0x460[4], 13 `int[4]` arrays of the config). Round 2 remaps `0x8bf158(0..3)` onto the
extra pads (idx 4..7 → locals 4..7): the game writes the race-config of locals 4..7 with its own setters.

## Changes (all with check of the original word; all-or-nothing groups)
| group | type | sites | effect |
|---|---|---|---|
| B1 | 8 imm patches + `cmp #3→#7` ×3 | 0x868e30 0x868ee4 0x869684 0x8699ec 0x86b940 (`b9018d8b→b9019d8b`), 0x86b0b4, 0x88236c, 0x882408; 0x86ec08, 0x86901c, 0x86b970 | slot→entry map from +0x18c to +0x19c int[12]; +0x17c int[8] |
| B1 | REPLACE 0x86af68, 0x868f00; ctor trampoline 0x8689b8 | | slot setter with 12 entries; compaction to 8 locals; initial -1s |
| B2 | patch 0xca3fc/0xca410; trampolines 0xca3e0, 0x7c5340, 0x7c6218, 0x7c62bc, 0x7c5044, 0x7c60c0, 0x7ce38c, 0x7ce8c4; tail of 0x7c5794/0x7c58d0 | | PIM with 8 GamePlayers (G1-G8), controller order +1 for 4..7 |
| B3 | REPLACE 0x86a594 | | free GamePlayer among 0..7 |
| B4 | trampolines 0x86a998, 0x86adec, 0x86ad18; patch 0x86ac14 | | rebindings and flag +0x76d for locals 4..7 |
| H-A2-0 | trampolines 0x3fd5a4, 0x3fdd70 | | loops i<N without CharaWin pages/entries for slots 4..7 |
| C1/C2 | 12 × `71000c1f→71001c1f`, 4 × `321e03e0→321d03e0` | UI pad family, touch sites | pad idx ≤ 7, touch pad = GetPad(8) |
| C3-C5 | trampoline 0x8bf040, REPLACE 0x8bf158, trampoline 0x8bf058 | | static extra pads, map (round2), calc + merge |
| A1-M1 | trampolines 0x4be854, 0x4be8d0; inline 0x4beb04 | | Page_Lyt 6pl/8pl name, w20 = 6/8, "side" animation (option MK8DX_LYT8) |
| S5.4 | trampolines 0x4b74a4, 0x4ba77c, 0x4badb0, 0x4c0898, 0x4c2820, 0x8ba5fc, 0x4203e0 | | two rounds (charsel and kart), types of locals 4..7, log |

## Discoveries / corrections to the previous documents
- ips_B crashed because of the renaming of the pane `mn_CharaKartSlct_Multi` (T_Name_00 NULL at 0x4bdf30), not because of the 8pl layouts.
- UI pad 4 = touch pad (not "any-controller"); the merge of the inputs (+0x2c5) is done by pad 0 in the race.
- raceMgr+0x178 stayed 4 because 0x86a594 does not find GamePlayers beyond the 4th (entry demoted to CPU).
- `0x8ba5fc(page, link)` is the generic page transition (109 callers); the kart advances at 0x4c2a44 (+0x498=1, +0x184=0x23).
- vt92 0x4bbd18: event type 0 (move) writes cfg+0x1fb4[slot] and the preview; type 2 (decide) → state 5. Without moves
  in round 2 the entry was not written: now the module writes cfg+0x1fb4[i] with 0x4203e0 at the start of round 2.
- The menu pages (including CharaParts 0x16) are all built on entering the menu (0x8b3a10 → 0x4048b4 → 0x726468 → 0x7240d8):
  the layout name cannot depend on N.

## Open (step 6)
1. Crash at race start with 8 locals (`Cannot execute instruction at unmapped address 0`, after the first frame with extra views):
   suspects HUD pages RaceView0..3 (4), 0x49c938 (ready/applet unrolled 0..3), 0x551b28 (u64[4] per local), 0x13e59c audio ≤4,
   +0x214/+0x224 int[4]. To locate it: Eden's GDB stub (the log has no backtrace) or hooks with LogBacktrace on the per-local functions.
2. Complete 4P race regression + results (slot map at +0x19c always active) and 1P.
3. Touch for pads 4..7 (0x422efc) not done; +0x1a8 bit 4 = touch pad (potential collision only with 8 active slots).
4. 8pl layout: only with 8 active slots (step5_blocker.md).
