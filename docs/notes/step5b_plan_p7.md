# Step 5b – step 7: variant window glitches at 8 and "Switch 2 style" layout – static plan

Date: 3 Nov 2026. Static analysis only: `src/` not modified, no build.

**Bases used**
- `../img/main.bin`, `../img/main.ann.asm`;
- RomFS 3.0.5/4.0.1 in `../romfs-tmp` (`v3/menu.sarc`, `v4/menu.sarc`, `menu4/mn_CharaKartSlct_{8pl,6pl,Multi}`, `menu4/mn_L_CharaWin_00.szs`,
  `v4/common.sarc` → `cm_L_BtnCursor_00`);
- observations: `step5b_data/eden_5b7_charsel_varianti.png`, `eden_log_5b7.txt`;
- Switch 2 references: `step5_data/ref_switch2_charsel_8p.jpg`, `ref_switch2_kart_8p.jpg`.

**Verification**: `step5b_data/p7_verify.py` → `p7_verify.txt`, **0 errors**. The script checks the cited words, the strings, the frames
`G_Ptn_00` 3.0.5/4.0.1 and the N_Player/N_Window positions 8pl/Multi. The bflyt/bflan parsers are in `p7_lyt.py` and `p7_flan.py`.

Labels: [VERIFIED] = read in main.bin/RomFS or measured on the screenshot; [HYPOTHESIS] = to be confirmed in Eden.

## 0. Summary

| glitch | cause | fix |
|---|---|---|
| **(a)** big windows "in the corners" covering the names | The `CharaWinPosHook` **fires**: the position is already the 8pl one (N_Player_0s + N_Window_0s). The problem is the **scale**. For the window 0x4694cc sets frame 0 or 1 of `G_Ptn_00` (scale of `N_SC_00` 1.0 / 0.65) and today it comes out 1.0. The RomFS 4.0.1 has **two new frames, 2 = 0.4 and 3 = 0.3**, absent in 3.0.5 and never set by the Switch 1 main [VERIFIED] | In the callback of `CharaWinPosHook` (same address, no new hook): with 5-8 players `Ptn` is set to frame **3** (8P) or **2** (6P), and restored with 0x4694cc in 1-4P sessions |
| **(b)** P5-P8: no frame around the variant | The 4-slot cursor of the CharaList 0x01/0x02/0x5e/0x64 leaves player 4+j in **slot 0 with state 2**: state 2 means "active, no item chosen" (log D: `slot0 2/0` constant) [VERIFIED]. There are two causes. **(1)** The activation 0x8afdd0 selects slot 0 with p = 0, and 0x8af3f4 exits immediately because bit 0 is missing in `page+0x1a8` = 0x80000080. **(2)** Nobody reads pad 4+j on that cursor: 0x8b0084 reads only p = 0..3, the 4..7 loop of `CursorPollHook` runs only if the cursor is wide, and with p = 0 the focus is that of P1. The drawing 0x8b0238, with state < 4, goes to 0x44316c, which hides the frame. So the p5fix2 fix, which copies the slot into the drawing, is right but receives a state 2 | the same temporary "wide" copy (slot 0 → slot s+4, `+0xbc = 8`) also applies in **activation** (`Cur8ActivateHook`) and in **pad reading** (`CursorPollHook`). No new address |
| **(c)** "all cursors purple" with windows open | The colour of the graphic cursors (ColorChange, anim[3]) is set **only** in 0x49a9c4 (onCreate of cm_Page_Cursor, only `bl 0x442ca0` in main) and in the mod's pause (`TintCursor0`). No menu code changes it when a window opens [VERIFIED]. Purple = frame 9 = P7's colour | cause **not found statically**. Targeted diagnostics in §3.3: ColorChange frame read with 0x8ad4cc and visibility of panes 00..07. A screenshot with the purple cursors is also needed |
| **(d)** dark carbon-pattern background | vanilla: `W_WinBase_Mt` (or `_B`) of `mn_L_CharaWin_00` with `tc_MtCarbon_16x16` + `tc_MtMarioKartLogo_00` [VERIFIED] | none |

