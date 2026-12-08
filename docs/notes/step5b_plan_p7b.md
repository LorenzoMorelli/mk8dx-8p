# Step 5b – step 7b: the box of the variants window of P5-P8 stays on the grid – static plan

Date: 3 Nov 2026. Static analysis only: `src/` not modified, no build.

**Bases used**
- `../img/main.bin`, `../img/main.ann.asm`;
- observations: `step5b_data/eden_5b8_riquadro_griglia.png`, `step5b_data/eden_log_5b8.txt` (`D:` lines);
- current code: `src/program/main.cpp` (namespace `cur8`, `Cur8DrawHook`, `CursorPollHook`, `CwGfxCursorHook`, "p5fix D" block).

**Verification**: `step5b_data/p7b_verify.py` → `p7b_verify.txt`, **0 errors**.

Labels: [VERIFIED] = read in main.bin; [HYPOTHESIS] = to be confirmed in Eden.

## 0. Summary

**Cause [VERIFIED].** The box of a variants window is **not placed by `0x8ae628`**, the generic items function that has the F5
clamp. It is placed by the window itself:
- the only cursor item of the CharaList is the **window part** (`part+0x30`);
- its **vt+0x70 is `0x46c15c` → `0x46c0a4(part, p)` → `0x4552b8(part, p)`**;
- `0x4552b8` writes the global matrix of the graphical cursor `cm_Page_Cursor+0x1d0[clamp4(p)]` with **two unpatched `cmp w20,#4` clamps**
  (0x4553f4 and 0x455468).

For P5..P8 (p = 4..7) the placement therefore ends up on **P1's cm_L_BtnCursor_00**. In the same frame `0x8b0238` **shows** `cm_L_BtnCursor_04..07`
(gfx V, 0x8b083c → 0x442f5c), which however keeps the last matrix it received. The flag 0x40 "user global matrix" makes the layout not
recompute it. That matrix is the grid cell on which the player had pressed A.

**Fix.** A new inline hook, the same callback on two addresses (0x4553fc and 0x455474): with p = 4..7 the graphic index becomes p+4
(slot +0x210..). No existing hook needs to be touched. 1-4P identical: p < 4 is not touched and in vanilla `0x4552b8` never receives p ≥ 4.

## 1. Chain [VERIFIED]

### 1.1 Who is the CharaList cursor item
- onCreate CharaList (0x4b28a4):
  - `0x468ea0` builds the window part (0x398 bytes) and saves it in `CharaList+0x1d0` (0x4b2930);
  - `0x468ef4` uses `x25 = part+0x30`, i.e. the item, and registers it with `0x8af3c0(CharaList+0x1b0, x25)` at 0x469230 (`item+0x60` = cursor).
- This explains `item=1` in log D. The variants are **not** cursor items: the window handles them internally (cell `part+0x168/+0x16c`).
- Item vtable: GOT 0x1308ce0 = 0x126d8a8, +0xc8 (0x468ecc). It contains:
  - **vt+0x60 = 0x46c1ec**, used by the "active?" check at 0x8b0318;
  - **vt+0x70 = 0x46c15c**: `sub x0,x0,#0x30; b 0x46c0a4`.

  For comparison, the generic button (`L_ChangeBtn`, GOT 0x1308548) has vt+0x70 = 0x8ae628.

### 1.2 The drawing 0x8b0238 (CharaList cursor, `AsWide` with V = s+4)
- `w21` = **raw** p (0x8b0268). The F14 and `Cur8FocD` patches use V only for the slot, the focus and the graphic `x20 = cp+0x1d0[V]`. So
  `x20` = cm_L_BtnCursor_04..07 and is correct.
- State 4 → 0x8b0810..0x8b0820: `vt+0x70(item, w21)`, called with **raw p = s** and not with V.
- Then 0x8b083c: `0x442f5c(x20, …)` **shows** the graphic V at the point where it is.

### 1.3 The window placement: `0x46c0a4(part, p)` → `0x4552b8(part, p)`

