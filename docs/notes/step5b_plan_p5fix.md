# Step 5b – step 5, fixes after the test in Eden (static plan)

Date: 3 Nov 2026. Static analysis only: `src/` not modified, no build. Base: `../img/main.bin`, `../img/main.ann.asm`,
RomFS `../romfs-tmp/menu4/mn_CharaKartSlct_{8pl,Multi}.sarc`. Screenshots: `step5b_data/eden_5b5_kart_vuota.png`,
`eden_5b5_kart_dopo_regole.png`, `eden_5b4_kart_p1vuoto.png`.
Word verification: `step5b_data/p5d_verify.py` → `p5d_verify.txt` (**0 errors**; no address already used in `main.cpp`).
Labels: [VERIFIED] = read in main.bin / RomFS; [HYPOTHESIS] = to be confirmed in Eden.

## 0. Summary
| defect | cause | fix |
|---|---|---|
| **A** L_KartSlot selectors invisible on first entry | **"Change"** animation (group 0 of the root part) started by the selection only on **0x16** (`sel+0x728`), never on **0x12** [VERIFIED] | in `KartEnterHook` (set B, `fromSel`): `0x8ad300(Change(0x12), 0, 1.0f)`; new trampoline **0x4c3360** (kart vt+0x280) to reverse the Change on 0x16 too when returning to the selection |
| **B** P5-P8 copy P1's parts | the selector reads the initial part from `cfg+0x1fd4/+0x1fe4/+0x1ff4[clamp4(sel+0x1e8)]`: 3 clamps **never patched** in 0x474d54/0x476724/0x4774f0 [VERIFIED] | 3 words `cmp #4 → #8` + 3 `Cfg8AddB8I9` (0x476630, 0x477408, 0x477e40) |
| **C** empty body icon (P1 and whoever copies P1) | transferred with the **value** `cfg+0x1fd4[0]`, not with the slot. Most likely hypothesis: value absent from the body list, hence no match at 0x476660 and selector position/scroll not initialised [HYPOTHESIS] | diagnostic log (§3.3); if confirmed, sanitise `cfg+0x1fd4[i]` before 0x4c0490 |
| **D** Link's variants window from P8: no movement or confirmation | unresolved. The decision code is **identical** for types 3..9 (Yoshi type 3, Link type 8) [VERIFIED]. Found instead a clamp on the graphical cursor (0x46c100): P8 moves P1's cursor [VERIFIED] | graphical cursor patch (§4.2); discriminating test Yoshi **with P8** and log (§4.4) |

New JIT entries: **+4 inline** (3 cfg8, 0x46c10c) and **+1 trampoline** (0x4c3360). Words: **+4** (3 clamp B, 1 clamp D).

## 1. A – invisible L_KartSlot selectors

### 1.1 Facts [VERIFIED]
- The two CharaParts pages have a single animation, **`Change`**, on the group `G_Change_00` (20 frames; bflan inside the sarc, a single
  FLAN per file):
  - `mn_CharaKartSlct_8pl`: `L_KartSlot_00..07` with **alpha (FLVC 16) 0 → 255 at frames 10..20** and scale 0.3 → 0.36;
    `N_Chara_00` alpha 255 → 0 and scale 1 → 0.8 (frame 0..10); `N_ConSuppo_00` alpha 255 → 0.
  - `mn_CharaKartSlct_Multi`: same animation, with `L_KartSlot_00..03` (scale → 0.48).
  - At frame 0 (rest state) **the L_KartSlots have alpha 0**: they are invisible until the Change is played.
- The animation functions (group `g = **(part+0x70)`, part = `[page+0x1d0]`):
  - `0x8ad300(g, idx, float speed)` → vt+0xb0, starts with that speed;
  - `0x8ad474(g, idx)` → vt+0xd8, brings the animation to the end.
- Who uses it:

| site | function | page | effect |
|---|---|---|---|
| 0x4bb538..0x4bb550 | selection vt+0x280 (0x4bb508, start of exit), destination 0x2f..0x31 | **`[sel+0x728]` = 0x16** | `0x8ad300(g,0,+1.0)`: N_Chara disappears, L_KartSlots appear |
| 0x4c0e38..0x4c0e4c | kart onEnter, "not from the selection" branch (`w26 = prev−0x2c ≥ 3`, e.g. from the rules) | `[kart+0x3a8]` | `0x8ad474(g,0)`: straight to the end |
| 0x4c3390..0x4c33a8 | kart vt+0x280 (0x4c3360, start of exit), destination 0x2c..0x2e | `[kart+0x3a8]` | `0x8ad300(g,0,−1.0)`: backwards |

  vtable: 0x4c3360 is at the same distance from 0x4c0898 (vt+0x258) in all kart vtables (0x1279a70 → 0x1279a98, +0x28 = vt+0x280);
  0x4bb508 is at +0x28 from 0x4bb6a0 − 0x10 in the selection vtables (0x12785d0).
- The kart onEnter's branch from the selection (0x4c0da8..0x4c0e34) does **not** touch the Change: it presumes the selection has already started it.

### 1.2 Cause
With set B the selection (0x4bb550) starts the Change on **0x16**, which in B has `N_Player_00..03` hidden (`p4::MultiNames(false)`).
Of its effects only the disappearance of the grid remains visible (screenshot: no grid, so correct). **0x12** stays at frame 0:
L_KartSlot_00..07 have alpha 0, while L_Name, pedestals and OK are visible (`eden_5b5_kart_vuota.png`).

From the rules the onEnter does `0x8ad474` on `[+0x3a8]` = 0x12, and the selectors appear (`eden_5b5_kart_dopo_regole.png`). The phenomenon is
fully explained [VERIFIED asm + bflan].

Related defect, predicted and not yet observed [strong HYPOTHESIS]:
- when going back from the kart B to the selection (B), 0x4c33a8 reverses the Change on **0x12** (`+0x3a8`) and not on 0x16;
- 0x16 stays at the end of the Change, with `N_Chara_00` (the character grid) at alpha 0;
- the selection does not reset the root animation of 0x16: no 0x8ad3xx/0x8ad4xx call on `+0x728` in the class, only on the L_Names
  (0x4be3b0..0x4be5ac).

Expected result: **invisible grid after B from the kart at 8**.

### 1.3 Fix
Helper (namespace p5):
```cpp
    static uint8_t* ChangeGrp(uint8_t* pg) {                 /* group 0 of the root part: like 0x4bb538..0x4bb544 */
        uint8_t* part = pg ? *(uint8_t**)(pg + 0x1d0) : nullptr; uint8_t** a = part ? *(uint8_t***)(part + 0x70) : nullptr;
        return a ? a[0] : nullptr;
    }
    static void Change(uint8_t* pg, float v) { if (uint8_t* g = ChangeGrp(pg)) mk8dx::Fn<void (*)(uint8_t*, int, float)>(0x8ad300)(g, 0, v); }
```
**KartEnterHook** (0x4c0898), in the `if (one)` block before `Orig`:
```cpp
            if (p5::fromSel) { mk8dx::Fn<void (*)(uint8_t*, bool)>(0x4c0490)(page, true);
                               p5::Change(*(uint8_t**)(page + 0x3a8), 1.0f); }          /* = 0x4bb550, but on 0x12 (set B) */
```
- Alternatively, without fade: `0x8ad474(g, 0)`, like 0x4c0e4c.
- The return from the rules stays unchanged: the onEnter already handles it.

**New trampoline `KartPreExitHook`** on **0x4c3360** (first word `d10143ff` `sub sp,sp,#0x50`, verified):
```cpp
HOOK_DEFINE_TRAMPOLINE(KartPreExitHook) {                /* 0x4c3360 kart vt+0x280: start of exit (Change -1 on +0x3a8) */
    static void Callback(uint8_t* pg) {
        Orig(pg);
        if (!p5::isB || p5::built != pg) return;
        uint8_t* l = *(uint8_t**)(pg + 0x168); int32_t dest = l ? *(int32_t*)(l + 0xc) : -1;   /* like 0x8ba5a0 */
        if (dest >= 0x2c && dest <= 0x2e) p5::Change(p5::A.p3a8, -1.0f);                     /* 0x16 goes back too */
    }
};
```
`p5::A.p3a8` is the 0x16 saved in BuildB [VERIFIED in main.cpp]. If 0x16 is not open, for example after rules → kart → selection,
when KartExitHook had closed it: [HYPOTHESIS] 0x8ad300 on a closed page is harmless, because it acts only on the animation object.