**Part B.**
- The 8pl layout coincides **to the pixel** with Switch 2 for names, grid and kart cells [VERIFIED, measurement §5.1]. Only the 3D preview above each
  nameplate is missing, centred on N_Window_0i.
- The 4 menu models are the **KartUnits of the KartDirector**, one per entry of `settings+0x180`. The limit 4 comes from:
  - the table of pose/camera presets `{3,4,5,6}[slot]`, read **without limit**;
  - the 4-entry 3D viewer, with the `BaseTable` pedestals.
- 8 real 3D previews require 4-6 sessions, with medium-high risk (§5.4). The 2D fallback with character icons on the panels requires
  1-2 sessions (§5.5).

## 1. (a) Position and size of the variant window

### 1.1 Facts [VERIFIED]
- **0x4694fc(win, &type, count = sel+0x8c0, slot = CharaList+0x1e8).** Called from 0x4b2cc4 and 0x4b2e74 (CharaList state machine,
  at opening). It does this:
  - sets the frames of `Kind` (anim[3]) and anim[4] according to the type;
  - computes `id = {0x14,0x15,−1,0x16}[count−1]` (0x469740..0x469758) and looks up in the layout of that CharaParts page the panes
    `"N_Player" + "_0"+slot` and `"N_Window" + "_0"+slot` (strings 0xee987e/0xee8fed, character at sp+0x4a/0x3a);
  - **adds the two local translations** (0x8addd4 = pane+0x30) and calls `0x8adff0(win+0x30, &pos)` (SetTranslate of the root pane, 0x46985c).
- **Scale.** 0x4694fc does not set any scale. The window scale comes from anim[2] = **`Ptn`** (ctor 0x469300.., string 0xee8cfa), the group
  `G_Ptn_00` of the layout `mn_L_CharaWin_00`:

  | Ptn frame | 0 | 1 | 2 | 3 |
  |---|---|---|---|---|
  | `N_SC_00` scale | 1.0 | 0.65 | **0.4** | **0.3** |
  | 3.0.5 | yes | yes | — | — |
  | 4.0.1 | yes | yes | **new** | **new** |

  - 4.0.1: max frame 3; with frames 1..3 `W_WinBase_*` also changes to 400×370 and the y offset from 32 to 0.
  - Only writer of Ptn: **0x4694cc(win, b)**, which does `frame = b ? 0 : 1` (fcsel 0x4694f4). Only caller: 0x4b2b2c, with `b = 0x3fe658() & 1`.
  - Frames 2 and 3 are never used by the Switch 1 main. It is another "5-8 players" part present only in the RomFS 4.0.1.
- **The graphic cursor follows the scale.** 0x46c0a4 scales the window's graphic cursor with `scale(N_All_00) × scale(N_SC_00)` (+0x2f8/+0x300,
  0x46c0c4..0x46c0f4) and then calls 0x49abc4. Scaling `N_SC_00` via Ptn therefore also scales the frame; scaling the root pane does not.
- **Geometry.**

  | layout | window = N_Player + N_Window | N_Window relative | distance between rows |
  |---|---|---|---|
  | 8pl | (±480, 294 / 136 / −22 / −180) | (∓140, −50) | 158 |
  | 6pl | — | (∓135, −30) | 208 |
  | Multi | (±460, 195 / −105) | (∓170, +10) | 300 |

  - 8pl: the `L_Name` nameplate is at (∓140, −130) relative to N_Player, that is **80 below** the centre of the window.

### 1.2 Diagnosis
- **The hook works** [VERIFIED on the screenshot]. P1's window has its centre at y ≈ 294 and exits from the top edge. Those of P7 and P8 are
  centred at y ≈ −170: 8pl foresees −180, Multi foresees −105. With the Multi layout P7 and P8 would not even have an N_Window_06/07.
