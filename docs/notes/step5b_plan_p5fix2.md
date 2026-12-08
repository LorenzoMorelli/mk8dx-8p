# Step 5b – step 5, fixes 2 (icons, kart frames, variants window cursor 4..7) – static plan

Date: 3 Nov 2026. Static analysis only: `src/` not modified, no build.
Base: `../img/main.bin`, `../img/main.ann.asm`, RomFS 4.0.1 (`../romfs-tmp/v4/common.sarc` → `cm_L_KPSlotCursor_00`, `cm_Page_PartsCursor`;
`../romfs-tmp/files.txt`), `exlaunch/source/lib/hook/nx64/inline_impl.cpp`.
Starting observations: `step5b_data/eden_5b6_kart8_icone.png`, `eden_log_5b6_kart8.txt`, `eden_5b4_kart_p1vuoto.png`.
Verification: `step5b_data/p5e_verify.py` → `p5e_verify.txt` (**0 errors**). Colours of the bflan: `step5b_data/p5e_kpslot_colorchange.txt`.
Labels: [VERIFIED] = read in main.bin, RomFS or exlaunch source; [HYPOTHESIS] = to be confirmed in Eden.

## 0. Summary
| defect | cause | fix |
|---|---|---|
| **1** empty icons: body of P1; body and glider of P5-P8 | The **loading queue of the "character colours" textures** (`tc_KP_*.bntx`) has **capacity 64 = 4 players × 16**. With 8 players 128 requests arrive: the 64 in excess are lost and **each one overwrites queue[0]**, i.e. the first request of P1 (body 0, Standard Kart). The texture heap is also sized for 64 [VERIFIED] | 2 words in ctor 0x40c5f4: queue 64 → **128**, heap `UIHeap_PartsTex` 0x6d0000 → **0xda0000** |
| **2** frames of P5-P8 invisible, frame of P1 red/orange | Hook **G3** (0x443590) writes V = 8..11 in **x9**. That register is then compared by the `cmp w9,#8` that the inline hook executes *after* the callback, so `csel` → 0. Controls 04..07 all position themselves on the item of **slot 0** (the body of P1) and cover the yellow frame of P1 [VERIFIED] | word of G3 in `cur8::kClampCmp`: `cmp w9,#8` → **`cmp w9,#0xc`** (0x7100313f) |
| **3** P8 (and P5-P7) in the variants window: it moves but the box is not visible | The cursor of the CharaList has 4 slots: P8 lives in slot 0 (V(c,7) = 0). The draw 0x8b0238(c,0) checks the focus of pad 0 (`mgr+0xc68[0]`, i.e. P1) and the graphical cursor +0x1d0[0], so it exits immediately [VERIFIED] | in `Cur8DrawHook` (REPLACE already existing on 0x8b01ec), for the CharaLists 0x01/0x02/0x5e/0x64: copy slot 0 into slot V = s+4, draw **with the cursor temporarily wide** (`+0xbc = 8`) with p = s, then copy the slot back and restore `+0xbc = 4` |

New addresses: **2 words** (0x40c62c, 0x40c630), **no new hook**. One existing table entry (0x443590) and the body of
`Cur8DrawHook` are modified. No collision with `main.cpp` (p5e_verify).

## 1. Missing icons in the parts selectors

### 1.1 Mechanism [VERIFIED]
**Selector cell.** Class 0x47446c (object 0x330):
- 6 cells (4 if the selector is small) at `s+0x288 + k*0x18` = `{+0 sel, +8 pane P_Img_0k, +0x10 shown id, +0x14 flag "to be reloaded"}`
  (`s+0x290` = pane, `s+0x29c` = flag of cell 0).
- 0x474bf0, after rebuilding the list, sets in every cell the empty texture `0x423fc4()` and raises the flag (0x474d1c..0x474d34).
- The cell update **0x473f50(cell, id, gift, k)** (called by 0x478088) proceeds as follows:
  - takes `holder = 0x8bf0b0(&3)` (menu system 3) + 0x1b0;
  - for body and glider: `tex = 0x41071c(holder, type, id, &sel+0x278 (character), sel+0x27c (variant))` (0x474174, 0x47432c);
  - the tyres (0x474254) use the same path, but have no variants;
  - `tex == NULL` → `0x423fc4()` (empty cell); then `0x8ada44(P_Img, tex, 0)`.

