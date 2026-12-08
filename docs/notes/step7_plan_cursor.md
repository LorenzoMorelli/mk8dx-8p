# Step 7 – pause cursor for players 5-8 and highlight colour (static analysis, main 4.0.1)

Base: `../img/main.bin` (offset = address), `../img/main.ann.asm`; comparison `../v305/main.ann.asm`; RomFS `../romfs-tmp/v4|v3/common.sarc`.
Extracts in `step7_data (unpublished data)/c_*.asm` and `c_btncursor_colorchange.txt`. `src/` not modified.
Labels: [VERIFIED] = read in the asm / words read from main.bin / RomFS data; [HYPOTHESIS] = to be confirmed in Eden.

Symptom reference (Eden log): the P4 hook (0x53e404) runs for pausers P5..P8, mask 0x800000ff, 2 buttons; (a) only with pausers
P1-P4 does the Continue/Quit cursor move; (b) the highlight is "almost always red".

## 0. Short answer

| | cause | certainty |
|---|---|---|
| (a) movement | the cursor **receives no events**: it reads the pads by itself in `0x8b0084` (per-frame update of the page), **unrolled on pads 0..3** (`0x8b00e0(cur,0..3)`); pads 4..7 are never read. Also the focus table `mgr+0xc68` has 4 entries (loop `cmp x20,#4` at 0x8bd96c) and the per-pad state is `cur+0x28+min(pad,0→)·0x20` (clamp `pad<4 ? pad : 0`) | [VERIFIED] |
| (a) confirmation (A) | the confirmation goes through the button scanner (0x8b4038 → 0x8b4174) but is conditioned by `0x8ae21c(item,pad)`: slot `clamp(pad)` in state ≥3 **and** slot index == button index. For pad ≥4 the slot is **0**, which our P4 hook immediately puts back in state 2 (it calls `0x8afaf0(cur,i)` for the non-pausers 4..7 → clamp → slot 0): with pausers P5..P7 A does nothing; with P8 A works only on Continue (initial index) | [VERIFIED] |
| (a) side effect | the same `0x8afaf0(cur,4..7)` of the P4 hook zeroes slot 0 even when the pauser is **P1**: in 5-8P P1 pauses but loses the active cursor (state 2: a key is needed to reactivate it) | [VERIFIED] code, on-screen effect [HYPOTHESIS] |
| (b) colour | the highlight is the graphic cursor `cm_L_BtnCursor_0i` of the global page `cm_Page_Cursor` (component 13 of the UI manager, `[0x8bf228()]+0x1d0+i·8`), **one per pad 0..3**; the colour is frame `i+1` of the `ColorChange` group, set **only once** at creation (0x49a9c4 `bl 0x442ca0`, only caller). Each site chooses the object with `clamp(pad)` → for pad ≥4 the cursor of P1 (yellow) is used. Frames 4.0.1: 1 yellow, 2 cyan, 3 **red** (255,65,65), 4 green, 5 red, 6 blue, 7 red, 8 blue, 9 purple, 10 orange | mechanism [VERIFIED] |
| (b) "red" | no path of the main produces a frame >4: a visible red cursor can only be object 2 (P3). For pausers P5..P8 the main shows the yellow of P1 (or no active cursor, see above), never the player's colour. The "almost always red" is not explained statically → diagnostics §5 | [HYPOTHESIS] |
| news 4.0.1 | `cm_Page_Cursor` 4.0.1 has **8** parts `cm_L_BtnCursor_00..07` (3.0.5: 4) and `ColorChange` reaches frame **10** (3.0.5: 6). The main 4.0.1 loops over the names 07..00 (0x49a958) but creates only 0..3 and **hides 04..07** (0x49a9cc); 3.0.5 creates 4 unrolled cursors without a loop. Frames 7..10 = red, blue, purple, orange = the colours P5..P8 of the `rc_Pause_SgOunce_00` panels | [VERIFIED] data and code; frame↔P5..P8 match [strong HYPOTHESIS] |

**Proposed fix (minimal, pause only, only with `view8::split`):**
1. **Change of the P4 hook** (0x53e404): for the non-pausers 4..7 update only the masks, **no `0x8afaf0`**; for pausers ≥4 call
   `0x8af3f4(cur, p, …)` (uses slot 0, free because P1 is not the pauser) and **recolour the graphic cursor 0** with frame `7+(p-4)`.