- **Size.**
  - Measurement on the screenshot: about 251×230 units, that is `W_FrameSh_Frame` 333×325 × `N_All` 0.8 × `N_SC` **1.0**. Ptn is therefore at frame 0.
  - With a step of 158 between the rows the window covers the nameplate of its own player (lower edge −165 against nameplate −130) and that
    of the row below.
  - "Multi-style corners" is only an impression: the columns at ±480 are close to the ±460 of the Multi.
- **How it should look (Switch 2)** [strong HYPOTHESIS]. The 8pl geometry and the new Ptn frames say so:
  - window centred on **N_Window_0i**, that is where Switch 2 draws the 3D preview (§5.1);
  - scale `N_SC` **0.3** (8P) or **0.4** (6P), therefore about 80×78 or 107×104 units;
  - it fits in the row above the nameplate. With 0.4: from y−102 to y+2 relative to N_Player, with the nameplate from −118 to −142. P1 reaches at
    most 356 < 360.

  In the reference images there are no open windows, so the exact frame for 8P (2 or 3) must be chosen by eye.

### 1.3 Fix (body of `CharaWinPosHook`, existing inline on 0x469760 `b90013e8`)
Registers at that point [VERIFIED]:
- `x19` = window (0x469524);
- `w20` = count (0x469534);
- `w22` = slot (0x469530), still valid: it is rewritten only at 0x469774.
```cpp
#define MK8DX_P7_PTN8 3.0f   /* G_Ptn frame with 7-8 players: 3 = N_SC 0.3, 2 = 0.4 */
namespace cw8 { static uint8_t ptnSet[8]; }                 /* window of slot s with Ptn forced */
HOOK_DEFINE_INLINE(CharaWinPosHook) {              /* 0x469760 str w8,[sp,#0x10] in 0x4694fc */
    static void Callback(exl::hook::InlineCtx* ctx) {
        uint32_t c = ctx->W[20], s = ctx->W[22]; uint8_t* win = (uint8_t*)ctx->X[19];
        int32_t na = *(int32_t*)(win + 0x68); uint8_t** an = *(uint8_t***)(win + 0x70);
        if (c > 4 && c <= 8 && p4::Names()) {
            ctx->W[8] = p4::kNamesId;
            if (an && na > 2) {                            /* anim[2] = Ptn (like 0x4694cc) */
                mk8dx::Fn<void (*)(uint8_t*, int, float)>(0x8ad3c4)(an[2], 0, c > 6 ? MK8DX_P7_PTN8 : 2.0f);
                if (s < 8) cw8::ptnSet[s] = 1;
            }
        } else if (s < 8 && cw8::ptnSet[s]) {             /* 1-4P session after an 8 one: Ptn like vanilla */
            cw8::ptnSet[s] = 0;
            mk8dx::Fn<void (*)(uint8_t*, bool)>(0x4694cc)(win, mk8dx::Fn<bool (*)()>(0x3fe658)());
        }
    }
};
```
- 1-4P: identical, because the restore branch fires only after an 8 session and repeats exactly 0x4b2b20..0x4b2b2c.
- [strong HYPOTHESIS] 0x4b2b2c (which sets Ptn 0/1) runs on entering the CharaList, **before** the state machine that calls 0x4694fc.
  If in Eden the window stayed big, a fallback trampoline on **0x4694cc** (first word `b9406808`, no PC-relative instruction) is needed
  with the same condition.
- [HYPOTHESIS] If the cursor inside the window turned out shifted: its scale is already handled by 0x46c0a4 (N_SC), so only check that
  `win+0x2d0 == 2` (branch 0x46c124).

## 2. (b) Variant frame for P5-P8

### 2.1 Chain [VERIFIED]
1. **Activation 0x8afdd0** (for s = 0..3: state 1 → `0x8af3f4(c, s, idx, 0, 1, 0)` → if it stays 1, state 2):
   - `0x8af3f4` requires `(page+0x1a8 >> 31) && (page+0x1a8 & 1<<p)` (0x8af430..0x8af468). For 0x64, +0x1a8 = 0x80000080 and p = 0:
     **it fails**, and slot 0 stays at 2.