Installation: in the p5 block, together with KartExitHook. It is a new address, with no collisions (p5d_verify).

### 1.4 Test
- 8P, selection → kart: the 8 selectors appear with the fade over 10 frames. Then B → selection: the grid is visible.
- Kart → rules → back: unchanged. Kart → B → selection → kart: the selectors appear again, because the Change of 0x12 has
  gone back to 0.
- 1-4P: no change. Everything is conditioned by `one`/`isB`.

## 2. B – P5-P8's parts copied from P1

### 2.1 Facts [VERIFIED]
- The part selector (class 0x47446c, object 0x330) receives the slot in **`sel+0x1e8`**: construction 0x4bfdd0, `str w23,[x27,#0x1e8]`
  at 0x4bfff4/0x4c0090/0x4c012c, with w23 = loop index, 0..`+0x39c`−1.
- `0x474bf0(sel, &pers, var, flag)` builds the list according to type `sel+0x274`:
  - 0 → 0x474d54 (body), 1 → 0x476724 (tires), 2 → 0x4774f0 (glider);
  - if the gift `sel+0x324` is −1, it positions the cursor on the saved part (`+0x110 = 0, +0x114 = idx, +0x118 = 0, +0x11c = idx,
    +0x120 = 0`):

| site | read | clamp |
|---|---|---|
| 0x47661c..0x476634 | `ldrsw x9,[x19,#0x1e8]` … `cmp w9,#4; csel x9,x9,xzr,lo; add x8,x8,x9,lsl #2; ldr w8,[x8,#0x1fd4]` | **0x476628** |
| 0x4773f4..0x47740c | same, `#0x1fe4` | **0x477400** |
| 0x477e2c..0x477e44 | same, `#0x1ff4` | **0x477e38** |