**Texture lookup.** `0x41071c` computes the index with `0x40f884(holder, type, id, &char, var)` and uses it to read `holder+0x20[idx]`:
- index ≥ 0 if the part **has per-character variants**; in this case it returns **NULL if it has not been loaded**;
- otherwise it looks up the generic texture by name (`0x40f544` + `0x8b6714` in the resource of system 4, preloaded by 0x40f23c).

**Queueing.** `0x4104a8(holder, &char, var)` queues for one character:
- all bodies 0..0x28 and all gliders 0..14 with index ≠ −1, in `holder+0x40[ +0x48++ ]`;
- with the write `csel x8, x11, x10, hi` (0x410514): **if the counter ≥ capacity (`+0x38`) it writes to queue[0]** and the counter grows
  anyway (0x410524).

**Caller.** Exit of the selection (0x4bb450..0x4bb4cc):
- `0x40c360(holder)`: unloads everything and clears the queue;
- for i < `+0x8c0` with state 7: `0x4104a8(holder, profile(pad i)+0x21c, variant)`;
- `0x40c29c(holder)`: starts the job.

  With the mod the loop goes to 8 (step 4: 0x4bb470 `cmp #8`, 0x4bb47c → +0xa28).

**Job.** `0x40c000` (GOT 0x1308138) loops i < `+0x48` over `queue[i]` with the same clamp (i ≥ capacity → queue[0]) and loads
`tc_KP_<part>_<character>^l.bntx` into the heap `holder+0x10`.

**Capacities.** Ctor 0x40c5f4 → `0x40bd38(holder, 0x230 textures, **w2 = 0x40** queue, name, **w4 = 0x6d0000** heap, 0)`:
- `+0x38` = 64: capacity of the queue;
- texture object pool `0x60a440(0x18, 64)`;
- heap "UIHeap_PartsTex" of 0x6d0000.

**RomFS.** The parts with `tc_KP_*` variants are **14 bodies + 2 gliders = 16 groups**:
- bodies: K_Std, V_Atv, B_Std, K_Skl, B_Sct, K_Gla, K_Shp, K_Kpc, V_Tnd, V_Spl, K_Ten, K_Snk, K_Fml, B_Mgp;
- gliders: G_Std, G_Umb;
- each file weighs 110696 bytes; 0x6d0000 / 64 = 0x1b400 = 111616 bytes.

So **16 requests per character, 4 × 16 = 64**: the vanilla queue and heap are sized exactly for 4 players.

### 1.2 Cause [VERIFIED mechanism; count "16 per character" deduced from RomFS and capacity]
With 8 confirmed players 128 requests arrive:
- the first 64 (P1-P4) fit;
- the 64 of P5-P8 all write to queue[0], which at the end contains the last request of P8;
- the first request of P1 (**bodies, id 0 = Standard Kart**, the body shown by P1) is lost.

This explains everything that is seen:
- P1: empty body, glider (6) and tyres present;
- P5-P8: empty body and glider, because their textures are never loaded;
- the tyres are always there, because they have no variants and use the generic texture;
- P2-P4 are correct;
- log "C" (`match=0`, valid value) confirms it: the problem is not in the list.

The same already happened with the two turns (`eden_5b4_kart_p1vuoto.png`), because the exit loop of the selection was already at 8 (step 4).

### 1.3 Fix (2 words, to be applied at startup: the ctor runs later)
| off | original | new | |
|---|---|---|---|
| 0x40c62c | 52a00da4 `mov w4,#0x6d0000` | **52a01b44** `mov w4,#0xda0000` | heap UIHeap_PartsTex: 128 textures |
| 0x40c630 | 321a03e2 `orr w2,wzr,#0x40` | **321903e2** `orr w2,wzr,#0x80` | queue and texture object pool: 128 |

- In the code: new table `p5::kTexQueue[] = {{0x40c62c,0x52a00da4,0x52a01b44},{0x40c630,0x321a03e2,0x321903e2}}`, checked with `chk` and
  written with `put` in the p5 block.