2. **Pad reading**:
   - `0x8b0084` calls `0x8b00e0(c, 0..3)`;
   - `CursorPollHook` adds 4..7 only if `Wide(c)`;
   - with p = 0 the focus `mgr+0xc68[0]` is that of P1 (≠ 0x64) and it exits at 0x8b011c;
   - state 2 would go to 3/4 only with `+0xac & keys` of the right pad (0x8b015c..0x8b0174).
3. **Drawing 0x8b0238**: with state < 4 (0x8b0310/0x8b0314) it goes to 0x8b0498 → `0x44316c(gfx, …)`, which hides the frame.
   - The p5fix2 block of `Cur8DrawHook` (copy slot 0 → s+4, `+0xbc = 8`, `0x8b0238(c, s)`) is correct: the focus `foc[s-4]` is the page,
     as log D `foc=1` says. But it copies a state 2, so it draws nothing.
- The decision already works (`7/0` in the p5fix logs): the page handles it on slot 0 with the real pad.

### 2.2 Fix (bodies of existing hooks)
Helper in the `cur8` namespace (after `Reset`). `kIds` is a copy of `cw8::kIds`, as in p5fix2:
```cpp
    static int CwSlot(uint8_t* c) {                         /* 4-slot cursor of a CharaList 0x01/0x02/0x5e/0x64 -> 4..7, otherwise -1 */
        if (!p4::one || !c || *(uint32_t*)(c + 0xb8) != kMagic || Wide(c)) return -1;
        uint8_t* pg = *(uint8_t**)(c + 8); if (!pg) return -1;
        static constexpr int32_t kIds[4] = { 0x01, 0x02, 0x5e, 0x64 };
        int32_t id = *(int32_t*)(pg + 0xe8);
        for (int j = 0; j < 4; j++) if (kIds[j] == id) return 4 + j;
        return -1;
    }
    template <class F> static void AsWide(uint8_t* c, int s, F f) { /* slot 0 lived as slot V = s+4 of the wide cursor */
        uint8_t* s0 = Slot(c, 0); uint8_t* sv = Slot(c, s); uint8_t keep[0x20];
        memcpy(keep, sv, 0x20); memcpy(sv, s0, 0x20);
        *(int32_t*)(c + 0xbc) = 8; f(); *(int32_t*)(c + 0xbc) = 4;
        memcpy(s0, sv, 0x20); memcpy(sv, keep, 0x20);
    }
```
1. **`Cur8ActivateHook` (T 0x8afdd0, `a9be4ff4`).** Right after `Orig(c)`, **before** `if (!cur8::Wide(c) …) return;`:
   ```cpp
        if (int s = cur8::CwSlot(c); s >= 4 && *(int32_t*)(c + 0x10) && *(int32_t*)cur8::Slot(c, 0) == 2)
            cur8::AsWide(c, s, [&] { uint8_t* sv = cur8::Slot(c, s); *(int32_t*)sv = 1;
                mk8dx::Fn<bool (*)(uint8_t*, int, int, int, int, int)>(0x8af3f4)(c, s, *(int32_t*)(sv + 8), 0, 1, 0);
                if (*(int32_t*)sv == 1) *(int32_t*)sv = 2; });
   ```
   With `Wide(c)`, F6/F7 give V = s+4 → the copy. Bit s is in +0x1a8, bit s in the items +0x58 is set by block D of `CharselFrameHook`,
   and the memtab write with V = 8..11 is redirected to `mem8` (CUR8_MEM).
