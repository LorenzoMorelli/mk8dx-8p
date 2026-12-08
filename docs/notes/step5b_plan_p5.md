# Step 5b – step 5: kart page with 8 slots in a single turn (static plan)

Date: 3 Nov 2026. Static analysis only: `src/` not modified, no build. Base: `../img/main.bin` (offset = address), `../img/main.ann.asm`,
bflyt/bflan of the 4.0.1 RomFS (`../romfs-tmp/menu4/*.sarc`, `../romfs-tmp/v4/common.sarc`).
Data in `step5b_data (unpublished data)/` (prefix `p5_`):
- `p5_verify.py` → `p5_verify.txt` (**0 errors**, no collision with the addresses of `main.cpp`) and `p5_table.inc`: all the words
  (original and new, disassembled with llvm-objdump) and the first words of the hooks.

Labels: [VERIFIED] = read in main.bin / RomFS (address or file given); [HYPOTHESIS] = to be confirmed in Eden.

## 0. Summary
- **Layout decision**: the kart page 0x31 is built **twice** in the same instance.
  - **Set A** (vanilla): page 0x16 Multi, 4 slots. Used in 1-4P and in two-turn 5-8P.
  - **Set B**: names page **0x12** (8pl), **8 slots**, own cursor with 32 items, `+0x110[8]`, `+0x450[8]` (OKWin).
  - On entering the kart page the fields of the page are swapped (`+0x3a8`, `+0x39c`, the 4 PtrArrays `+0x3c0..+0x3ff`, `+0x450`, `+0x108/+0x110`,
    `+0x1b0`, content of `**(+0x178)`), according to `p4::one`.
  - The kart page **cannot** always use 0x12: the onCreate runs only once per menu and in 1-4P the kart page must stay Multi (§2).
- **+0x460[4] → +0x4a0[8]** (stride 8, `+0x464` timer → `+0x4a4`): **40 words** (ldr/str/add), factories 0x4a0 → **0x4e0** (Single, WiFi,
  Multi, which share the code).
  - Unrolled zeroing 0x4c157c: with `+0x39c = 8` it is not executed (`cmp w8,#3; b.hi`) [VERIFIED 0x4c157c..0x4c1580]. No hook needed,
    only the relocation of its 5 `str`.
- **Clamps**: **34 `cmp #4 → #8`**:
  - the 23 kart ones of `kClamp904`, with the 7 shared ones;
  - 6 on `+0x460`/cursor (0x4c2948, 0x4c2b70, 0x4c2f20, 0x4c3dc4, 0x4c3e40, 0x4c3fe4);
  - selector masks 0x4c16d4;
  - 3 configs 0x4c1dd8/0x4c1e8c/0x4c1f40, with 3 cfg8 hooks;
  - PartsCursor 0x49ae2c.
- **Cursors**: 5 kart kPageSlotFix (0x4c192c, 0x4c1b08, 0x4c2bd8, 0x4c3dd0, 0x4c3e4c). The B cursor is wide (`cur8::SetWide`).
- **PartsCursor 0xe** (coloured frames `cm_L_KPSlotCursor_0i`):
  - the RomFS **already has 8 parts** `cm_L_KPSlotCursor_00..07` [VERIFIED `cm_Page_PartsCursor.szs`];
  - the onCreate creates the controls only for 0..3 (0x49ad48 `cmp x25,#3`) and hides 4..7. Patch `#7` + object 0x1f8 → 0x230;
  - the controls 4..7 go to `+0x210..+0x228`, as for cur8;
  - 4 inline hooks on the indices are needed.
- **Total step 5**: **79 words** and **18 JIT entries** (14 inline + 4 trampolines), plus 5 existing hooks modified. Capacity: about
  186 + 18 = **204 of 327**.
- **Glitch (2), "wrong" previews**: the 4 models really show P1..P4. They are however in the Multi positions (corners) and the 8pl layout
  **alternates left/right** (even N_Player at x = −340, odd at x = +340) [VERIFIED bflyt]. The bottom-left model (P3) ends up
  next to the panel of P5, the bottom-right one (P4) next to P6, and whoever reads by columns (P1-P4 on the left) reads them wrong (§1.2).
  At step 5 the previews are **hidden** in single-turn mode; the 8 real ones are step 7.
- **Latent crash found**: `0x14a038(model, …)` goes to 0x148b50, which reads `[x0+0xd7]` **without a check** [VERIFIED 0x148b6c]. The kart page
  calls it with `0x13d47c(mgr, i)`, which for i ≥ 4 returns NULL (0x4c19a4/0x4c19c0, 0x4c2c64/0x4c2c70, 0x4c40cc/0x4c40ec). A guard trampoline
  is needed **before** bringing `+0x39c` to 8.
- **Glitch (1), P1 body icon**: no site of step 4 is in the path of P1's selector (§1.1). Most likely cause: the vanilla "parts gift"
  flow (P1 only, `[+0x3d8][0]+0x324`) or the icon loading. Not solved statically: a targeted test in Eden is needed (§1.1).

## 1. The two glitches

### 1.1 Empty body icon of P1 (`eden_5b4_kart_p1vuoto.png`)
Facts [VERIFIED]:
- The selectors receive character and parts on **leaving the selection**, not in the onEnter of the kart page:
  - 0x4bb650 `0x4c0490(kart, 1)`: for each slot i < `+0x39c` in state 7, entry `0x8be068(0x8bf158(i))`, then
    `0x474bf0(sel, &pers, 0x41ffd8(e+0x210), flag)` for body, tires and glider (0x4c04c4..0x4c063c);
  - the onEnter calls 0x4c0490 only when coming back from the rules (0x4c0af4: `w26 = previous id − 0x2c ≥ 3`).
