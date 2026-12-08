# Step 5 – 6pl/8pl character selection: implementation plan (summary, 2 Nov 2026)

Merges the four static plans produced in parallel (all [VERIFIED] on the disassembly, no runtime test):
`step5_plan_A1.md` (selection class, 6pl/8pl layout, ips_B crash), `step5_plan_A2.md` (slot → kart →
race-config flow), `step5_plan_B.md` (raceMgr with 8 locals, PIM players 4..7), `step5_plan_C.md` (UI pads 4..7).
Raw data in `step5_data/`. Offset = decompressed main 4.0.1; IPS = +0x100.

## 0. Discoveries that change the design compared to step4_menu_plan §5

| starting hypothesis | reality [VERIFIED] | source |
|---|---|---|
| ips_B crashes because the 8pl layouts have no L_CameraPlay | ips_B also renamed the **pane** `mn_CharaKartSlct_Multi` (0xeeb5b4): the pane is not found, the part stays empty and the L_Name bind dereferences a NULL `T_Name_00` at 0x4bdf30. L_CameraPlay/L_Entry are looked up null-safe. To load 6pl/8pl it is enough to change the Page_Lyt name (slot 13 = 0x4be854) | A1 §1-2 |
| UI pad 4 is an "any-controller" | it is the **touch** pad (buttons/touch off at creation; the 4 sites `0x8bf158(4)` call SetTouchOn 0x8be478). The input merge (+0x2c5) is done by **pad 0** in the race, reading the GamePlayers of ptr[0..3] | C §0-1 |
| raceMgr+0x178 stays 4 because of a clamp in the fill | there is no clamp: **0x86a594** looks for a free GamePlayer only among indices 0..3 and for the 5th entry returns NULL → 0x864fcc downgrades the entry to CPU (type 1). The fill counts only type 0 | B §1.1 |
| +0x17c must be relocated elsewhere | **in place**: +0x17c becomes int[8] (+0x17c..+0x19b) and the slot→entry map moves from +0x18c to **+0x19c int[12]** (12 slots by construction); already covered by the 5 memset 0x50; 8 immediate patches + REPLACE 0x86af68 + REPLACE 0x868f00 + 3 `cmp #3→#7` | B §1.4-1.5 |
| +0x904 is the only per-slot array of the selection | +0x904 has 72 accesses/39 clamps in **three** classes; in addition +0x928 (4 queues), +0x660 (4 links), **CharaWin pages 0x28..0x2b** (17 sites `0x28+i`), 7-13 `int[4]` arrays of the config, framework cursor selector with 4 (object 0xb8, p=0..3 unrolled, PageMgr+0xc68[4]), kart page +0x460[4]. The ips_A clamp 0x4bc630 was on +0x660, not +0x904 | A1 §3, A2 §2 |
| 0x4ba77c for N>4 is harmless | with N>4 the `i<N` loops of 0x4b7218→0x3fd5a4 and 0x3fdd70 read the "CharaWin pages" 0x2c..0x2f (NULL) and the NULL entry of pad 4: **35 accesses to null addresses in the Eden log of step 4** (Eden tolerates them, the console does not) | A2 §2.3, `a2_eden_unmapped_step4.txt` |
| the selection writes the race-config with 4-fold loops | everything goes through the **slot** (`0x8be03c(0x8bf158(slot))` → setters 0x42022c/0x4202f4/0x420ac0/0x420b88/0x420c50); no fixed loop of 4: with UI pads 4..7 and an 8-entry map the indices become valid by themselves | A2 §4 |

## 1. Decision: 8 simultaneous cursors vs two-turn selection

Eight simultaneous cursors (A2-full) require extending the UI framework (selector 0xb8 with 4 states, 19 clamps
`cmp #4`, PageMgr+0xc68[4], cursor memory [0x88][4], cursor graphic objects [4], page panels 0xe [4]),
4 extra CharaWin pages with remapping by return address, the kart page (+0x460[4], +0x39c, selectors
4..7) and shadow arrays of the config: dozens of sites with uncertain semantics. **Not reachable in this step with
acceptable risk** (details and catalog in step5_plan_A1 §3.4, A2 §2.2/§2.5/§3.3/§6.1 "A2-full").

Choice for step 5: **two-turn selection with 4 cursors**. Turn 1: UI pads 0..3 (locals 0..3) choose and
confirm. Turn 2: the module remaps `0x8bf158(i)` for i<4 onto the extra pads (idx 4..7 → locals 4..7), puts
slots 0..3 back into the "choosing" state and players 5-8 choose with their own controllers; the game's chain
(`slot → pad → 0x86ebf8(idx) → entry`) writes the race-config of locals 4..7 with the original setters. Same thing
in the kart page. Each player chooses character and kart independently (not simultaneously). The 6pl/8pl layout
is loaded (A1-M1) but with 4 active panels: panels 4..7 stay static [documented limit].

## 2. Sub-goals, in order (one commit each, test in Eden after each)