2. **`CursorPollHook` (T 0x8b0084, `f81e0ff3`).** In the `p < 0` branch, after `Orig(cur)`:
   ```cpp
            if (int s = cur8::CwSlot(cur); s >= 4) cur8::AsWide(cur, s, [&] { mk8dx::Fn<void (*)(uint8_t*, int)>(0x8b00e0)(cur, s); });
   ```
   - F13 gives V = s+4 → focus `foc[s-4]` (Cur8FocP) = page.
   - `0x8ba634(page, s)` lets the pad through because bit s is in +0x1a8, and `0x8bf158(s)` returns the extra pad.
   - 0x8af3f4 runs while the cursor is still wide, because it is a tail call inside f().
   - Check that `CursorPollHook` is installed every time `cur8::on` is true: today the installation at 3401 is in the pause block
     (`pause8::pollHooked`).
3. **`Cur8DrawHook` (R 0x8b01ec).** The p5fix2 block reduces to:
   ```cpp
        if (int s = cur8::CwSlot(c); s >= 4 && cur8::foc[s - 4] == *(uint8_t**)(c + 8))
            cur8::AsWide(c, s, [&] { mk8dx::Fn<Draw>(0x8b0238)(c, s); });
   ```
   - The graphic is `cp+0x1d0+(s+4)*8` = `cm_L_BtnCursor_0s`, with colour P5..P8 (frames 7..10).
   - The per-player ColorChange of the item is given by vt+0x70(item, s) at 0x8b0810.
- **1-4P**: `CwSlot` returns −1 (`p4::one` false, id 0x28..0x2b) → identical.
- **Expected in Eden**:
  - on opening P8's window the orange frame appears immediately on the current variant (index from `mem8`);
  - it moves with P8's pad;
  - on confirmation: "decided" and the frame disappears;
  - log D: `slot0 4/idx` (or 3), no longer 2.

## 3. (c) Purple cursors

### 3.1 Facts [VERIFIED]
- The graphic cursors (`cm_L_BtnCursor_00..07`, objects from 0x442a84) have 4 animations: [0] In/Out, [1] Decide/Loop, [2] **SizeChange**,
  [3] **ColorChange**.
- `0x442ca0(g, n)` sets ColorChange. Its **only** caller in main is 0x49a9c4 (onCreate; the mod: frames 7..10 for 04..07). The mod also
  uses it in `pause8::TintCursor0`, only in the pause and only on cursor 0.
- `0x442c7c` (only caller 0x8b07bc) uses anim[2] = SizeChange with the item's `CursorSize` value: it is not a colour.
- The other methods touch only In/Out, Loop, alpha (0x8ae048 from 0x46c0a4) and matrix or scale (0x49abc4, 0x443404):
  0x442f5c, 0x44316c, 0x44309c, 0x443008, 0x442ef0, 0x442f10.
- ColorChange of `cm_L_BtnCursor_00` (10 frames, base colour):

  | frame | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 |
  |---|---|---|---|---|---|---|---|---|---|---|
  | colour | yellow | cyan | pink | green | red | blue | red | blue | **purple** | orange |

### 3.2 Conclusion
- No code recolours the cursors when the windows open. Purple is P7's colour (frame 9, graphic cursor 06).
- Hypotheses, in order of probability [HYPOTHESIS]:
  1. **It is not a colour change but an object change**: cursor 06 is seen in place of others. Candidates:
     - the p5fix2 block when P7's window (0x5e) is open: `0x8b0238(c, 6)` with V = 10 → gfx 06 → 0x44316c;
     - `0x49abc4(cp, p, s)` (G5, `Vg`) called by 0x46c148 for the windows.
     It must be ruled out with the diagnostics.
  2. The perceived "frame" is the highlighting of the variant buttons (`mn_L_CharaWinSlctBtn`, vt+0x70(item, p) → `BtnPlayerHook`, frame
     p+1): with p = 6 the 8-colour table gives purple. It does not explain "all".
- The 5b7 screenshot shows P1's frame **yellow**. A screenshot of the moment when the cursors are purple is needed, with an indication of
  which windows were open.