- 0x474bf0 → 0x474d54 (body list per character):
  - with flag = 1 and offline it writes `sel+0x324` = "gift" part read from the save (`0x866dfc(save+0x190)`, type 1) and includes it in the
    list even if locked (0x474fa4..0x474ff8, 0x475024..0x475038);
  - then it clears the textures of all the visible icons (`0x8ada44(pane, 0x423fc4(), 0)`, flag `+0x29c` per icon; 0x474cf0..0x474d34).
- The kart page reads only `[+0x3d8][0]+0x324`, that is **only P1** (0x4c0f9c, vt+0x2d8 0x4c2608). If the field is ≠ −1 the gift is activated:
  - 3D in body mode (`0x14ae4c(&1)`) and `+0x398 = 0`;
  - the names become "?" (0x4c1b3c, string 0xf26f2c = "?");
  - per frame the page **0x27 = PartsPresent** is opened (`img/pages.txt`), passing the selectors in `+0x238[4]`.
- Sites of step 4 or of cur8 in the path: **none**.
  - The kart clamps are still at 4.
  - cfg8 triggers only with index 4..7.
  - The kPageSlotFix of step 4 are in the selection, the kart page does not have them yet.
  - The kart cursor is not wide (`cur8::Wide` false).
  - 0x49ae1c works on 0..3.
  - CloseNames touches only the visibility of N_Player_00..03 of 0x16 and the page 0x12.

Reading of the screenshot: the names show "Kart standard", not "?". So at the time of the photo `+0x398` was −1: the gift was not active,
or it had already been consumed.

Hypotheses, in order:
- **H1** [HYPOTHESIS]: pending body gift, with the icon of the gifted part kept hidden until the PartsPresent reveals it. The
  transition to 0x27 happens in vt+0x2d8 only with `+0x120 == 3 && +0x124 == 0` (0x4c2570..0x4c2580), so a different animation or exit
  (two turns, PageLinkHook) can leave P1's selector in this state.
- **H2** [HYPOTHESIS]: limit of the asynchronous icon loader. With step 4 the page 0x12 adds 8 machine icons (`P_MachineIcon_00`
  in the L_Names) to the 4×4×3 of the selectors.

Test in Eden (before step 5, few builds):
1. Same save, **4P without mod**: if the icon is missing there too, it is vanilla behaviour (H1).
2. **8P with `MK8DX_SEL1ROUND 0`** (two turns, without step 4): if it is missing there too, the glitch was already there with the two turns.
3. GDB, on entering the kart page, breakpoint at 0x4c0f9c, then read `sel = **(kart+0x3d8)`: `+0x278` (character), `+0x27c`, `+0x324`
   (gift), `+0x31c`, `+0x320`. Compare with `*(*(kart+0x3d8)+8)` (P2) and watchpoint on `sel+0x324`.
4. If `+0x324 ≠ −1`, the glitch is H1. Step 5 inherits it without making it worse: vt+0x2d8 always reads only slot 0.

### 1.2 3D previews (`eden_5b4_charsel8.png`, `eden_5b4_kart_p1vuoto.png`)
- The 8pl names pages have N_Player_0i **alternated**: even at x = −340, odd at x = +340, rows at y = 344/186/28/−130 for the pairs (0,1),
  (2,3), (4,5), (6,7) [VERIFIED `mn_CharaKartSlct_8pl.sarc`].
  - Order on screen: P1 top left, P2 top right, P3 and P4 in the second row, …
  - Confirmed by the Switch 2 photo `ref_switch2_kart_8p.jpg` (yellow/cyan, pink/green, red/blue, purple/orange per row).
- The 4 previews stay at the Multi corners and show slots 0..3. The selection uses the **slot as model index**:
  - `0x13d4ac(mgr, ev+0x2c, &pers)` at 0x4bc6e0;
  - `0x13d424(mgr, slot, 0)` at 0x4bc6c0 and 0x4ba23c;
  - the model data go to the viewer (`0x398898()+0x270`) at index `model+0xc0` (0x148038/0x42766c, 0x148108/0x427698).
  - In the selection screenshot: Iggy (P1, top left), Villager (P2, top right), Larry (P3, bottom left),
    Waluigi (P4, bottom right) = slots 0..3.
- **Cause**: no wrong map. It is an **overlap of positions**:
  - bottom left there is the model of P3 next to the panels of P5/P7;
  - bottom right there is P4 next to P6/P8.

  Whoever reads the 8pl by columns (P1-P4 on the left, P5-P8 on the right) sees "top right = P5" and "bottom right = P6".
- **Step 5**: in single-turn mode (`p4::one`) the 4 models are hidden with `0x14a7ac(i, false)` at every frame, in selection and in kart page (option
  `MK8DX_P5_HIDE3D`, default 1).
  - In 1-4P nothing changes.
  - The per-frame call is needed because the kart page turns the models back on with 0x14a7ac/0x14a038/0x13d424 in several places
    (0x4c1010, 0x4c19c0, 0x4c2c70, 0x4c40ec).

  0x14a7ac is null-safe [VERIFIED step 4].
- **Crash risk** (§0):
  - `0x14a038(0x13d47c(mgr, i), …)` with i ≥ 4 dereferences NULL (0x148b50 → `ldrb w8,[x19,#0xd7]`) → guard trampoline **0x14a038**.
  - 0x148038/0x148108 also read `[x0+0xc0]` without a check, but only if `0x398898()+0x270` is not null. The log of step 4 (`0x13d424
    slot 4 saltato`, with an explicit call to `0x148108(nullptr)`) shows that in the menu that branch is not reached [VERIFIED log].
- **For step 7** (8 real previews):
  - models in `[0x7e7434()+0x190+4*8]+0x238`: `+0xc0` count = 4, `+0xc8` array; model object `+0x30`, viewer index `+0xc0`;
    state `+0x350/+0x354/+0x358/+0x361`;
  - viewer `0x398898()+0x270 → +0x70`, with character set 0x430e24 and reload 0x430e58.
  - The point where the 4 models are created and the constant 4 were not found in this analysis (to look for: writers of `+0xc0` of the
    manager, callers of 0x7e7434 with +0x238).

