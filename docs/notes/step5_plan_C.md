# Step 5 – sub-goal C: real UI pads 4..7, "special" pad moved to 8 (static plan)

Main 4.0.1 (BID 158C0C73…), offsets in the decompressed main `../img/main.bin`. Static analysis only:
[VERIFIED] = read in the disassembly in this session (addresses cited), [HYPOTHESIS] = deduced,
[TO BE VERIFIED AT RUNTIME] = to be confirmed in Eden. Raw data in `step5_data (unpublished data)/`:
`c_padui_family.asm` (complete family 0x8bde24-0x8bf188 with signatures at the top), `c_fill_and_calc.asm`
(creation/calc/allocator), `c_8bf158_callers.txt` (185 GetPad calls: argument and use),
`c_cmp3_sites.txt` (12 sites), `c_index4_sites.txt` (all the uses of index 4 found).

## 0. Summary (the important corrections to the starting hypotheses)

1. **UI pad 4 is not an "any-controller": it is the TOUCH-only pad** [VERIFIED]. At creation it has buttons
   (+0x1c) and touch (+0x1d) off (0x3ffb94-0x3ffbac); the 4 literal `0x8bf158(4)` sites only call
   `0x8be478` = **SetTouchOn** (not "highlight"). Its idx 4 makes all the `cmp #3` fail, so it never has
   input from a GamePlayer. It is the default "owner" of the menu controls (field +0x118 = 4 in the base ctor
   0x8ba39c) and bit 4 of the page masks +0x1a8.
2. **The input merge (flag +0x2c5) does not belong to pad 4**: the flag is set on **pad 0** by the race page
   (0x49d020-0x49d034, restored at 0x49e764-0x49e770). A pad with +0x2c5 merges the inputs of the
   GamePlayers of `ptr[0..3]` of the container (0x8beb70-0x8bec08) reading the GamePlayers directly, not the
   fields of the other pads ⇒ the order of the calcs does not matter.
3. Every UI pad reads its input from **GamePlayer+0x3d8** (the GamePlayer's controller object, sead layout:
   +0x8 trig, +0x10 repeat, +0x114 hold) through idx → `0x86ebf8` → raceMgr+0x58[e] → +0x200. **0x86ebf8 has
   exactly 12 callers in the whole main, all in the UI pad family** (grep `bl 0x86ebf8` = 12).
4. Proposal: REPLACE hook on 0x8bf158 **conditioned on N>4** (slots 4..7 = extra pads only in 5-8 mode;
   index 8 = touch pad always; in 1-4P answers identical to the original), trampoline on 0x8bf040 (idx of the
   touch pad 4 → 8 and creation of the 4 extras in the module's static memory), trampoline on 0x8bf058 (calc of the
   extras + extension of the merge), 12 patches `cmp #3 → #7`, 4 patches `#4 → #8`.

## 1. UI pad object (0x2c8 B) and function family

### 1.1 Layout [VERIFIED unless indicated]
| off | type | meaning | evidence |
|---|---|---|---|
| +0x00 | ptr | vtable `[GOT 0x1310a40]+0x10` (= 0x12d45c0+0x10) | ctor 0x8bde34-0x8bde5c |
| +0x08 | s32 | **idx** = local player index (written only by 0x8bf040: `str w1,[x2,#8]`) | 0x8bf04c |
| +0x0c | u32 | **hold** buttons (from ctrl+0x114) | 0x8bec30-0x8bec34 |
| +0x10 | u32 | **trig** buttons (from ctrl+0x8) | 0x8bec38-0x8bec3c |
| +0x14 | u32 | **trig\|repeat** (ctrl+0x8 \| ctrl+0x10) | 0x8bec40-0x8bec4c |
| +0x18 | u32 | **injected** buttons (OR into +0xc/+0x10/+0x14, then cleared: `stp w8,wzr,[x19,#0x14]`); written by pages (0x4329ec, 0x432a34, 0x434d30, 0x434d78, 0x47a410, 0x4bbd6c) | 0x8bec50-0x8bec64 |
| +0x1c | u8 | **active buttons** (setter 0x8be458) | 0x8be698, 0x8beb60 |
| +0x1d | u8 | **active touch** (setter 0x8be478) | 0x8be6a0, 0x8be7d8 |
| +0x1e/+0x1f | u8 | touch: valid / bit15 of [touch+8] | 0x8be80c, 0x8be8bc |
| +0x20..+0x27 | float2 | touch position (filtered if +0x1e) | 0x8be85c-0x8be8b8 |
| +0x28..+0x117 | 2 × 10 × float3 | touch history A (+0x28, +0xa0) | ctor 0x8be000-0x8be028 |
| +0x118 | u8 | touch B valid | 0x8be8d8 |
| +0x11c..+0x213 | float2 + 2 × 10 × float3 | touch B | ctor |
| +0x214 | u8[10] | active touch zones (helper 0x8bec98, written by 0x422d38) | 0x8bece8, 0x422e04 |
| +0x220 | 10 × 16 B | zone rects (init FLT_MAX/-FLT_MAX then from [GOT 0x13082d8]) | ctor, 0x8bed04 |
| +0x2c0 | s32 | last player type (gp+0x73c): if it changes → touch state reset | 0x8be708-0x8be718 |
| +0x2c4 | u8 | "must confirm" (read in unrolled loops 0..3: 0x43d2a8, 0x4523d4, 0x453324, 0x4588b4) | c_index4_sites §I |
| +0x2c5 | u8 | **input merge of pads 0..3** (set on pad 0 by 0x49d034) | 0x8beb68 |