### 3.3 Diagnostics (log only, in block D of `CharselFrameHook`, every 60 frames)
```cpp
uint8_t* cp = cur8::GfxPage();
for (int i = 0; cp && i < 8; i++) { uint8_t* g = *(uint8_t**)(cp + 0x1d0 + (i < 4 ? i : i + 4) * 8); if (!g) continue;
    uint8_t** an = *(uint8_t***)(g + 0x70); float fc = *(int32_t*)(g + 0x68) > 3 ? mk8dx::Fn<float (*)(uint8_t*)>(0x8ad4cc)(an[3]) : -1;
    Logging.Log("[mk8dx-8p] C7: gfx%d=%p frameColor=%.0f vis=%d act=%d", i, g, fc, mk8dx::Fn<bool (*)(uint8_t*)>(0x8adf84)(g + 0x30), g[0xc0]); }
```
- `0x8ad4cc(anim)` returns the current frame, as 0x442ea4 uses it.
- If all are 9 → someone calls SetFrame on ColorChange: log-only trampoline on 0x8ad3c4 filtered on `x0 == an[3]` to print LR.
- If the frames are right → it is case 3.2.1.

## 4. (d) Carbon-pattern background [VERIFIED]
`mn_L_CharaWin_00`, `N_WinBlack_00`:
- `W_WinBase_B` and `W_WinBase_Mt` (475×490, scaled by Ptn) with the textures `tc_MtCarbon_16x16^s`, `tc_MtMarioKartLogo_00^s`, `tc_MtBlock_8x8^r`;
- themed versions with `N_WinBase_Mt_{Yoshi,Heyho,Suits,Mario,Catherine,Animal}`, `Splatoon`, `Link`;
- `G_Kind` chooses the version.

It is the vanilla background of the variant window (Link → `W_WinBase_Link_00`). There is nothing to fix.

## 5. Part B – layout like Switch 2

### 5.1 Comparison with the reference [VERIFIED, measurements]
Reference scale: play area from x = 180 to 1820 over 2000 px, that is 1.281 px per unit.

| element | Switch 2 | 8pl layout |
|---|---|---|
| P1 nameplate | (−480, 214) | N_Player_00 + L_Name = (−340−140, 344−130) = (−480, 214) ✓ |
| rows | 214 / 56 / −102 / −260 | 344/186/28/−130 −130 ✓ |
| colours | P1 yellow, P2 cyan, P3 pink, P4 green, P5 red, P6 blue, P7 purple, P8 orange (left = even, right = odd) | ✓ |
| grid | centred (x = 0, width ~640) | `N_Chara_00` (0, 25) + `W_GlassBoard` 644×495 ✓ (same as Multi) |
| kart: cells | L_KartSlot at x = ±163 | N_Player ± 177 = ±163 ✓ |
| 3D preview | about 117 units high, centre about 95 above the nameplate, that is ≈ N_Player + (∓140, −35) | ≈ **N_Window_0i** (∓140, −50) |

- **Grid and panels of 0x12 are already fine as they are.**
- Only missing:
  - the 8 previews (character on kart with dark pedestal) centred on N_Window_0i;
  - "−/+🔍" next to the nameplate in the kart page.
- The pedestals seen today in the screenshot (2 at half height) are the `BaseTable` of the Multi viewer (§5.2). `Hide3D` hides the
  KartUnits but not them: they must be hidden too, §5.4 stage 0.

### 5.2 Origin of the menu models [VERIFIED unless stated]
- **KartDirector (0x13d778, init).**
  - `x20 = 0x86f7bc()`; `+0xc0 = [x20+0x180]` (0x13d7b8/0x13d7bc);
  - heap **"KartWork"** of 0x1864000 or 0x2464000 (0x13da10, the second if `+0xe9 == 0`);
  - array `+0xc8 = new KartUnit*[+0xc0]` (0x13da98);
  - for i < +0xc0: `0x8843a8(i)`, `new 0x368`, `0x16e3dc(obj, i, +0xe9)` (same KartUnit class as the race), then 0x16ca28.
  - In the menu +0x180 = 4 (log `modelli 4`). **The 4 is not a constant in the code**: it is the number of entries of the menu configuration at the moment
    of the scene init.
  - The nearby strings (`KartDirector::CalcPosition`, etc.) indicate that it is the same KartDirector as the race.
