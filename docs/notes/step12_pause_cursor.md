# Step 12 – Pause / quit-dialog cursor for P5-P8: original flow at N = 8

Base: decompressed main 4.0.1 (`main.ann.asm`, `main.bin`), `src/program/main.cpp` at dd75cbb. Static only, nothing built or run.
Labels: [VERIFIED] = read in the asm/binary (address cited); [HYPOTHESIS] = needs an Eden measurement (field to log given).

## 0. Short answer

- The game has **no dynamic cursor colour**. `0x442ca0` (ColorChange frame) has exactly one caller in main, `0x49a9c4` in the onCreate
  of `cm_Page_Cursor` (0x49a8fc), with `w1 = i+1` (`0x49a9b8 sub w1,w22,#0x39`) [VERIFIED]. Graphic cursor *i* has colour *i+1* forever;
  the colour "follows the player" only because **slot i is drawn with graphic cursor i** (`cp+0x1d0+clamp(i)*8`, clamp sites F5/F7/F11/F14/F15/G5).
  So `TintCursor0` (recolouring graphic 0) has no counterpart in the game: it is the symptom patch. Q3's alternative does not exist.
- Pause and Dialog pick the slot **= the owner's pad index** directly: `0x8af3f4(cur, owner, idx, 0, 1, 0)` (pause loop 0x53e314, dialog
  0x49dc90 / 0x49ddb0) [VERIFIED]. With a 4-slot cursor an owner >= 4 is clamped to slot 0 = graphic 0 = P1 yellow.
- The original flow at N = 8 is therefore: **an 8-slot ("wide") cursor on the pause page and on the dialog, owner p >= 4 on slot V = p+4,
  drawn by graphic cursor p+4 (`cp+0x210+(p-4)*8`, `cm_L_BtnCursor_04..07`)**, which the mod already creates with frames 7..10
  (`Cur8GfxStoreHook` 0x49a9c0 sets `w1 = i+3` before `bl 0x442ca0` at 0x49a9c4) [VERIFIED]. The pause loop `cmp w20,#4` (0x53e3fc) is the
  4-limit to extend. All the clamp/focus/draw/poll/decide machinery of cur8 is generic (cursor object, not selection-specific) and applies.
- Result: `TintCursor0`, `PauseAssignExtraHook`, `DialogOwnerBtn8Hook`, the `pause8::Owner` branches of `CursorPollHook` and
  `Cur8ActivateHook` and the tint lines in `PageLinkHook`/`DialogClose8Hook` are all removed. Bugs (a) and (b) disappear because graphic
  cursor 0 is never recoloured.

## 1. Original flow (Q1)

### 1.1 Pause page 0x6f, vt75 = 0x53e0bc (vtable 0x1288638, vt75 at +0x258 = 0x1288890) [VERIFIED]
- 0x53e1f0..0x53e1fc: pauser = `[obj+0x3f3] - 1` stored in `page+0x51c`; 0x53e220: copied to `page+0x3d4` (later the dialog request owner).
- Loop `w20 = 0..3` (0x53e228..0x53e400, limit `cmp w20,#4` at **0x53e3fc = 0x7100129f**, `b.ne` 0x53e400):
  - `i == pauser` (0x53e234): every button `btn+0x88 |= 1<<i` (0x53e254..0x53e2e4), `page+0x1a8 |= 1<<i`, then
    **`0x8af3f4(cur=page+0x1b0, i, btn0+0x98, 0, 1, 0)`** (0x53e314) -> slot clamp(i) active (state 4), graphic clamp(i) "In".
  - otherwise: `btn+0x88 &= ~(1<<i)`; `page+0x1a8` bit i = `page[0x51d]` (multi) ; **`0x8afaf0(cur, i)`** (0x53e3f4) -> slot released.
  - `lsl w8,w22,w20` and `cmp w20,w10,uxtb` are generic: the body already works for i = 4..7.