## 2. Decision: the kart page uses the names page 0x12 only in single-turn mode, with a second set of controls
Facts [VERIFIED]:
- Multi kart vtable `0x127a0f0` (vptr +0x10):
  - +0x240 = 0x4c4ed0: cursor `0x8bafb8(page, +0x39c<<2)`;
  - **+0x248 = onCreate 0x4c4c84**: `+0x3a8 = 0x8bf0ec(0x16)`, `+0x3b0 = 0x19`, `+0x3b8 = 0x2e`, then 0x4bfdd0;
  - +0x258 = onEnter 0x4c0898; +0x290 = exit 0x4c3564; +0x2a0 = per frame 0x4c2820; +0x2d0 = events 0x4c3cdc; +0x2d8 = 0x4c24f4.
- The onCreates are called by 0x8bad70 (vt+0x248, 0x8baf70) once per page, when the menu is built. N is not known at that moment.
- 0x4bfdd0 builds everything from the page `+0x3a8` with `+0x39c` slots:
  - `0x8bb0ac(page,4)` → `+0x108/+0x110` (colour per player);
  - PtrArray +0x3c0 (`L_KartSlot_0i`), +0x3d0/+0x3e0/+0x3f0 (`L_Body/L_Tire/L_Glider_00`, controls 0x330, cursor items through
    `[ctl+0x50]+0x1b0` 0x474b34), +0x450 (`L_KartPartsOKWin_0i`);
  - `0x8bb180(page,i,slot,1)` (colour);
  - `0x8bb2b8(page,+0x420)` (scanner in +0x198);
  - `B_MP_00` in each L_Name;
  - the block `**(+0x178)` (buffer of 2 parts, `0x8af1c4(obj, root)`).
- In the 8pl layout there are `L_KartSlot_00..07` and `L_KartPartsOKWin_00..07` under `N_Player_00..07` [VERIFIED bflyt].

Options:

| option | outcome |
|---|---|
| kart page always on 0x12 (8pl) | no: in 1-4P the kart page would have 8 small panels, hence not identical |
| clone the kart page with a new id | no: constants 0x31 at 20 menu sites (back from rules, links, …) to be remapped |
| **second set in the same object (B), swapped on entry** | **yes**: the references to 0x31 stay valid. 0x4bfdd0 is reusable with few field saves (§3.1) |

When to build B: **both** pages (kart 0x31 and names 0x12) must have done the onCreate. The order depends on the registration
(0x12 is registered after `Orig` of 0x40476c, so probably after 0x31) [HYPOTHESIS]. B is built in the **second** of the two onCreates:
- new trampoline on the kart onCreate **0x4c4c84**;
- existing `CharaPartsCreateHook` for 0x12.

Both run in the preparation thread, like vanilla [HYPOTHESIS].

## 3. Construction and swap of the sets

### 3.1 Saved fields (struct `p5::Set`)
| field | content | note |
|---|---|---|
| +0x3a8 | CharaParts page | A = 0x16, B = 0x12 |
| +0x39c | number of slots | A = 4, B = 8 |
| +0x3c0..+0x3ff | 4 PtrArrays {count, cap, ptr} | 0x5fb2a4 always allocates a new buffer, without free [VERIFIED 0x5fb2a4] |
| +0x450..+0x45f | OKWin PtrArray | |
| +0x108, +0x110 | colour per player | 0x8bb0ac **without** free: for B W1 = 8 is needed (hook 0x4bfdf4) |
| +0x1b0 | cursor | B: `0x8bafb8(page, 32)`, ctor cur8 (magic) |
| `**(+0x178)` 0x18 B | {cap, buf, count} | 0x4c03e4 **frees** the buffer if present and does not clear count: before B buf/cap/count are cleared, so A is not freed |
| +0x198 (count) | scanner list | 0x8bb2b8 would add +0x420 again: the count is restored |

`+0x1a8 |= 0x10` and `+0x440 = 0x1d` are idempotent. The controls of B (8 L_KartSlot, 24 selectors, 8 OKWin, 8 B_MP) enter the control lists
of the page (0x8bc0c4 → +0x38/+0x48/[+0x30]+8) and receive enter/update also in mode A: they are bound to panes of
0x12, which in A is closed [HYPOTHESIS harmless].

### 3.2 Entry, exit, selection
- **CharselExitHook (0x4bb6a0)**: if the destination is 0x2f..0x31, `p4::one` is active and B is built, the names page **stays open** and
  N_Player_00..03 of 0x16 stay hidden; only `SetWide(sel,false)` is done. `p5::fromSel = true`.
- **KartEnterHook (0x4c0898)**, before Orig:
  - `Use(page, one)`;
  - `kartRound = one ? 0 : TwoRounds()`;
  - with one: `0x8afc54(curB)`, because the page-enter 0x8bb454 has already restored cursor A; then `cur8::SetWide(page,true,N)`, before the
    mask loop 0x4c15e0;
  - if `fromSel`: `0x4c0490(page, 1)`, because at 0x4bb650 the game initialised the A selectors, not the B ones.

  After Orig:
  - PartsCursor 4..7 `ctl+0xb8 = page` (0x49af58 is unrolled on 4);
  - 3D hidden.
- **New KartExitHook (0x4c3564, vt+0x290)**, after Orig, if B is active:
  - PartsCursor 4..7 `+0xb8 = 0` and `0x49ae1c(pc,i,0)`;
  - `SetWide(page,false)`;
  - if going forward: closing of 0x16 (`0x8b258c(&0x16)`), which in B nobody closes, `p4::namesOpen = false`, `MultiNames(true)`. Orig
    already closes +0x3a8 (= 0x12) and +0x3b0 (0x4c35c0..0x4c35e4).
  - If going back to the selection, 0x12 stays open and the selection reopens it (OpenNames) [HYPOTHESIS: 0x8b21dc on an already open page is
    harmless, like 0x16 in vanilla].