- **Menu 3D viewer** (`[0x398898()+0x270]+0x70`, class 0x42fxxx..0x431xxx; resources `UI3D/BaseTable/BaseTable.bfres` etc.):
  - **4 fixed entries** of 0x138 from +0x568, ctor loop up to `cmp x24,#0x3a8` (0x42feac);
  - entry: model `+0x570` (pedestal), matrix +0x578..+0x5a4 (translation **+0x59c..+0x5a4**), +0x630/+0x632 animation;
  - accessors by index:
    - 0x430cc4: visible, via 0x427648(v, i, b, 0);
    - 0x430d5c: position, via 0x427654;
    - 0x430d7c, 0x430d8c, 0x430e24, 0x430e58.
- **"Menu-kart" object per slot** (0x147680.., `+0xc0` = slot = viewer index, `+0xc4` = screen type):
  - type 0 → preset 0; type 1 → `(slot&1)+1`; **type 2 (Multi) → `{3,4,5,6}[slot]`** (0x131f478, written by the static init, read at
    0x14771c **without limit**); type 3 → 7;
  - 0x74-byte presets at `0x131f450+0x38+k*0x74` (8 presets, float constants written by 0x14a408), copied into `this+0x8..+0x78`
    (pose/camera);
  - position from `arg+0x1c..+0x24` → `+0xec` → `0x427654(viewer, slot, +0xec)` (0x147850): pedestal.
  - With slot 4..7 the table reads the floats of preset 0 as an index: today it does not happen only thanks to the guards (`Model3DSlotHook`, 0x14a038).
- **The 2D positions do not come from the layout.** In the Multi layout `L_CameraPlay_0i` is only the "rotate camera" icon: the CharaParts onCreate
  hides it at 0x4bee84..0x4beeb0. The on-screen position comes from **presets 3..6** (per-player pose/camera). The detail (projection offset
  per quadrant or viewport per model) is [HYPOTHESIS] and must be read at runtime (stage 0).

### 5.3 Memory and cost
- [strong HYPOTHESIS] KartWork in the menu is 36 MB, the same heap class that in race holds the KartUnits of all the karts. 8 KartUnits in the menu
  (character + kart + tyres + glider) should fit.
- Each KartUnit costs 0x368 bytes plus its resources.
- The GPU cost is about double that of the Multi menu models.
- [HYPOTHESIS] If the menu draws each model in its own viewport (preset = camera), 8 viewports are needed in the menu too. In that case the
  step 2 infrastructure is reused ("Main" renderer with N views 0x6a8f10, 0x69bb0c). It is verified in stage 0 with the viewport logs already
  present (hook 0x582c94 and SetViewport).