2. **TRAMPOLINE 0x8b0084** (`f81e0ff3`): if the cursor page is Race_Pause (0x6f) opened by a pauser p ≥4: during `Orig` temporarily
   turn off bit 0 of `page+0x1a8` (P1 must not drive the shared slot 0), then call `0x8b00e0(cur, p)`.
3. **Restoring the colour** (frame 1) on leaving the pause: in the existing `PageLinkHook` (0x8ba5fc) when `page+0xe8 == 0x6f`.

No clamp site is touched; in 1-4P and in all the other menus the behaviour is identical (see §4).

## 1. The cursor class (page+0x1b0) [VERIFIED] — `c_cursor_*.asm`

Object layout (from the sites of 0x8af3f4, 0x8afc54 init, 0x8b00e0):

| offset | meaning |
|---|---|
| +0x8 | owner page |
| +0x10 / +0x18 | number of entries / item array (item = button+0x30; item+0x58 = pad mask of the button = button+0x88, bit31 active; item+0x68 = index; item+0x78 visible; item+0x60 = cursor) |
| +0x20 | navigator (vt+0: `next(idx, keys)`) |
| +0x28 + s·0x20, s = 0..3 | **per-pad slot**: +0 state (0 none, 1/2 inactive, 3/4 active, 5..7 decided), +4 flag, +8 current index, +0xc, +0x10 previous index, +0x14..+0x1c position |
| +0xa8 / +0xac / +0xb0 | mask of movement keys / of reactivation / bit per pad (zeroed by 0x8b01ec) |

Slot 3 ends at +0xa8 and +0xa8.. are the masks: **the array cannot be extended in place** (the cursor would have to be reallocated and
15+ sites touched, plus the global table of the last index per page `[[0x1306e70]+0x60] + pageId·16`, 4 × s32 per page, index
`clamp(pad)` at 0x8af55c..0x8af5d0 / 0x8afbec / 0x8afc54). Discarded.

Functions:

| function | role | for pad ≥4 |
|---|---|---|
| **0x8b0084** (`f81e0ff3`) | per frame, called from 0x8bc45c with `page+0x1b0`: `0x8b00e0(cur, 0..3)` **unrolled** | **never called with 4..7** ← cause (a) |
| 0x8b00e0 (`f81c0ff7`) | `mgr=0x8bdc8c(); if (mgr+0xc68[clamp(p)] != page) return; if (!0x8ba634(page,p)) return; s=slot[clamp(p)]; if (s.state ∈ 5..7) return; pad=0x8bf158(p); t=pad+0x14;` state 2: `t & cur+0xac` → `0x8af3f4(cur,p,s.idx,t,1,0)`; state 3/4: `t & cur+0xa8` → `n = nav->next(s.idx,t)` → `0x8af3f4(cur,p,n,t,1,0)` | would work (clamp → slot 0, `0x8bf158(p)` → extra pad with the mod) |
| 0x8af3f4 (`d10303ff`) | selects: checks bit `1<<p` (not clamped) in page+0x1a8, slot `clamp(p)` (0x8af474/0x8af490), `0x8af87c` checks bit p in the item mask, sets state 4, focus-in event to the item (vt+0x58, ev+0x2c = p), `[0x8bf09c()]+0x30 |= 1<<p` (zeroed every frame at 0x8bf06c), `In` animation of the graphic cursor `clamp(p)` | slot 0 |
| 0x8afaf0 (`d101c3ff`) | "release": if bit p in page+0x1a8, slot `clamp(p)` (0x8afb48): state → 2 + focus-out event | **slot 0** ← hits P1 / the pauser |
| 0x8b01ec (`f81e0ff3`) | per frame (0x8bdac0/0x8bdba4): `0x8b0238(cur, 0..3)` unrolled, then `cur+0xb0 = 0` | slot 0 is drawn as pad 0 |
| 0x8b0238 (`d10403ff`) | drawing: if `mgr+0xc68[clamp(p)] == page` and slot state ≥4 (0x8b0310): graphic cursor `clamp(p)` positioned on the item (0x8ae628 = item vt+0x70), animations | — |
| 0x8ae21c (`f9403009`) | `item is selected by pad p` = slot `clamp(p)` state ≥3 && slot.idx == item+0x68 | slot 0 |
| 0x8affa4 / 0x8b0034 / 0x8aff64 / 0x8aff4c / 0x8afbec | decide animation (clamp 0x8affcc) / state 6,7 → 5,3/4 (0x8b0040) / focus loss (0x8aff70) / bit +0xb0 / last index (0x8afc1c) | slot 0 |