- From the rules to the kart page (0x32 → 0x31): the onEnter opens `[+0x3b0]` and `[+0x3a8]` (0x4c108c..0x4c10bc), so with B the 0x12. 0x16 is
  closed. Correct.

## 4. Per-slot sites in the kart page (all [VERIFIED])
| area | index | treatment |
|---|---|---|
| onEnter 0x4c0dcc / 0x4c0e64 / 0x4c0edc / 0x4c0fe0 | selection states `+0xa28[i]` (clamps 0x4c0dd0, 0x4c0e68, 0x4c0f0c, 0x4c0fe4) | #8 |
| onEnter L_Entry `[+0x3a8]+0x1d8/+0x1e0` (0x4c0edc; 0x4c0f20 **not checked**) | i < +0x39c | 0x12 has `+0x1d8` = w20 = 8 (0x4beb04..0x4bec1c). [HYPOTHESIS] L_Entry_04..07 with valid `+0x70`: to be verified (crash at 0x4c0f30 if null) |
| init +0x460 0x4c1548 | clamp 0x4c154c (shared) | #8 + relocation |
| zeroing 0x4c157c | [+0x39c, 4) | with 8 it is not executed; str relocated |
| masks 0x4c15e0 | `cmp w11,#4` 0x4c16d4 | #8 (for i < 4 it also clears the bits 4..7, which are 0 by default) |
| `0x8af3f4(cur,i,3i+k)` 0x4c1820 | cursor slot i | cur8 V(cur,i) with wide cursor B |
| PartsCursor `0x49ae1c(pc,0..3,0)` 0x4c1870..0x4c18ac | unrolled | for 4..7 KartEnterHook (off) |
| parts write 0x4c18cc → 0x4c1bfc | clamp 0x4c18d0 + cursor slot 0x4c192c | #8 + kPageSlotFix |
| 3D 0x4c1948..0x4c19c0 | `0x13d47c(mgr,i)` → `0x14a038` | **guard 0x14a038** |
| colour `+0x110` 0x4c19dc | `csel hi` on +0x108 (i ≥ +0x108 → [0]) | B: +0x108 = 8 |
| names 0x4c1a84 / 0x4c1b84 | clamp 0x4c1aa4/0x4c1b8c, cursor 0x4c1b08, L_Name **not checked** at 0x4c1ae4 | #8, kPageSlotFix, 0x12 has 8 L_Name |
| 0x4c1bfc entry/cfg | `0x8bf158(i)` → extra padui (step 4); cfg `+0x1fd4/+0x1fe4/+0x1ff4` clamp 0x4c1dd8/0x4c1e8c/0x4c1f40 | #8 + cfg8 (0x4c1dec, 0x4c1ea0, 0x4c1f54) |
| per frame 0x4c2860 (+/− and slow from L_Name) | clamp 0x4c2864 | #8 |
| state machine 0x4c2948 | clamp only +0x460 | #8 + relocation |
| **advance 0x4c2a08** | clamp 0x4c2a10: all i < +0x39c in state 7 with +0x460 == 3 | #8 + relocation. Slots N..7 in state 1 ("empty") ignored. With `kartRound = 0` PageLinkHook does not intervene |
| online 0x4c2a88 | 0x4c2a9c | #8 (not used offline) |
| **cancel 0x4c2b40** | clamp 0x4c2b70 on +0x460, PartsCursor (0x4c2ba4), cursor (0x4c2bd8), 3D (0x4c2c70) | #8, PartsCursor fix, kPageSlotFix, guard |
| confirm 0x4c2e6c | clamp 0x4c2f20 on +0x460 and PartsCursor (0x4c2fa0) | #8 + fix |
| 0x4c2fe4 / 0x4c3118.. / 0x4c34c4 / 0x4c44f4 | clamp 0x4c2ff8, 0x4c312c, 0x4c31a0, 0x4c3204, 0x4c350c, 0x4c451c | #8 |
| events 0x4c3cdc | ev+0x2c: clamp 0x4c3dc4 (cursor 0x4c3dd0), 0x4c3e40 (cursor 0x4c3e4c), 0x4c3fe4 (+0x460); 0x64/0x65: 0x4c3d74/0x4c3ed0 | #8 + kPageSlotFix |
| 0x4c4124 (statistics) | selectors `[+0x3d8][slot]` **not checked** | B has 8 |
| exit 0x4c3564 | cfg 0x4c37e0 only i ≤ 1 (0x4c377c) | unchanged |
| PartsPresent vt+0x2d8 | `0x27+0x238[clamp4 i]` (0x4c2658, 0x4c26cc, 0x4c2748) | stay at 4 (safe); hook 0x4c2768 rewrites [0..3] with slots 0..3 (otherwise [0] = slot 7) |
| online 0x4c09f0, 0x4c37e0 | i ≤ 1 | unchanged |

**PartsCursor (page 0xe)**:
- onCreate 0x49acdc: loop w22 = 0x41..0x3a, creates for `x25 ≤ 3` (0x49ad48), saves in `[x19, x22*8]` (+0x1d0..), colour
  `0x443738(ctl, i+1)`;
- 0x49ae1c(pc,i,on) with clamp 0x49ae2c;
- `0x49af58(pc,page)` sets `+0xb8` on 4;
- Per-frame loop 0x49ae90 on 4;
- position of the control `0x44355c`: cursor `[ctl+0xb8]+0x1b0`, slot `ctl+0xc0` with clamp G3 0x443590, already cur8;
- `ColorChange` of `cm_L_KPSlotCursor_00` has 8 frames [VERIFIED bflan], so the colours P5-P8 = frames 5..8 [HYPOTHESIS strong].