Initial values (ctor 0x8bde24, single argument x0): +0x8..+0x17 = 0, +0x18 = 0, **+0x1c = +0x1d = 1**
(`mov w8,#0x101; stp wzr,w8,[x20,#0x18]`), +0x2c0 = 0, +0x2c4/+0x2c5 = 0 (`strh wzr,[x20,#0x2c4]`).

### 1.2 Family (deduced signatures; all [VERIFIED] in the body, names [HYPOTHESIS])
| function | signature | behaviour |
|---|---|---|
| 0x8be03c | `s32 EntryIndex(pad)` | idx≤3 ? 0x86ebf8(idx) : -1 |
| 0x8be068 | `Entry* GetEntry(pad)` | raceMgr+0x58[e] (e < raceMgr+0x50) or NULL |
| 0x8be0bc | `Ctrl* GetCtrl(pad)` | gp = entry+0x200; gp ? gp+0x3d8 : NULL |
| 0x8be124 | `void GetPlayerType(pad, x8=out)` | *out = gp+0x73c (0 if missing) |
| 0x8be190 | `bool ()` | always 1 |
| 0x8be198 | `bool IsActive(pad, flag)` | gp && (flag && [[0x8ace7c()]+0x38]+0xf5 \|\| !gp->vt[0xa0]) && 0x7ce350(gp) (gp+0x760≠0 and gp+0x770 ≠ PIM+0xb0) && !gp->vt[0x88] |
| 0x8be248 | `bool IsReady(pad, flag)` | as above without 0x7ce350 → gp->vt[0x80] (tail call) |
| 0x8be2e8 | `void ResetPlayer(pad, flag)` | gp->vt[0x70]; entry+0x40 = 0; flag → 0x865a14(entry, -1) |
| 0x8be36c | `void Rumble(pad, a, b)` | 0x7cdbac(gp+0x3d8, a, b): byte +0x35c/+0x35d [HYPOTHESIS vibration] |
| 0x8be3f0 | `void RumbleStop(pad)` | 0x7cd990(gp+0x3d8) [HYPOTHESIS] |
| 0x8be458 | `void SetButtonsOn(pad, on)` | +0x1c = on; switching off clears +0xc/+0x10/+0x14 |
| 0x8be478 | `void SetTouchOn(pad, on)` | +0x1d = on; switching off clears +0x1e..+0x210 |
| 0x8be674 | `void Calc(pad)` | §1.3 |
| 0x8beff4 | `ctor(container)` | 0x38 B zeroed |
| 0x8bf008 | `void(container, heapArg*)` | +0x28 = 0x5faba8(0x218, [x1], 8) + ctor 0x7267e4 (default controller) |
| 0x8bf040 | `void SetPad(container, i, pad)` | **pad+8 = i always**; ptr[i<5 ? i : 0] = pad |
| 0x8bf058 | `void CalcAll(container)` | +0x30 = 0; Calc(ptr[0..4]) unrolled (last one as tail call) |
| 0x8bf09c | `Container* Get()` | `[[GOT 0x1306e70]]+0x58` |
| 0x8bf158 | `Pad* GetPad(i)` | ptr[i<5 ? i : 0] (`cmp w19,#5; csel`, unsigned) |