### 5.4 Staged plan (8 3D previews)
| stage | content | estimate |
|---|---|---|
| **0** reconnaissance (Eden + gdb, log only) | (1) log trampoline on 0x13d778: `+0x180`, scene; (2) dump of `0x131f450` (+0x38, 8×0x74) and of the 4 viewer entries (+0x568..); (3) number of active viewports/cameras in the Multi menu (log 0x582c94/SetViewport); (4) KartWork: free space after 4 models. Also, immediately: hide the 4 single-turn pedestals with `0x427648([0x398898()+0x270], i, false, 0)` in `p5::Hide3D` [HYPOTHESIS: semantics from 0x14860c] | 0.5 session |
| **1** 8 KartUnits | inline on **0x13d7bc** (`b900c268`): with menu scene and option `MK8DX_P7_MENU3D8`, `w8 = max(w8, 8)`. The KartDirector is born before the choice of the number of players, so the option also applies in 1-4P: hide KartUnits 4..7 with `0x14a7ac(i,false)` (visually identical, +memory). Alternatively recreate the menu scene after the 5-8 choice (more invasive) | 0.5-1 |
| **2** 8-entry viewer | entries 4..7 in a buffer of the mod. REPLACE the 6 accessors `(viewer, i)` (0x430cc4, 0x430d5c, 0x430d7c, 0x430d8c, 0x430e24, 0x430e58): with i ≥ 4 they operate on the buffer. Init of the entries copying the ctor scheme (0x42fde8..0x42feb4) and creating 4 more `BaseTable` instances. The creation point of the models +0x570 is found in stage 0 | 1-2 |
| **3** 8pl pose/camera | inline on **0x14771c**/0x147734 (type 2, slot ≥ 4 or 8P mode): preset index from a table of the mod with 8 new presets, derived from presets 3..6. Offset and scale are recomputed for (±480, 294/136/−22/−180) at about 0.5 of the Multi. Tuning by eye in Eden | 1-2 |
| **4** integration | guards and `Hide3D` removed when the KartUnits are 8. Remaining: 0x13d4ac (character), 0x14a038/0x13d47c (kart), PartsPresent `+0x238[4]` (p5 §, clamp4 → 8), 0x14a990 (variant window → pose) | 0.5-1 |

- **Total: 4-6 sessions, medium-high risk.** The crux is stage 2/3: models and cameras by index, with possible viewport per model.
- **1-4P identical** only if the option is off, or accepting +4 hidden KartUnits in memory.

### 5.5 Recommended fallback for now: 2D icons in the panels (1-2 sessions, low risk)
- **Layout (LayeredFS, `../tools/sarcpatch.py`).** In `mn_CharaKartSlct_8pl` add under each `N_Window_0i` a `prt1 L_CharaIcon_0i` (part
  `mn_L_CharaIcon_00`, already in the menu RomFS) at about 0.6. It can also be done with a 96×96 `pic1`.
- **Code.**
  - In the names page 0x12, at every character change (log A2 = 0x4203e0 / `0x13d4ac(mgr, slot, &pers)`, already intercepted) the character's
    face texture is set on the `P_Img` of the slot's icon, with `0x8ada44(P_Img, tex, 0)`, like the grid cells.
  - The getter of the face texture used by the `L_Chara_XX` buttons must be extracted: it is the onCreate path of the grid 0x4bee.., in stage 0.
- **Kart page.**
  - Same icon plus the icons of the 3 parts, already in `L_KartSlot_0i`.
  - Nothing is needed for the nameplate colours: L_Name is already there.
- With the fallback the pedestals are also hidden (stage 0) and `Hide3D` and the guards are kept.

## 6. Address table (verified, `p7_verify.txt`)
| type | address | word | action |
|---|---|---|---|
| existing hook (I) | 0x469760 `CharaWinPosHook` | b90013e8 | new body §1.3 (Ptn 2/3; restore 0x4694cc) |
| fallback (T) | 0x4694cc | b9406808 | only if §1.3 is not enough |
| existing hook (T) | 0x8afdd0 `Cur8ActivateHook` | a9be4ff4 | §2.2.1 |
| existing hook (T) | 0x8b0084 `CursorPollHook` | f81e0ff3 | §2.2.2 (always install it with `cur8::on`) |
| existing hook (R) | 0x8b01ec `Cur8DrawHook` | f81e0ff3 | §2.2.3 (p5fix2 block with `AsWide`) |
| called functions | 0x8ad3c4 SetFrame, 0x4694cc, 0x3fe658, 0x8af3f4, 0x8b00e0, 0x8b0238, 0x8ad4cc (diag) | — | — |
| B (future) | 0x13d7bc `b900c268`, 0x14771c `b9402908`, 0x42feac `f10ea31f`, 0x430cc4..0x430e58 | — | stages 1-3 |

No new address for part A: only the bodies of 4 already installed hooks change. The JIT capacity does not change.