## 5. Tables (verified with `p5_verify.py`, excerpt: full list in `p5_table.inc`)
- `kClampKart` (23) + `kClampKart2` (11: 6 on +0x460/cursor, 0x4c16d4, 3 cfg, 0x49ae2c): `cmp …,#4 → #8` (+0x1000).
- `kReloc460` (40):
  - 28 in the kart code: `ldr/str w …#0x460/0x464` +0x4000, `add …#0x460/0x464` +0x10000;
  - 12 in the 3 ctors (`str wzr,[x19,#0x460/468/470/478]` → +0x4a0/4a8/4b0/4b8). No other w access to +0x460..+0x47f in the class 0x4bfdd0..0x4c4ee0
    [VERIFIED scan; the `ldr x…,#0x460` at 0x4bf4c0.. and 0x4c5018.. belong to other classes and are 64-bit].
- `kFactory` (3): 0x409248, 0x409274, 0x4092a0 `52809400 → 52809c00` (0x4a0 → 0x4e0).
- `kPartsCursor` (2): 0x49ad48 `f1000f3f → f1001f3f`, 0x408f28 `321d17e0 → 52804600` (0x1f8 → 0x230).
- `kHookWords` (18, first words):

| off | word | type | purpose |
|---|---|---|---|
| 0x4bfdf4 | aa0003f3 | I | `mov x19,x0` in 0x4bfdd0: W1 = 8 during the construction of B (0x8bb0ac) |
| 0x4c192c | b9803108 | I | kPageSlotFix, cursor = `[x19+0x1b0]` |
| 0x4c1b08 | b9803108 | I | kPageSlotFix T8 C9 (= P4SlotFixEnter) |
| 0x4c2bd8 | b9803129 | I | kPageSlotFix T9 C8 (= P4SlotFixGift) |
| 0x4c3dd0 | b980314a | I | kPageSlotFix T10 C9 (new) |
| 0x4c3e4c | b9803129 | I | kPageSlotFix T9 C8 (= P4SlotFixGift) |
| 0x4c1dec / 0x4c1ea0 / 0x4c1f54 | 8b090908 | I | Cfg8AddB8I9 (+0x1fd4 / +0x1ff4 / +0x1fe4) |
| 0x49ad98 | 5100eac8 | I | PartsCursor onCreate: `x26 += 0x40` if x22 ≥ 0x3e |
| 0x49ae34 | 8b080c08 | I | 0x49ae1c: `x8 = w1+4` for w1 in 4..7 |
| 0x4c2ba4 | 8b160c08 | I | cancel: `x0 += 0x20` if x22 in 4..7 |
| 0x4c2fa0 | 8b150c08 | I | confirm: `x0 += 0x20` if x21 in 4..7 |
| 0x4c2768 | f9400529 | I | PartsPresent +0x238[0..3] |
| 0x4c4c84 | d10103ff | T | Multi kart onCreate → construction of B |
| 0x4c3564 | d10283ff | T | vt+0x290 kart exit |
| 0x14a038 | 91010008 | T | null model guard |
| 0x49ae90 | f81d0ff5 | T | KPSlotCursor loop 4..7 (optional, cosmetic) |

Collisions with the addresses already in `main.cpp`: **none** [VERIFIED p5_verify]. No hook falls on a patched word.

