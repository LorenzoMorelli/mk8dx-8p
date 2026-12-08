# Step 5 – sub-goal A2: selection flow for 8 slots, from input to the race (static plan)

Main 4.0.1 (BID 158C0C73…), offsets in the decompressed main (`../img/main.bin`); IPS = offset + 0x100.
Static analysis of the disassembly only, plus a re-reading of the step 4 Eden log. Convention:
**[VERIFIED]** = read in the disassembly (addresses cited), **[HYPOTHESIS]** = inferred,
**[TO BE VERIFIED AT RUNTIME]** = to be checked in Eden. Data in `step5_data (unpublished data)/a2_*`:

| file | content |
|---|---|
| `a2_statemachine.asm` | slot init, per-frame switch on the states, events, writers of +0x904 |
| `a2_routing.asm` | 4-player selector (cursors), PageMgr +0xc68[4], UI pad chain → entry, CharaWin |
| `a2_flow_racecfg.asm` | links between pages, kart page, race-config setters, 0x86f074 |
| `a2_422efc.asm` | full body of 0x422efc and of the getter 0x8bf11c |
| `a2_charsel_sites.txt`, `a2_kart_sites.txt` | catalog of the sites (original word) in the two pages |
| `a2_eden_unmapped_step4.txt` | reads/writes to null addresses in the step 4 Eden log (8g), with attribution |

The parts on the class structure (relocation of +0x904, 8pl layout, crash 0x4bd9dc) belong to colleague
A1. The UI pads 4..7 belong to colleague C (`step5_plan_C.md`: `padui::extra`, `padui::active8`, 12 `cmp #3→#7`).
raceMgr+0x17c and GamePlayer 4..7 belong to colleague B. Here I use their APIs as dependencies.

## 0. Summary

1. **Slot states** (+0x904[i].state) [VERIFIED]: 0 = non-existent slot, 1 = empty slot (no player),
   3 = choosing the character (cursor active), 5 = character chosen (a CharaWin window may be open),
   6 = wait of 10 frames, **7 = confirmed**. 2 and 4 appear in the jump tables but **in 4.0.1 nobody
   writes them**. +0x908 is the 10-frame counter. +0x1a8 is not "ready": it is the **per-player input
   mask of the page** (bit31 = page active, bit p = player p can move their own cursor).
2. **Routing** [VERIFIED]: the index is the same everywhere, there is no slot→pad table. UI pad i →
   player i of the **selector** (cursors, framework 0x8ae000-0x8b1000) → event with `ev+0x2c = i` → slot i →
   local i → `raceMgr+0x17c[i]` → entry. **The selector is limited to 4 players**: per-player state
   4 × 0x20 inside an object of 0xb8 B, per-frame input unrolled p = 0..3 (0x8b0084), per-player focus
   PageMgr+0xc68 ptr[4], cursor memory [0x88 pages][4]. Plus the per-slot **CharaWin** window: only 4
   pages (id 0x28..0x2b). For i ≥ 4 the game computes 0x28+i = **0x2c..0x2f**, that is the
   Single/WiFi/Multi character selection pages and the Single kart page.
3. **Evidence from the step 4 Eden log** (8g): on entering the character selection (173.01 s) there are 35 accesses to
   null addresses in 1 ms (Read64 @0x1d0 ×4, Write32 @0x368..0x384 ×24 = 3 series of 8, Read8 @0x29c ×2…). They match the
   `i < N` loop of 0x4b7218 (vt94), which for i = 4..7 reads the "CharaWin page" 0x2c..0x2f and the NULL entry of pad 4.
   Eden logs them and goes on; **on console they would be data aborts** [strong HYPOTHESIS] (`a2_eden_unmapped_step4.txt`).
4. **Advancing**: `w28 == N` at 0x4ba938 (w28 = slots in state 7 with i < +0x8c0) → link this+0x1d0 → page
   **0x31** (Multi kart, +0x39c = 4 slots) → link → 0x32 (or 0x35/0x36 according to cfg+0x1fb0) → … → cup 0x3c → race.
   The kart page has **its own per-slot state machine** (+0x460[4] stride 8) and advances when all the slots
   i < +0x39c in state 7 have kart state 3.
5. **Writes into the race-config** [VERIFIED]: entry = `0x8be03c(0x8bf158(slot))`, then:
   0x42022c type (entry+0x224 and descriptor+0x44), 0x4202f4 character (+0x21c/+0x220, descriptor +0x3c/+0x40),
   0x420ac0/0x420b88/0x420c50 body/tires/glider (entry +0x210/+0x214/+0x218, descriptor +0x30/+0x34/+0x38).
   Descriptor = settingsB (0x86f7d4) + 0x30 + d·0x1c with d = entry+0x22c. Every setter returns without doing anything if
   entry = -1, so today **slots 4..7 write nothing** (0x8be03c has `cmp #3`).
   **0x86f074(settings)** recomputes +0x180/+0x184/+0x188[] (here on settingsB). It is a writer of settings+0x180,
   which step 1 had not found statically. It zeroes +0x180 if a non-empty descriptor has a field at -1.
6. **Per-player config with 4 entries** [VERIFIED]: cfg+0x1fb4 (character), +0x1fc4, +0x1fd4 (body),
   +0x1fe4 (tires), +0x1ff4 (glider), +0x2004..+0x2074 (variants), all contiguous `int[4]` with stride 0x10
   and index clamped to 4. For slots 4..7 the clamp falls back to slot 0 (wrong write, but confined).
   If the clamps are removed without moving the arrays, the next array gets overwritten.