- After vt75 the generic page entry 0x8bb3e8 calls `0x8afdd0(cur)` (0x8bb4fc, activation of slots 0..3 with pad i) and setFocus for the pads with
  bit in `page+0x190` (0x8bb504..0x8bb564; `+0x190 = -1` by default, page ctor 0x8ba3b8/0x8ba43c). Order in 0x8bb3e8 [VERIFIED]:
  `0x8afc54` memtab restore (0x8bb454) -> vt75 (0x8bb4d8) -> vt87 -> `0x8afdd0` (0x8bb4fc) -> setFocus 0..3 -> 0x8bb568 (Cur8PageFocusHook).

### 1.2 Dialog (page 7), vtable 0x12723e0, vt75 = 0x49d570 [VERIFIED]
- Owner: request copied by `0x49b640(dialog+0x1d0, req)` (`+0x14` -> `+0x1e4` at 0x49b68c/0x49b690) **before** the opening 0x49be54
  (callers 0x49bd38 -> 0x49bd48 and 0x49e8c8 -> 0x49e8ec). So `Dialog+0x1e4` is valid at DialogOpen8Hook (0x49bf0c).
- Opening 0x49be54: for pads 0..3 unrolled `+0x190 |= bit`, `setFocus(mgr,i,dialog)` + `0x8ba614(dialog,i)`; ends with `b 0x8bb3e8` (0x49bf18).
- vt75: `page+0x1a8 |= 1 << owner` (0x49d678..0x49d68c, generic `lsl`, also for 4..7); 2-button case: masks `|= 0x80000000` (0x49dc30..0x49dc4c),
  **`0x8af3f4(cur, owner, idx, 0, 1, 0)` at 0x49dc90**; 3-button case same at **0x49ddb0**; then an unrolled switch on owner 0..3 clears the
  other bits 0..3 of `+0x1a8` (owner >= 4: bits 0..3 all cleared, bit owner kept).
- Per frame 0x49df40: slot `clamp(owner)` read with G4 (0x49dfbc, already in kClampCmp) [VERIFIED].
- Close 0x49c118: setFocus(p, nullptr) 0..3, ends with `b 0x8bb3b8` (page state +0x120 = 2, no exit wait) [VERIFIED].
- Quirk: 0x49e050 (dialog type `+0x1dc == 0`) resets **graphic 0** (`ldr x0,[cp,#0x1d0]`, `bl 0x443008`) whatever the owner [VERIFIED];
  vanilla behaves the same for owners 1..3, not extended.

### 1.3 Colour [VERIFIED]
Only `0x442ca0` call: 0x49a9c4, frame = i+1 for graphic i. Selection of the graphic everywhere = `cp+0x1d0+V*8`; with the cur8 clamps V = p+4 for
p >= 4 on a wide cursor, i.e. `cp+0x210..0x228` = objects 04..07 with frames 7..10 = red, blue, purple, orange (P5..P8 of the 8pl pause panels,
step7_plan_cursor.md §3).

## 2. Wide cursor on pause/dialog (Q2)

### 2.1 What applies as is (generic, keyed on `Wide(cursor)`) [VERIFIED in main.cpp]
| piece | role for pause/dialog |
|---|---|
| kClampCmp F1..F15, G1..G5 + Cur8Clamp* | slot/graphic V = p+4: 0x8af3f4, 0x8afaf0, poll 0x8b00e0, draw 0x8b0238, decide 0x8affa4, 0x8ae21c (A confirm), G4 dialog per frame |
| Cur8FocP/D, foc[] shadow, FocusExtra, Cur8SetFocusHook, Cur8PageFocusHook | focus of pads 4..7 (poll/draw compare `mgr+0xc68[V]` with the page) |
| Cur8MemA/B/C, Cur8RestoreHook | last index per page for slots 4..7 (ids 0x6f and 7 < 0x88) |
| Cur8ActivateHook (wide part), Cur8DrawHook (n = 8), CursorPollHook (wide part: pads 4..7) | activation / draw / pad read of slots 4..7 |
| Cur8ExitWaitHook, Cur8IdleWaitHook, Cur8DecidedHook, Cur8AnyHook | page exit waits for the decide anim of slots 4..7, item vt+0x28 for them |
| Cur8GfxLoopHook, Cur8GfxBusyHook, Cur8GfxEnableHook (gated on `wideCur`) | Loop anim / busy (dialog checks 0x49ab04 at 0x49d33c) / enable of 04..07 |
| DialogOpen8Hook / DialogClose8Hook (gated on `wideCur`) | focus of pads 4..7 to the dialog and back, like 0x49be54/0x49c118 for 0..3 |