The other `cmp #4` cited are not clamps: 0x8af620 (`state == 4`), 0x8afff0 (`(state & ~1) == 4`), 0x8b0310 (`state >= 4`);
`sub #5; cmp #2/#3` = "slot in decided state 5..6 / 5..7".

**Focus per pad** [VERIFIED] — `c_focus_mgr_8bd890.asm`: UI manager (0x8bdc8c, object 0xda0 B ctor 0x8bcd80) `+0xc68` = 4 pointers
(memset 0x70 at 0x8bce10). Every frame 0x8bd890..0x8bd970, for pad 0..3 (`cmp x20,#4` 0x8bd96c, `f100129f`), assigns the topmost page
of the list with pad bit in `page+0x190` (0x8bd920), calling 0x8ba624/0x8ba614 (focus loss/gain). `page+0x190` = `0xffffffff` by
default (base ctor 0x8ba3b8 `mov w9,#-1` → 0x8ba43c). Therefore during the pause `mgr+0xc68[0]` = pause page [strong HYPOTHESIS: it is at the top of the list].

**Confirmation (A)** [VERIFIED] — `c_btn_events_435a5c.asm`, `c_scanner_event_8b4174.asm`: button (0x3d0 B, ctor 0x434d90, vtable
[0x13084e8]+0x10, item at +0x30) with its own scanner at +0xd8 (class 0x8b4010, registered on the item with 0x8ae9cc). Scanner 0x8b4038:
`0x8ae0d0(item,p)` (bit p in the mask +0x88, bit p in page+0x1a8) → 0x8b4174: `+0x24 & trig` (=1, written at 0x43552c) →
**`0x8ae21c(item,p)`** → event → item vt+0x58 = 0x435a5c → vt+0x90 = 0x435ba0 (decides: `0x8affa4(cur,p)`, link +0x158 with 0x8ba5fc).
With the mod the scanner already covers pad 4 (native) and 5..7 (BtnScanHook): only the cursor slot in state ≥3 on the right button is missing.

## 2. Why today with pausers P5..P8 the cursor is still [VERIFIED]

Sequence in vt75 0x53e0bc + P4 hook with pauser p (e.g. 4 = P5), multi (`pause+0x51d = 1`):
1. original loop i = 0..3 (non-pausers): `0x8afaf0(cur,i)` → slot i state 2; bit i stays in `page+0x1a8` (panels).
2. hook, i = 4 (pauser): masks +0x88 |= bit 4, `0x8af3f4(cur,4,btn0.idx,0,1,0)` → **slot 0** state 4, focus-in, graphic cursor 0 (yellow).
3. hook, i = 5,6,7 (non-pausers): `0x8afaf0(cur,i)` → clamp → **slot 0** state 2 + focus-out. The pauser's cursor is turned off.
4. every frame `0x8b0084` reads only pads 0..3: P5 can neither move (pad 4 never read) nor reactivate; A passes the scanner but
   `0x8ae21c(item,4)` sees slot 0 in state 2 → no confirmation. With pauser P8 step 3 does not happen after 2 (i = 7 is the last):
   slot 0 in state 4 on Continue → A confirms Continue, movement stays impossible.
5. with pauser **P1** (p = 0) step 3 applies for i = 4..7 → P1's slot 0 goes back to 2 right after the assignment (regression of the P4 hook).

The return with B (cancel, vt90 0x53ea20, scanner event of the page with `ev+0x2c == pauser`) does not depend on the cursor: it should
already work for P5..P8 [strong HYPOTHESIS, to be tested].

## 3. Highlight colour [VERIFIED except where indicated] — `c_page_cursor_49a8b8.asm`, `c_btncursor_442a84.asm`, `c_btncursor_colorchange.txt`