- With sel+0x1e8 = 4..7 the index becomes **0**: P5-P8 position themselves on P1's saved part. The value then goes into the entries e4..e7
  through 0x4c1bfc, which writes them correctly (cfg8 on slots 4..7). This explains the log `carr=0 gomme=8 ali=5` for e0, e4..e7 and
  the screenshot after the rules (orange tires and P1's glider in P5-P8).
- **Complete scan** of the accesses `cfg+0x1fb4..+0x208f` in the selector (0x46c000..0x47c000) and in the kart class (0x4bfdd0..0x4c4ee0):
  - selector: only the 3 sites above;
  - kart: 0x4c0a08/0x4c0a78/0x4c0adc (onEnter, loop `i ≤ 1` at 0x4c0998, copy into +0x480), 0x4c1df0/0x4c1ea4/0x4c1f58 (write, already cfg8),
    0x4c37f0..0x4c3b8c (exit, `i ≤ 1` at 0x4c3778: P1/P2 statistics), 0x4c113c/0x4c11b4 (`+0x1fb0`, scalar). No others.
  - The `+0x1e8` fields in the selector are read only in these 3 places.
- **Scan of the unpatched `cmp #4` + `csel …xzr`**:
  - selector: only 0x476628/0x477400/0x477e38;
  - kart: only 0x4c09f0 (i ≤ 1), 0x4c2658/0x4c26cc/0x4c2748 (PartsPresent, deliberately left at 4, §4 of p5), 0x4c37e0 (i ≤ 1),
    0x4c1594 (`b.hs` in the zeroing 0x4c157c, not executed with +0x39c = 8).
- The shadow layout is compatible: `cfg8::Base() = sh − 0x1fb4 − 16`. With xI = 4..7 and imm 0x1fd4/0x1fe4/0x1ff4 one gets
  `sh[8/12/16 + xI−4]`, the same cells written by 0x4c1df0/0x4c1f58/0x4c1ea4.

### 2.2 Fix (verified table, p5d_verify.txt)
| off | original | new | |
|---|---|---|---|
| 0x476628 | 7100113f `cmp w9,#0x4` | **7100213f** `cmp w9,#0x8` | body |
| 0x477400 | 7100113f `cmp w9,#0x4` | **7100213f** `cmp w9,#0x8` | tires |
| 0x477e38 | 7100113f `cmp w9,#0x4` | **7100213f** `cmp w9,#0x8` | glider |

Inline hook `Cfg8AddB8I9` (existing, `X[9]−4 < 4 → X[8] = cfg8::Base()`) on:
- **0x476630**, **0x477408**, **0x477e40**, all with word `8b090908` `add x8,x8,x9,lsl #2`.

In `main.cpp`: add the 3 entries to `p5::kClampKart2` (or to a new `kClampSel` controlled by the same `chk`). Then add the 3
`InstallAtOffset` next to those of 0x4c1dec/0x4c1ea0/0x4c1f54, and the 3 words to `p5::kHookWords`.

1-4P identical: sel+0x1e8 ≤ 3, so the clamp is inert and the hook does not fire. The initial values of P5-P8 are those of the shadow: 0 the first
time (Standard Kart / Standard / Super Glider), then the last choice of the session (RAM only).

### 2.3 Test
- 8P: on entering the kart, P5-P8 show 0/0/0 (or the last choice), not P1's parts. `cfg8::hits` grows by 3×4 on entry.
- `LogAssigned("kart Multi -> forward")`: e4..e7 with the values chosen by each.
- Exit and re-enter: P5-P8 find their choice again, read from the shadow.

## 3. C – empty body icon

### 3.1 Facts
- [VERIFIED screenshot `eden_5b4_kart_p1vuoto.png`] In P1's body column:
  - above there is "?" (end-of-list placeholder), below the same bike as P2;
  - so the **displayed position is index 0**, as for P2, but the **central texture is missing**;
  - the plate says "Standard Kart", P1's 3D model has the Standard Kart, and the entry receives body = 0.
- [VERIFIED log/screenshot 5b5] The defect appears in P1 and in the slots that read `cfg+0x1fd4[0]` (P5-P8, because of the clamp of §2), not in
  P2-P4 with the same body 0. All the B selectors go through the **same** 0x4c0490(page,1) → 0x474bf0(flag=1), with gift and list
  computed the same way. So **the variable is the value `cfg+0x1fd4[0]`**, not slot 0 as such.
- [VERIFIED 0x474d54] The body list contains:
  - the owned ids 0..0x27 (`0x865f60(0x8ad024()+0x190, &id)`), plus the possible gift `+0x324`;
  - a **placeholder id −1 with flag byte+8 = 1** if at least one body is missing (0x476508..0x47652c, `+0x320 = 0`).

  The positioning (0x476660..0x4766fc) writes +0x110..+0x124 **only if it finds `item.id == cfg[slot]`**. Without a match the previous values remain:
  ctor 0 or residual scroll state (`+0x120/+0x124`).
- [VERIFIED] The only writer of `cfg+0x1fd4` in the main is 0x4c1df0, which skips −1 (0x4c1d4c). The value therefore comes from here or from the
  loading of the save (memcpy).

### 3.2 Hypotheses, in order
- **C1** [HYPOTHESIS, the most likely]: `cfg+0x1fd4[0]` contains an id that is not in the list (not owned, ≥ 0x28 or −1/dirty).
  - No match, so +0x110..+0x124 are not initialised.
  - The displayed row is 0 by ctor (neighbours = those of index 0), but the scroll/loading state of the central cell is not
    reset and the icon stays empty.
  - The entry receives list[0] = 0: "Standard Kart".
  - It also explains the "copy" onto P5-P8 (same value) and the presence of the defect already with the two turns.
  - Plausible origin [HYPOTHESIS]: a previous two-turn session that wrote P5's part into `cfg+0x1fd4[0]`, or a
    value from the save.
- **C2** [HYPOTHESIS, less likely]: value in the list that coincides with the **placeholder −1** (flag+8 = 1, "locked" icon). It is
  contradicted by the neighbours seen in the screenshot: with the final index, below there would be index 0 (Standard Kart), not the bike.
- **C3** ruled out: PartsPresent gift (`[+0x3d8][0]+0x324`). It would apply to all selectors (same flag) and the names would be "?".

### 3.3 Verification (one build, no effect on the game)
In `KartEnterHook`, after `0x4c0490(page,true)` (and also in 1-4P after `Orig`), log for i < +0x39c the body selector
`s = [+0x3d8][i]`:
```cpp
uint8_t* cfg = menu8::Cfg(); uint8_t** ss = *(uint8_t***)(page + 0x3d8);
for (int i = 0; i < *(int32_t*)(page + 0x39c); i++) { uint8_t* s = ss[i]; if (!s) continue;
    int32_t want = i < 4 ? *(int32_t*)(cfg + 0x1fd4 + 4 * i) : cfg8::sh[8 + i - 4];
    int cnt = *(int32_t*)(s + 0xcc), hit = -1; uint8_t* it = *(uint8_t**)(s + 0xc0);
    for (int k = 0; k < cnt && it; k++) if (*(int32_t*)(it + 16 * k) == want) hit = k;
    Logging.Log("[mk8dx-8p] C: sel%d slot=%d char=%d cfg=%d match=%d n=%d +324=%d +110=%d +114=%d +118=%d +11c=%d +120=%d,%d", i,
        *(int32_t*)(s + 0x1e8), *(int32_t*)(s + 0x278), want, hit, cnt, *(int32_t*)(s + 0x324), *(int32_t*)(s + 0x110),
        *(int32_t*)(s + 0x114), *(int32_t*)(s + 0x118), *(int32_t*)(s + 0x11c), *(int32_t*)(s + 0x120), *(int32_t*)(s + 0x124)); }
```
Reading the results:
- `match = -1` only for sel0 → **C1 confirmed**.
- `match = n−1` (placeholder) → C2.
- `match = 0` like P2 → the cause is in the texture loading: watchpoint on `s+0x29c` (reload flag of cell 0, stride 0x18
  from +0x290).

Independent test: 4P **without the mod** with the same save. With C1 the defect is present in vanilla too, because the value comes from the
save.

### 3.4 Fix (if C1)
Sanitise before 0x4c0490, in `KartEnterHook` (all cases) and/or in `CharselExitHook`. For i < N, if `v = cfg+0x1fd4[i]` (shadow for
4..7) is < 0, ≥ 0x28 or `!0x865f60(0x8ad024()+0x190, &v)` [signature VERIFIED from 0x475010..0x475024: `bool (void* save190, int32_t* id)`]:
write 0. The same goes for tires and glider, if the log shows similar cases. The maximum ids are derived from the unrolled loop of
0x476724/0x4774f0, to be verified before using them.

## 4. D – Link's variants window opened by P8 (slot 7, CharaList 0x64)

### 4.1 Facts [VERIFIED]
- Window **type** (vt92 0x4bbd18, table 0xf2919c per character 4..0x34, in `CharaList+0x2a0`):
  - character 4 → 3; 0x10 → 4; 0xd/0x25 → 5; 0x29/0x2a → 6; 0x1f/0x2b → 7; **0x2c → 8**, only if `0x8636bc(&0x2c) == 0`; 0x20/0x24 → 9;
  - characters with `0x8636bc ≠ 0` → type 1 (2 for 0x30..0x33, table 0xf23780). These go through the **single per-page** flag `sel+0x9c9`
    (`cbnz` → no window; then `strh 1`) and the heavy decision 0x4b3380 (cfg array +0x2004..+0x2074, already cfg8).
  - Name correspondence [HYPOTHESIS]: Yoshi = 4 (type 3), Shy Guy = 0x10 (type 4), Link = 0x2c (type 8, if BotW Link is unlocked).
- **Decision** (event 7, vt92 0x4b31fc → table 0xf28cd4): types 3..9 execute **the same code** (0x4b40a0..0x4b4258):
  `0x4b43b4(parent, slot, &idPers, item+0x10)`, with the character id as the only difference. No different per-slot index between Yoshi and Link.
- **Entry** 0x4b29e0:
  - with type 1 and +0x2d1 it exits immediately (type := 2);
  - otherwise the mask +0x1a8 is unrolled on 0..3 and for slot 7 it clears only bits 0..3;
  - bit 7 comes from **vt93 0x4b3160** (`+0x1a8 |= 1<<slot`, with `0x8bd5f8(mgr, slot, page)` for the focus, already extended by cur8).
- CharaList **cursor**: vt+0x240 = 0x409f90 → `0x8bafb8(page, 10)`, i.e. 4 slots, **not wide**. `cur8::V(c,7) = 0`: P8 uses the state
  of slot 0 of the cursor of its **own** page. It is acceptable, because the page is per player, but it requires bit 7 in the masks
  of the items (+0x58) and P8's focus.
- **Graphical cursor**: the window part 0x46c0a4(part, slot) takes `cm_Page_Cursor+0x1d0[clamp4(slot)]` (**0x46c100 `cmp w19,#4` not
  patched**) and applies `0x8ae048(gfx+0x30, …)` to it. With slot 7 it manipulates **P1's cm_L_BtnCursor_00**. If +0x2d0 == 2 it also calls
  `0x49abc4(cp, slot)` (G5, already cur8).
- 0x4b2e4c `0x14a990(slot, 1)` is null-safe (0x13d47c returns NULL and there is the `cbz` at 0x14aa10).

### 4.2 Certain fix (cosmetic, but touches P1's cursor)
| off | original | new |
|---|---|---|
| 0x46c100 | 7100127f `cmp w19,#0x4` | **7100227f** `cmp w19,#0x8` |

Inline hook on **0x46c10c** (`8b090e89` `add x9,x20,x9,lsl #3`, x20 = cm_Page_Cursor 0x230, x9 = slot):
```cpp
HOOK_DEFINE_INLINE(CwGfxCursorHook) { static void Callback(exl::hook::InlineCtx* ctx) { if (ctx->X[9] - 4 < 4) ctx->X[9] += 4; } };  /* 4..7 -> +0x210.. */
```
In 1-4P the slot is < 4 and nothing changes. The controls 04..07 already exist (cur8, onCreate 0x49a8fc).

### 4.3 Hypotheses on P8's block [HYPOTHESIS]
- **D1**: the block does not depend on Link but on slot 7. In this case Yoshi and Shy Guy were tested with P1-P4.
  - Candidate causes, all for slots ≥ 4: masks of the window's items (+0x58 = 0x8000000f by default, without bit 7, nowhere
    in the class 0x468000..0x46e000 is `1<<slot` found on the masks: the `lsl` found are save unlock flags);
    focus/activation of slot V=0 of the non-wide cursor.