## 6. Code (to be integrated in main.cpp, after the p4 block; tables from `p5_table.inc`)
```cpp
/* ---- step 5b step 5 (step5b_plan_p5.md): kart page with 8 slots in single-turn mode (set B on the names page 0x12) ---- */
#ifndef MK8DX_P5_HIDE3D
#define MK8DX_P5_HIDE3D 1        /* 1 = in single-turn mode the 4 3D models (Multi positions) are hidden */
#endif
namespace p5 {
    /* #include "p5_table.inc" */
    struct Set { uint8_t* p3a8; int32_t n39c; uint8_t arr[0x40]; uint8_t okw[0x10]; int32_t c108; uint8_t* p110; uint8_t* cur; uint8_t o178[0x18]; };
    static bool on, building, isB, fromSel;
    static uint8_t* built;                       /* kart page with set B built (nullptr = no) */
    static Set A, B;
    static uint8_t* Obj178(uint8_t* pg) { uint8_t** q = *(uint8_t***)(pg + 0x178); return q ? *q : nullptr; }   /* like 0x4c03e4 */
    static void Save(uint8_t* pg, Set& s) {
        s.p3a8 = *(uint8_t**)(pg + 0x3a8); s.n39c = *(int32_t*)(pg + 0x39c);
        memcpy(s.arr, pg + 0x3c0, 0x40); memcpy(s.okw, pg + 0x450, 0x10);
        s.c108 = *(int32_t*)(pg + 0x108); s.p110 = *(uint8_t**)(pg + 0x110); s.cur = *(uint8_t**)(pg + 0x1b0);
        if (uint8_t* o = Obj178(pg)) memcpy(s.o178, o, 0x18);
    }
    static void Load(uint8_t* pg, const Set& s) {
        *(uint8_t**)(pg + 0x3a8) = s.p3a8; *(int32_t*)(pg + 0x39c) = s.n39c;
        memcpy(pg + 0x3c0, s.arr, 0x40); memcpy(pg + 0x450, s.okw, 0x10);
        *(int32_t*)(pg + 0x108) = s.c108; *(uint8_t**)(pg + 0x110) = s.p110; *(uint8_t**)(pg + 0x1b0) = s.cur;
        if (uint8_t* o = Obj178(pg)) memcpy(o, s.o178, 0x18);
    }
    static void BuildB(uint8_t* pg) {
        uint8_t* nm = p4::Names();
        if (!on || !pg || !nm || built == pg || *(int32_t*)(pg + 0xe8) != 0x31 || *(int32_t*)(pg + 0x3c0) != 4) return;
        uint8_t* o = Obj178(pg); if (!o) return;
        Save(pg, A);
        int32_t n198 = *(int32_t*)(pg + 0x198);
        *(uint8_t**)(pg + 0x3a8) = nm; *(int32_t*)(pg + 0x39c) = 8;
        mk8dx::Fn<void (*)(uint8_t*, int)>(0x8bafb8)(pg, 32);                 /* cursor B: 8 slots x 4 items (like 0x4c4ed0) */
        *(uint64_t*)(o + 8) = 0; *(int32_t*)o = 0; *(int32_t*)(o + 0x10) = 0;  /* 0x4c03e4 does not free buffer A */
        building = true; mk8dx::Fn<void (*)(uint8_t*)>(0x4bfdd0)(pg); building = false;
        *(int32_t*)(pg + 0x198) = n198;                                         /* 0x8bb2b8 added +0x420 again */
        for (int k = 0; k < 8; k++) { *(int32_t*)(pg + 0x4a0 + 8 * k) = 0; *(int32_t*)(pg + 0x4a4 + 8 * k) = 0; }
        Save(pg, B); Load(pg, A); built = pg; isB = false;
        Logging.Log("[mk8dx-8p] p5: set B kart built: slot=%d sel=%d okw=%d cur=%p (A cur=%p)", *(int32_t*)(B.arr + 0),
                    *(int32_t*)(B.arr + 0x10), *(int32_t*)B.okw, B.cur, A.cur);
    }
    static void Use(uint8_t* pg, bool b) {
        if (built != pg || b == isB) return;
        Save(pg, isB ? B : A); Load(pg, b ? B : A); isB = b;
        Logging.Log("[mk8dx-8p] p5: kart set %c (+0x39c=%d)", b ? 'B' : 'A', *(int32_t*)(pg + 0x39c));
    }
    static uint8_t* PcCtl(int i) { uint8_t* pc = cur8::GfxPage() ? mk8dx::Fn<uint8_t* (*)()>(0x8bf2c8)() : nullptr;
                                   return pc ? *(uint8_t**)(pc + 0x1d0 + (i < 4 ? i : i + 4) * 8) : nullptr; }
    static void Hide3D() { if (MK8DX_P5_HIDE3D) for (int i = 0; i < 4; i++) mk8dx::Fn<void (*)(int, bool)>(0x14a7ac)(i, false); }
}
HOOK_DEFINE_INLINE(KartBuildCountHook) {               /* 0x4bfdf4 mov x19,x0: W1 = count of 0x8bb0ac(+0x108/+0x110) */
    static void Callback(exl::hook::InlineCtx* ctx) { if (p5::building) ctx->W[1] = 8; }
};
HOOK_DEFINE_INLINE(P5SlotFixPage) {                    /* 0x4c192c: x8 = cur+i*0x20, cur = [x19+0x1b0] */
    static void Callback(exl::hook::InlineCtx* ctx) { uint8_t* c = *(uint8_t**)(ctx->X[19] + 0x1b0);
        if (cur8::Wide(c) && ctx->X[8] - (uintptr_t)c >= 0x80) ctx->X[8] += 0x80; }
};
P4_SLOTFIX(Ev, 10, 9)                                  /* 0x4c3dd0 */
HOOK_DEFINE_INLINE(PcCreateHook) {                     /* 0x49ad98: [x19, x26] with x26 = x22*8 -> slots 4..7 at +0x210.. */
    static void Callback(exl::hook::InlineCtx* ctx) { if (ctx->X[22] >= 0x3e) ctx->X[26] += 0x20; }   /* fixed in Eden: +0x40 went out of the 0x230 page */
};
HOOK_DEFINE_INLINE(PcIndexHook) {                      /* 0x49ae34 add x8,x0,x8,lsl #3 (cmp 0x49ae2c at #8) */
    static void Callback(exl::hook::InlineCtx* ctx) { if (ctx->W[1] - 4u < 4) ctx->X[8] = ctx->W[1] + 4; }
};
#define P5_PCFIX(N, I) HOOK_DEFINE_INLINE(P5PcFix##N) { static void Callback(exl::hook::InlineCtx* ctx) { \
    if (ctx->X[I] - 4 < 4) ctx->X[0] += 0x20; } };
P5_PCFIX(Cancel, 22) /* 0x4c2ba4 */  P5_PCFIX(Confirm, 21) /* 0x4c2fa0 */
HOOK_DEFINE_INLINE(PartsPresentFixHook) {              /* 0x4c2768: x8 = page 0x27, x9 = &PtrArray type, x19 = kart */
    static void Callback(exl::hook::InlineCtx* ctx) {
        if (*(int32_t*)(ctx->X[19] + 0x39c) <= 4) return;
        uint8_t** a = *(uint8_t***)(ctx->X[9] + 8);
        for (int k = 0; k < 4; k++) *(uint64_t*)(ctx->X[8] + 0x238 + 8 * k) = a[k] ? (uintptr_t)a[k] + 0x30 : 0;
    }
};
HOOK_DEFINE_TRAMPOLINE(KartCreateHook) {               /* 0x4c4c84 onCreate Multi kart */
    static void Callback(uint8_t* pg) { Orig(pg); p5::BuildB(pg); }
};
HOOK_DEFINE_TRAMPOLINE(Model3DModeHook) {              /* 0x14a038(model, a, b) -> 0x148b50 reads [x0+0xd7] */
    static void Callback(uint8_t* m, bool a, bool b) { if (m) Orig(m, a, b); }
};
HOOK_DEFINE_TRAMPOLINE(KartExitHook) {                 /* 0x4c3564 vt+0x290 */
    static void Callback(uint8_t* pg) {
        uint8_t* l = *(uint8_t**)(pg + 0x168); int32_t dest = l ? *(int32_t*)(l + 0xc) : -1;
        bool b = p5::isB && p5::built == pg;
        Orig(pg);
        if (!b) return;
        for (int i = 4; i < 8; i++) { if (uint8_t* c = p5::PcCtl(i)) *(uint8_t**)(c + 0xb8) = nullptr;
            uint8_t* pc = mk8dx::Fn<uint8_t* (*)()>(0x8bf2c8)(); if (pc) mk8dx::Fn<void (*)(uint8_t*, int, bool)>(0x49ae1c)(pc, i, false); }
        cur8::SetWide(pg, false, 0);
        if (dest < 0x2c || dest > 0x2e) {                                       /* forward: Orig closed +0x3a8 (= 0x12) and +0x3b0 */
            int32_t id = 0x16; mk8dx::Fn<void (*)(int32_t*)>(0x8b258c)(&id);
            p4::namesOpen = false; p4::MultiNames(*(uint8_t**)(pg + 0x3b8), true);
        }
        Logging.Log("[mk8dx-8p] p5: kart B exit to 0x%x", dest);
    }
};
HOOK_DEFINE_TRAMPOLINE(KpLoopHook) {                   /* 0x49ae90 (optional): Loop of the KPSlotCursor 4..7 */
    static void Callback(uint8_t* pc) {
        Orig(pc); if (!p5::isB) return;
        for (int k = 0; k < 4; k++) { uint8_t* c = *(uint8_t**)(pc + 0x210 + 8 * k);
            if (c && mk8dx::Fn<bool (*)(uint8_t*)>(0x8adf84)(c + 0x30)) mk8dx::Fn<void (*)(uint8_t*, float)>(0x44375c)(c, *(float*)(pc + 0x1f0)); }
    }
};
```
Changes to the existing hooks:
```cpp
// CharaPartsCreateHook (0x4be8d0), at the end: if the page is 0x12 and the kart page already exists, build B here
        if (p5::on && cid == p4::kNamesId) { int32_t k = 0x31; p5::BuildB(mk8dx::Fn<uint8_t* (*)(int32_t*)>(0x8bf0ec)(&k)); }
// MenuPagesSetupHook (0x40476c), next to p4::reg = false:
        p5::built = nullptr; p5::isB = false; p5::fromSel = false;
// CharselExitHook (0x4bb6a0): after the CharaList check, before p4::CloseNames
        if (dest >= 0x2f && dest <= 0x31) p5::fromSel = true;
        if (dest == 0x31 && p4::one && p5::built) { cur8::SetWide(page, false, 0);
            Logging.Log("[mk8dx-8p] p5: towards kart B, names page open"); return; }
// KartEnterHook (0x4c0898): replaces the current body
    static void Callback(uint8_t* page) {
        bool one = p4::one && p5::built == page;
        p5::Use(page, one);
        padui::round2 = false; sel8::kartRound = (!one && sel8::TwoRounds()) ? 1 : 0;
        if (!one && p4::namesOpen) p4::CloseNames(*(uint8_t**)(page + 0x3b8));
        if (one) {
            mk8dx::Fn<void (*)(uint8_t*)>(0x8afc54)(*(uint8_t**)(page + 0x1b0));      /* 0x8bb454 had restored cursor A */
            cur8::SetWide(page, true, menu8::LocalCount());                          /* before the mask loop 0x4c15e0 */
            if (p5::fromSel) mk8dx::Fn<void (*)(uint8_t*, bool)>(0x4c0490)(page, true);   /* like 0x4bb650, on the B selectors */
        }
        p5::fromSel = false;
        Orig(page);
        if (one) { for (int i = 4; i < 8; i++) if (uint8_t* c = p5::PcCtl(i)) *(uint8_t**)(c + 0xb8) = page;   /* like 0x49af58 */
                   p5::Hide3D(); Logging.Log("[mk8dx-8p] p5: single-round kart, +0x39c=%d", *(int32_t*)(page + 0x39c)); }
        if (sel8::kartRound) { /* existing log */ }
    }
// KartFrameHook (0x4c2820) and CharselFrameHook (0x4ba77c): with p4::one -> p5::Hide3D() after Orig
```
`p4::MultiNames` is `static` in the same file: fine. `cur8::GfxPage()` is used only to know whether the menu is active; it can also be removed.