- Page `cm_Page_Cursor` (alloc 0x1f8 at 0x408efc, ctor 0x49a8c4, name 0x49a8b8), onCreate 0x49a8fc: loop `w22 = 0x41..0x3a`, name
  `"cm_L_BtnCursor_0" + ('0'+i)`, i = w22-0x3a = 7..0; **i ≤ 3** (0x49a968 `cmp x25,#3; b.hi`): alloc 0xc8, ctor 0x442a84(obj,i),
  0x8bbf04, `page[0x1d0+i·8] = obj`, **`0x442ca0(obj, i+1)`** (0x49a9c4, only caller in the whole main); **i ≥ 4**: pane found with
  0x725ad0 and made invisible (`+0x58 &= ~1`). The page has room only for 4 pointers (+0x1d0..+0x1e8; +0x1f0 float, +0x1f4 byte).
- 3.0.5 (0x49740c): 4 unrolled creations `cm_L_BtnCursor_03..00`, no loop nor "hide" branch → the 8-name loop is new code of 4.0.1.
- Cursor object (0x442ae4 = bind): groups 0 `In/Out`, 1 `Decide/Loop`, 2 `SizeChange` (0x442c7c), 3 **`ColorChange`** (0x442ca0:
  `0x8ad3c4(group3, (float)n, 0)`); only 0x442ca0 and the bind (frame 0) touch group 3.
- The pause button (`cm_L_CmnBtn_00`) has no colour animations (only InOut, Decide, Loop, OnOff): the coloured highlight is the
  overlapped graphic cursor.
- Choice of the object: `[0x8bf228()]+0x1d0 + clamp(pad)·8` in 0x8ae628 (0x8ae64c), 0x8af690, 0x8affd8 (0x8affcc), 0x8b02cc (0x8b0278),
  0x8b08ac (0x8b08a4), 0x8bd87c → pad ≥4 = **object 0 = yellow**.
- `ColorChange` colours (P_BtnCursorBase_00, RGB at the integer frame):

| frame | 4.0.1 | 3.0.5 |
|---|---|---|
| 1 | (255,200,0) yellow – P1 | same |
| 2 | (0,255,255) cyan – P2 | (0,120,255) |
| 3 | **(255,65,65) red – P3** | same |
| 4 | (60,230,10) green – P4 | same |
| 5 | (240,20,10) red | same (red team) |
| 6 | (0,120,255) blue | (10,50,220) (blue team) |
| 7..10 | (240,20,10) red, (0,60,255) blue, (120,0,255) purple, (245,28,0) orange | – (frameSize 6) |

  The 8pl pause panels show for P5..P8 red, blue, purple, orange = frames 7..10 → cursor colour for player k (0-based)
  = `k < 4 ? k+1 : k+3` [strong HYPOTHESIS].
- `PlayerColorIdxHook` (0x86a720 in 0x86a708) is irrelevant: 0x86a708 is not used by the cursor (the cursor colour does not go through there).

**Why "red"**: statically the main never reaches frames 5..10; a red cursor can only be object 2 (frame 3, P3).
For pausers P1..P4 the expected colour is the pauser's (with the regression on P1, §2.5); for P5..P8 yellow or no active cursor.
If in Eden red is seen even with pauser P1/P2/P4, then the drawn slot is 2 (or another cursor): verify with the diagnostics §5.

## 4. Fix