7. **Two ways**: **A2-min** keeps interface and selector at 4. Slots 4..7 are assigned and confirmed
   automatically by the module (character and parts written with the game's setters). The flow reaches the race
   with N locals without touching the framework. **A2-full** requires extending selector, PageMgr, CharaWin
   pages, kart page and layout (many sites, §2.5 and §3.3). I recommend A2-min as the first deliverable of step 5
   (§6).

## 1. Slot state machine

### 1.1 Values and transitions [VERIFIED] (`a2_statemachine.asm`)

Character selection class (Multi = page 0x2e, vtable 0x1278930). Slot i: `this+0x904+i*8` (+0 state,
+4 = +0x908 counter), always with the clamp `cmp #4; csel …, xzr, lo`.

| state | meaning | who writes it | exit |
|---|---|---|---|
| 0 | slot beyond +0x8c0 (does not exist) | 0x4bc958 (base ctor 0x4bc844); 0x4b81f8/0x4b8230/0x4b8248/0x4b8274/0x4b8284 (vt77, i in [+0x8c0,4), **unrolled** with `cmp #3`) | – |
| 1 | empty slot (i ≥ N) | 0x4b81dc (vt77, i in [N, +0x8c0), bit i of +0x1a8 cleared); 0x4ba488/0x4ba628 (4→1) | – |
| 2 | return to selection | **no writer** in 4.0.1 | 0x4ba430/0x4ba5d0: if `0x14a858(i)` → 3, bit i, cursor `0x8af3f4(sel,i,…)` |
| 3 | choosing the character | 0x4b80c8/0x4b80fc/0x4b8108 (vt77, i < N, bit i set); 0x4b9510 (vt80); 0x4b564c (CharaWin vt83); 0x4ba440/0x4ba5e0 (2→3); 0x4ba730 (7→3) | "decide" event → 5 |
| 4 | player exit | **no writer** | 0x4ba47c: if `0x14a8f4(i)` → 1 |
| 5 | character chosen | **0x4bc028** (vt92 0x4bbd18, type 2 event on the icon; slot = ev+0x2c) | CharaWin (page 0x28+i)+0x120 outside [3,7] (branch A) / [3,8) (branch B) → 6, +0x908 = 0, `0x14b46c(i)` |
| 6 | wait | 0x4ba558/0x4ba6e4 | +0x908 > 9 → 7 (0x4ba4fc/0x4ba69c) |
| 7 | **confirmed** | 0x4ba4fc/0x4ba69c | branch A only: UI pad i `+0x10 bit2` (cancel, [HYPOTHESIS] B) → 0x4ba71c: 3, bit i, `0x8ba814(this,i)`, `0x14b508(i)` |

- State 5: 0x4bc074 clears bit i from +0x1a8 (the player's cursor stops). Then, according to the character
  (table 0xf2919c, id 4..0x34), it opens the variants window: 0x4bc59c..0x4bc648 takes the page
  `0x8bf0ec(0x28+slot)`, writes +0x2a0 = type and +0x2d1 = 0, and follows the link `this+0x660+clamp4(slot)*0x28`.
  Without variants the window does not open and the 5→6 transition happens immediately.
- Branches A/B of the switch (vt93 0x4b99c8, tables 0xf29164 / 0xf29150): A if `[this+0x120] == 4` and
  `!0x4b1504()` (0x4ba3a0-0x4ba3cc), otherwise B. B has no case 7 and uses the thresholds 3..7 / ≥10.
- 0x4b80c4 (cited in step 1) is not the start of a function: it is inside vt77 **0x4b74a4** (onEnter),
  block 0x4b80a0-0x4b82c4. The `csinc` at 0x4b8100 is the second element of a loop unrolled in pairs (i, i+1)
  that writes 3 for i < N. The `tbnz w8,#0` at 0x4b80b0 handles odd N by writing slot 0 first.
- Bit i of +0x1a8 (input mask of the page) follows the state: set with 3, cleared with 1 and 5. The
  selector checks it in 0x8af430/0x8af45c, 0x8ba634 also checks bit31. Note from colleague C: **bit 4
  is used for the touch pad** (page field +0x118 = 4). With 8 slots bit 4 of slot 4 collides
  [TO BE VERIFIED AT RUNTIME] (§6, risks).

### 1.2 Loops over the slots in the character selection [VERIFIED] (`a2_charsel_sites.txt`)

| function (vtable) | limit | what it does per slot i | problem for i ≥ 4 |
|---|---|---|---|
| 0x4b6970 (from vt77) | fixed 4 (0x4b70a8/0x4b71f0 `cmp x23,#4`; 0x4b6a28..0x4b6f48 unrolled 0x28..0x2b) | validates cfg+0x2004[i]/+0x2034… and zeroes the CharaWin data | – (fixed 4) |
| vt77 0x4b74a4 | i < +0x8c0 (0x4b75e0) | cfg+0x1fb4[i] valid (0x8636bc) or zeroes it | cfg clamp 4 |
| vt77 | i < N, only i ≤ 1 (0x4b77c0) | copy for online (+0x9e0[2]…) | – |
| vt77 | i < +0x8c0 (0x4b7c7c) | cursor i on the icon of cfg+0x1fb4[i] (`0x8af3f4(+0x1b0, i, …)`), icons +0x740[0x30] | selector at 4 |
| vt77 | i < +0x8c0 (0x4b7d6c) | `0x8bb3b8(page 0x28+i)` | **pages 0x2c..0x2f** |
| vt77 | init (0x4b80a0-0x4b8294) | states 3/1/0 | clamp + unrolled 4 |
| vt77 | i < +0x8c0, state 3 (0x4b8330) | entry = 0x8be068(pad i) → character (0x4203e0/0x420948) and parts (entry+0x210/214/218 ← cfg+0x1fd4/1fe4/1ff4[i]) | NULL entry / cfg clamp |
| vt77 | 0x4b8658-0x4b8678: i in [+0x8c0, 4) | `0x14a7ac(i, 0)` | fixed 4 |
| vt77 | i < +0x8c0 (0x4b87d4) | state 3: object `this+0x728` → +0x1f0[i] (per-slot vector, count +0x1e8), `0x4be370/0x4be55c`; otherwise `0x4b43b4` | layout (A1) |
| vt94 0x4b7218 | **i < N** (0x4b7350/0x4b7460) | `0x3fd5a4(cfg+0x1fa4, CharaWin(0x28+i)+0x1d0, i)` | **pages 0x2c..0x2f → NULL+0x1d0; NULL entry for i=4** (Eden log) |
| vt94 → 0x3fdd70 | **i < N** (0x3fe018) | entry = 0x8be068(pad i): writes entry+0x208/+0x20c/+0x209 | NULL entry for i=4 (Eden log), entry of local 0 for i=5..7 |
| vt93 0x4b99c8 | i < +0x8c0 (0x4b9b78 and 0x4ba404/0x4ba5a4) | amiibo/Mii (+0x928+i·0x28), state switch | clamp 4 on the per-slot arrays (A1) |
| vt86 0x4ba77c | i < +0x8c0 (0x4ba860) | counts the states 7 (w28), +0x900, CharaWin(0x28+i)+0x120 | pages 0x2c..0x2f (read-only +0x120 on a wrong or NULL page) |
| vt86 | i < N (0x4ba994) | `0x8be248(0x8bf158(i))` ready → applet | step 4 (H4) |
| vt86 | 0x4baaa0-0x4baaf4 | `0x8be478` (touch) on UI pads 0..3 **unrolled** | i 4..7 never |
| vt81 0x4bab18 | i < +0x8c0 (0x4bac38) | closes CharaWin(0x28+i): +0x2d0 = 1, `0x8ba5fc(p, p+0x2a8)` | **pages 0x2c..0x2f: write + link on the wrong page** |
| vt81 | – | `0x49e960(0x8bf368(), &1, N)`: +0x1628 = N, u8[4] +0x162c..+0x162f = (N > i) **unrolled** | 4 flags (step 6) |
| vt87 0x4badb0 | i < +0x8c0 (0x4bae18) | like vt81 (open CharaWin windows) | **like vt81** |
| vt87 stage 1 | 0x4bb000-0x4bb0f4: entry 0..15 → type 4 (unrolled); i < +0x8c0 state 7 (0x4bb108) → `0x42022c(0x8be03c(pad i), &0)`, cfg+0x1434++ | type of the locals | entry -1 for i ≥ 4 → skipped |
| vt87 stage 2 | i < +0x8c0 (0x4bb1e8) | waits for the CharaWin windows to close | pages 0x2c..0x2f |
| vt87 0x4bb460 | i < +0x8c0, state 7 | `0x4104a8(…, entry+0x21c, 0x41ffd8(entry+0x210))` [HYPOTHESIS: model preparation] | NULL entry → skipped |
| vt84 0x4bb6a0 | i < N, only i ≤ 1 | online | – |
| vt92 0x4bbd18 | slot = ev+0x2c (selector, < 4) | state 5, cfg+0x1fb4/+0x1fc4[slot clamp 4], CharaWin | – as long as the selector is at 4 |

Per-slot functions of the menu audio/models (0x14a7ac, 0x14a858, 0x14a8f4, 0x14b46c, 0x14b508, 0x13d424,
0x13d47c): they go through `0x7e7434()+0x190[4]+0x238` and the array +0xc0/+0xc8. **0x13d47c returns NULL if
slot ≥ count** and 0x14a858 in that case answers 1 [VERIFIED]: for slots 4..7 they do not crash,
they simply do nothing. The maximum count (≤4) is in the catalog of 0x13e59c (sites_step5).

## 2. Input routing

### 2.1 Chain [VERIFIED] (`a2_routing.asm`)

```
pad UI i = 0x8bf158(i)            container [[0x1306e70]]+0x58 ptr[5]; pad+8 = i
  calc 0x8be674: buttons +0xc/+0x10/+0x14 from GamePlayer(idx)+0x3d8 only if idx<=3 and +0x1c (buttons on)
page selector (page+0x1b0, 0xb8 B, alloc 0x8bafcc, init 0x8af2c4)
  0x8b0084: 0x8b00e0(sel, p) for p = 0,1,2,3 (UNROLLED)  <- 0x8bc45c (page input)
     0x8b00e0: PageMgr+0xc68[p] == page? (focus of player p) ; 0x8ba634(page,p) ; pad = 0x8bf158(p)
               state sel+0x28+p*0x20 ; masks sel+0xa8/+0xac & pad+0x14 -> 0x8af3f4(sel, p, item, …)
  0x8af3f4 -> event on the stack: +0x20 sel, +0x28 type, +0x2c = p, +0x30 buttons, +0x34 flag
     -> page->vt[0x58] -> charsel vt92 0x4bbd18 (slot = ev+0x2c) / kart vt92 0x4c3cdc (slot = ev+0x2c)
slot i -> 0x8be03c/0x8be068(pad i) -> 0x86ebf8(i) [cmp #3] -> raceMgr+0x17c[i] = e -> raceMgr+0x58[e]
entry -> 0x86ebbc(e) [e<=15] -> entry+0x22c = d -> descriptor settingsB+0x30+d*0x1c
```
**UI pad, selector player, slot, cfg index, CharaWin page (0x28+i), audio objects and local
always use the same i.** The only map is `raceMgr+0x17c[i]` (local → entry), filled by 0x869180 (step 4,
colleague B). The kart page uses the same scheme (ev+0x2c, `0x8be03c(0x8bf158(slot))` in 0x4c1bfc).

### 2.2 4-limits of the UI framework [VERIFIED]

| site | what | word | note |
|---|---|---|---|
| 0x8bafcc | `mov w0,#0xb8` size of the selector | 52801700 | per-player state +0x28..+0xa7 (4×0x20), then masks +0xa8/+0xac, +0xb0 |
| 0x8b00a0..0x8b00d0 | per-frame input p = 0..3 (`orr w1,wzr,#1/#2/#3`, the last at 0x8b00c4 `320007e1` + `b`) | – | unrolled |
| 0x8b01f8..0x8b0224 | cursor update p = 0..3 (0x8b021c `320007e1`) | – | unrolled |
| 0x8b0108, 0x8b0278, 0x8af474, 0x8af490 | `cmp w,#4` player clamp | 7100127f / 710012bf | + another 15 clamps in 0x8ae1e4..0x8b16b4 (`a2_routing.asm`) |
| 0x8bd5f8 (0x8bd610) / 0x8bd6d8 (0x8bd96c `cmp x20,#4`, f100129f) | PageMgr+0xc68 ptr[4]: per-player focus (right after, +0xc88 is another field) | – | cannot be extended in place |
| 0x8bf228()+0x1d0 ptr[4] (0x8b08a4 clamp) | cursor graphic objects | – | |
| [[0x1306e70]]+0x60 [0x88][4] int (0x8af6bc-0x8af6d8) | last cursor position per page and player | – | |
| page 0xe +0x1d0 ptr[4] (0x49ae1c, clamp 0x49ae2c) | per-player panels, called 0..3 unrolled from kart 0x4c1870-0x4c18ac and 0x4c3c40-0x4c3c7c | – | |

### 2.3 Per-slot CharaWin pages and id collision [VERIFIED]

- Registration of the pages (0x404d50-0x404e70): id 0x28, 0x29, 0x2a, 0x2b, all with the factory **0x40918c**
  (GOT 0x1307b38): alloc 0x310, ctor 0x4b27c4, vtable 0x1278048 (`mn_L_CharaWin_00`, `L_ChangeBtn_00`,
  `CharaList`). Page table: 0x88 entries (`cmp w9,#0x88`, 0x404d18). Registered ids: 108. Free
  (< 0x88): 0x0-0x3, 0xa, 0xc, 0x12, 0x1d, 0x43, 0x5b, 0x5e, **0x64-0x6d**, 0x71, 0x73, 0x75, 0x79, 0x7e, 0x84,
  0x87. That they are really unused is a [HYPOTHESIS]: I only checked the calls to 0x8b3cb0.
- CharaWin: slot = id − 0x28 (0x4b28d4, `+0x1e8`). In onEnter 0x4b29e0, parent = source page
  (0x8ba570). The input mask +0x1a8 takes **only the bit of the slot, with an if unrolled over 0..3**
  (0x4b2ab8-0x4b2b6c): for slot ≥ 4 it is left without a bit. Focus +0x190 |= 1<<slot.
- Links from the selection: +0x660/+0x688/+0x6b0/+0x6d8 (`0x8b21cc(link, &id, -1)`: link+0xc = id) set in
  vt77 at 0x4b7a38-0x4b7a94 with id 0x28..0x2b. Used only at 0x4bc63c (`madd` with clamp 4 of the slot).
- **0x8bf0ec(id)** = `0x8bd0e8(PageMgr, id)` (clamp to the number of pages). Then every caller checks the type with
  `vt[0x10](GOT 0x1308cd8)` and gets NULL if the page is not a CharaWin. Sites that compute `0x28+i`
  (`a2_charsel_sites.txt`, 17): 0x4b4a30, 0x4b7028, 0x4b710c, 0x4b7170 (i<4), 0x4b7394 (**i<N**), 0x4b77c8
  (i≤1), 0x4b7d6c, 0x4b9efc, 0x4ba490, 0x4ba630, 0x4ba87c, 0x4baba8, 0x4bae18, 0x4bb1e8 (i < +0x8c0), 0x4bb964
  (i≤1), 0x4bc32c, 0x4bc59c (slot of the event). **In the range 0x4b1298-0x4bc844 no call to 0x8bf0ec
  uses the constants 0x2c..0x2f**: the only constant use of 0x2d is at 0x4b10ac, outside the range. This makes
  it possible to remap by return address (§6, H-A2-4).
- For N > 4, today: vt94 (i < N) hits the ids 0x2c..0x2f → NULL → `ldr x25,[NULL+0x1d0]` (0x4b73f4) →
  `0x3fd5a4(cfg, NULL, i)` writes to NULL+0x368..0x384. It matches the step 4 Eden log exactly
  (`a2_eden_unmapped_step4.txt`: 4 × Read64 @0x1d0, 3 × 8 Write32 @0x368..0x384 for i = 5,6,7, Read8 @0x29c
  for i = 4). Also 0x3fdd70 (i < N) dereferences the NULL entry of pad 4 (0x3fde34 `ldrb [x23,#0x29c]`,
  0x3fdec4, 0x3fdf5c, 0x3fe00c). **These two `i < N` loops must be protected already now, even with the selection at 4
  seats** (H-A2-0, §6).

### 2.4 Functions of the UI pad family used by the flow [VERIFIED]

| function | use in the flow | limit |
|---|---|---|
| 0x8bf158(i) | everywhere, with i = slot | clamp 5 (colleague C) |
| 0x8be03c(pad) → e | 0x4b9c08, 0x4bbdec, 0x4bb128, 0x4203fc, 0x420968, 0x4c1c28, 0x4b44d8 | `cmp #3` at 0x8be040 |
| 0x8be068(pad) → entry* | 0x4b8350, 0x4bb490, 0x4bb9dc, 0x3fd5cc, 0x3fde28, 0x4b1f28 | `cmp #3` at 0x8be078 |
| 0x8be248(pad, flag) ready | 0x4ba994 (i<N), 0x4b9738 (vt80, i<N) | `cmp #3`, H4 step 4 |
| 0x8be2e8(pad, flag) reset | 0x4baa48 (pad 0) | `cmp #3` |
| 0x8be478(pad, on) touch | 0x4baaac..0x4baaf4 (0..3), 0x4b82b0/0x4bbce8/0x4c17d4/0x4c3ca4 (pad 4 = touch), 0x422efc | – |
| pad+0x10 bit2 (cancel), bit3/4 (0x18) | 0x4ba50c (state 7), 0x4c29d8 (kart), 0x4c2884, 0x4baa28 (pad 0) | – |
| pad+0x2c4 = 0 | 0x4b8728, 0x4c125c (pad 0) | – |

### 2.5 Sites with comparisons on 3/4/5 in the flow to be taken to 8 [VERIFIED]

Full list with original words in `a2_charsel_sites.txt` (146 lines) and `a2_kart_sites.txt` (183 lines).
Summary by type:

| group | sites | orig. word → new | who |
|---|---|---|---|
| `cmp x,#4; csel` clamps on +0x904 (17) | 0x4b1d20 0x4b563c 0x4b80e4 0x4b80f4 0x4b81bc 0x4b8330 0x4b87d4 0x4b901c 0x4b94dc 0x4b9b78 0x4ba404 0x4ba5a4 0x4ba860 0x4bb108 0x4bb470 0x4bc018 0x4bc630 | `…#0x4` → `…#0x8` plus the relocation of the array | **A1** |
| unrolled init of the states 0 (`cmp #3`/`#4`) | 0x4b81e8 (`cmp w8,#3`), 0x4b8210, 0x4b822c, 0x4b8254, 0x4b826c | to be rewritten as a loop up to 8 (hook, not patch) | A1/A2 |
| player clamp on +0x928+i·0x28 (amiibo) | 0x4b91e4, 0x4bb28c, 0x4bc4f0, 0x4ba1b8 (madd with clamped x21) | array 4 × 0x28 (A1) | A1 |
| per-player cfg clamp (`cmp #4`, +0x1fb4..+0x2074) | 0x4b75ec, 0x4b7b44, 0x4b7888, 0x4b8330, 0x4b9b78 (x21), 0x4bbf18, 0x4bbfac, 0x4bc228, 0x4b394c…0x4b3ffc (CharaWin), 0x4204c4, 0x4209f0, 0x4c1dd8, 0x4c1e8c, 0x4c1f40, 0x4c37e0, 0x4c09f0 | shadow cfg array at 8 (§4.3) | A2 |
| fixed bounds of 4 in the flow | 0x4b70a8/0x4b71f0 (`f10012ff`), 0x4b8674 (`cmp w22,#4`), 0x4b2ac0-0x4b2b6c (CharaWin onEnter), 0x4baaa0-0x4baaf4, 0x49e960 | hook | A2 |
| selector and PageMgr | §2.2 | framework relocation (A2-full) | A2-full |
| kart page | §3.3 | | A2-full |

## 3. Advancing and next pages

### 3.1 0x4ba938 [VERIFIED]
`w28` = slots in state 7 with i < +0x8c0 (loop 0x4ba860-0x4ba924, clamp 4 at 0x4ba860). `w22` = N
(cfg+0x1fa4, saved at 0x4ba830 and re-read at 0x4ba934). If equal: `0x8ba5fc(this, this+0x1d0)` (0x4ba948).
0x8ba5fc(page, link): link+8 = page+0xe8 (source id), then `link->vt[0x10]` (transition). The link
+0x1d0 is set in vt77 in the offline branch (0x4b8748): `+0x8c0 ≤ 1` → 0x2f, otherwise `cfg+0x1fa8 == 2` → 0x30,
otherwise **0x31** (0x4b8b2c `52800628`). With P5b of step 4 (5-8 → mode 3) → 0x31. The online branch
(0x4b79bc) uses 0x2f/0x30.

`ips_C` (`cmp w28,w28`) always advanced. Without states 7 for all the slots, however, the kart page had no slots in
state 7, its loops did nothing and the kart advancing requires "all the slots in state 7 have kart 3".
With zero slots the condition is true immediately. This is compatible with "4 seats, input blocked" [HYPOTHESIS].

### 3.2 Sequence of the pages [VERIFIED unless noted]
```
0x24 (Multi mode) -> 0x2e charsel Multi (0x409210, 0xa28, +0x8c0=4)
   vt87 stage 1 (0x4baf64): 16 entries -> type 4, slots in state 7 -> type 0, cfg+0x1434 = number
   vt81 (0x4bab18): 0x49e960(obj, &1, N)  [presence u8[4], step 6]
-> 0x31 kart Multi (0x409294 -> ctor 0x4c4b74, 0x4a0 B, +0x39c=4, +0x3a8 = page 0x19, +0x3b0 = 0x17, +0x3b8 = 0x2e)
-> 0x32 (cfg+0x1fb0 != 0,1) / 0x35 (==0) / 0x36 (==1)   [0x32 = mn_ItemSwitch_00, rules]
-> ... -> 0x3c cup selection (0x492204/0x4922fc: loop i<N on 0x8be248, applet; step 4) -> race
```
Back from the kart: link +0x1f8 → 0x2c/0x2d/0x2e according to +0x39c (0x4c12fc-0x4c138c).

### 3.3 Kart page (0x2f/0x30/0x31) [VERIFIED] (`a2_flow_racecfg.asm`, `a2_kart_sites.txt`)

Vtable 0x1279b00: 75 = 0x4c46dc (init), 77 = 0x4c0898 (onEnter), 81 = 0x4c3058, 84 = 0x4c3564 (back),
86 = 0x4c2820 (per frame), 92 = 0x4c3cdc (events: ev+0x8 part 0/1/2 or 0x64/0x65, ev+0x2c slot), 93 = 0x4c24f4.

| field | meaning | limit |
|---|---|---|
| +0x39c | number of slots (1/2/4: 0x4c46c8 / 0x4c49a0 / **0x4c4c70 `321e03e8`**) | bound of all the loops |
| +0x3b8 | charsel page: reads `+0x904[i]` == 7 (clamp 4) | A1 |
| +0x3a8 | page 0x19 (Multi; 0x14 Single), +0x1e8/+0x1f0 per-slot vector (models) | layout |
| +0x3d0/+0x3d8, +0x3e0/+0x3e8, +0x3f0/+0x3f8 | per-slot vectors of the body/tires/glider selectors (count + ptr) | created in 0x4bfdd0 from `L_KartSlot_0i` (i < +0x39c) [HYPOTHESIS] |
| +0x460 + i·8 (state), +0x464 (timer) | kart state per slot: 4→1 (10 frames, bit i +0x1a8), 1 = choosing, 2→3 (25 frames), 3 = confirmed | **4 entries** (+0x460..+0x47f), then +0x480 int[2] |
| +0x480/+0x488/+0x490 int[2] | parts for i ≤ 1 (online) | – |
| +0x498 | 1 when it advances (0x4c2a48) | – |

- onEnter: +0x460[i] = (charsel state == 7) for i < +0x39c (0x4c1548), then 0 for i in [+0x39c, 4) **unrolled**
  (0x4c157c-0x4c15dc). +0x1a8 bit i. Masks +0x88 of the 3 per-slot selectors with `cmp w11,#4` (0x4c16d4).
  `0x422efc(N, 0)` (0x4c17c4). Cursors `0x8af3f4(sel, i, 3i+k)` for i < +0x39c (0x4c1820). Initial parts:
  `0x4c1bfc(this, i, 0/1/2, 1)` for the slots in state 7 (0x4c18f8/0x4c190c/0x4c1920).
- Per frame 0x4c2820: advances if **for every i < +0x39c with charsel state 7, +0x460[i] == 3** (0x4c2a10-0x4c2a40),
  then +0x498 = 1, +0x184 = 0x23, tail-call `0x8ba5fc(this, this+0x1d0)` (0x4c2a6c).
- 0x4c1bfc(kart, slot, part, flag): e = `0x8be03c(0x8bf158(slot))`; value = current element of the part selector
  (+0x3d8/+0x3e8/+0x3f8)[slot]; then 0x420ac0 / 0x420b88 / 0x420c50 (e, &value) and cfg+0x1fd4 / +0x1fe4 /
  +0x1ff4[slot clamp 4] (0x4c1dd8, 0x4c1f40, 0x4c1e8c).

4-limits of the kart page to be taken to 8 (A2-full), original word → new:

| site | orig | new / action |
|---|---|---|
| 0x4c4c70 `orr w8,wzr,#4` (+0x39c Multi) | 321e03e8 | dynamic: hook on onEnter 0x4c0898 (`+0x39c = N`) only if +0x460 is relocated |
| `cmp x,#4` clamp (`f10012..`/`f100113f`) on +0x3b8→+0x904 (24) | see file | as A1: 0x4c04cc 0x4c0658 0x4c0dd0 0x4c0e68 0x4c0f0c 0x4c0fe4 0x4c154c 0x4c18d0 0x4c19ec 0x4c1aa4 0x4c1b8c 0x4c27c0 0x4c2864 0x4c2a10 0x4c2a9c 0x4c2ff8 0x4c312c 0x4c31a0 0x4c3204 0x4c350c 0x4c3d74 0x4c3ed0 0x4c451c (+0x4c154c also on +0x460) |
| `cmp x11,#4` clamp (`f100117f`) on `x8+0x238` ptr[4] per slot (unidentified object) | f100117f | 0x4c2658 0x4c26cc 0x4c2748 (vt93 0x4c24f4): external array at 4 |
| +0x460 stride 8 with 4 entries (clamp 0x4c2948 `f100129f`, 0x4c154c, 0x4c2b70 `7100127f`, 0x4c3fe4/0x4c3e40 `7100103f`, 0x4c3008..0x4c3014) | – | relocate to the tail (0x4a0 → +0x40) |
| 0x4c157c-0x4c15dc unrolled zeroing `cmp #3` | – | hook |
| 0x4c16d4 `cmp w11,#4` (masks +0x88 of the per-slot selectors, loop over the 4 players) | 7100117f | `cmp w11,#8` (7100217f) only with selectors 4..7 |
| 0x4c1870-0x4c18ac, 0x4c3c40-0x4c3c7c: 0x49ae1c(page 0xe, 0..3) | – | page 0xe +0x1d0[4] (layout) |
| 0x4c1dd8/0x4c1e8c/0x4c1f40 `cmp w19,#4` cfg parts | 7100127f | shadow cfg §4.3 |

## 4. Writes into the race-config

### 4.1 Fields [VERIFIED] (`a2_flow_racecfg.asm`)

| object | field | written by |
|---|---|---|
| entry = raceMgr+0x58[e] (e ≤ 15) | +0x210 body, +0x214 tires, +0x218 glider | 0x420ac0 / 0x420b88 / 0x420c50; vt77 0x4b8478/0x4b84e0/0x4b8544 directly |
| | +0x21c character, +0x220 u8 variant, +0x221 u8 | 0x4202f4 (from 0x4203e0, 0x420948, 0x4908xx, 0x4ff8xx) |
| | +0x224 type (0 = human local, 4 = empty) | 0x42022c |
| | +0x22c descriptor index d | 0x869040/0x869180 (step 1/4) |
| | +0x208/+0x209/+0x20c | 0x3fdd70 (vt94) |
| descriptor = settingsB(0x86f7d4)+0x30+d·0x1c (d < 12) | +0x30 body, +0x34 tires, +0x38 glider, +0x3c character, +0x40 u16 variant, +0x44 type, +0x48 | the same setters (they copy and update the whole descriptor) |
| settingsB | +0x180 total, +0x184 humans, +0x188[type<5] (type 0 = locals) | **0x86f074** (tail-call from 0x4202f4) |

It matches the "descriptor with stride 0x1c, fields +0x30/+0x34/+0x38/+0x3c" of step 1: the four fields are
**body, tires, glider, character**. +0x44 type. The descriptor is in **settingsB** (system+0x248,
getter 0x86f7d4 = `0x7e741c()->[0x10]`). In step 1 it was attributed to 0x8ace28: only the entries are there.
The entry+0x60/+0x64/+0x68 cited in the hand-over do not appear in the setters of the flow [not found].

### 4.2 Who writes, for which slots [VERIFIED]

| moment | function | slot | entry index |
|---|---|---|---|
| entering charsel (not from kart) | vt77 0x4b8330-0x4b862c | i < +0x8c0, state 3 | 0x8be068(pad i) |
| "decide" event on the icon | vt92 → 0x4203e0(slot, &char) (0x4bc290) | slot of the event | 0x8be03c(pad slot) |
| CharaWin variants window | 0x4b3970…0x4b3ec4 → 0x4203e0(+0x1e8) | slot of the window | same |
| towards the kart page | vt87 0x4bb000-0x4bb144: `0x42022c(j, &4)` j=0..15, then `0x42022c(0x8be03c(pad i), &0)` for state 7 | i < +0x8c0 | 0x8be03c |
| entering the kart page | 0x4c18cc-0x4c19cc → 0x4c1bfc ×3 | i < +0x39c, charsel state 7 | 0x8be03c |
| parts choice (kart events) | 0x4c3eac → 0x4c1bfc | ev+0x2c | 0x8be03c |

With `cmp #3` in 0x8be03c/0x8be068 the slots 4..7 produce e = -1 or NULL and all the setters return immediately
(0x42024c, 0x42031c, 0x420ae0 `cmn w,#1`). **In 4.0.1 there is no "for i < 4" loop that writes the
race-config**: everything goes through the slot, so colleague C's patches (`cmp #3→#7`) and colleague B's map
are enough to make the indices valid. What remains are the slot limits (+0x8c0, +0x39c) and the cfg ones.

### 4.3 Per-player config (`int[4]`, stride 0x10) [VERIFIED]
cfg = singleton+0x30. Arrays: +0x1fb4 character (read/written in 0x4b75f8, 0x4b9db8, 0x4bbf2c), +0x1fc4
(0x4b9eb4, 0x4bbfc0, 0x4bc238; [HYPOTHESIS] amiibo/secondary character), +0x1fd4 / +0x1fe4 / +0x1ff4 parts
(0x4c1df0 / 0x4c1f58 / 0x4c1ea4; read in 0x4b8474/0x4b84dc/0x4b8540, 0x4c0a08…, 0x4c37f0…), +0x2004, +0x2014,
+0x2024, +0x2034, +0x2044, +0x2054, +0x2064, +0x2074 (per-character variants: CharaWin 0x4b3960…0x4b4008,
0x4203e0, 0x420948). Every access uses `cmp idx,#4; csel …, xzr, lo`. After +0x2074+0xc comes +0x2084 (another
field, 16 readers). So **they cannot be widened in place**. Proposal (A2-full): shadow array
`int cfgx[13][8]` in the module, synchronised for slots 4..7 with hooks on the setters (0x4c1bfc, 0x4bbd18,
CharaWin vt) and read at the points of use. With A2-min the values chosen by the module are enough (§6).

### 4.4 Acceptance log "characters assigned" (proposal)

**Where**: trampoline on the per-frame of the kart page **0x4c2820** (`stp x24,x23,[sp,#-0x40]!`, relocatable).
After `Orig`, if `page+0x498 == 1` has just become 1 (0x4c2a48), print once per entry:
+0x498 is zeroed in onEnter (0x4c08f4). It is the last moment of the menu in which character, parts and type of
all the locals are final. Optional second line at the advancing of the charsel (trampoline 0x4ba77c,
when the count of states 7 reaches N).

```cpp
/* ---- step 5 A2: log of the assigned characters (report/step5_plan_A2.md §4.4) ---- */
namespace a2 {
    static uint8_t* SettingsB() { return mk8dx::Fn<uint8_t* (*)()>(0x86f7d4)(); }
    static uint8_t* RaceMgr()   { return mk8dx::Fn<uint8_t* (*)()>(0x8ace28)(); }
    static void LogAssigned(const char* tag) {
        uint8_t* rm = RaceMgr(); uint8_t* sb = SettingsB();
        int n = menu8::LocalCount();
        int cnt = *(int32_t*)(rm + 0x50); uint8_t** ent = *(uint8_t***)(rm + 0x58);
        Logging.Log("[mk8dx-8p] A2 %s: N=%d race+0x178=%d sB+0x180=%d +0x184=%d +0x188[0]=%d entry=%d",
                    tag, n, *(int32_t*)(rm + 0x178), *(int32_t*)(sb + 0x180), *(int32_t*)(sb + 0x184),
                    *(int32_t*)(sb + 0x188), cnt);
        for (int j = 0; j < cnt && j < 16; j++) {                 /* all the entries: type 0 = local */
            uint8_t* e = ent[j]; if (!e) continue;
            int32_t d = *(int32_t*)(e + 0x22c);
            uint8_t* ds = (d >= 0 && d < 12) ? sb + 0x30 + d * 0x1c : nullptr;
            Logging.Log("[mk8dx-8p] A2   e%d type=%d/%d char=%d var=%u body=%d tires=%d glider=%d d=%d | desc char=%d body=%d tires=%d glider=%d type=%d",
                j, *(int32_t*)(e + 0x224), *(int32_t*)(e + 0x44), *(int32_t*)(e + 0x21c), e[0x220],
                *(int32_t*)(e + 0x210), *(int32_t*)(e + 0x214), *(int32_t*)(e + 0x218), d,
                ds ? *(int32_t*)(ds + 0xc) : -9, ds ? *(int32_t*)(ds + 0x0) : -9, ds ? *(int32_t*)(ds + 0x4) : -9,
                ds ? *(int32_t*)(ds + 0x8) : -9, ds ? *(int32_t*)(ds + 0x14) : -9);
        }
        for (int i = 0; i < n && i < 8; i++) {                     /* per-slot view, with the game's path */
            uint8_t* pad = mk8dx::Fn<uint8_t* (*)(int)>(0x8bf158)(i);
            int e = mk8dx::Fn<int (*)(uint8_t*)>(0x8be03c)(pad);  /* -1 for i>=4 as long as cmp #3 (colleague C) */
            Logging.Log("[mk8dx-8p] A2   slot %d -> pad %p idx=%d -> e=%d", i, pad, pad ? *(int32_t*)(pad + 8) : -1, e);
        }
    }
}
HOOK_DEFINE_TRAMPOLINE(KartFrameHook) {                           /* 0x4c2820(page) per frame of the kart page */
    static void Callback(uint8_t* page) {
        uint8_t before = page[0x498];
        Orig(page);
        if (!before && page[0x498]) a2::LogAssigned(*(int32_t*)(page + 0xe8) == 0x31 ? "kart Multi -> forward" : "kart -> forward");
    }
};
/* exl_main: verify the first word as for MenuEventHandlerInsn: 0x4c2820 = a9bc5ff8 (stp x24,x23,[sp,#-0x40]!),
   then KartFrameHook::InstallAtOffset(0x4c2820). Other first words: 0x4ba77c d10203ff, 0x4badb0 d10243ff,
   0x3fd5a4 d101c3ff, 0x3fdd70 d10203ff, 0x422efc d101c3ff, 0x8bf0ec f81e0ff3 [VERIFIED in main.asm] */
```
Acceptance (N = 5..8): N entries with `type=0/…`, character and parts ≠ -1 in entry and descriptor, `sB+0x188[0] == N`,
`sB+0x180 ≥ N`; "slot i → e" lines with distinct e ≥ 0 for i < N (requires C+B). 1-4P regression: the same
lines with N ≤ 4 must match a run without the mod for the same characters.

## 5. 0x422efc [VERIFIED] (`a2_422efc.asm`)

Body (0x422efc-0x423054): touch of the UI pad k = 0..3 with `0x8be478(0x8bf158(k), c)`, where
c = `count != 0`, `count > 1`, `count > 2`, `count > 3` (unsigned, `cset ne/hi`). Then the pointers
`0x8bf11c(&k)` (`0x8bfcc0()+8+k·8`, clamp 10) → `0x8bfb20(ptr, abil, 0, &-1)` with m = `(count > 1) && flag`:
k=5 abil = !m; k=1 m && count != 0; k=2 m; k=3 m && count > 2; k=4 m && count > 3.
**It does not touch the buttons (+0x1c)**, only touch and pointers. Callers: 0x3ffbb8, 0x4b82a0 (1,0), 0x4bbcd8 (1,0),
**0x4c17c4 (N,0)**, 0x4c3c94 (1,0), 0x4d4008, 0x4d5838, 0x4dc1b0, 0x4dcaf8, 0x53e488, 0x53e818.
With flag = 0 (all the callers of the flow) the per-player pointers 1..4 stay off and the 5 (shared)
on: you get a single pointer, as in 1-4P. The only difference for N > 4 is the touch of the pads 4..7.

REPLACE proposal (requested), with the touch pad at index 8 and colleague C's extras:
```cpp
HOOK_DEFINE_REPLACE(TouchEnableHook) {                            /* 0x422efc(count, flag) – replaces the original */
    static void Callback(uint32_t count, uint32_t flag) {
        using PadFn = uint8_t* (*)(int); using OnFn = void (*)(uint8_t*, bool);
        int lim = (padui::active8 && count > 4) ? 8 : 4;          /* 1-4P: exactly the 4 original calls */
        for (int k = 0; k < lim; k++) {
            uint8_t* pad = mk8dx::Fn<PadFn>(0x8bf158)(k);
            mk8dx::Fn<OnFn>(0x8be478)(pad, k == 0 ? count != 0 : count > (uint32_t)k);
        }
        bool m = (count > 1) && (flag & 1);                       /* w21 = w23 & w21 (0x422f94) */
        auto ptr = [](int k) { return mk8dx::Fn<void* (*)(int*)>(0x8bf11c)(&k); };
        auto set = [](void* p, bool on) { int none = -1; mk8dx::Fn<void (*)(void*, bool, int, int*)>(0x8bfb20)(p, on, 0, &none); };
        set(ptr(5), !m);
        set(ptr(1), m && count != 0);
        set(ptr(2), m);
        set(ptr(3), m && count > 2);
        set(ptr(4), m && count > 3);                              /* pointers 6..9: unknown semantics, not touched */
    }
};
```
Safer alternative (recommended): **TRAMPOLINE**, `Orig(count, flag)` and then only
`for k in 4..min(count,8)-1: 0x8be478(0x8bf158(k), true)` if `padui::active8` (and `false` for k ≥ count).
This way 1-4P stays byte for byte the original. Same logic for the touch at the end of the charsel frame
(0x4baaa0-0x4baaf4): trampoline on 0x4ba77c, after `Orig`, `0x8be478(pad k, [this+0x900] == k)` for k = 4..7.
**The touch is only needed for the touchscreen** (pad+0x1d). To play with the buttons neither of the two is
indispensable [strong HYPOTHESIS: 0x8be674 reads the buttons with +0x1c, independent of +0x1d].

## 6. Summary: A2 changes, risks, things to verify

### 6.1 Proposed order

**H-A2-0 (right away, even without 8 seats; fixes the bug seen in the step 4 log)** – trampoline on **0x3fd5a4**
`(field*, page1d0*, i)` and on **0x3fdd70** `(field*)`. In the first: if `i ≥ 4` or `page1d0 == nullptr` → return
(no read from the NULL entry, no write to NULL+0x360). In the second: run `Orig` with cfg+0x1fa4
temporarily at `min(N,4)` and restore it right after. Alternatively, REPLACE of the loop with `i<min(N,4)`.
It is only a precondition: the profile/Mii data for locals 4..7 are handled with C+B.
```cpp
HOOK_DEFINE_TRAMPOLINE(ProfileToCharaWinHook) {                    /* 0x3fd5a4(cfg+0x1fa4, CharaWin+0x1d0, i) */
    static void Callback(int32_t* field, uint8_t* obj, int32_t i) {
        if (i >= 4 || !obj) { Logging.Log("[mk8dx-8p] A2 0x3fd5a4 skipped i=%d obj=%p", i, obj); return; }
        Orig(field, obj, i);
    }
};
HOOK_DEFINE_TRAMPOLINE(ProfileToEntriesHook) {                     /* 0x3fdd70(cfg+0x1fa4) loops i<*field */
    static void Callback(int32_t* field) {
        int32_t n = *field;
        if (n > 4) *field = 4;                                     /* i 4..7: NULL entry / entry of local 0 */
        Orig(field);
        *field = n;
    }
};
```
(Signatures deduced from 0x3fd5b8-0x3fd5c4 and 0x3fdd90/0x3fddec. Callers: 0x3fd5a4 ← 0x469350, 0x4b7458; 0x3fdd70 ← 0x4b72dc,
0x4c086c (kart onEnter), 0x5324fc. For N ≤ 4 the hook changes nothing.)
When C and B provide valid entries for 4..7, the second hook will be able to leave N whole.

**A2-min way (recommended for step 5)**: 4-seat interface, slots 4..7 automatic.
1. Preconditions: C (UI pads 4..7, `cmp #3→#7`) and B (raceMgr+0x17c at 8 / LocalMapHook), so that
   `0x8be03c(0x8bf158(i))` gives the entry of local i for i < 8.
2. Charsel advancing – trampoline on **0x4ba77c**: before `Orig`, if N > 4 and slots 0..3 are all in
   state 7, set cfg+0x1fa4 = 4 only for that call (it advances at 0x4ba938 with w28 = 4 = w22, branch
   without applet) and restore it afterwards. In the other frames N stays whole, so applet and ready stay as
   in step 4. Alternative with a patch: none (there is no free register for min(N,4)).
3. Type of locals 4..7 – trampoline on **0x4badb0** (vt87): read `stage = page+0x124` and
   `dest = 0x8ba5a0(page)` (outgoing link +0x168 → +0xc) before `Orig`. If stage == 1, dest ∈ [0x2f,0x31] and
   N > 4, after `Orig`: for i = 4..N-1 `e = 0x8be03c(0x8bf158(i))`, `0x42022c(e, &0)` and cfg+0x1434++
   (like 0x4bb134-0x4bb140).
4. Character and parts of locals 4..7 – at the same point: `0x4202f4(e, &char, var, 0)` and
   `0x420ac0/0x420b88/0x420c50(e, &v)`. Values: copy of player i-4, or a table of the module.
   **The four fields must be ≠ -1**, otherwise 0x86f074 zeroes +0x180 (0x86f14c).
5. Kart page: no change. With +0x39c = 4 only players 1-4 decide and the advancing ignores 4..7.
   The 4.4 log checks that the parts of locals 4..7 are still those of step 4: 0x4c1bfc acts only on slots
   < 4.
6. Optional: touch for the pads 4..7 (§5, trampoline).
7. Log 4.4 + H-A2-0.

**A2-full way (after A2-min, with A1)**: 8 cursors.
- Selector: reallocate with size 0xb8 + 4·0x20 and move the per-player state. Or a second
  selector for players 4..7 with remapped index. Plus 0x8b0084/0x8b01ec to be extended (trampolines that
  call 0x8b00e0/0x8b0238 for p = 4..7, but the 19 `cmp #4` clamps inside send back to p = 0: to be patched together
  with the relocation). Plus PageMgr+0xc68[4] (0x8bd5f8, loop 0x8bd6d8) and the graphic cursors 0x8bf228()+0x1d0[4].
- CharaWin pages 4..7: register 4 extra pages with the factory 0x40918c and free ids (e.g. 0x64..0x67, to be
  verified). Trampoline on 0x8bf0ec (H-A2-4): if `*id ∈ [0x2c,0x2f]` and the return address is in
  [0x4b1298, 0x4bc844) → `*id = extra[*id-0x2c]` (§2.3: there are no constant uses of 0x2c..0x2f in the range).
  Slot = id−0x28 in 0x4b28d4 becomes wrong for the extra ids: patch or hook of the ctor 0x4b28a4.
  CharaWin onEnter 0x4b29e0: after `Orig`, `+0x1a8 |= 1<<slot` for slot ≥ 4. Link +0x660: trampoline on 0x4bbd18
  that for ev+0x2c ≥ 4 temporarily rewrites `this+0x660+0xc` (id of link 0) with the extra id.
- State +0x904 at 8 (A1), init of slots 4..7 (rewrite 0x4b80a0-0x4b8294 as a loop in a hook after vt77),
  `+0x8c0 = N` set in vt77 before `Orig` (not in the ctor 0x4bcc70: the page is built once).
- Kart page: +0x39c = N in onEnter 0x4c0898, +0x460 relocated, unrolled zeroing, per-slot selectors for slots 4..7
  (layout `L_KartSlot_04..07`: A1), shadow cfg §4.3.
- 0x49e960 (presence u8[4] in the race): step 6.

### 6.2 Patches and hooks (summary)

| id | type | offset | orig → new / signature | depends on |
|---|---|---|---|---|
| H-A2-0a | trampoline | 0x3fd5a4 | `(int32_t*, uint8_t*, int32_t)`, skip i≥4 / obj NULL | – |
| H-A2-0b | trampoline | 0x3fdd70 | `(int32_t*)`, N clamp 4 | – |
| H-A2-1 | trampoline | 0x4ba77c | `(uint8_t* page)`, advancing with slots 0..3 at 7 | C, B |
| H-A2-2 | trampoline | 0x4badb0 | `(uint8_t* page)`, type/character/parts 4..N-1 | C, B |
| H-A2-3 | trampoline | 0x4c2820 | `(uint8_t* page)`, log 4.4 | – (log), C+B (values) |
| H-A2-5 | trampoline (or REPLACE) | 0x422efc | `(uint32_t count, uint32_t flag)`, touch pads 4..7 | C |
| H-A2-4 (full) | trampoline | 0x8bf0ec | `(int32_t* id)` → remaps 0x2c..0x2f by LR in charsel | extra pages |
| P (full) | patch | 0x4c4c70 | `321e03e8` → dynamic via hook | relocation +0x460 |

### 6.3 1-4P regression risks
- H-A2-0: with N ≤ 4 the condition `i ≥ 4` does not trigger. `obj == NULL` does not happen today with N ≤ 4, because the
  pages 0x28..0x2b exist. The same holds for the clamp of 0x3fdd70: no effect.
- H-A2-1/H-A2-2: active only with N > 4. 0x4badb0 and 0x4ba77c are shared by Single/WiFi/Multi: the filter
  N > 4 is enough, because cfg+0x1fa4 ≤ 4 in Single/WiFi.
- REPLACE of 0x422efc: it is a complete rewrite. A mistake changes the touch or the pointers in all the menus,
  so prefer the trampoline version.
- H-A2-4 (full): a wrong return address would change the page in 1-4P. It must be activated only with
  `padui::active8`.
- Bit 4 of page+0x1a8: today it indicates the "touch pad" (colleague C). Setting bits 4..7 for slots 4..7 (A2-full,
  CharaWin) may give touch or control to the wrong player. In A2-min they are not set.

### 6.4 [TO BE VERIFIED AT RUNTIME]
1. H-A2-0: redo the 8g run of step 4 and check that Read64 @0x1d0, Write32 @0x368..0x384 and
   Read8 @0x29c disappear (`a2_eden_unmapped_step4.txt`). The other null accesses (Write8 @0x394 at 166 s/187 s, Read64
   @0x200, Write8 0x208/0x209, Write32 0x20c) must be attributed with a watchpoint (suspects: 0x3fdd70 and a
   GamePlayer reader). With the debugger: breakpoint at 0x4b73f4 and 0x3fde34 with N = 8.
2. States 2 and 4: write watchpoint on `+0x904+i*8`. I expect no writes (no static writer).
3. Role of +0x1c (buttons) and +0x1d (touch) of the UI pad and of bit2 of pad+0x10 as "cancel" (state 7→3).
4. A2-min: after step 2 the kart page must not get stuck with N > 4 (it advances with slots 0..3 only). 4.4 log lines
   with `sB+0x188[0] == N`. Then verify in the race that locals 4..7 have the assigned characters
   (depends on B for GamePlayer and on step 2 for the views).
5. Pages with id 0x64..0x67 really free (0x88-entry table, dump of PageMgr+0x30 at runtime).
6. That 0x86f074 is the only writer of settingsB+0x180 in the menu → race path (watchpoint).