## 7. Installation (exl_main, after the step 4 block, all or nothing)
```cpp
    if (p4::on) {
        bool ok = true;
        for (auto* t : {p5::kClampKart, ...})  /* check orig of kClampKart, kClampKart2, kReloc460, kFactory, kPartsCursor and kHookWords */
        ...
        if (ok) {
            p5::on = true;
            exl::patch::RandomAccessPatcher rp;                 /* 1) 79 words */
            /* kClampKart, kClampKart2, kReloc460, kFactory, kPartsCursor */
            rp.Flush();
            /* 2) inline */
            KartBuildCountHook::InstallAtOffset(0x4bfdf4);
            P5SlotFixPage::InstallAtOffset(0x4c192c); P4SlotFixEnter::InstallAtOffset(0x4c1b08);
            P4SlotFixGift::InstallAtOffset(0x4c2bd8); P4SlotFixEv::InstallAtOffset(0x4c3dd0); P4SlotFixGift::InstallAtOffset(0x4c3e4c);
            Cfg8AddB8I9::InstallAtOffset(0x4c1dec); Cfg8AddB8I9::InstallAtOffset(0x4c1ea0); Cfg8AddB8I9::InstallAtOffset(0x4c1f54);
            PcCreateHook::InstallAtOffset(0x49ad98); PcIndexHook::InstallAtOffset(0x49ae34);
            P5PcFixCancel::InstallAtOffset(0x4c2ba4); P5PcFixConfirm::InstallAtOffset(0x4c2fa0);
            PartsPresentFixHook::InstallAtOffset(0x4c2768);
            /* 3) trampolines */
            KartCreateHook::InstallAtOffset(0x4c4c84); KartExitHook::InstallAtOffset(0x4c3564);
            Model3DModeHook::InstallAtOffset(0x14a038); KpLoopHook::InstallAtOffset(0x49ae90);
        } else Logging.Log("[mk8dx-8p] p5: step 5 NOT activated, two-round kart");
    }
```
- Everything in exl_main, before the menu is built: factories 0x4e0 and 0x230, PartsCursor onCreate.
- The words and the Flush come before the hooks. No hook falls on a patched word.
- The block requires p4 (`p4::Names`, cfg8, CharselExitHook) and cur8.
- The **0x14a038** guard can also be installed outside the block: it already protects today the same path in the selection (0x4b8614).