| point | what it does | state with p = 4..7 |
|---|---|---|
| 0x46c0f8 | `bl 0x4552b8(part, p)`: **placement** | **wrong** |
| 0x46c100/0x46c10c | graphic for `0x8ae048` (**alpha** only) | already correct (p5fix + `CwGfxCursorHook`) |
| 0x46c148 | `0x49abc4(cp, p, s)` (**scale** only, if `part+0x2d0 == 2`) | already correct (G5, `Vg`) |
| **0x4552b8** | `x19 = cp` (0x4552e8), `w20 = p` (0x4552d4, never rewritten). Chosen cell → position | — |
| 0x4553f0..0x4553fc | `sxtw x8,w20; cmp w20,#4; csel x8,x8,xzr,lo; add x19,x19,x8,lsl #3` | **clamp to 0** |
| 0x45540c/0x455418 | `0x8adfb0([x19+0x1d0]+0x30, mtx)`: copies the global matrix and sets the flag 0x40 (0x8adfdc) | writes to **gfx 00** |
| 0x45542c, 0x455444 | `0x443404` (size) and `0x8ae048` (alpha) on the same graphic | gfx 00 |
| 0x455464..0x455474 | "no cell" branch (`cbz x22` at 0x45533c): same clamp, then alpha only (0x455498) | gfx 00 |

Callers of `0x4552b8`: only 0x46c0f8 (variants window) and 0x4554a0, the vt+0x70 thunk of the base part [VERIFIED].

### 1.4 Why it works in vanilla and not for P5-P8
- **P1..P4**: the CharaList cursor is in slot p, `vt+0x70(item, p)` → `0x4552b8(part, p)` → `gfx[p]`. The same object that the
  drawing shows is also placed on the variant.
- **P5..P8**:
  - `0x8b0238` shows `gfx[s+4]`;
  - `0x4552b8` places `gfx[0]`, i.e. P1's;
  - the matrix of `gfx[s+4]` stays the one last written by `0x8ae628` of the wide selection cursor, i.e. the grid cell.
- Everything matches log D:
  - `g+c0=1`, because 0x442f5c sets it to 1;
  - `pane+58=d3`;
  - `draw` grows by 2 per frame (P5 and P8);
  - `foc=1`.
- The colours of the two frames in the screenshot also match: Shy Guy red (frame 7 = P5) and Link orange (frame 10 = P8).
- Side effect (before the fix): two open windows (P5 and P8) fight over `gfx 00` every frame (matrix and alpha). It is not visible
  because P1 has already decided, but it is wrong.

### 1.5 Ruled out: the wide selection cursor does not redraw P5-P8 [VERIFIED]
- Order of the drawings (0x8bda78..0x8bdad0): the pages are scanned from the top. First the CharaList (above), then the selection. The loop
  0x8bdb5c..0x8bdbb4 only applies to pages with `+0x194 ≠ 0`.
- For the selection, `0x8b0238(sel, 4)` with F14 gives V = 8 and `Cur8FocD` gives `foc[0]`, which is the CharaList (`foc=1`). The function **exits at
  0x8b0294** without touching the graphic.
- Between the two drawings nobody changes `foc`: `FocusExtra` runs in 0x8bd6d8, not in the drawing loop. The condition `foc[s-4] == CharaList` holds
  at every drawing of the CharaList, as the `draw` counter shows.
- In the cursor code the only writers of the graphic position are:
  - vt+0x70 (0x8b07dc/0x8b0814; 0x8be33c is pad code);
  - 0x8b0880 (decision animation, states 5/6).

  `0x8b0888` (F15) and `0x4433ac` only stop the animations. `CursorPollHook`, `Cur8DecidedHook`, `0x8af3f4` and `FocusExtra` place nothing.
- Scan (section 6 of the script): all the `cmp #4 / csel xzr` that index `cm_Page_Cursor+0x1d0` after `bl 0x8bf228` are covered
  (F5, F10..F15, p5fix 0x46c100). The only uncovered ones are **0x4553f4 and 0x455468**.

## 2. Fix

### 2.1 New hook (next to `CwGfxCursorHook`, in `main.cpp`)
```cpp
HOOK_DEFINE_INLINE(CwCellGfxHook) {   /* 0x4553fc add x19,x19,x8,lsl #3 and 0x455474 add x8,x19,x8,lsl #3 in 0x4552b8(part, p):
                                         graphical cursor placed by the variants window, p 4..7 -> slot +0x210.. (the csel has already zeroed x8) */
    static void Callback(exl::hook::InlineCtx* ctx) {
        uint32_t p = ctx->W[20];                         /* w20 = p (0x4552d4), unchanged up to both points */
        if (p - 4u < 4u) { ctx->X[8] = p + 4; cur8::cwCell++; }
    }
};
```
- `cur8::cwCell`: diagnostic counter, to be declared next to `cwAct` and `cwDraw` (`static int cwAct, cwDraw, cwCell;`).
- The first words are non-PC-relative instructions [VERIFIED]:
  - 0x4553fc `8b080e73`;
  - 0x455474 `8b080e68`.

  The callback runs before the original instruction, like `CwGfxCursorHook` on 0x46c10c.