- Alternative in a block of its own, always active when `menu8` is at 8: it is independent of the rest of step 5.
- 1-4P: identical behaviour, with at most 64 requests. Only the reserved memory changes, +7 MB.
- [HYPOTHESIS] Space in the parent heap. The heap is born with `0x605128(size, name, 0, 8, 1)` inside system object 3, created by
  0x40293c (virtual function, vtable 0x1265d08), and I do not know whether it lives only in the menu or for the whole session.
  - If the allocation fails (crash at startup or at the menu): use **0x52a01684** (`mov w4,#0xb40000`, 106 textures). It is enough because, with 8
    different characters, the distinct textures are at most 8×5 (K_Std, V_Atv, B_Std, K_Skl, G_Std: one per character) + the
    small groups limited by the number of variants (8+8+8+8+7+7+5+4+4+3+3) = 105. Duplicate requests do not take up heap (the job skips
    `holder+0x20[idx] != NULL`).
  - The queue, however, must stay at 128.

### 1.4 Test in Eden
- 8P, selection → kart: all the bodies and gliders have the coloured icon of the character, including that of P1.
- Optional: one-time log in `KartEnterHook` of `h = 0x8bf0b0(&3)+0x1b0`: `+0x38` (must be 128), `+0x48` (≤ 128), `+0x10`
  (heap ≠ NULL).
- Scroll through all the bodies of P8: no empty cells must appear.
- 1-4P and 8P race: no crash, so the memory holds.

## 2. KPSlotCursor frames (PartsCursor page 0xe)

### 2.1 Facts [VERIFIED]
- **Layout.** `cm_Page_PartsCursor` already has 8 parts, `cm_L_KPSlotCursor_00..07`. In vanilla the onCreate 0x49acdc hides 04..07
  (0x49adcc). With the mod (0x49ad48 `cmp x25,#7` + `PcCreateHook`) it creates all 8, 04..07 at +0x210.
- **Colour.** `0x443738(ctl, i+1)` (0x49adac) positions the **ColorChange** animation (group 2 of the part) at frame i+1. The bflan
  ColorChange has **8 frames**, with one player colour per frame (`p5e_kpslot_colorchange.txt`, base RGB):

  | frame | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
  |---|---|---|---|---|---|---|---|---|
  | RGB | 255,200,0 | 0,255,255 | 255,65,65 | 60,230,10 | 240,40,30 | 20,60,220 | 140,20,255 | 240,80,20 |
  | colour | yellow | cyan | pink | green | red | blue | purple | orange |

  The colours of 04..07 are therefore already right, frames 5..8.
- **Switch-on.** `0x4c24f4` (kart state `+0x120 == 3`), for i < `+0x39c`: `0x49ae1c(pc, i, sel_state[i] == 7)`. With `PcIndexHook`,
  4..7 → +0x210.. It shows the part (`0x8ae098(part+0x30,1)`) and brings "In" to the end. The frames 04..07 **are switched on**.
- **Position.** Control method **0x44355c**:
  - `slot = clamp(ctl+0xc0)` (0x443588..0x443594, G3), then `idx = [[ctl+0xb8]+0x1b0] + slot*0x20 + 0x30` and `item = cur+0x18[idx]`;
  - copies position and scale from the item's pane.
- **exlaunch execution order** (`inline_impl.cpp`): the entry does `bl impl` (callback) **before** `b trampoline`, which executes the moved
  original instruction.
  - G3 is installed **on the `cmp w9,#4`** itself (0x443590), patched to `#8`. The callback `CUR8_CLAMP(G3, 9, 9, X8)` writes
    `x9 = V(cur, w9)` = **8..11** for the controls 4..7 (wide cursor B).
  - Right after, `cmp w9,#8` → `csel x9,x9,xzr,lo` → **0** is executed.
  - It is the only `CUR8_CLAMP` with PAD == SRC (p5e_verify: `['G3']`). In the others the compared register is the original pad (< 8) and the
    value V is in another register.

