# Step 8 – the P5-P8 box stays visible after the variants window is closed – static analysis

Date: 6 Nov 2026. Static analysis only: `src/` not modified, no build, no Eden/gdb.

**Bases used**
- `../img/main.bin`, `../img/main.ann.asm`;
- `src/program/main.cpp`: `cur8` (`V`, `Gfx`, `SetFoc`, `FocusExtra`, `CwSlot`, `AsWide`), `Cur8ActivateHook`, `Cur8DrawHook`,
  `CursorPollHook` (step 7 b), `Cur8SetFocusHook`, `Cur8FocusFrameHook`, the "p5fix D" block, `CwGfxCursorHook`/`CwCellGfxHook`;
- `step5b_plan_p7b.md` (placing the box in the window, fix 0x4553fc/0x455474 already applied).

Labels: [VERIFIED] = read in the disassembly and word checked in main.bin; [HYPOTHESIS] = to be confirmed in Eden.

## 0. Summary

**The P1-P4 box is not "hidden" by a hide call on close.** In the original game the last act on the graphic cursor
is the window's **decide**: `0x8affa4(CharaList cursor, p)`, called at 0x4b3f34 when the variant is chosen. It plays the **Decide**
animation on the graphic `cm_L_BtnCursor_0p` and turns the Loop off (`g+0xc0 = 0`). After that, both the CharaList (until it closes) and the
selection see the slot in state 7 and no longer touch the graphic. [VERIFIED]

**With the mod, for p = 4..7:**
- the decide runs **outside `AsWide`**: the CharaList cursor has 4 slots, so the F11 clamp (`cur8::V` = 0 for a non-wide cursor)
  gives `x21 = 0`;
- `0x8affa4` works on slot 0 (correct: it is the storage of the P5..P8 state in the window);
- but it also uses **gfx[0]**, i.e. P1's box, instead of gfx[s+4]. [VERIFIED]
- The P5..P8 box (gfx 04..07), shown with "In + Loop" by the `AsWide` drawing on the window cell, never receives the Decide and
  stays visible where it was. P1's box instead receives a spurious Decide. [VERIFIED the path; HYPOTHESIS that it is the Decide animation that
  makes the box disappear, see §2.3]

**Fix** (same step as the game, extended to 4..7, in the same style as step 7 b):
- a TRAMPOLINE hook on `0x8affa4` (word `f81d0ff5`);
- if the cursor is that of a CharaList of slots 4..7 (`cur8::CwSlot(c) == p`), the original decide runs inside
  `cur8::AsWide(c, p, …)`, exactly as already happens for activation, pad reading and drawing;
- in this way F11 gives V = p+4: slot V, which is the copy of slot 0, and gfx V = cm_L_BtnCursor_04..07.

With 1-4 players nothing changes: `CwSlot` is -1.

## 1. Original opening and closing path of the variants window (P1-P4) [VERIFIED]

| step | where | what it does on the cursor/graphic |
|---|---|---|
| A on a character with variants | selection cursor → `0x8affa4(selCur, p)` (F11) | slot p: 4→7 (5→6). gfx[p]: `0x442f5c(g,1)` (In+Loop) + `0x443320(g)` (Decide, `g+0xc0=0`) |
| type 2 event on the selection | 0x4bc014..0x4bc088 | `sel+0x904[p] = 5`, `sel+0x1a8 &= ~(1<<p)`, opens the CharaList 0x28+p (link `+0x660+p*0x28`, 0x4bc640/0x4bc648) |
| onEnter CharaList | 0x4b3160..0x4b3194 | `0x8bd5f8(mgr, p, CL)`: the selection loses focus (`0x8ba624`→`0x8aff64`: 6→7, 5→4, no graphic), the CL takes it (`0x8ba614`→`0x8aff4c`: `cur+0xb0 \|= 1<<p`); `CL+0x1a8 \|= 1<<p` |
| window open | drawing `0x8b0238(clCur, p)` state 4 | `vt+0x70` (0x46c15c→0x46c0a4→0x4552b8) places gfx[p] on the cell; `0x442f5c` (0x8b083c) shows it |
| **variant chosen** | **0x4b3f2c..0x4b3f34**: `0x8affa4([CL+0x1b0], [CL+0x1e8])` | **slot p: 4→7. gfx[p]: `0x442f5c(g,1)` (0x8b0000) + `0x443320(g)` (0x8b0008)**. Then `CL+0x2d0 = 0`, `+0x184 = 0x19`, return link `0x8ba5fc(CL, CL+0x2a8)` (0x4b3f50..0x4b3f64) |
| CL exit | 0x8bb8b8..0x8bb90c | waits until slots 0..3 are not in 5..6, then `vt+0x268` |
| drawing during the exit | `0x8b0238`, state 7 | 0x8b034c→0x8b078c: only size (0x443404) and 0x442c7c; at 0x8b0800 `state\|1 == 7` → jump to 0x8b0840: **neither places, nor shows, nor hides** |
| CL removed from the list | `0x8bd6d8` 0x8bd890..0x8bd960 | focus p → highest page with bit p in `+0x190` (selection): `0x8ba624(CL,p)` (no-op on 7), `0x8ba614(sel,p)` |
| selection drawing | `0x8b0238(selCur, p)`, slot p = 7 | same branch: no action on the graphic |