## 8. Identical 1-4P requirement
- Relocation +0x460 → +0x4a0: semantics unchanged, also for the Single/WiFi kart pages (same ctors relocated).
- Clamp #8: with `+0x39c ≤ 4` the indices stay < 4. Exceptions:
  - the mask 0x4c16d4, which for i < 4 now also clears the bits 4..7 of the items, bits that in vanilla are already 0
    (0x8ad8d4 = 0x8000000f) [VERIFIED];
  - 0x49ae2c, with w1 always < 4.
- Hooks: they trigger only with index 4..7, `p5::building`, set B, or `p4::one`. 0x14a038 changes behaviour only with a null model, which today
  would be a crash.
- **PartsCursor**: the 4 controls 04..07 are now created in all modes and turned off by `0x8ae098(ctl+0x30, 0)` (0x49adbc), instead of
  hiding the pane (0x49addc). [HYPOTHESIS strong] invisible. Test: 1P/4P kart page without extra frames. If they appear, CharaPartsCreateHook or
  KartEnterHook in A re-apply `pane+0x58 &= ~1`, as `cur8::ShowPanes(false)` does.
- Bigger kart page (0x4e0) and an 8pl CharaParts with extra kart controls: menu memory [HYPOTHESIS sufficient; step 4 showed no
  problems].

## 9. Test in Eden
**Log at startup**: no `unexpected word/hook*`. In the menu: `p5: set B kart built: slot=8 sel=8 okw=8 cur=…`, once per menu
(also after a race).

**1P, 2P, 4P**:
- Multi/Single kart page unchanged, no `p5: kart set B` line;
- frames, names, 3D and cancel as before;
- advance and rules;
- return from the rules (0x4c0490 flag 0).

**8P** (step 4 active):
1. Single-turn selection → `p5: towards kart B, names page open` → `p5: kart set B (+0x39c=8)`, `cur8: cursor … of page 0x31 with 8
   slots`, `p5: single-round kart, +0x39c=8`.
2. On screen [HYPOTHESIS]: 8 selectors on two columns (8pl layout, like `ref_switch2_kart_8p.jpg`), with part names and −/+/slow in the L_Name
   0..7, KPSlotCursor frames coloured for 8 players and 3D previews hidden.
3. Everyone changes body/tires/glider with their own controller.
   - Log `A2: personaggio…` absent: 0x4c1bfc writes.
   - With `LogAssigned` at the advance: e0..e7 with parts ≠ −1, chosen by each.
4. A to confirm (state 2 → 3 in 25 frames), B to cancel (0x4c2b40), also for P5-P8.
5. When the 8 slots are in state 3: `A2 kart Multi -> forward` (only once, no `kart round 2`) → rules → cup → race with the chosen
   parts. Watchpoint on `kart+0x480..+0x49f`: it must not trigger (old +0x460 area no longer used).
6. B from the kart page → single-turn selection with the names page visible. Kart page again → set B.
7. From the rules → back → kart B (0x12 reopened by the onEnter, 0x16 closed).

**5P/7P**: slots N..7 are "empty" (selection state 1, kart 0) and the advance happens with N confirmed. Without a player nobody moves
those selectors.

Diagnostics:
- `cfg8::hits` grows with the parts of P5-P8;
- breakpoint at 0x148b6c with x19 = 0: it must never be reached (guard);
- dump of `kart+0x3c0..+0x45f` in A and in B.

## 10. Risks
| risk | prob. | mitigation |
|---|---|---|
| order of the onCreates (0x12 after 0x31) or creation on different threads | medium | B built in the second onCreate; BuildB log; alternatively lazy construction at the first KartEnterHook with one |
| `**(+0x178)` shared between pages (not only kart) | medium | pointer log in BuildB; if it is shared it is saved/restored only in Use and not cleared in BuildB |
| L_Entry_04..07 of 0x12 with null `+0x70` (0x4c0f2c, not checked) | medium | first test with a breakpoint at 0x4c0f30; if null, inline hook 0x4c0f2c (skip if x9 is null) |
| `+0x190` of the kart page without bits 4..7: P5-P8 without focus (Cur8PageFocusHook/SetFoc) | medium | in KartEnterHook with one `+0x190 \|= 0xf0` if missing [HYPOTHESIS] |
| colours `+0x110` and `ColorChange` frames 5..8 on 8pl L_KartSlot | low, cosmetic | screenshot |
| 0x8b21dc on the already open 0x12 (return to the selection) | low | PageOpenHook log |
| glitch (1) H1 (gift for P1) also present in B | medium | §1.1; vt+0x2d8 stays only slot 0, PartsPresent fixed by 0x4c2768 |
| double set of controls in per-frame update | low (CPU) | only in the kart menu |

## 11. JIT capacity
- Inline: 0x4bfdf4, 5 kPageSlotFix, 3 cfg8, 0x49ad98, 0x49ae34, 0x4c2ba4, 0x4c2fa0, 0x4c2768 = **14**.
- Trampolines: 0x4c4c84, 0x4c3564, 0x14a038, 0x49ae90 = **4** (0x49ae90 optional).

From about 186 to about **204** entries, out of 327 (`JitSize` 0x10000). Patched words: **79** (34 clamps, 40 relocation, 3 factories, 2 PartsCursor).
