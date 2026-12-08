# Step 9 – P5-P8 assists in the character/kart selection (static analysis, 4 Dec 2026)

Bug [VERIFIED by the user in Eden, 6 players]: in the character/kart selection P5 and P6 press L / Y / R and no assist changes;
for P1-P4 it does. In the pause the assists of P5-P8 work (step 7). Offsets = main 4.0.1; words read from main.bin.

## 1. Summary
The selection assists are the same L_SwitchBtn controls as in the pause (same class, ctor 0x51c088, onCreate 0x51c110), children of the
L_Name panels of the CharaParts 8pl page 0x12 (set B, step 5c). The input of a player i reaches the control only if **two** masks
have bit i:
1. control mask (obj+0x88 = ctl+0x58): onCreate 0x51c110 restricts it with a chain unrolled for i = 0..3; for i >= 4
   it stays 0x80000000 (no pad) [VERIFIED 0x51c348..0x51c42c];
2. mask of the owning page (CharaParts+0x1a8): the CharaParts onCreate sets it based on the number of L_Name with `cmp #3` ->
   0xf for any number > 3 [VERIFIED 0x4beeb4..0x4beeec].
In the pause the mod fixes point 1 "downstream" in BtnScanHook (only with `view8::split` != 0, i.e. after SceneInitRace) and point 2 on
the pause page (PauseFrame, `p+0x1a8 |= bit`). In the selection neither is extended: **most likely cause [strong HYPOTHESIS,
consistent with all static reads]**. Proposed fix following the "original flow with N = 8": extend the two sites at the source
(two inline hooks), then remove the downstream fix in BtnScanHook.

## 2. Input path of the assists in the selection [VERIFIED static]
- **L_Name panels**: the CharaParts onCreate (0x4be8d0) creates w20 panels (loop 0x4becbc..0x4bed28) calling the factory 0x4bef20 with
  player = w21 = 0..w20-1, saved in L_Name+0x108 (0x4befbc `str w25,[x23,#0x108]`). On 0x12 w20 = 8 (CharaPartsSlotCountHook
  0x4beb04), so L_Name_04..07 have player 4..7.
- **L_SwitchBtn children**: the L_Name onCreate 0x4bd9a4 (L_Name vtable 0x1278f38, entry +0x48) creates three L_SwitchBtn with descriptor
  0x51c070(&d, &type, L_Name+0x108, 0) at 0x4bdc90 (type 1 = Y), 0x4bdd40 (type 0 = L), 0x4bddf4 (type 2 = R); ctor 0x51c088: player in
  obj+0xc8 (0x51c0d8), type in obj+0xcc, +0xd0 = 0, +0xd1 = 1. Control at obj+0x30 with vtable 0x1285598 (the same one BtnScanHook
  recognises in the pause). Owning page = [L_Name+0x50] = the CharaParts (registration 0x8bc0c4 with x0 = [x20+0x50]).
- **Per-frame enabling**: L_Name vt+0x58 = 0x4be1b0 turns bit 31 of obj+0x88 of the three buttons on/off at the end of the entry
  animation; no index, it applies to all 8 panels.
- **Scanner**: every L_SwitchBtn has a scanner at obj+0xd8 (ctor 0x8b4010, linked to the control by 0x8ae9cc at 0x51c3b4), key in
  obj+0xf8 (0x51c2d0: L 0x800, Y 0x400, R 0x1000). The scanner 0x8b4038 tries pads 0..4 unrolled; BtnScanHook adds 5..7 with
  `padui::active8`. For each pad i: `0x8ae0d0(ctl,i)` = ctl+0x78 active, ctl+0x58 bit 31 **and bit i**, then `0x8ba634(ctl+0x20, i)` = page
  +0x1a8 bit 31 **and bit i**, page +0x120 == 4 (open), global block `0x8bf09c()+0x30 & (bit i | bit 31) == 0`, page 0xb +0x158 == 0.
- **Event**: 0x51cc2c (vt +0x68 of the object): with +0xd1 and source == scanner +0xd8 it calls the toggle 0x51cd34, which does
  `entry = 0x8be068(0x8bf158(+0xc8))` (already at 8: C1 0x8be078 `cmp #7`, B1i 0x86ec08 `cmp #7`) and writes entry+0x20c / +0x208 (+ kart) /
  +0x209 as in the pause (step7_plan_hud8.md §B.1).
- **Kart page**: with p5 set B the kart uses the same 0x12 (+0x3a8); the loop 0x4c1b88 that updates the buttons (0x4be2f0) is already extended
  (clamp 0x4c1b8c `cmp x21,#8`, +0x904 -> +0xa28 at 0x4c1b98). So the same fix applies to the kart [strong HYPOTHESIS].

## 3. Sites with the limit at 4