**Who hides the box in general.** The only calls to the hide functions are these [VERIFIED, grep `bl/b 0x44316c|0x443290`]:
- `0x8b0490` / `0x8b04c4` in `0x8b0238`: cursor without item, or state < 4, or inactive item with state ≠ 6/7;
- `0x8bd888` in `0x8bd6d8`: pad with no page having bit p and no previous focus.

On closing after a decide none of the three fires, because the state is 7 and the focus passes to the selection. So in the original game
**the only action on the graphic when the variant is confirmed is `0x443320` inside `0x8affa4`**. The index is `clamp4(p)` = p for P1-P4.

The graphic animations are defined in `0x442ae4` (strings in main.bin) [VERIFIED]:
- group 0 = "In"(0) / "Out"(1);
- group 1 = "Decide"(0) / "Loop"(1);
- then "SizeChange" and "ColorChange".

The functions that use them:
- `0x442f5c(g,1)` = In + Loop, `c0 = 1`;
- `0x443290` = Out + Loop stopped, `c0 = 0`;
- `0x443320` = if group 0 is on In: group 0 = In, group 1 = Loop at frame 0 and then **Decide from 1.0** (0x8ad300), `c0 = 0`.

## 2. Why the box stays for P5-P8

### 2.1 The decide of window 4..7 uses gfx[0] [VERIFIED]
- With the mod, `CL+0x1e8 = s` (4..7) (`CharaListSlotHook` 0x4b28d8). The CL cursor has 4 slots (`+0xbc = 4`, magic 'CUR8').
- `0x8affa4(c, s)`:
  - 0x8affcc `cmp w20,#4` is patched to `#8`, with the PRE `Cur8ClampF11`: `x8 = cur8::V(c, s)`;
  - the cursor is not wide, so **V = 0**;
  - 0x8affd0 `csel x21, x8, xzr, lo`: `x21 = 0`.
- 0x8affd8/0x8affdc: `x20 = [cp + 0x1d0 + 0*8]` = **cm_L_BtnCursor_00 (P1)**.
- 0x8affe4..0x8b0008: slot 0 is in state 4. The code shows **gfx 00** and applies the Decide to it; slot 0: 4→7 (0x8b000c..0x8b0020).
- The **slot** 0 is correct: it is where `AsWide` carries the P5..P8 state (`memcpy(s0, sv)` on exit). The **graphic** is not: the `AsWide` drawing
  (`Cur8DrawHook`, F14 with V = s+4) showed gfx[s+4] (0x8b083c), which stays "In + Loop" (`g+0xc0 = 1`, Loop driven by
  `Cur8GfxLoopHook`) in the last position: the variant cell in the window.
- After the decide nobody touches it any more:
  - CL drawing in state 7: no action (§1);
  - `SetFoc(p, selection)` from `FocusExtra`: `OwnsSlots(CL)` is false, so no `0x8ba624`; `0x8ba614(sel, p)` acts only on `+0xb0`;
  - selection drawing, slot V = 7: no action.

  The box therefore stays on screen until the slot is reactivated (B / return).

### 2.2 The other CL steps with p = s are already fine [VERIFIED]