- No word patch: the `cmp #4` stay, because the callback rewrites `x8` after the `csel`.

### 2.2 Installation (`if (p4::on)` block of step 5, in the `ok` check and in the installation)
```cpp
        for (auto [o, v] : {std::pair<uint32_t, uint32_t>{0x4553f4, 0x7100129f}, {0x4553fc, 0x8b080e73},
                            {0x455468, 0x7100129f}, {0x455474, 0x8b080e68}})
            if (*reinterpret_cast<uint32_t*>(base + o) != v) { ok = false; Logging.Log("[mk8dx-8p] p7b: unexpected word at %x", o); }
        ...
            CwGfxCursorHook::InstallAtOffset(0x46c10c); CwCellGfxHook::InstallAtOffset(0x4553fc); CwCellGfxHook::InstallAtOffset(0x455474);
```
- The graphic slots 04..07 at +0x210 are needed, created by cur8 (0x49a968 + `Cur8GfxStoreHook`). It is the same dependency as `CwGfxCursorHook`, which
  is already in this block.
- Two inline hooks are added. The JIT capacity must be considered (+2 trampolines).

### 2.3 1-4P identical
- With p < 4 the callback does nothing.
- In vanilla `0x4552b8` receives p from `0x8b0238` (always 0..3) and from the thunk 0x4554a0, so the mod only changes the cases p ≥ 4:
  - the `AsWide` of the window;
  - a possible wide cursor on a base part. Today it does not exist: the grid items use 0x8ae628 and work.
- The pause (`pause8`) only draws p < 4.

### 2.4 Expected result in Eden
- When P5's (P8's) window opens the red (orange) frame **disappears from the grid** and appears on the current variant cell
  in the window.
- It moves with P5's (P8's) pad and on confirmation behaves as for P1.
- With P5 and P8 open together the two frames are independent.
- P1's cursor (gfx 00) is no longer moved or faded by windows 5-8.

## 3. Diagnostic log (only if in Eden the box stays out of place)
In block D of `CharselFrameHook` (every 60 frames, window open), after the two current lines:
```cpp
auto Tr = [](uint8_t* g, int k) -> float {            /* global translation of the root pane of the graphic: [[g+0x40]+0x18]+0x7c/+0x8c */
    uint8_t* l = g ? *(uint8_t**)(g + 0x40) : nullptr; uint8_t* pn = l ? *(uint8_t**)(l + 0x18) : nullptr;
    return pn ? *(float*)(pn + 0x7c + 0x10 * k) : 0.0f; };
uint8_t* g0 = cur8::Gfx(0); uint8_t* gw = cur8::Gfx(4 + j);
Logging.Log("[mk8dx-8p] D7b: P%d cell=%d gfx0=(%.0f,%.0f) gfx%d=(%.0f,%.0f) win=(%.0f,%.0f) cell=%d,%d", 5 + j, cur8::cwCell,
            Tr(g0, 0), Tr(g0, 1), 4 + j, Tr(gw, 0), Tr(gw, 1), Tr(part, 0), Tr(part, 1),
            part ? *(int32_t*)(part + 0x168) : -1, part ? *(int32_t*)(part + 0x16c) : -1);
```
- `Tr(part)` reads `[part+0x40]+0x18` = `[item+0x10]+0x18` (item = `part+0x30`), the root pane of the window, like 0x8adf40. For the
  graphics `g+0x40` = `(g+0x30)+0x10`, same structure.
- Expected after the fix:
  - `cell` grows by 1 per open window at every frame;
  - `gfx{4+j}` close to `win` (within half a window), changes with the cell.

  If `cell` stays 0, the state 4 → vt+0x70 branch is not reached: check `vt+0x60` = 0x46c1ec and `0x8adf40` of the item.
- Before the fix: `gfx0` follows the window and `gfx{4+j}` stays still on the grid cell.

## 4. Address table (verified, `p7b_verify.txt`)
| type | address | word | action |
|---|---|---|---|
| new (H) | 0x4553fc `CwCellGfxHook` | 8b080e73 | `x8 = p+4` for p 4..7 (branch with cell) |
| new (H) | 0x455474 `CwCellGfxHook` | 8b080e68 | same (branch without cell, alpha only) |
| check | 0x4553f4, 0x455468 | 7100129f | clamps left unchanged |
| reference | 0x46c15c (vt+0x70 window item), 0x46c0a4, 0x4552b8, 0x8b0814/0x8b081c (vt+0x70 with raw w21) | — | — |