### 2.2 Selection-specific, NOT used here
`CwSlot`/`AsWide`/`CwDecideHook`/CW gfx hooks (variants windows), `p4`/`sel8*`, `SetWide`'s own activation loop (the pause/dialog vt75 and
`0x8afdd0` activate in the original order).

### 2.3 What is missing
1. Turning the pause cursor wide at the right point and extending the pause loop to `nLocal` (0x53e3fc).
2. Turning the dialog cursor wide when its owner is >= 4 (open) and back to 4 at close.
3. `wideCur` is a single pointer: the dialog opens while the pause cursor is wide. `SetWide(dialog,false)` would set `wideCur = nullptr` and
   `ShowPanes(false)` (hides panes 04..07) while the pause still needs them. Needs a one-level "under" for the dialog.

### 2.4 Graphic cursors 04..07 in the race
`cm_Page_Cursor` is the global component 13 of the UI manager (`0x8bf228` = `0x8bd0e8(mgr, 13)`), created once by onCreate 0x49a8fc, not per
scene [VERIFIED code; persistence confirmed by symptom (b): the tint of graphic 0 survives race -> menu]. With `kWords` `cmp x25,#7` (0x49a968)
the same onCreate creates 04..07 and `Cur8GfxStoreHook` gives them frames 7..10 [VERIFIED]. They exist in the race; panes 04..07 are hidden
(`ShowPanes(false)`) until `SetWide(true)` shows them. [HYPOTHESIS to check once]: boot log line `cur8: graphic cursors 00..03 …, 04..07 …` has
4 non-null 04..07 pointers and appears once.

## 3. Patch plan (Q4)

All new code is installed only inside the cur8 `if (ok)` block (needs `cur8::on`) and only if the pause-at-8 block is active (`pause8::active`).