### 2.2 Cause
- Controls 04..07 read the index of **slot 0** (P1) and all position themselves on the cell that P1 has selected, i.e. the body
  of P1.
- They are drawn on top of 00 (order of the panes 00..07): the frame of P1 appears orange-pink, a mix of 07 orange, 06, 05 and 04 over
  the yellow. Screenshot pixel on the border: (255,143,96), with G > B, i.e. orange; the frame of P3 instead has (255,152,153).
- P5-P8 "have no" frame because theirs are on top of P1.
- [VERIFIED mechanism; strong HYPOTHESIS on the colour mix]

### 2.3 Fix
In `cur8::kClampCmp` change **only the new word of G3**:
```
        {0x443590, 0x7100113f, 0x7100313f},   /* w9 x9 cur=X8 ... G3: cmp w9,#0xc (PAD==SRC: the callback writes V=0..11 in w9) */
```
- V is always < 12: `p<4 → p`; wide → `p+4` ≤ 11; otherwise 0.
- The `csel` therefore lets V through; `add x9,x8,x9,lsl #5` → slot V (+0x128.. for 4..7), `ldrsw [..,#0x30]` → index of the slot.
- 1-4P: V = p < 4, no difference.
- The check at startup compares only `orig` (7100113f), which stays unchanged.

### 2.4 Test
- 8P kart: P1 with **yellow** frame; P5 red, P6 blue, P7 purple, P8 orange, each on the part (body/tyres/glider)
  chosen by that player, and they move with its pad.
- The Loop (pulsing) of 04..07 is given by `KpLoopHook`, already installed.

## 3. Cursor box in the variants window of slots 4..7

### 3.1 Facts [VERIFIED]
- **CharaList cursor.** Created by `0x409f90 → 0x8bafb8(page,10)`: object 0x1a8 with magic `CUR8`, `+0xbc = 4`, so not wide.
  For P8: `V(c,7) = 0`, and the entry/decision logic uses **slot 0** (log D: `slot0 2/0`, then `7/0`).
- **Focus.** The focus of P8 is page 0x64: `cur8::foc[3] == cl`, log `foc=1`.
- **Draw.** `0x8b01ec` (= `Cur8DrawHook`, REPLACE) → `0x8b0238(c, p)` for p < 4. In 0x8b0238 the same `x22 = V(c, w21)` (F14) indexes:
  - the **focus** `mgr+0xc68[x22]`; `Cur8FocD` brings it to `foc[x22-8]` for x22 ≥ 8, and the value is compared with `c+8` (page);
  - the **graphical cursor** `cp+0x1d0[x22]`, with x22 = 11 → +0x228 = `cm_L_BtnCursor_07` (0x8b02d0);
  - the **slot** `c+0x28+x22*0x20`, read and also **written**: state 5/6 → 4/7, +0x10 = −1, position +0x14..+0x1c (0x8b0500..0x8b0788).

  The real pad `w21` is used only for the bit `c+0xb0` (0x8b04b4, 0x8b082c) and for `item vt+0x70(item, w21)` (0x8b07e4/0x8b081c).
- **Why P8 is not visible.** With p = 0, `mgr+0xc68[0]` is the focus of P1, i.e. the selection and not 0x64: immediate exit, and P8 is
  never drawn. The (wide) cursor of the selection for p = 7 also exits, because `foc[3]` ≠ selection.