### S1 – mask of the L_SwitchBtn control (onCreate 0x51c110) [VERIFIED static]
- 0x51c348 `ldr w9,[x19,#0xc8]` (b940ca69) loads the player; chain 0x51c350..0x51c42c: i = 0 -> bit 0, 1 -> bit 1, 2 -> bit 2,
  3 -> bit 3 (bits 0..3 of the non-selected ones cleared); for i >= 4 the branch 0x51c424 `b.ne 0x51c380` (54fffae1) also clears bit 3 ->
  obj+0x88 = 0x80000000. All branches converge at **0x51c388 `add x21,x19,#0x108` (91042275)** right after the last write
  (0x51c384 `str w8,[x19,#0x88]`, b9008a68).
- Fix: **INLINE at 0x51c388**, x19 = L_SwitchBtn object. Callback: `pl = W(x19+0xc8); if (4 <= pl < 8) [x19+0x88] =
  ([x19+0x88] & ~0xff) | (1 << pl)`. No register modified (w8 is reloaded at 0x51c3c4 from +0xd0), no cmp/b.cond straddled.
  Equivalent alternative: TRAMPOLINE on 0x51c110 (d101c3ff `sub sp,sp,#0x70`), same write after Orig (the mask is read only by
  the scanner).
- Applies to all L_SwitchBtn (selection and pause): in the pause it already produces at creation the same value that BtnScanHook currently
  sets on the first frame. After S1 the "assists button" branch of BtnScanHook (main.cpp, `view8::split && vtable 0x1285598`) no longer fires
  (`m & 0xff` is not 0): to be removed in the same commit (downstream fix, no longer needed).
- Risk: low. In 1-4P there are no L_SwitchBtn with player >= 4 except those of 0x12, which in 1-4P stays closed (+0x120 != 4)
  and without the page bits 4..7 if S2 is conditioned on the number of panels (see below).

### S2 – mask of the CharaParts page (onCreate 0x4be8d0) [VERIFIED static]
- 0x4beeb8 `ldr w8,[x19,#0x1a8]` (b941aa68), then for w20 = 1 -> |1, 2 -> |3, 3 -> |7, > 3 -> |0xf (0x4beee0 `orr w8,w8,#0xf`
  32000d08, 0x4beee4 `cmp w20,#3` 71000e9f, 0x4beee8 `csel w8,w8,w9,hi` 1a898108); write **0x4beeec `str w8,[x19,#0x1a8]`
  (b901aa68)**. With w20 = 8 (page 0x12) bits 4..7 stay off; no other write of CharaParts+0x1a8 in the game (only writers
  in the framework: 0x8ba444, initial value 0x80000001) nor in the mod.
- Fix: **INLINE at 0x4beeec** (the hook runs before the `str`), x19 = page, w20 = number of L_Name already raised to 8 by
  CharaPartsSlotCountHook: `if (4 < W20 <= 8) W8 |= (1u << W20) - 1`. Same criterion as the game (bit per created panel), N = 8.
  Alternative without a new hook: in CharaPartsCreateHook (trampoline 0x4be8d0, after Orig) `page+0x1a8 |= (1 << n) - 1` with
  n = page+0x1e8 if n > 4.
- Risk: low/medium [HYPOTHESIS]. 0x12 receives input only when open (0x8ba634 requires +0x120 == 4), i.e. with 5-8 players. Other
  controls of 0x12 with bits 4..7 in their own mask: the L_Name panels and the children created by the loop 0x4bdba4 are born with 0x8000000f
  (ctor 0x8ad888), so they stay closed to pads 4..7; the set B of sel8b/p5 belong to pages 0x2e/0x31, not to 0x12. To be
  verified in the log that 0x12 has no page scanners of its own (events of P5-P8 towards vt+0x2d0 of the CharaParts).

### Existing downstream fix (pause) and why it is not enough in the selection [VERIFIED main.cpp]
- BtnScanHook fixes only the control mask and only with `view8::split` != 0 (set in SceneInitRace, never cleared in the menu):
  in the first selection it is 0; after a 5-8 player race the control mask would be fixed in the selection too, but the mask of the
  page 0x12 (S2) stays 0x8000000f: **assists stuck even after a race** [prediction HYPOTHESIS, verifiable].
- The pause page receives bits 4..7 from PauseFrame (`p+0x1a8 |= bit`): that is why it works in the pause.

## 4. Points already at 8 (no action) [VERIFIED]
L_Name creation loop (w20 = 8), player L_Name+0x108 = 4..7, enabling 0x4be1b0, scanner pads 5..7 (BtnScanHook with active8),
pad 4 in the original scanner (touch moved to idx 8), player entry (0x8be078, 0x86ec08), kart loop 0x4c1b88 (0x4c1b8c,
0x4c1b98), aid8 save/load (AidsSaveHook 0x3fe040 from 0x4c3c1c at end of kart; ProfileToEntriesHook 0x3fdd70 from 0x4b72d4 with
`sel8::slotsReady`).