The 12 `cmp w0,#3` sites are all in these functions (§4). No other `cmp #3/#4/#5` in the family besides
`cmp x22,#0x20` (0x8bec04, merge over 4 pointers) and the clamps to 5 of 0x8bf044/0x8bf170 [VERIFIED grep on
0x8bde24-0x8bf188].

### 1.3 Input chain and annotated disassembly of 0x8be674 [VERIFIED]
Chain: `pad+8 (idx) →[cmp #3] 0x86ebf8(idx) = raceMgr+0x17c[idx] → e → raceMgr+0x58[e] → entry+0x200 = GamePlayer
→ ctrl = gp+0x3d8` (not gp+0x760: that one is the raw sead::Controller used by 0x7ce350).
```
8be674  prologue; x19 = pad
8be698  if (!pad[0x1c] && !pad[0x1d]) return            ; pad off: nothing (old state stays)
8be6a8  if (0x86a958(0x8acdcc()->[+0x800])) return      ; raceMgr: [sys+0x9a8] 0x862120 || raceMgr+0x200==1
8be6b8  t = idx<=3 (cmp #3 @8be6bc) && e!=-1 && gp ? gp+0x73c : 0
8be70c  if (t != pad+0x2c0) { pad+0x2c0 = t; clears +0xc,+0x10,+0x1e, restores touch +0x20..+0x210 }
8be790  x25 = ctrl = idx<=3 (cmp #3 @8be794) ... gp ? gp+0x3d8 : 0
8be7d8  if (pad[0x1d]) {                                 ; TOUCH
8be7f0     t = 0x7c6360(PIM 0x8ace0c());  pad[0x1f] = ([t+8]>>15)&1
8be810     if touch pressed (t+0x14 bit0): pos = t+0x118/0x11c (filtered with 0xed5b24 if +0x1e) -> +0x20/+0x24
8be8e0     list = 0x8bfcc0(); for 10 zones: 0x8bec98(...) updates histories +0x28.. / +0x124..
        } else pad[0x1f] = 0
8beb60  if (!pad[0x1c]) { +0xc = +0x10 = +0x14 = 0; goto 8bec50 }   ; BUTTONS off
8beb68  if (pad[0x2c5]) {                                ; MERGE
8beb70     c = 0x8bf09c(); +0xc = +0x10 = +0x14 = 0
8beb84     for (x22 = 0; x22 != 0x20; x22 += 8) {        ; ONLY ptr[0..3] of the container
             q = c[x22/8]; if (!q || q+8 > 3 (cmp #3 @8beb90)) continue
             gp = ...0x86ebf8(q+8)...+0x200; if (!gp) continue
             +0xc |= gp+0x4ec ; +0x10 |= gp+0x3e0 ; +0x14 |= gp+0x3e0 | gp+0x3e8   ; = ctrl+0x114/+0x8/+0x10
           }
        } else if (ctrl) { +0xc = ctrl+0x114; +0x10 = ctrl+0x8; +0x14 = ctrl+0x8 | ctrl+0x10 }
          else { 0 }
8bec50  +0xc |= +0x18; +0x10 |= +0x18; +0x14 |= +0x18; +0x18 = 0
```

## 2. Pad creation and proposal for the extras 4..7

### 2.1 Context [VERIFIED] (`c_fill_and_calc.asm`)
- Menu system object 0xd0 B: `0x5faba8(0xd0, heap, 8)` at 0x3fecb8, vtable 0x1265898+0x10, then
  0x8b1164(this, arg): `[GOT 0x1306e70] = this` (singleton) and, if +0x58 is NULL, `0x5fa960(0x38)` + ctor
  0x8beff4 + 0x8bf008 (0x8b1208-0x8b122c).
- Filling in 0x3ff5d0 (vtable slot at 0x12658e0 of the same object): 0x3ffaec-0x3ffb90, 5 times
  `p = 0x5fa960(0x2c8); 0x8bde24(p); 0x8bf040(this+0x58, i, p)` for i = 0..4 in order; then
  0x3ffb94-0x3ffbac `p4 = cont[4]; 0x8be458(p4, 0); 0x8be478(p4, 0)` and 0x3ffbb8 `0x422efc(1, 0)`
  (touch: pad 0 on, 1..3 off; buttons of 0..3 stay on from the ctor).