| call in the CharaList class | gfx index with the mod | state |
|---|---|---|
| 0x4b3058 `0x8b0888(cur, s)` (F15, stops the animation) | `Vg(s)` = s+4 if `wideCur` | OK |
| 0x4b317c `0x8bd5f8(mgr, s, CL)` | `Cur8SetFocusHook` → `SetFoc` (non-wide CL → `0x443290(Gfx(s))`, then the `AsWide` drawing shows it again) | OK |
| activation / pad reading / drawing | `Cur8ActivateHook` / `CursorPollHook` / `Cur8DrawHook` inside `AsWide` | OK |
| placement in the window 0x4552b8 / alpha 0x46c10c / scale 0x49abc4 | `CwCellGfxHook` / `CwGfxCursorHook` / G5 | OK |
| **0x4b3f34 `0x8affa4(cur, s)` (decide)** | **F11 → V = 0 → gfx 00** | **wrong** |

Other callers of `0x8affa4`: only 0x435bf0 (`9411e8ed`, other class) [VERIFIED]. In 0x8affa4..0x8b0030 no other clamp.

### 2.3 Reservations [HYPOTHESIS]
1. **That the Decide makes the box disappear.**
   - It is deduced from the fact that for P1-P4 it disappears and that in the code there is no other hide on this path (§1).
   - The "Decide" bflan of `cm_L_BtnCursor_00` has not been opened. If it ended visible, P1's box would also stay on the
     window, which contradicts the observation reported by the user.
2. **That the decide is called outside `AsWide`.**
   - 0x4b3f34 is in the event handler of the CL page (`0x4b31fc` = vt+0x2e0, vtable at 0x1278048, pointer at 0x1278328);
   - that handler is called from `0x8bbef4`, which in turn is called by the message/link delivery 0x8b2020..0x8b2fbc of the page manager;
   - it is not called by the pad reading 0x8b00e0 (which ends in `0x8af3f4`).
   - If instead it were inside `AsWide`, `CwSlot` would be -1 (cursor temporarily wide) and F11 would already give V: the defect would not
     come from here. The log line of §4 distinguishes the two cases.
3. **Current side effect.** For every variant chosen by P5..P8, P1's box (gfx 00) receives `0x442f5c` + Decide in its last
   position: a flash of P1's box. It disappears with the fix.

## 3. Proposed fix (original flow with N = 8)

### 3.1 Hook
```cpp
HOOK_DEFINE_TRAMPOLINE(CwDecideHook) {      /* 0x8affa4(cur, p) decide; from the CharaList at 0x4b3f34 with p = CL+0x1e8 = 4..7 (slot 0 as V = p+4) */
    static void Callback(uint8_t* c, int32_t p) {
        int s = cur8::CwSlot(c);
        if (s >= 4 && p == s) {                                   /* variants window of slots 4..7: same decide on slot/gfx V */
            int32_t before = *(int32_t*)cur8::Slot(c, 0);
            cur8::AsWide(c, s, [&] { Orig(c, p); });
            cur8::cwDec++;
            uint8_t* g = cur8::Gfx(s);
            Logging.Log("[mk8dx-8p] p8v: decide window P%d slot0 %d->%d gfx%d=%p c0=%d", s + 1, before,
                        *(int32_t*)cur8::Slot(c, 0), s, g, g ? g[0xc0] : -1);
            return;
        }
        if (*(uint32_t*)(c + 0xb8) == cur8::kMagic && *(int32_t*)(c + 0xbc) == 8 && cw8::SlotOfId(*(int32_t*)(*(uint8_t**)(c + 8) + 0xe8)) >= 4)
            Logging.Log("[mk8dx-8p] p8v: decide window P%d INSIDE AsWide (fallback 2)", p + 1);   /* diagnostics only */
        Orig(c, p);
    }
};
```
- `cur8::cwDec` is a diagnostic counter: it must be added to `static int cwAct, cwDraw;` (line 2227) as `cwAct, cwDraw, cwDec;`.
- The second log line (CL cursor temporarily wide) only serves to close reservation 2 and can be removed after the test.
- `cw8` is defined after `cur8`: the hook must be placed after `namespace cw8`, for example next to `CwGfxCursorHook` (line ~4155).

**What it does inside `AsWide`** [VERIFIED on the code of 0x8affa4 and of `AsWide`]:
- `c+0xbc = 8`, so `Wide(c)` is true and F11 gives `x8 = V = s+4`;
- `cmp w20,#8` with p = 4..7 → `lo` → `x21 = V`;
- 0x8affd8: `cp + 0x1d0 + V*8` = `cp + 0x210 + (s-4)*8` = **cm_L_BtnCursor_04..07**;
- 0x8affe4 / 0x8b000c: `c + 0x28 + V*0x20` = `Slot(c, s)`, which holds the copy of slot 0 → state 4→7 (5→6);
- on exit `AsWide` copies slot V back into slot 0 and restores V and `+0xbc = 4`.