### 4.1 Corrected P4 hook (replaces the body of `PauseAssignExtraHook`, same site 0x53e404 `320007e8`)
```cpp
namespace pause8 {
    static int tint = 1;                                   /* current ColorChange frame of the graphic cursor 0 */
    static void TintCursor0(int frame) {                   /* 0x442ca0(obj, n): group 3 ColorChange, frame n */
        if (frame == tint) return;
        uint8_t* cp = mk8dx::Fn<uint8_t* (*)()>(0x8bf228)();             /* page cm_Page_Cursor (component 13) */
        uint8_t* g0 = cp ? *(uint8_t**)(cp + 0x1d0) : nullptr;
        if (!g0) return;
        mk8dx::Fn<void (*)(uint8_t*, int)>(0x442ca0)(g0, frame);
        tint = frame;
    }
    static int Owner(uint8_t* cur) {                       /* pauser >= 4 of the active pause that owns cur, otherwise -1 */
        if (!view8::split || !cur) return -1;
        uint8_t* pg = *(uint8_t**)(cur + 0x8);
        if (!pg || *(int32_t*)(pg + 0xe8) != 0x6f || !(*(uint32_t*)(pg + 0x1a8) >> 31)) return -1;
        int p = pg[0x51c];
        return (p >= 4 && p < 8 && p < view8::nLocal) ? p : -1;
    }
}
HOOK_DEFINE_INLINE(PauseAssignExtraHook) {                 /* 0x53e404, after the 0..3 loop of vt75 0x53e0bc; x19 = pause page */
    static void Callback(exl::hook::InlineCtx* ctx) {
        if (!view8::split) return;
        uint8_t* p = (uint8_t*)ctx->X[19];
        int pauser = p[0x51c], nb = *(int32_t*)(p + 0x1e8);
        uint8_t** btn = (uint8_t**)*(uintptr_t*)(p + 0x1f0);
        uint8_t* cur = *(uint8_t**)(p + 0x1b0);
        if (!cur) return;
        for (int i = 4; i < view8::nLocal && i < 8; i++) {
            uint32_t bit = 1u << i;
            if (i == pauser) {
                for (int k = 0; k < nb; k++) *(uint32_t*)(btn[k] + 0x88) |= bit;
                *(uint32_t*)(p + 0x1a8) |= bit;
            } else {
                for (int k = 0; k < nb; k++) *(uint32_t*)(btn[k] + 0x88) &= ~bit;
                if (p[0x51d]) *(uint32_t*)(p + 0x1a8) |= bit; else *(uint32_t*)(p + 0x1a8) &= ~bit;
                /* NO 0x8afaf0(cur,i): with i >= 4 it would hit slot 0 (clamp 0x8afb48) = P1 or the pauser */
            }
        }
        /* after the masks (also of the non-pausers): slot 0 (P1, already released by the original loop) becomes the pauser's */
        if (pauser >= 4 && pauser < 8 && nb > 0)
            mk8dx::Fn<void (*)(uint8_t*, int, int, int, int, int)>(0x8af3f4)(cur, pauser, *(int32_t*)(btn[0] + 0x98), 0, 1, 0);
        pause8::TintCursor0(pauser >= 4 && pauser < 8 ? 7 + (pauser - 4) : 1);
        Logging.Log("[mk8dx-8p] P4: pause of P%d, mask 0x%x, buttons %d, cursor colour %d", pauser + 1,
                    *(uint32_t*)(p + 0x1a8), nb, pause8::tint);
    }
};
```
- `0x8af3f4` after the loop: the pauser's bit in page+0x1a8 is already on (check 0x8af45c), slot 0 is in state 2 (or 0 with flag, first
  entry) as for a native P1 pauser [VERIFIED path]. With P1 pauser slot 0 is no longer touched → regression §2.5 solved.
- `TintCursor0(1)` also for pausers 1-4: restores yellow if an exit did not go through the restore.

### 4.2 TRAMPOLINE 0x8b0084 – reading the pauser's pad (`f81e0ff3`, `void (uint8_t* cur)`)
```cpp
HOOK_DEFINE_TRAMPOLINE(CursorPollHook) {                   /* 0x8b0084: 0x8b00e0(cur, 0..3) unrolled */
    static void Callback(uint8_t* cur) {
        int p = pause8::Owner(cur);
        if (p < 0) { Orig(cur); return; }
        uint32_t* m = (uint32_t*)(*(uint8_t**)(cur + 0x8) + 0x1a8);
        uint32_t save = *m;
        *m = save & ~1u;                                   /* P1 does not drive the shared slot 0 (0x8b00e0 -> 0x8ba634(page,0) false) */
        Orig(cur);
        *m = save;
        mk8dx::Fn<void (*)(uint8_t*, int)>(0x8b00e0)(cur, p);   /* slot clamp -> 0, mgr+0xc68[0], GetPad(p) = extra pad */
    }
};
/* exl_main, next to BtnScanHook: */
CursorPollHook::InstallAtOffset(0x8b0084);                 /* expected word 0xf81e0ff3 */
```
- Bit 0 is turned off only during `Orig` of 0x8b0084, which touches only the cursor: P1's panels (own scanners) are not affected
  [VERIFIED: 0x8b0084 calls only 0x8b00e0]. Without this, with slot 0 active a P1 direction would go from `nav->next` to
  `0x8af3f4(cur,0,…)`→`0x8af87c`, which in vanilla is never exercised with a pad without a bit in the buttons [risk avoided].