### 3.2 Fix (in the body of `Cur8DrawHook`, no new address)
```cpp
HOOK_DEFINE_REPLACE(Cur8DrawHook) {                        /* 0x8b01ec: 0x8b0238(cur,0..3) unrolled, then +0xb0 = 0 */
    static void Callback(uint8_t* c) {
        using Draw = void (*)(uint8_t*, int);
        int n = cur8::Wide(c) ? 8 : 4;
        for (int p = 0; p < n; p++) mk8dx::Fn<Draw>(0x8b0238)(c, p);
        /* p5fix2 §3: variants window of slots 4..7 (CharaList 0x01/0x02/0x5e/0x64, 4-slot cursor: player 4+j uses
           slot 0). Draw with the cursor temporarily wide: slot 0 -> slot V = s+4, focus foc[s-4], graphic cp+0x210+(s-4)*8. */
        uint8_t* pg = n == 4 && p4::one && *(uint32_t*)(c + 0xb8) == cur8::kMagic ? *(uint8_t**)(c + 8) : nullptr;
        if (pg) {
            static constexpr int32_t kIds[4] = { 0x01, 0x02, 0x5e, 0x64 };   /* = cw8::kIds (cw8 is defined further down) */
            int32_t id = *(int32_t*)(pg + 0xe8); int s = -1;
            for (int j = 0; j < 4; j++) if (kIds[j] == id) s = 4 + j;
            if (s >= 4 && cur8::foc[s - 4] == pg) {
                uint8_t* s0 = cur8::Slot(c, 0); uint8_t* sv = cur8::Slot(c, s); uint8_t keep[0x20];
                memcpy(keep, sv, 0x20); memcpy(sv, s0, 0x20);
                *(int32_t*)(c + 0xbc) = 8;                   /* Wide(c): V(c,s) = s+4 in F14/FocD */
                mk8dx::Fn<Draw>(0x8b0238)(c, s);
                *(int32_t*)(c + 0xbc) = 4;
                memcpy(s0, sv, 0x20); memcpy(sv, keep, 0x20); /* the state updated by the draw goes back into slot 0 */
            }
        }
        *(uint32_t*)(c + 0xb0) = 0;
    }
};
```
- It works for all slots 4..7: P5 → 0x01, P6 → 0x02, P7 → 0x5e, P8 → 0x64.
- The CharaLists 0x28..0x2b (1-4P and slots 0..3) do not change: different ids and `p4::one` false in 1-4P.
- The original call with p = 0 stays. In CharaList k it exits immediately (focus of P1 ≠ page) without touching slot 0.
- The graphical cursor 04..07 is already visible (`ShowPanes(true)` of the wide selection). Colour (frames 7..10) and Loop are handled by
  `Cur8GfxStoreHook` and `Cur8GfxLoopHook`.
- `CwGfxCursorHook` (0x46c10c) already acts on the same graphic (+0x228 for slot 7), so it is consistent.
- [HYPOTHESIS] `item vt+0x70(item, s)` receives the real pad 4..7, as already happens with the wide cursor of the selection (P5-P8 draw
  correctly there). If the window's item (button `mn_L_CharaWinSlctBtn`) had a clamp to 4 without a hook, the box
  would have the colour or frame of P1; if that happens, look for the clamp in vt+0x70 of that class.
- **Discarded alternative.** Making the CharaList "wide" permanently (`+0xbc = 8` on opening, like the selection) would move
  P8 from slot 0 to slot V = 11 also for input, activation and decision. Today that flow works on slot 0, everything would have to be re-verified
  (CursorPoll, Activate, Decided, masks, single `wideCur`) and the risk is high. The temporary copy touches only the draw.

### 3.3 Test
- 8P: P8 with Link (or any character with variants), P5 with Yoshi.
- In the variants window the box of that player's colour appears around the variant and follows the movement.
- On confirmation: "decided" animation and the box disappears.
- P1-P4 with their windows: unchanged.
- Check that the cursor of P8 in the selection does not reappear while the window is open.

## 4. Summary table to integrate (verified, `p5e_verify.txt`)
| type | address | expected word | new / action |
|---|---|---|---|
| word | 0x40c62c | 52a00da4 `mov w4,#0x6d0000` | 52a01b44 `mov w4,#0xda0000` (reserve: 52a01684 `#0xb40000`) |
| word | 0x40c630 | 321a03e2 `orr w2,wzr,#0x40` | 321903e2 `orr w2,wzr,#0x80` |
| word (existing table) | 0x443590 | 7100113f `cmp w9,#4` | 7100313f `cmp w9,#0xc` (was 7100213f) |
| existing hook | 0x8b01ec `Cur8DrawHook` (R, first word f81e0ff3) | — | new body (§3.2) |

- No new trampoline or inline hook: the JIT capacity does not change.
- `0x40c62c` and `0x40c630` do not appear in `main.cpp`.
- Optional diagnostics: log of `holder+0x38/+0x48/+0x10` (§1.4).