**Registers / ABI.** It is a trampoline at the function start, not an inline hook:
- it reads `x0` (cursor) and `w1` (p);
- it does not write caller registers: `0x8affa4` is `void` (the caller at 0x4b3f38 reloads `w2` from `[x19+0x1e8]`);
- first instruction `f81d0ff5` `str x21,[sp,#-0x30]!`, not PC-relative: it can be moved into the trampoline;
- the inline F11 PRE at 0x8affcc stays where it is and works inside `Orig`.

### 3.2 Installation
In the step 3 block (`cur8`), where `Cur8ActivateHook`/`Cur8DrawHook` are installed (lines ~5270-5277):
- add the word to `cur8::kHookWords`: `{0x8affa4, 0xf81d0ff5},   /* T decide (variants window 4..7, step 8) */`;
- install: `CwDecideHook::InstallAtOffset(0x8affa4);`.

Alternatively it goes in the p5 block, next to `CwGfxCursorHook::InstallAtOffset(0x46c10c)` (line 5383), with a check
`*(uint32_t*)(base + 0x8affa4) == 0xf81d0ff5`.

Cost: +1 trampoline (JIT capacity already raised to 0x8000).

### 3.3 Word table (verified in main.bin)
| type | address | word | role |
|---|---|---|---|
| new (T) | 0x8affa4 | f81d0ff5 | `CwDecideHook` |
| reference | 0x8affcc / 0x8affd0 | 7100129f / 9a9f3115 | F11 (`cmp` patched to `#8` + PRE) and `csel x21` |
| reference | 0x8affd8 / 0x8affdc | 8b150c08 / f940e914 | gfx = `[cp+0x1d0+x21*8]` |
| reference | 0x8affe4 / 0x8b0020 | 8b151668 / b9002909 | slot x21 and state write |
| reference | 0x8b0000 / 0x8b0008 | 97ee4bd7 / 97ee4cc6 | `bl 0x442f5c` / `bl 0x443320` (Decide) |
| reference | 0x4b3f2c / 0x4b3f30 / 0x4b3f34 | f940da60 / b941ea61 / 940ff01c | `x0 = CL+0x1b0`, `w1 = CL+0x1e8`, `bl 0x8affa4` |
| reference | 0x435bf0 | 9411e8ed | only other caller (other class, `CwSlot` = -1) |

### 3.4 What does not change
- **1-4 players and P1-P4 in 5-8P:**
  - `CwSlot` is -1 for the cursors of the CharaLists 0x28..0x2b, of wide cursors and of every other page, and if `p4::one` is false;
  - even with `CwSlot ≥ 4`, `p == s` is required.

  So `Orig(c, p)` runs identically.
- Exit with **B** from the window (0x4b3254, without decide): not touched. The selection reactivates slot V (0x4b5610 → `0x8ba814` G2) and the
  box returns to the grid as today.
- No patched word, no extra clamp: the step the game does for 0..3 is extended to 4..7, in the same way
  (`AsWide`) already used for activation, pad reading and drawing of the same window.

## 4. Verification in Eden (`MK8DX_LOG=1` build)
Test: 5 players, P5 picks Yoshi → variants window → picks a color.

Expected in the log, one line per variant chosen:
`p8v: decide window P5 slot0 4->7 gfx4=0x... c0=0`

- `c0=0` = the Decide started on P5's box;
- `gfx4` must be the pointer of cm_L_BtnCursor_04 printed by `cur8: cursori grafici …` (`Cur8GfxCreateHook`).

Expected on screen:
- on confirmation P5's red box plays the confirm animation on the window cell and disappears like P1's;
- P1's box no longer flashes.

Diagnostic cases:
- **No `p8v` line** → the decide does not go through 0x8affa4 with the CL cursor, or `CwSlot` fails: check `p4::one` and
  `cw8::ready`.
- **"DENTRO AsWide" line** → reservation 2: the decide was already on the right graphic and the cause is something else.
- **Line present, `c0=0`, but the box stays** → reservation 1: the Decide does not hide. In this case compare with P1 by adding a
  line on the state of the graphic's animation groups (`[[g+0x70]]+0x28`, with 0 = In) in block D of `CharselFrameHook`, before
  looking elsewhere.

Minimal regression: 4 players, P1 with Yoshi → no `p8v` line, behaviour identical to before.