- 0x5fa960(size) = new on the current heap (`0x609f64` → vt+0x30 alloc(size, 8); without HeapMgr 0x58294c).
- Calc: 0x8b1074 (vtable 0x12d3558, menu system calc) → 0x8bf058(this+0x58) at 0x8b10f4, every frame except
  the branch `this+0xa8 && subsystem[2]+0x415`.

### 2.2 Initial state to replicate
| pad | +0x8 | +0x1c buttons | +0x1d touch | origin |
|---|---|---|---|---|
| 0 | 0 | 1 | 1 | ctor + 0x422efc(1,0) |
| 1..3 | 1..3 | 1 | 0 | ctor + 0x422efc(1,0) |
| 4 (touch) | 4 → **8** | 0 | 0 | 0x3ffba0 / 0x3ffbac |
| extra 4..7 (new) | 4..7 | 1 | 0 | like 1..3 |

### 2.3 Proposed creation
- Memory: **static in the module** (`alignas(16) uint8_t mem[4][0x2c8]`) instead of 0x5fa960: the "current" heap
  depends on the caller's context and the extra pads are not in the container (nobody destroys them). The ctor
  0x8bde24 takes only `x0`.
- When: in the trampoline of **0x8bf040** when `i == 4` (last of the 5 sets, same instant as the original).
  There `pad4+8 = 8` is also set (the touch pad leaves the 0..7 range of the `cmp #7`: without this, with the
  #7 patch the touch pad would read player 5's GamePlayer).
- No other writer of pad+8 besides 0x8bf040 [VERIFIED: no `[x0,#0x8]` in the uses of the result of
  0x8bf158, `c_8bf158_callers.txt`]; 0x8bf040 is called only from the 5 sites 0x3ffb10..0x3ffb90.

### 2.4 REPLACE hook on 0x8bf158 (conditioned)
Map: `i<4 → ptr[i]`; `i==8 → ptr[4]` (touch, always); `4≤i≤7 → extra[i-4]` **only if active8**; otherwise
`i==4 → ptr[4]`, rest `→ ptr[0]` (original clamp, unsigned). In 1-4P every answer is identical to the original,
including the unpatched sites that pass 4 with "touch" meaning (field +0x118 = 4, §2.5).

### 2.5 Other uses of index 4 (not covered by the 4 patches) [VERIFIED] (`c_index4_sites.txt`)
| site | use | effect in 5-8 with the conditioned hook |
|---|---|---|
| 0x4b82a4, 0x4bbcdc, 0x4c17c8, 0x4c3c98 | `orr w0,wzr,#4` → GetPad → SetTouchOn | patch `321e03e0 → 321d03e0`: they stay on the touch pad |
| 0x8ba3bc (controls base ctor 0x8ba39c) | +0x118 = 4 (default owner) | index 4 = player 5: touch on those controls read from the extra pad (touch off) |
| 0x53b6f8, 0x46249c | +0x118 = 4 (0x462488: 6 if w2&1) | same; 6 → in 1-4P stays ptr[0] (clamp) |
| 0x4524a0..0x4524c0, 0x452650, 0x453000, 0x453058, 0x4533ec, 0x4554d4, 0x455570, 0x456c10 | readers of +0x118 → 0x8ba634 / 0x8bf158 | [TO BE VERIFIED]: with N>4 index 4 = player 5 |
| 0x4b57b4, 0x4c02bc, 0x4c9cf4 (`orr w8,w8,#0x10`), 0x4c9b50(page,4) at 0x4b82bc/0x4c17dc | bit 4 of the page mask +0x1a8 = pad 4 | the page accepts pad 4 = player 5 |
| scanners 0x8b4038 / 0x8b4c0c (vtable 0x12d3d98 / 0x12d3dd0) | for i = 0..4 unrolled: 0x8ba634/0x8ae0d0 → 0x8b4174 / 0x8b4d48 | players 6..8 not scanned; 0x8b4d48 has state s32[5] at +0x20 (`cmp w20,#5`) not extendable in place |
| container +0x30 (bit i = pad i consumed input; global bit31) | 0x4c3fac, 0x8af764, 0x8af848, 0x4e1f4c, 0x537ae8, test 0x8ba680 | 32 bits: indices up to 8 fit |
| 0x8af3f4 (list/grid class, 64 callers) | state per pad 4 × 0x20 at +0x28 with `cmp w21,#4` (0x8af474, 0x8af490) | pads 4..7 share pad 0's state (for A2) |
| 0x8beb84-0x8bec08 | merge over ptr[0..3] | extended in the calc (§3) |
| 0x4be760/0x4be794 | `cmp w1/w2,#4..#8`: page STATE transitions → animation frame | not pad indices: nothing to do |

No loop up to 5 on the container besides 0x8bf058; the readers of 0x8bf09c (17) use only +0x28, +0x30 or
ptr[0..3] (0x8beb70) [VERIFIED, `c_index4_sites.txt` §G]. Option "C-bis" if the logs show problems with
owner 4 in 5-8: also move the defaults to 8 (`0x8ba3bc 321e03ea→321d03ea`, `0x53b6f8 321e03e8→321d03e8`,
`0x46249c 321e03e8→321d03e8`) and the mask bits (`0x4b57b4/0x4c02bc/0x4c9cf4 321c0108→32180108` = `#0x100`),
plus 0x4c9b50 (comparison `w1==4`); NOT recommended right away: it also touches 1-4P (the 0..4 scanners would no longer see
the touch bit).

## 3. Per-frame calc 0x8bf058 and merge
Only caller 0x8b10f4 (in 0x8b1074). The merge reads the GamePlayers, not the other pads ⇒ a single
**trampoline on 0x8bf058** is enough: after `Orig` (computes 0..4, merge over 0..3 included) compute the extras and
add to the pads with +0x1c && +0x2c5 the inputs of the GamePlayers of players 4..7, with the same guard
0x86a958 as 0x8be6a8. The OR after `Orig` is equivalent: +0x18 has already been consumed and the original merge is a
pure OR. No hook on 0x8be674 is needed.

## 4. The 12 sites `cmp #3 → #7` [VERIFIED] (`c_cmp3_sites.txt`, word read from main.bin)
| site | b.hi → | "false/empty" branch |
|---|---|---|
| 0x8be040 | 0x8be060 | `mov w0,#-1` (EntryIndex) |
| 0x8be078 | 0x8be0ac | x0 = NULL (GetEntry) |
| 0x8be0cc | 0x8be114 | x0 = NULL (GetCtrl) |
| 0x8be138 | 0x8be180 | *out = 0 (GetPlayerType) |
| 0x8be1ac | 0x8be234 | false (IsActive) |
| 0x8be25c | 0x8be2c0 | false (IsReady) |
| 0x8be2fc | 0x8be360 | ret (ResetPlayer) |
| 0x8be388 | 0x8be3e0 | ret (Rumble) |
| 0x8be400 | 0x8be44c | ret (RumbleStop) |
| 0x8be6bc | 0x8be700 | type 0 (Calc) |
| 0x8be794 | 0x8be7e4 | ctrl = NULL (Calc) |
| 0x8beb90 | 0x8bec00 | skips the pad (merge) |
All `71000c1f` followed by `b.hi` (cond 8) and by `bl 0x86ebf8` (0x8be040: after the prologue). `#7` is correct:
`71001c1f` (imm12 = 7) lets idx 4..7 through and rejects 8 (touch pad) and the negatives (unsigned). After
0x86ebf8 every site checks `cmn #1`, `e < raceMgr+0x50`, entry/gp NULL: with 0x86ebf8(4..7) = -1 the result is
the same as the old false branch. 0x8be068 (used by 0x3fd5a4) is in the list; 0x8be2e8/0x8be36c/0x8be3f0 too.
**Warning** 0x3fd5a4: with w2≠0 it dereferences `[entry+0x29c]` without a NULL check (0x3fd5d0-0x3fd5d4); called with
i = slot from 0x4b7454 (charsel): for slots 4..7 the entry must exist (B).

## 5. Effect on 1-4 players and risks
- 1-4P [VERIFIED static]: idx 0..3 unchanged; the touch pad has idx 8 → `cmp #7` b.hi as before with 4;
  GetPad(4) → ptr[4], GetPad(5..7) → ptr[0], GetPad(8) → ptr[4] (= old GetPad(4) of the 4 patched sites);
  extras never returned nor calculated; the merge stays on 0..3. Identical behaviour.
- Risks 5-8:
  1. owner/mask 4 (§2.5): "touch/common" controls with +0x118 = 4 and pages with bit 4 become player 5's; touch on
     those controls stops working (in 5-8 one does not play handheld; the table remains) [TO BE VERIFIED].
  2. buttons scanner 0..4 and state s32[5] (0x8b4d48), cursors at 4 (0x8af3f4), loops 0..3 on +0x2c4 and on the race
     page 0x49c938: players 6..8 do not press the "common" buttons nor confirm (next steps/A2).
  3. dependency on B: without the 0x86ebf8 hook (and GamePlayers for entries 4..7, 0x86a594) the extra pads have
     null input and IsReady false → applet in a loop as before step 4 (if H4 is removed).
  4. 0x3fd5a4 with NULL entry for slots 4..7 → crash (§4).
  5. 0x8bf0b0 (Cfg) per frame inside the calc: already used in the menu by PadReadyHook; 0x3ffbc4 itself calls it
     right after creation [HYPOTHESIS: valid during the calc].

## 6. Summary of the C changes (order)
Prerequisite B: `LocalMapHook` hook on 0x86ebf8 (i = 4..7 → local i or -1) + filling of +0x17c/+0x18c and
GamePlayers for entries 4..7. Do **not** patch 0x86ec08 to #7 without relocating +0x17c (it would read +0x18c..).

| # | type | offset | orig → new | notes |
|---|---|---|---|---|
| C1 | patch ×12 | 0x8be040 0x8be078 0x8be0cc 0x8be138 0x8be1ac 0x8be25c 0x8be2fc 0x8be388 0x8be400 0x8be6bc 0x8be794 0x8beb90 | `71000c1f → 71001c1f` | 0x8be25c is inside PadReadyHook (trampoline on 0x8be248: touches only the 1st instruction, OK) |
| C2 | patch ×4 | 0x4b82a4 0x4bbcdc 0x4c17c8 0x4c3c98 | `321e03e0 → 321d03e0` | GetPad(8) = touch pad |
| C3 | trampoline | 0x8bf040 (1st instr. `93407c28`) | – | i==4: pad+8 = 8, creates extras |
| C4 | REPLACE | 0x8bf158 (`f81e0ff3`) | – | map §2.4 |
| C5 | trampoline | 0x8bf058 (`f81e0ff3`) | – | active8, calc extras, merge |
| C6 | change | PadReadyHook | – | remove H4's `idx==4 && n>4` case (slot 4 is the real player 5); keep the log |
```cpp
/* ---- step 5 C: UI pads 4..7 (report/step5_plan_C.md) ---- */
namespace padui {
    constexpr int Extra = 4;
    alignas(16) static uint8_t mem[Extra][0x2c8];
    static uint8_t* extra[Extra];
    static bool active8;                                             /* N>4, updated per frame in C5 */
    static uint8_t** Cont() { return mk8dx::Fn<uint8_t** (*)()>(0x8bf09c)(); }
}
HOOK_DEFINE_TRAMPOLINE(PadSetHook) {                                 /* 0x8bf040(container, i, pad) */
    static void Callback(uint8_t** c, int32_t i, uint8_t* pad) {
        Orig(c, i, pad);
        if (i != 4 || !pad) return;
        *(int32_t*)(pad + 0x8) = 8;                                  /* touch pad outside 0..7 */
        if (!padui::extra[0]) for (int k = 0; k < padui::Extra; k++) {
            uint8_t* p = padui::mem[k];
            mk8dx::Fn<void (*)(void*)>(0x8bde24)(p);                /* ctor: +0x1c = +0x1d = 1 */
            *(int32_t*)(p + 0x8) = 4 + k;                            /* like 0x8bf040 */
            mk8dx::Fn<void (*)(void*, bool)>(0x8be478)(p, false);   /* touch off, like pads 1..3 */
            padui::extra[k] = p;
        }
        Logging.Log("[mk8dx-8p] padui: cont=%p pad0..4=%p %p %p %p %p, touch idx->8, extra=%p..%p",
                    c, c[0], c[1], c[2], c[3], c[4], padui::extra[0], padui::extra[3]);
    }
};
HOOK_DEFINE_REPLACE(GetPadHook) {                                    /* 0x8bf158(i) */
    static uint8_t* Callback(int32_t i) {
        uint8_t** c = padui::Cont();
        uint32_t u = (uint32_t)i;
        if (u < 4) return c[u];
        if (u == 8) return c[4];                                     /* touch pad (C2 sites) */
        if (u < 8 && padui::active8 && padui::extra[u - 4]) {
            /* log once per caller: who asks for 4..7 in 5-8 mode */
            return padui::extra[u - 4];
        }
        return u == 4 ? c[4] : c[0];                                 /* = original clamp */
    }
};
HOOK_DEFINE_TRAMPOLINE(PadCalcAllHook) {                             /* 0x8bf058(container) */
    static void Callback(uint8_t** c) {
        Orig(c);
        int n = menu8::LocalCount();
        bool a = n > 4 && n <= 8 && padui::extra[0];
        if (a != padui::active8) Logging.Log("[mk8dx-8p] padui: active8 %d -> %d (N=%d)", padui::active8, a, n);
        padui::active8 = a;
        if (!a) return;
        for (int k = 0; k < padui::Extra; k++) mk8dx::Fn<void (*)(void*)>(0x8be674)(padui::extra[k]);
        /* merge (+0x2c5): 0x8beb84 merges only ptr[0..3]; adds players 4..7 (same guard as 0x8be6a8) */
        uint8_t* rm = mk8dx::Fn<uint8_t* (*)()>(0x8ace28)();
        if (!rm || mk8dx::Fn<bool (*)(void*)>(0x86a958)(rm)) return;
        for (int j = 0; j < 5; j++) {
            uint8_t* p = c[j];
            if (!p || !p[0x1c] || !p[0x2c5]) continue;
            for (int k = 0; k < padui::Extra; k++) {
                uint8_t* ctl = mk8dx::Fn<uint8_t* (*)(void*)>(0x8be0bc)(padui::extra[k]);   /* gp+0x3d8 */
                if (!ctl) continue;
                *(uint32_t*)(p + 0xc)  |= *(uint32_t*)(ctl + 0x114);
                *(uint32_t*)(p + 0x10) |= *(uint32_t*)(ctl + 0x8);
                *(uint32_t*)(p + 0x14) |= *(uint32_t*)(ctl + 0x8) | *(uint32_t*)(ctl + 0x10);
            }
        }
    }
};
/* exl_main, after the step 4 patches/hooks and AFTER the B hooks (0x86ebf8 + fillings): */
static const uintptr_t cmp3[] = {0x8be040, 0x8be078, 0x8be0cc, 0x8be138, 0x8be1ac, 0x8be25c,
                                 0x8be2fc, 0x8be388, 0x8be400, 0x8be6bc, 0x8be794, 0x8beb90};
bool okC = true;
for (uintptr_t o : cmp3) okC &= input::Patch(o, 0x71000c1f, 0x71001c1f, "C1 pad UI idx cmp #3 -> #7");
for (uintptr_t o : {0x4b82a4, 0x4bbcdc, 0x4c17c8, 0x4c3c98})
    okC &= input::Patch(o, 0x321e03e0, 0x321d03e0, "C2 GetPad(4) tocco -> GetPad(8)");
if (okC) { PadSetHook::InstallAtOffset(0x8bf040); GetPadHook::InstallAtOffset(0x8bf158); PadCalcAllHook::InstallAtOffset(0x8bf058); }
```
(If a C1/C2 patch fails the others already written stay: better to verify all 16 words before
writing any, as for P3/P4.) The hooks must be installed before the menu system is created (exl_main is.)

### [TO BE VERIFIED AT RUNTIME] and logs
1. Start: PadSetHook log (5 pointers, extras created only once; if 0x3ff5d0 runs several times it appears several
   times). 2. 1-4P: no `active8 -> 1`; menu/charsel/4P race regression unchanged (touch in handheld in the 1P
   charsel: touch pad via GetPad(8)). 3. 8p: `active8 0 -> 1`; one-off log (i, LR = `__builtin_return_address(0)`
   – Base) for GetPad(4..7) → real list of callers (expected 0x4ba998, 0x492300, 0x4b7458…; those from +0x118
   = risk §5.1). 4. Log changes of +0xc/+0x10 of the extras (press on controller 5..8 → UI pad 4..7). 5.
   IsReady(extra) true for 4..N-1 without H4 (requires B) and applet called once. 6. Pause in race with +0x2c5
   on pad 0: controller 6 opens/navigates the pause (log OR non-zero in the merge).