- **D2**: it is really tied to type 8 (Link, 2 entries). The difference would be in the construction of the items per type inside the part
  (`part+0x2d0` = type, written by 0x4694fc at 0x469528; consumers 0x46a160, 0x46b058, 0x46b2a0, 0x46b47c, 0x46bf74, 0x46c024, 0x46c2b4…),
  not in the decision.
- **D3**: the character falls into types 1/2 (`0x8636bc ≠ 0`). In this case the window is the "heavy" one:
  - single flag `sel+0x9c9`;
  - onEnter that with +0x2d1 exits before mask and focus;
  - two-phase page (type 2, vt85 0x4b2ca8, with `0x4694fc(…, +0x8c0, slot)`).

### 4.4 Discriminating test
1. Yoshi **with P8** (same slot 7). If Yoshi gets stuck too → D1. If Yoshi works → D2/D3.
2. Log once per second in `CharselFrameHook`, for slot 7's CharaList:
   - `p = 0x8bf0ec(&0x64)`: `+0x2a0` (type), `+0x120`, `+0x124`, `+0x1a8`, `+0x190`, `+0x2d1`;
   - `[p+0x1d0]+0x2d0` (type in the part);
   - `c = [p+0x1b0]`: slot 0 `{+0x28 state, +0x30 index}`;
   - `cur8::foc[3]`;
   - `sel+0x9c9`.

   With D1 expect `+0x1a8` with bit 7 and the cursor stuck. With D3 `+0x2a0` = 1/2.
3. GDB: breakpoint at 0x4b327c (vt92, event received) with x19 = page 0x64. If it never fires when P8 presses A, the input does not reach
   the page (mask/focus/item). If it fires with w8 ≠ 7, the event arrives but not as a decision.

## 5. Summary table to integrate (verified, `p5d_verify.txt`)
- Words: 0x476628, 0x477400, 0x477e38 `7100113f → 7100213f`; 0x46c100 `7100127f → 7100227f`.
- Inline hooks: 0x476630, 0x477408, 0x477e40 (`8b090908`, `Cfg8AddB8I9`); 0x46c10c (`8b090e89`, `CwGfxCursorHook`).
- Trampoline: 0x4c3360 (`d10143ff`, `KartPreExitHook`).
- Change: `KartEnterHook`, with the Change on 0x12 after 0x4c0490 when `fromSel`.
- Optional: log C (§3.3) and log D (§4.4).
- JIT capacity: about 204 + 5 = **209 of 327**.