## 5. Residual risks to measure
1. **entry+0x200 null for locals 4..7 in the menu** [HYPOTHESIS, crash risk on console]: the Y toggle (type 1) reads `[entry+0x200]+0x394`
   without a check (0x51cdac `ldr x8,[x0,#0x200]` then 0x51cdb0 `ldrb w9,[x8,#0x394]`); the mod itself checks entry+0x200 before using it
   (RebindByIndexHook, aid8::Apply). If in the menu it is null only for 4..7, after S1+S2 the Y key of P5-P8 would cause an unmapped read
   (in Eden 0, on the console a crash). Measurement: log in CharselEnterHook of `aid8::GpOf(i)` and `[+0x200]` for i = 0..7, plus sanitizer
   (use_gdbstub + recloop) while P5 presses Y. If null: ask for confirmation before any guard.
2. Global block `0x8bf09c()+0x30` [HYPOTHESIS]: bits 4..7 presumably always 0 (P5-P8 already navigate the grid on 0x2e, but that one
   goes through the same 0x8ba634): low risk.
3. Persistence: with the assists changing in the selection, the aid8 shadow is updated only at the end of the kart (0x4c3c1c) and in the race (0x535404); if
   going back from the kart without confirming, the original game for P1-P4 behaves the same way (no save) [HYPOTHESIS].

## 6. Confirmation before the patch (optional, with the debugger) and test afterwards
Confirmation of the hypothesis without code: Eden with GDB stub, selection at 6, manual interrupt; from the log `sel8b: selection set B built on
0x12 <nm>` take the address of 0x12; `x/wx nm+0x1a8` (expected 0x8000000f), and for an L_SwitchBtn of P5 (L_Name = [[nm+0x1f0]+8*4],
buttons = [[L_Name+0x118]+8*k]) `x/wx obj+0x88` (expected 0x80000000 or 0x8000000f.. with bit 31 depending on the animation). With
`set *(int*)(nm+0x1a8) |= 0x30` and `set *(int*)(obj+0x88) |= 0x10` (stepi, then continue) P5 should change that assist.

Log lines to add with the patch (MK8DX_LOG=1 build):
- S1: `[mk8dx-8p] aids8: L_SwitchBtn %p player %d type %d mask 0x%x page 0x%x` (first 24 times; page = id of [obj+0x50]+0xe8);
  expected 24 lines on entering the menu (8 L_Name x 3) with masks 0x...10/20/40/80 on page 0x12, and 3 x (N-4) in the pause.
- S2: `[mk8dx-8p] aids8: CharaParts 0x%x +0x1a8 = 0x%x (L_Name %d)`: expected 0x800000ff for 0x12, 0x8000000f for 0x16.
- One-off in BtnScanHook (diagnostic, then to be removed): `0x8ae0d0(ctl,pl)` true for pl >= 4 on a control 0x1285598.
- Already present: `aid8: saved assists 5-N ... (R=...)` at the end of the kart and `p6: saved` on SD.

Test in Eden (after the patch):
1. Start a 6-player game up to the character selection.
2. With P5 press L, then R, then Y: the assist icons under P5's name must change at every press. Repeat with P6.
3. Check that P1-P4 still change their own assists and that P5's keys do not change those of other players.
4. Choose the characters, go to the kart, repeat step 2 for P5 and P6.
5. Confirm the karts, start the race, open the pause with P5: the assists shown must be the ones chosen in the selection.
6. Leave the race, go back to the selection: the assists of P5-P6 must still be the chosen ones; repeat step 2.
7. Regression: 4-player game, the assists of P1-P4 in selection and in pause as before.

## Offset summary
| site | offset | original word | meaning | fix |
|---|---|---|---|---|
| S1 | 0x51c388 | 91042275 | confluence after the unrolled chain 0..3 of obj+0x88 (0x51c348..0x51c42c) | INLINE: obj+0x88 = (& ~0xff) \| 1<<pl for pl 4..7 |
| S1 alt. | 0x51c110 | d101c3ff | onCreate L_SwitchBtn | TRAMPOLINE, same write after Orig |
| S2 | 0x4beeec | b901aa68 | `str` CharaParts page mask (0xf for n > 3) | INLINE: W8 \|= (1<<W20)-1 if 4 < W20 <= 8 |
| S2 alt. | 0x4be8d0 | d10303ff | existing CharaPartsCreateHook | after Orig: page+0x1a8 \|= (1<<n)-1 |
| cleanup | BtnScanHook (0x8b4038, f81e0ff3) | – | assists mask branch with view8::split | remove after S1 |
| risk | 0x51cdac | f9410008 | Y toggle reads [entry+0x200]+0x394 without a check | measure entry+0x200 for 4..7 in the menu |