### S5.1 – raceMgr with 8 locals and input players 4..7 (plan B, + H-A2-0)
- B1: slot→entry map at +0x19c: patch `b9018d8b→b9019d8b` at 0x868e30 0x868ee4 0x869684 0x8699ec 0x86b940,
  `b9018d01→b9019d01` at 0x86b0b4, `b9818d1a→b9819d1a` at 0x88236c, `b9818d15→b9819d15` at 0x882408; REPLACE
  0x86af68 (SlotSet with 12 entries); ctor trampoline 0x8689b8 (memset -1 on +0x19c..+0x1cb); REPLACE 0x868f00
  (compaction to 8); `71000e7f→71001e7f` at 0x86ec08; `71000d1f→71001d1f` at 0x86901c, 0x86b970.
- B2: PIM with 8 players: patch 0xca3fc `52800500→52800900`, 0xca410 `528000a8→52800128`; trampoline 0xca3e0
  (G1 external buffer with 8, G3 GamePlayer creation 4..7); trampolines 0x7c5340, 0x7c6218, 0x7c62bc (G4), 0x7c5044
  (G5), 0x7c60c0 (G6); G7 at the tail of PimReset1/2Hook; G8 on 0x7ce38c and 0x7ce8c4 (order +1 for 4..7).
- B3: REPLACE 0x86a594 (free GamePlayer among 0..7).
- B4: trampolines 0x86a998 (after), 0x86adec (before), 0x86ad18 (before); patch 0x86ac14 `f100129f→f100229f`.
- H-A2-0: trampolines 0x3fd5a4 (skips i≥4 / NULL obj) and 0x3fdd70 (N limited to 4 during the call) until
  slots 4..7 have valid entries (then the second becomes inert).
- Log: MenuEventHook extended to +0x17c[0..7] and S[0..11]; InitPlayersHook; AssignGamePlayerHook.
- Acceptance: 8 players → `race+0x178=8`, `+0x17c={0..7}`, S={0..7,-1,…}; no null access @0x1d0/0x368; 1P and 4P
  as before (the moved slot map is always active: complete 4P race + results screen).

### S5.2 – UI pads 4..7 (plan C)
- C1 (12 × `71000c1f→71001c1f`), C2 (4 × `321e03e0→321d03e0`), all-or-nothing; C3 trampoline 0x8bf040 (touch pad
  idx 4→8, 4 extra pads in static memory); C4 REPLACE 0x8bf158 (4..7 → extra only with N>4; 8 → touch);
  C5 trampoline 0x8bf058 (extra calc + merge); C6 PadReadyHook without the special case H4.
- Acceptance: 8 players → applet once, `pad UI 4..7 ready=1` (real), keys 5..8 → buttons of the extra pads;
  1-4P: no `active8`, no regression in menu/charsel 4P.

### S5.3 – 6pl/8pl layout (plan A1-M1)
- H-A1a trampoline 0x4be854 (Page_Lyt name 6pl/8pl for page 0x16 with N 5-6 / 7-8), H-A1b inline 0x4beb04
  (w20 = 6/8). No string patches.
- Acceptance: 8 players → 8pl graphics, 4 active cursors, no crash; 2-4P unchanged. Risk: construction moment of
  page 0x16 (backtrace in the log).

### S5.4 – two-turn selection and log of assigned characters (plan A2, variant)
- Charsel: trampoline 0x4ba77c. Turn 1 → when slots 0..3 are all in state 7 and N>4: `round=2`,
  remap, slots 0..3 → state 3 as 0x4ba71c (state 3, bit i of +0x1a8, 0x8ba814(this,i), 0x14b508(i)).
  Turn 2 → when they are all 7 again: cfg+0x1fa4 = 4 for the single call (w28 == w22 at 0x4ba938 → advances).
- Types: trampoline 0x4badb0: after Orig, if stage 1 and N>4, `0x42022c(e, &0)` for all locals 0..N-1
  (the loop 0x4bb108 covers only the 4 current pads) and cfg+0x1434 consistent.
- Kart: trampoline 0x4c0898 (onEnter: round=1) and 0x4c2820: before Orig, if all slots with charsel 7 have
  +0x460[i]==3 and N>4 and round==1: round=2, remap, +0x460[i] = 4 (restart) and `0x4c1bfc(page,i,0/1/2,1)` for i<4
  (initial parts of locals 4..7). Complete turn 2 → Orig advances.
- "Assigned characters" log (A2 §4.4) on 0x4c2820 when +0x498 changes to 1: entry, character/parts/type, settingsB
  descriptors, sB+0x188[0] == N.
- Acceptance: 8 players choose character and kart (two turns), cup selection, race with 8 locals
  (`race+0x178=8`, N type-0 entries with fields ≠ -1).

### Closing
STATE.md, STRUCTS.md (corrections: UI pad 4 = touch, +0x17c int[8]/+0x19c, 0x86a594, selector with 4, CharaWin,
selection class fields), `step5_charsel.md` with outcomes, and `step5_blocker.md` for the criterion
"8 simultaneous cursors / 8pl layout with 8 active slots" (not reached: catalog and estimate).

## 3. 1-4P regression risks to verify
| change | why it may affect 1-4P | check |
|---|---|---|
| B1 slot map +0x19c | active in every match | complete 4P race + results + "next race" |
| B2 8 GamePlayers always | players 4..7 tied to misc, state 0 (like 1..3 in 1P) | 1P race, periodic player-state log |
| C4 GetPad REPLACE | identical answers for N≤4 (clamp replicated) | menu/charsel 4P |
| S5.4 trampolines | active only with N>4 | charsel 4P → kart → race |