- Drawing: no hook. 0x8b01ec draws slot 0 as pad 0 with the graphic cursor 0 (recoloured) on the pauser's entry.
- Confirmation: with slot 0 in state 3/4 on the right index `0x8ae21c(item,p)` is true → the pauser's A decides (scanner already extended).

### 4.3 Restoring the colour on exit (in the existing `PageLinkHook`, 0x8ba5fc `b940e808`)
```cpp
/* at the top of PageLinkHook::Callback(page, link): */
if (page && *(int32_t*)(page + 0xe8) == 0x6f) pause8::TintCursor0(1);   /* Continue (+0x220) and buttons (+0x158) pass through here */
```
The exits from the pause use 0x8ba5fc: cancel (vt90 0x53ea64 `b 0x8ba5fc` with `pause+0x220`) and decide of the button (0x435c20 with
link +0x158) [VERIFIED]; other exits (forced end of race, disconnection) [HYPOTHESIS] → covered by `TintCursor0(1)` at the next
entry into the pause and, if needed, by a `TintCursor0(1)` also in SceneInitRace.

### 4.4 Discarded alternatives
- **Extending the slot array**: impossible in place (+0xa8.. occupied, §1) and 15+ sites + global table 4 × s32 per page.
- **Hooking all the clamps** (0x8af474, 0x8af490, 0x8afb48, 0x8afc1c, 0x8aff70, 0x8affcc, 0x8b0040, 0x8b0108, 0x8b0278, 0x8ae1e4,
  0x8ae228, 0x8ae274, 0x8ae64c, 0x8b08a4): memory for slots 4..7 would still be needed → same problem.
- **Real graphic cursors 4..7** (from the hidden parts `cm_L_BtnCursor_04..07` of 4.0.1, frames 7..10): creation in an array of the mod
  (the page has room for 4), hook of the 6 sites `+0x1d0[clamp]` and of the update loops of the cursor page (0x49aa1c, 0x49ab14,
  0x49ab78, 0x49abdc `cmp w1,#4`). Useful only if several players ≥5 must have a cursor at the same time (8-player menu): not for the pause.
- **Remapping the pauser onto a slot 0..3 by changing GetPad**: GetPad(s) is also needed by the L_SwitchBtn panels of players 1-4 → invasive.

## 5. Risks and tests in Eden
1. [strong HYPOTHESIS] `mgr+0xc68[0]` = pause page (focus of P1): if not, 0x8b00e0/0x8b0238 exit immediately. Diagnostics in CursorPollHook
   (only page 0x6f, one line every ~60 frames):
   ```cpp
   uint8_t* mgr = mk8dx::Fn<uint8_t* (*)()>(0x8bdc8c)(); uint8_t* pg = *(uint8_t**)(cur + 8);
   uint8_t* cp = mk8dx::Fn<uint8_t* (*)()>(0x8bf228)();
   for (int s = 0; s < 4; s++) Logging.Log("[mk8dx-8p] C: slot %d state %d idx %d focus=%d gfx=%p", s, *(int32_t*)(cur + 0x28 + s*0x20),
       *(int32_t*)(cur + 0x30 + s*0x20), *(uint8_t**)(mgr + 0xc68 + s*8) == pg, cp ? *(uint8_t**)(cp + 0x1d0 + s*8) : nullptr);
   ```
   This line also serves for (b): the slot with state ≥4 is the one drawn; if with pauser P1/P2/P4 slot 2 turns out active, the "red" is
   P3's cursor and the cause is upstream (pauser/pad index), not in the colour.
2. Pause from P1..P4 in 8P: cursor and colour of the pauser (P1 must work again); pause 1P/4P: identical (hooks inert without split).
3. Pause from P5..P8: moves with the directions, A on Continue/Quit, B returns to the race; colour red/blue/purple/orange (frames 7..10).
4. After the pause of P5..P8: in the menus P1's cursor yellow again (restore §4.3).
5. P1..P4 must not be able to move or confirm the pause of P5..P8 (masks +0x88 and bit 0 off during the read).
6. The memory of the last index of page 0x6f (slot 0) is shared between P1 and the pauser ≥5: at most the next pause of P1
   starts from "Quit" if the last pauser was on it [VERIFIED mechanism 0x8afbec; cosmetic impact].
7. `0x442ca0` changes only the frame of the static group: it applies at the next layout computation [strong HYPOTHESIS: it is also how the
   colour is set at creation].