| # | address | original word | type | registers / context | what it does |
|---|---|---|---|---|---|
| 1 | **0x53e3fc** | `7100129f` `cmp w20,#4` | word -> `7100229f` (`cmp w20,#8`, written with the other kClampCmp words before `rp.Flush()`), then **INLINE** `Pause8LoopHook` on the same address | x19 = pause page, w20 = i+1 (after `add` 0x53e3f8); hook runs before the cmp, NZCV-safe | `c = [x19+0x1b0]`. If `W20 == 4 && view8::split && view8::nLocal > 4 && c && !Wide(c)`: `cur8::SetWide(page, true, nLocal, /*entry*/false)` (slots 0..3 already done, V(i)=i for i<4). Then `lim = Wide(c) ? min(nLocal,8) : 4; if (W20 == lim) X20 = 8;` -> loop runs i = 4..nLocal-1 with the original body (masks, `0x8af3f4` for the pauser on slot p+4, `0x8afaf0` for the others). 1-4P: lim = 4 -> identical. w20 is dead after the loop (0x53e404..0x53e49c) [VERIFIED] |
| 2 | 0x49bf0c (existing DialogOpen8Hook) | `a9417bfd` | INLINE, extended | x19 = Dialog, x20 = mgr | before the focus loop: `o = [x19+0x1e4]`; if `view8::split && 4 <= o < min(nLocal,8) && cur8::wideCur && PageId(wideCur) == 0x6f` -> `SetWide(dg, true, n, false)` (sets bits 4..n-1 in the dialog buttons' +0x88 = the N=8 analogue of their default mask 0x8000000f, shows panes). Existing loop then gives focus of 4..n-1 to the dialog (SetFoc: focus loss on the pause slot, focus gain on the dialog slot, like 0x49be84/0x49be90 for 0..3) |
| 3 | 0x49c1ac (existing DialogClose8Hook) | `f94ada68` | INLINE, modified | x19 = Dialog, x20 = mgr | drop the `TintCursor0(1)` line; after the `SetFoc(p, nullptr)` loop: `if (Wide([dg+0x1b0])) SetWide(dg, false, 0)` |
| 4 | `cur8::SetWide` | - | C++ | - | (a) new parameter `entry` (default true = today's behaviour): when false skip the `SetFoc` + `0x8af3f4` activation loop (the game's vt75/0x8afdd0/Cur8PageFocusHook do it). (b) one level of nesting **for the dialog only**: in `w`: `if (wideCur && wideCur != c && PageId(c) == 7) wideUnder = wideCur;` in `!w`: `if (wideCur == c) { wideCur = wideUnder; wideUnder = nullptr; }` and call `ShowPanes(false)` only if `!wideCur`. `Reset()` clears `wideUnder`. Selection paths never hit the dialog branch -> unchanged |
| 5 | 0x8b0084 CursorPollHook | `f81e0ff3` (unchanged) | TRAMPOLINE, simplified | - | delete the `Owner()` branch (bit-0 masking + `0x8b00e0(cur,p)`): the wide branch already polls pads 4..7 |
| 6 | 0x8afdd0 Cur8ActivateHook | `a9be4ff4` (unchanged) | TRAMPOLINE, simplified | - | delete the `!Wide && Owner(c) >= 4` block |
| 7 | install block | - | - | - | remove the 0x53e404 check/installation from the pause block (replace by the 0x53e3fc word check in the cur8 block), remove 0x49dc50/0x49dd5c checks and installs |

**Obsolete (delete):** `PauseAssignExtraHook` (0x53e404), `DialogOwnerBtn8Hook` (0x49dc50/0x49dd5c), `pause8::tint`, `pause8::TintCursor0`,
`pause8::Owner`, `pause8::active` (keep only if used elsewhere as the "pause block installed" flag), the tint line in `PageLinkHook` (0x8ba5fc;
the hook stays for the kart round), the tint line in `DialogClose8Hook`. `pause8::pollHooked` stays (install bookkeeping of 0x8b0084).

**Lifetime of the wide pause cursor.** It is set at the first pause of a split race and stays 8-slot until the scene changes (`cur8::Reset()` in
SceneInitRaceHook / MenuPagesSetupHook clears `wideCur`, `foc[]`, panes). The pause vt76 is the shared empty `ret` 0x4618e8 [VERIFIED], and
un-widening at the decide (PageLinkHook) would cut the exit wait of slot p+4, so no earlier un-wide point is proposed. Side effect while racing:
`FocusExtra` runs per frame and `Vg(p>=4)` returns p+4 (any mod path asking the graphic of p >= 4 now gets the right colour instead of P1's).

## 4. Risks

1. [HYPOTHESIS] Graphic p+4 hidden by `SetWide(dialog,false)` (`0x443290`) is shown again on the pause after "No" through FocusExtra -> `0x8ba614`
   focus gain -> draw. Log: slot p+4 state of the pause cursor and `foc[p-4]` for 3 frames after the close.
2. [HYPOTHESIS] Dialog close (0x49c118) runs after its decide animation (dialog checks Busy 0x49ab04 -> `+0x15a0`); otherwise the decide anim of
   graphic p+4 is cut (cosmetic). Log: `Cur8GfxBusyHook` result at close.
3. Panes 04..07 stay visible during the race after the first pause (objects hidden): same state as panes 00..03 in vanilla. Check visually.
4. Pads nLocal..7 are not touched by the loop (lim = nLocal): their bits stay 0 (button ctor default 0x8000000f, page ctor 0x80000001).
5. Menu dialogs with an owner >= 4 are left as today (narrow condition `PageId(wideCur) == 0x6f`). `view8::split` stays set in the menus after
   an 8P race, so the old `Owner()` path also applied there; after this change those dialogs fall back to the vanilla clamp (slot 0). Open issue:
   log the owner of every Dialog opened in the menus to know if it can be >= 4.
6. Install dependency: without cur8 (step 3) the P5-P8 pause cursor is no longer handled (before it worked via slot 0). cur8 is always installed in
   practice.

## 5. Logs to add (diagnostic build)
- Pause8LoopHook (once per pause, at W20 == 4): pauser `page[0x51c]`, `lim`, `Wide`, `+0x1a8`, `cur8::wideCur`.
- After the loop (first frame of 0x8b0084 on the pause): slot states 0..7 and graphic V of the pauser (existing `cur8 diag` every 120 frames covers it).
- DialogOpen8Hook: owner, wide yes/no, `wideUnder`; DialogClose8Hook: `wideCur` after restore (must be the pause cursor).
- Optional: ColorChange frame of 04..07 read with `0x8ad4cc` once at the first wide pause (expect 7..10).

## 6. Eden tests (MK8DX_LOG=1 build)
1. 5P VS race. P5 presses + : cursor on Continue is **red** (frame 7); move with P5 up/down; P1-P4 cannot move it. B closes the pause.
2. 7P race, P7 pauses: cursor **purple**; Continue with A resumes the race.
3. 7P, P7 pauses -> Quit -> dialog: cursor purple from the first frame (no yellow flash); move between Yes/No with P7; **No** -> back in the pause,
   cursor purple on the pause again and movable.
4. Same, **Yes** -> back to the menu: the menu cursor of P1 is **yellow** (bug b).
5. 8P, P8 pauses: **orange**; Quit -> No -> Continue.
6. 8P, P1 pauses: yellow, works; P3 pauses: red (frame 3); quit dialog of P3 normal.
7. Regression 1-4P: 4P race, P2 pauses (cyan), Quit -> No -> Quit -> Yes.
8. Character selection 8P (step 5b/5c): P5-P8 cursors and variants windows as before; a quit dialog in the selection behaves as before.
Log checks: `cur8: cursor … of page 0x6f with 8 slots (N=…)`, no `dialog8` lines from the removed hook, `trampolines used N / 655` (lower).

## 7. Implementation and results (9 Dec 2026)
Implemented as in §3 (Pause8LoopHook 0x53e3fc with the word `cmp w20,#8`, DialogOpen8Hook/DialogClose8Hook, SetWide `entry` flag and
`wideUnder`); PauseAssignExtraHook, DialogOwnerBtn8Hook, TintCursor0 and the `Owner()` branches removed (trampolines 329 -> 327).
Reported problem: after quitting the race from the dialog of P5 the menu cursor kept P5's colour; when pressing "quit" the cursor flashed
yellow for a frame. Both came from recolouring graphic cursor 0.
Eden [VERIFIED log + user]: 7P pause of P5 and 6P pause of P6, quit dialog with 8 slots over the pause, owner's colour, closing returns
to the pause cursor, menu cursor yellow after quitting; character selection 6/7/8 unchanged. One 7P race start aborted in NVN queue
submit (0x684734) while the host swap was full (23/23 GB): not reproduced after freeing memory [HYPOTHESIS: host memory].
Second session: 8P pause of P6, quit -> No (dialog closed, wide cursor back to the pause, cursor still P6's) -> quit -> Yes; 4P race with the
pause of P2 (no 8-slot cursor, vanilla path): OK [VERIFIED log + user]. Not tested yet: console.
