# Step 5b – step 4: single-turn Multi selection with N cursors (5..8), kart page still two-turn (static plan)

Date: 3 Nov 2026. Static analysis only: `src/` not modified, no build. Base: `../img/main.bin` (offset = address), `../img/main.ann.asm`.
Data in `step5b_data (unpublished data)/` (prefix `p4_`):
- `p4_verify.py` → `p4_verify.txt` (**0 errors**) and `p4_table.inc`: verifies all the words (orig/new disassembled with llvm-objdump),
  the first words of the hooks, the table 0xf200a8 and the collisions with the addresses already used in `main.cpp` (none).
- `p4_cfg_uses.txt` (`p4_cfgslice.py`, `p4_uses.py`): all the accesses to cfg+0x1fb4..+0x2083 in the zone 0x3f0000-0x4e0000, with the clamp that
  produces the index and all the uses of the register after the `csel`.
- `p4_8c0_readers.txt`: the 34 readers and the 3 writers of +0x8c0.

Labels: [VERIFIED] = read in main.bin/main.ann.asm or in the RomFS files (address or file indicated); [HYPOTHESIS] = to be confirmed in Eden.

## 0. Summary
- **Layout (a)**: page 0x16 stays **always Multi**; a **second CharaParts "names" page with 8pl layout on id 0x12** is added
  (factory of 0x16). The selection uses 0x16 for the grid (48 L_Chara bound in onCreate, B_MP, N_ConSuppo) and the names page for
  the L_Name/N_Player/N_Window panels. The grid is **identical in the two layouts** (N_Chara_00 (0,25), L_Chara_00 (-270,192), L_Chara_47
  (269,-193), scale 0.58) [VERIFIED bflyt]. The 19 reads `[sel+0x728]` that lead to L_Name (+0x1e8/+0x1f0) are moved to a new
  field **+0xce8** (selection object 0xce8 → **0xcf0**). In 1-4P +0xce8 = +0x728, so the behaviour does not change.
- **+0x8c0 (b)**: must be set in **CharselEnterHook (0x4b74a4), before Orig**, to **8** for N = 5..8 (slots N..7 become "empty",
  state 1, like slot 3 of vanilla in 3P) and to **4** in the other cases. Of the 34 readers, the only one that crashes with a value > 4 is
  **0x4694fc** (position of the variants window): it maps 1/2/4 → id 0x14/0x15/0x16 and for the other values uses -1, hence NULL at
  0x4697dc. It is fixed with an inline hook at 0x469760.
- **Clamp (c)**: **50 words `cmp #4 → #8`**:
  - 16 of the 39 `kClamp904` (selection and gifts; the 23 of the kart page stay at 4 until step 5);
  - 6 of step 2;
  - 28 for the config shadow.

  **4 kPageSlotFix hooks** and **38 inline hooks** are added on the `add xB,xB,xI,lsl #2` of the config: with 4 ≤ xI < 8 the base becomes
  a shadow `int32 sh[13][4]` in the module.
- **3D (d)**: **0x13d424 does not check the limit** (0x13d428 `ldr x9,[x9,w1,sxtw #3]` and writes +0x350/+0x354/+0x361 *before* the
  check) and is called with the slot in 7 places: a guard trampoline is needed. The other per-slot functions (0x13d47c, 0x13d4ac,
  0x14a7ac..0x14b824) are null-safe [VERIFIED]. 0x49ae1c (page 0xe = PartsCursor) is called only by the kart page.
- **Entry (e)**: with `padui::round2 = false` the chain slot i → `0x8bf158(i)` → `0x8be03c` (C1 `cmp #7`) → `0x86ebf8` (B1i `cmp #7`) →
  raceMgr+0x17c[i] writes **local i** also for i = 4..7 [VERIFIED]. The advance 0x4ba938 (states 7 with i < +0x8c0 == cfg+0x1fa4)
  works by itself with N states 7. The kart page stays two-turn (S5.4 unchanged).
- **Total step 4**:
  - **72 words**: 50 clamps, 19 `+0x728→+0xce8`, 3 factories;
  - **44 inline hooks**: 38 cfg8, 4 kPageSlotFix, 0x469760, 0x4be8fc;
  - **3 new trampolines**: 0x4bb6a0, 0x13d424, 0x43ce4c;
  - **changes** to 7 existing hooks.

  In all **47 more JIT entries**: about 139 installations today, about 186 after step 4, out of 327 available with `JitSize` 0x10000
  [VERIFIED hook_impl.cpp:56-59].

## 1. (a) Layout: invariant +0x8c0 ≤ w20 of the CharaParts page

### 1.1 Facts [VERIFIED]
- The pages are born when entering the menu (0x40476c registers; 0x16 at 0x404870, factory `x21 = [GOT 0x1307ad0]` = **0x409070**: alloc
  0x200, ctor 0x4be890; layer w20 = 0xa, 0x404798). At that moment N is not known. Multi +0x8c0 = 4 in the ctor (0x4bcc70 `321e03e8`).
- onCreate Multi 0x4bcc84: +0x728 = `0x8bf0ec(0x16)` with cast (0x4bcd1c), +0x730 = 0x19 (0x4bcda8), then **0x4b5688**. 0x4b5688 creates the 48
  L_Chara under `[[+0x728]+0x1d0]+0x30` (0x4b56ac), i.e. the grid controls, which are also the cursor items. It also binds B_MP_00
  (+0x738), which is in **N_ConSuppo_00** of the part.
- onEnter 0x4b74a4 opens BG and CharaParts by id: `0x8b21dc(&[+0x730].id,1)` (0x4b7d24) and `0x8b21dc(&[+0x728].id,0)` (0x4b7d3c).
  The exit vt84 **0x4bb6a0** (0x8bb368 → `vt+0x290`) closes them with `0x8b258c` (0x4bb714/0x4bb728), **except** when the destination
  (`[page+0x168]+0xc`, 0x8ba5a0) is 0x2f..0x31 (kart, 0x4bb6d0..0x4bb6dc). In that case the kart reuses 0x16: kart Multi +0x3a8 =
  `0x8bf0ec(0x16)` (0x4c4c98..0x4c4d1c) and its L_Name at 0x4c0300.., 0x4c1ac8...
- Uses of `[sel+0x728]` (28 sites, `grep #0x728]`): **19 → L_Name** (+0x1e8 count, +0x1f0 array; table §7), 4 → part +0x1d0
  (0x4b56ac grid, 0x4b5ea8, 0x4b7ca4, 0x4bb538), 2 → id +0xe8 (0x4b7d28 opening, 0x4bb718 closing), 3 writes (onCreate
  Single/WiFi/Multi).
- Other users of the id 0x16 with a constant: only 0x4bcc98 and 0x4c4c98 (scanner on 0x8bf0ec/0x8b21dc/0x8b258c/0x8b21cc/0x8b2314/0x8b3cb0).
  0x4694fc takes it from the table 0xf200a8 = {0x14, 0x15, -1, 0x16} with index +0x8c0−1 (0x46972c..0x469758).
- **Panes** (bflyt extracted from `romfs-tmp/menu4/*.sarc`):

| pane | Multi | 8pl |
|---|---|---|
| N_Player_0i (L_Name, L_KartSlot, L_KartPartsOKWin, N_Window and, only in Multi, L_CameraPlay) | 4: (±290, 185 / −115), L_Name scale 1.0 | 8: (±340, 344/186/28/−130), L_Name scale 0.67, no L_CameraPlay |
| N_Chara_00 + L_Chara_00..47 | (0,25), L_Chara_00 (−270,192), _05 (115,192), _47 (269,−193), scale 0.58 | **identical** |
| N_ConSuppo_00 (B_MP_00, W_Base, P_CSIcon, P_BtnIcon) | (0,−283) | identical |

### 1.2 Options
| option | outcome |
|---|---|
| (1) 8pl always for 0x16 | **no**: in 1-4P the 4 panels would become small (0.67) and in two columns, with 4 empty panels, no L_CameraPlay and the variants windows in different positions (0x4694fc reads N_Player/N_Window of 0x16). 1-4P would not be identical [VERIFIED bflyt] |
| (2) rebuild 0x16 when N changes | **no**: no per-page destruction in the framework. The pages are born with the registration (0x8b3cb0 → 0x726330) and die with the scene (0x8b3b6c); +0x740[48], +0x738, the selection cursor and +0x3a8 of the kart point to controls of the old part [VERIFIED; recreation HYPOTHESIS discarded] |
| (3) second 8pl CharaParts and +0x728 redirected | **yes, but only for the names**. Moving all of +0x728 to the 8pl would leave the visible grid without controls, because the L_Chara are bound to 0x16 in onCreate and there are no other binding moments. Only the 19 L_Name reads are redirected; the grid, B_MP and N_ConSuppo stay on 0x16 |
| (3') second full selection (cloned class 0x2e) | discarded: requires 2 ids and the redirection of the constant references to 0x2e (kart +0x3b8 0x4c4db4, gifts 0x4b10ac, back link of the kart) |

### 1.3 Decision: "names page" 0x12 + field +0xce8
- **Id 0x12** (DebugLocalRoom): in retail it is never registered [VERIFIED p1 §4] and is free in the menu before every race
  (`eden_log_5b2_pagetab.txt`). After a 5-8 race it contains the RaceView factory of `hud8` (`[GOT 0x1307d68]`, written unconditionally by
  `RacePagesSetupHook`) with the owner of the race scene already destroyed. The mod therefore overwrites it at every menu, accepting a null
  factory, CharaParts or RaceView. The ids 0x71/0x73/0x78..0x83 are excluded because they are race ids; 0x01/0x02/0x5e/0x64 belong to
  cw8; 0x1d/0x43/0x5b stay with hud8.
- **Registration** in `MenuPagesSetupHook` (0x40476c, already present): factory `[GOT 0x1307ad0]`, owner = scene, `0x8b3cb0(scene,
  &0x12, 0xa)` like 0x4048a4..0x4048b0.
- **onCreate** 0x4be8d0 chooses the branch with the id copied into `[sp+0x4c]` (0x4be8fc), re-read at 0x4be900/0x4beb30/0x4bee4c. An **inline hook
  at 0x4be8fc** (`b9004fe8 str w8,[sp,#0x4c]`) makes w8 = 0x16 if it is 0x12. So the whole onCreate follows the Multi branch: part
  "mn_CharaKartSlct_Multi", present with the same name in the 8pl Page_Lyt (A1 §1.2). In the class only 0x4be858 (slot 13) and 0x4be8f8 read
  +0xe8 [VERIFIED grep]. The layout name (0x4be854) and w20 = 8 (0x4beb04) stay with the existing A1 hooks, now bound to the id 0x12.
  This configuration has already been tried in Eden with `MK8DX_LYT8=8`: the 8pl layout loads, with 8 static panels.
- **Field +0xce8** (pointer to the page from which to read the L_Name):
  - 19 words `ldr xD,[xB,#0x728]` → `#0xce8` (imm12 0xce8/8 = 0x19d), all verified;
  - factories `mov w0,#0xce8` → `#0xcf0` (`52819d00 → 52819e00`);
  - value set in CharselEnterHook before Orig (also applies to Single/WiFi, which share vt77): names page if playing single-turn,
    otherwise +0x728.

  None of the 19 sites is reachable before the first onEnter: 0x4b5688 does not call 0x4b43b4/0x4be3xx [VERIFIED]; CharaList, vt92 and vt93
  exist only after the onEnter.
- **Opening and visibility** (single-turn only), after `Orig` of CharselEnterHook:
  - `0x8b21dc(&0x12, 0)`, like 0x4b7d3c;
  - in the names page **N_Chara_00** and **N_ConSuppo_00** are hidden, after the opening, because the CharaParts onEnter 0x4bf0b0..0x4bf0d8
    turns N_ConSuppo_00 back on (string 0xeeb5f0);
  - in 0x16 **N_Player_00..03** are hidden.

  Panes via `0x8ad8e8(part+0x30, &SafeString)` + `0x8ade74(pane, on)` [VERIFIED same scheme in 0x4697dc..0x46980c and hud8::SetVisible].
  The names page does not take the pads' focus: the CharaParts onCreate does `0x8ba5f0(page,0)` → +0x190 = 0 (0x4beef8) [VERIFIED].
- **Closing**: trampoline on **vt84 0x4bb6a0** (`d10343ff`). After Orig, if the names page is open and the destination is not a CharaList,
  the names page is closed (`0x8b258c(&0x12)`), N_Player_00..03 of 0x16 are turned back on (the kart reuses them) and `cur8::SetWide(page,false)`
  is called. Additional safety in KartEnterHook.
- **Invariant +0x8c0 ≤ w20**:
  - single-turn: +0x8c0 = 8 and w20 = 8 (names page, read through +0xce8);
  - otherwise 4 and 4;
  - with step 4 active `CharaPartsLayoutNameHook` no longer builds 0x16 as 8pl: today, with `MK8DX_LYT8=0`, after an 8-player race the
    menu would be rebuilt with N = 8.

  0x4be3b0 is not null-safe, but always receives an existing L_Name.
- **Kart page at step 4**: unchanged. It uses 0x16 (4 panels, `+0x39c = 4`, two turns). Its L_KartSlot_0i are children of N_Player_0i,
  which is why they are turned back on at exit. The names of panels 0..3 of 0x16 are not updated by the single-turn selection
  (they go to the names page): it is an aesthetic problem [HYPOTHESIS], solved at step 5 with the kart on the names page.

## 2. (b) +0x8c0
- **Where**: CharselEnterHook (0x4b74a4) **before Orig**. The page is built only once (0x4bcc70 = 4) and N can change between one
  entry and the next. No reader is executed before the onEnter: the only external reads are 0x4b1d0c (gifts, via +0x1f8) and
  0x4b2cb8/0x4b2e68 (CharaList, via +0x1d8), all after the onEnter. A trampoline on 0x4bcc84 is not needed.
- **Value**: `one ? 8 : 4` only for page 0x2e. With N = 5..7 slots N..7 become 1 ("empty", 0x4b81bc with clamp #8, bit removed from
  +0x1a8): it is the same scheme as vanilla with 3P on M4. The advance compares `w28` (states 7 with i < +0x8c0) with `w22 = N` (0x4ba938).
  Alternative (+0x8c0 = N): forces hiding N_Player_N..7 in the names page. Not chosen.
- **The 34 readers** [VERIFIED, `p4_8c0_readers.txt`]:

| readers | role | with 8 |
|---|---|---|
| 0x4b1d0c | gifts: loop slot → state, cursor, icon → 0x4b43b4 | clamp 0x4b1d20 #8 + fix 0x4b1d40 |
| 0x4b2cb8, 0x4b2e68 | CharaList → **0x4694fc(layout,&anim,count,slot)**: id = table[count−1], −1 if count > 4 → `ldr x8,[NULL,#0x1d0]` (0x4697dc) | **hook 0x469760**: count > 4 → id 0x12 (N_Player_0i/N_Window_0i 0..7 exist in the 8pl) |
| 0x4b7568 | onEnter: validation loop cfg+0x1fb4[i] (0x4b75ec) | cfg8 |
| 0x4b7ab4, 0x4b7c6c | onEnter: cursor i on the icon of cfg+0x1fb4[i] (`0x8af3f4(cur,i,…)`) | cfg8 (0x4b7b44) + V(cur,i) (step 3) |
| 0x4b7cc0 | onEnter: L_Name 0x4be3b0, i < +0x8c0 | +0xce8, count 8 |
| 0x4b7d40 | onEnter: `0x8bb3b8(CharaList 0x28+i)` | LR 0x4b7d7c remapped (step 2) |
| 0x4b81a8 | onEnter: state 1 for i in [N,+0x8c0) | clamp 0x4b81bc #8 |
| 0x4b8308 | onEnter: slot in state 3 → entry (0x4203e0/0x420948), parts | clamp 0x4b8330 #8 + cfg8 (4 add) |
| 0x4b8630, 0x4b8688, 0x4b8ed8, 0x4bb358, 0x4bb380 | branches `==1` / `>1` (1P versus multi) | as 4 |
| 0x4b8658 | i in [+0x8c0,4) → 0x14a7ac(i,0) | no iteration |
| 0x4b8748, 0x4b8bd0 | offline link (≤1 → 0x2f, then 0x30/0x31) and back link (≥2 → 0x24) | as 4 |
| 0x4b79b8 | online link (==2) | not used offline |
| 0x4b87b0 | onEnter: L_Name / cursor per slot | clamp 0x4b87d4 #8 + fix 0x4b885c + +0xce8 |
| 0x4b8934, 0x4b8960 | loop `0x8af3f4(cur,i,…)` | V(cur,i) |
| 0x4b9008 | loop → 0x4203e0(i) (0x4b90d4) | clamp 0x4b901c #8 + cfg8 (0x4203e0) |
| 0x4b91b4, 0x4b941c | queue consumption 0x4b9190 → 0x420948, 0x13d424 | clamp 0x4b91e4 (p2) + cfg8 + guard 0x13d424 |
| 0x4b9af8 | vt93: Mii/amiibo, cfg+0x1fb4/+0x1fc4, queues | clamp 0x4b9b78 + cfg8 (4 add) |
| 0x4ba3c0 | vt93: per-slot state machine | clamp 0x4ba404/0x4ba5a4 + fix 0x4ba460/0x4ba600 |
| 0x4ba81c | vt86: count of states 7, CharaList+0x120 | clamp 0x4ba860 + remap LR 0x4ba88c |
| 0x4bab78, 0x4bade4, 0x4bb1bc, 0x4bb278 | vt81/vt87: closing and wait of the CharaLists, queues | remap (p2) + clamp 0x4bb28c (p2) |
| 0x4bb0f8 | vt87 stage 1: type 0 for the slots in state 7 | clamp 0x4bb108 #8; pads 4..7 give locals 4..7 |
| 0x4bb460 | vt87: 0x4104a8 (preload list, with limit, 0x410510) | clamp 0x4bb470 #8 [HYPOTHESIS: sufficient capacity for 8] |

- **Mask +0x1a8** [VERIFIED]: starting value 0x80000001 (0x8ba42c/0x8ba444); onCreate sets bit 4 (0x4b57b4 `orr #0x10`).
  The onEnter turns on bits 0..N−1 with unbounded `lsl` (0x4b80e4..). State 5 removes the bit (0x4bc074, unbounded), 7→3 puts it back
  (0x4ba734..0x4ba750), state 1 removes it (0x4b81bc). With the touch moved to idx 8 (C2), bit 4 belongs to P5. No
  patch is needed.

## 3. (c) Clamp

### 3.1 The 39 `kClamp904`
- **16 at #8** (selection and gifts): 0x4b1d20, 0x4b563c, 0x4b80e4, 0x4b80f4 (`csinc` form), 0x4b81bc, 0x4b8330, 0x4b87d4, 0x4b901c, 0x4b94dc,
  0x4b9b78, 0x4ba404, 0x4ba5a4, 0x4ba860, 0x4bb108, 0x4bb470, 0x4bc018. Words in `p4_table.inc` [VERIFIED].
- **23 of the kart stay at 4** (0x4c04cc..0x4c451c). Their loops go up to kart+0x39c = 4 and read `[+0x3b8]+0xa28[i]` for i < 4:
  they need the states 7 of slots 0..3, which exist in single-turn. Step 5.

The 12 shared ones:

| clamp | beyond +0xa28 it indexes | after steps 1-3 | step 4 |
|---|---|---|---|
| 0x4b1d20 (gifts) | cursor `[sel+0x1b0]+i*0x20+0x30` (0x4b1d3c) | cursor with virtual slots, but this access **does not go through V** | #8 + **kPageSlotFix 0x4b1d40** (`x9 += 0x80` if x9−x8 ≥ 0x80 and Wide) |
| 0x4b8330 | cfg+0x1fb4/+0x1fd4/+0x1fe4/+0x1ff4[x28] (0x4b83c4, 0x4b8470, 0x4b84d8, 0x4b853c) | no (cfg at 4) | #8 + 4 cfg8 hooks |
| 0x4b9b78 | cfg+0x1fb4/+0x1fc4[x21] (0x4b9bf8, 0x4b9ca0, 0x4b9db4 write, 0x4b9eb0 write), queues `madd x21,#0x28` 0x4ba1b8/0x4ba1d8/0x4ba1f8 | queues: yes (+0xba8 [8], step 2); cfg: no | #8 + 4 cfg8 hooks |
| 0x4ba404, 0x4ba5a4 | cursor `x0+x23*0x20+0x30` (0x4ba45c/0x4ba5fc → 0x8af3f4) | like 0x4b1d20 | #8 + **fix 0x4ba460, 0x4ba600** |
| 0x4c154c, 0x4c18d0, 0x4c2a10, 0x4c2a9c, 0x4c2ff8, 0x4c3d74, 0x4c3ed0 | kart +0x460[4] and kart cursor | no | **at 4** (step 5) |

Also **0x4b87d4** (not shared according to `clamp_reuse.txt`) indexes the cursor after the jump to 0x4b8854: `add x8,x9,x8,lsl #5` with x8 =
clamped index. So **fix 0x4b885c** is needed. The 4 kPageSlotFix are inline hooks of the scheme of p3 §6, with the additional check
`cur8::Wide(cur)` [VERIFIED: registers at 0x4b1d3c, 0x4b8858, 0x4ba45c, 0x4ba5fc].

### 3.2 The 7 clamps of step 2
0x4b4f0c, 0x4b53c8, 0x4b91e4, 0x4bb28c, 0x4bc4f0, 0x4bc630 to #8. 0x4b9b78 is already in §3.1. The queues (+0xba8) and the links (+0xa68) have 8 entries
[VERIFIED step 2].

### 3.3 Config: minimal `cfg8` shadow already in step 4
The 13 int[4] tables cfg+0x1fb4..+0x2083 cannot be widened in place (A2 §4.3). All the accesses of the zone have the form
`ldr x8,[x8,#0x30]` (cfg) → `add xB,xB,xI,lsl #2` → `ldr/str [xB,#imm]` (imm 0x1fb4..0x2074) [VERIFIED, `p4_cfg_uses.txt`].

- **Scheme**: the clamp's `cmp #4` becomes `#8`. A **PRE INLINE hook on the `add`** sets `X[B] = sh − 0x1fb4 − 16` when 4 ≤ X[I] < 8:
  the shifted `add` computes `sh − 0x1fb4 + (I−4)·4` and the `+imm` access lands on `sh[k][I−4]`, with k = (imm−0x1fb4)/0x10. The base is
  always reloaded from [x8,#0x30] right before and the `add` has destination = base: modifying it touches nothing else [VERIFIED,
  `p4_verify.py`].
- **Shadow clamps (28)**:
  - SetChara 0x4203e0/0x420948, variants: 0x4204c4, 0x420564, 0x420610, 0x4206c0, 0x42077c, 0x420820, 0x4208c4, 0x4209f0;
  - CharaList, variants write: 0x4b394c, 0x4b3a30, 0x4b3b14, 0x4b3bf8, 0x4b3cdc, 0x4b3dc0, 0x4b3ea4, 0x4b3ffc;
  - 0x4b43b4, variants read: 0x4b4480, 0x4b45ac, 0x4b46d4, 0x4b47fc, 0x4b4c60, 0x4b4d90, 0x4b4e24;
  - vt92, +0x1fb4/+0x1fc4[slot]: 0x4bbf18, 0x4bbfac, 0x4bc228;
  - onEnter: 0x4b75ec (x27, 3 add), 0x4b7b44.

  Every `csel` has a single use, except x27 (3 add) [VERIFIED `p4_uses.py`]. The callers of 0x4203e0/0x420948 are only in the selection
  (11 + 3), with slot < +0x8c0 [VERIFIED]: in 1-4P the index stays < 4.
- **38 hooked adds**: table `kCfgAdd`; 5 (base, index) combinations: (8,9)×27, (8,27)×3, (8,28)×4, (8,21)×3, (9,21)×1. One inline hook
  type can be installed at several points, because `InlineHook::InstallAtOffset` is stateless [VERIFIED inline.hpp].
- **Not touched**, because at 4 the vanilla behaviour is obtained, i.e. index 0:
  - 0x4b6558 (0x4b64b4 parts validation; the index x23 serves 3 different bases and an address kept in x27);
  - 0x4b7888 and 0x4bba4c (i ≤ 1, online);
  - kart 0x4c09f0/0x4c1dd8/0x4c1e8c/0x4c1f40/0x4c37e0.. (step 5);
  - 0x3fd448.., 0x476634.., 0x486870.., 0x4b6ad4.., 0x4d6d44.. (other objects or fixed indices).
- **Shadow**: `alignas(16) int32_t sh[13*4]` in the module, zeroed (character 0, parts 0, variant 0, all valid; the validation 0x4b75ec
  rewrites 0 if not valid). It persists as long as the game is open, like `aid8`.

## 4. (d) vt92 0x4bbd18 and 3D preview for slots 4..7
- **Type 0 (movement)**: `cfg+0x1fb4[slot]`/`+0x1fc4` (0x4bbf2c/0x4bbfc0) → shadow. The slot's L_Name through 0x4b43b4 → +0xce8. 3D
  model through **0x13d424 (0x4bc6c0)**, which is not safe, and 0x13d4ac (0x4bc6e0), which is limited.
- **Type 2 (decide)**: state 5 (0x4bc028, clamp 0x4bc018 #8), bit removed (0x4bc074), +0x1fc4 → shadow (0x4bc238), `0x4203e0(slot,&pers)`
  (0x4bc290) → entry of the local slot, variants window `CharaList(slot)` (LR 0x4bc5ac) and link +0xa68+slot·0x28 (clamp 0x4bc630 #8),
  queues +0xba8 (0x4bc4f0 #8) [VERIFIED].
- **3D**: menu models = `0x7e7434()+0x190[4]+0x238`, with +0xc0 count and +0xc8 ptr[]. **0x13d424(mgr, slot, flag)** reads
  `+0xc8[slot]` and writes to it (0x13d424..0x13d444) **before** the check `slot < +0xc0` (0x13d44c). Callers with the slot: 0x4b3f28
  (CharaList +0x1e8), 0x4b85a8 (onEnter), 0x4b93ec (queues), 0x4ba23c (vt93), 0x4bc6c0 (vt92), 0x4c1fc8 (kart); 0x4b9140 uses 0.
  → **trampoline 0x13d424** (`f9406409`): if slot ≥ 4 and slot ≥ +0xc0 only `0x148108(nullptr)` is called, like the out-of-limit branch
  0x13d46c, and it returns. All callers ignore x0 [VERIFIED].
- **Already safe** [VERIFIED]: 0x13d47c, 0x13d4ac, 0x13d540 (check before the access). Moreover 0x14a7ac, 0x14a858, 0x14a8f4, 0x14b46c,
  0x14b508, 0x14a990 and 0x14b824 have a `cbz` after 0x13d47c; 0x14aa2c, 0x14ab30, 0x14ac5c and 0x14b5a4 are loops bounded by +0xc0.
- **0x49ae1c** (page 0xe = PartsCursor, `cmp w1,#4`): called only by the kart (0x4c187c..0x4c18ac, 0x4c27f4, 0x4c3c4c..0x4c3c7c), so
  it does not concern the selection.
- Expected result: P5-P8 **without 3D preview**, without crash. Models 0..3 stay active in the Multi positions [HYPOTHESIS: they may
  overlap the 8pl panels → visual test; if needed, `0x14a7ac(i,false)` for i = 0..3 when opening the names page, option
  `MK8DX_P4_HIDE3D`].

## 5. (e) Entry writing and two-turn logic
- **Chain** [VERIFIED]: slot i → `0x8bf158(i)` (GetPadHook: i < 4 → `c[i]` if `!round2`; 4..7 → `padui::extra[i−4]` with `active8`;
  `pad+8 = 4+k`, PadSetHook) → `0x8be03c` (C1 0x8be040 `cmp #7`) → `0x86ebf8(idx)` (B1i 0x86ec08 `cmp #7`) → `raceMgr+0x17c[idx]`.
  Writers: vt92 0x4bc290, CharaList 0x4b3970.., onEnter 0x4b840c/0x4b83f0 and parts 0x4b8478.., vt87 stage 1 `0x42022c(e,&0)` for the
  states 7 with i < +0x8c0 (0x4bb108..), which become 8 without CharselStageHook.
- **Advance** 0x4ba938: `w28 == w22` with N states 7 → `0x8ba5fc(this,+0x1d0)` → 0x31. No hook is needed; the old trick
  `cfg+0x1fa4 = 4` of CharselFrameHook is not used.
- **Changes**:
  - `#define MK8DX_SEL1ROUND 1` (0 = S5.4 as it is today) and runtime check `p4::one`, computed at every onEnter;
  - **CharselEnterHook**: computes `one`, sets +0x8c0 and +0xce8, `round = one ? 0 : (TwoRounds ? 1 : 0)`, `round2 = false`. With `one`
    it calls **`cur8::SetWide(page,true,N)` before Orig**: the onEnter resets the cursor (0x4b79a4 → 0x4b5910 → 0x8af308, Cur8ResetHook
    puts slots 4..7 back to 0) and then positions the cursors i < 8 (0x4b7af0..0x4b7c80, `0x8af3f4(cur,i,…)`). With a narrow cursor the
    indices 4..7 would end up on slot 0. After Orig the names page is opened or closed;
  - **CharselFrameHook**: no logic change (with `round == 0` it calls Orig), only the log;
  - **CharselStageHook**: unchanged; with a single turn it finds no type 4 entries and does nothing;
  - **KartEnterHook / KartFrameHook / PageLinkHook**: unchanged, the kart stays two-turn (`TwoRounds()` = active8 && N > 4). The turn 2
    parts go to locals 4..7 via round2. In addition, KartEnterHook closes the names page for safety.

  CharselProfileHook and ProfileToCharaWinHook stay limited to 4: no profile in the variants window of P5-P8, with the internal clamp
  0x3fd694 [HYPOTHESIS]. ProfileToEntriesHook/aid8 stay unchanged.
- **Cancel (B) for P5-P8**: state 7 → `0x8bf158(i)+0x10 bit2` (0x4ba504..0x4ba514, i unbounded) → 0x4ba71c: state 3, bit,
  `0x8ba814(page,i)` (G2) and `0x14b508(i)` (null-safe). Works for i = 4..7 [VERIFIED].

## 6. (f) Controls
- **Grid items**: item+0x58 mask (= control+0x88, ctor 0x8ad888 on obj+0x30) default 0x8000000f. `SetWide` adds the
  bits 4..N−1 (step 3) [VERIFIED main.cpp].
- **CharaList 4..7**:
  - +0x1a8: the onEnter 0x4b2ab8..0x4b2b6c turns on only bits 0..3, but **vt93 0x4b3160** (per frame: 0x8bd83c → 0x8bc378 → 0x8bc46c
    `vt+0x2d8`) does `setFocus(mgr,slot,page)` and `+0x1a8 |= 1<<slot` without limit (0x4b3174..0x4b3194) [VERIFIED]. A hook
    on the onEnter is not needed;
  - the setFocus with slot ≥ 4 goes through Cur8SetFocusHook towards the shadow; this is why `wideCur` active is needed, which is guaranteed in single-turn;
  - the CharaList has no cursor (+0x1b0 null; no thunk of 0x8bafb8 in 0x4b27c4..0x4b5600) and uses the scanner +0x2e0, which
    BtnScanHook extends to pads 5..7 [HYPOTHESIS on the key path].
  - **L_ChangeBtn_00**: `0x43ce4c(btn,slot)` (0x4b29a4) with slot ≥ 4 zeroes bits 0..3 of +0x88 without turning on bits 4..7
    (0x43ce94..0x43cf18) and sets frame slot+1 → **trampoline 0x43ce4c**: after Orig `+0x88 = (+0x88 & ~0xff) | 1<<slot` for slot 4..7.
    The frame stays slot+1 = 5..8 [aesthetic HYPOTHESIS; the P5..P8 colours of the cursor are 7..10].
- **L_Name (SwitchBtn +0xe8[3], +0x118[3])**: the functions 0x4be0d0..0x4be2e0 change only bit 31 of +0x88; the player bits stay
  0x0000000f. They are buttons of the CharaParts page, which has no focus (+0x190 = 0) [HYPOTHESIS: touch/visual commands]. If in Eden
  they are needed by P5-P8, `CharaPartsCreateHook` (names page) can add `1<<i` to the 6 buttons of L_Name_04..07, without a new hook.
- **+/− and B from state 3**: they go through the selection scanner +0x8d0 (BtnScanHook) and through vt92 with `ev+0x8 == 0x64` (0x4bbd54..), where
  some branches are only for pad 0 (0x4bbd7c `cbnz ev+0x2c`). The behaviour stays that of vanilla for P2-P4 [HYPOTHESIS].

## 7. Code (to be integrated in main.cpp; tables in `step5b_data/p4_table.inc`)
```cpp
/* ---- step 5b step 4 (step5b_plan_p4.md): single-turn Multi selection, kart still two-turn ---- */
#ifndef MK8DX_SEL1ROUND
#define MK8DX_SEL1ROUND 1        /* 0 = two-turn selection S5.4 (previous behaviour) */
#endif
namespace cfg8 {                 /* shadow of the 13 int[4] cfg+0x1fb4..+0x2083 for indices 4..7 (RAM only) */
    alignas(16) static int32_t sh[13 * 4];
    static uint32_t hits;
    inline uintptr_t Base() { return (uintptr_t)sh - 0x1fb4 - 16; }   /* add xB,xB,xI,lsl #2 with xI = 4..7 -> &sh[k*4 + xI-4] + imm */
}
namespace p4 {
    /* #include "p4_table.inc": kClamp[50], kCfgAdd[38], kNames[19], kFactory[3], kHookWords[14] */
    constexpr int32_t kNamesId = 0x12;             /* DebugLocalRoom: never registered by retail; in race hud8 reuses it */
    static bool on, reg, one, namesOpen;
    static uint8_t* Names() {                      /* valid 8pl CharaParts page, otherwise nullptr */
        if (!reg) return nullptr;
        int32_t id = kNamesId; uint8_t* p = mk8dx::Fn<uint8_t* (*)(int32_t*)>(0x8bf0ec)(&id);
        uintptr_t vp = *(uintptr_t*)(mk8dx::Base() + 0x13093a0) + 0x10;            /* CharaParts vptr (ctor 0x4be8a8..0x4be8bc) */
        if (!p || *(int32_t*)(p + 0xe8) != kNamesId || *(uintptr_t*)p != vp || *(int32_t*)(p + 0x1e8) != 8 || !*(uint8_t**)(p + 0x1d0)) return nullptr;
        return p;
    }
    static void SetPane(uint8_t* page, const char* name, bool v) {                  /* like 0x4697dc..0x46980c: root = part+0x30 */
        uint8_t* part = page ? *(uint8_t**)(page + 0x1d0) : nullptr; if (!part) return;
        hud8::SafeString ss = hud8::Str(name);
        uint8_t* pane = mk8dx::Fn<uint8_t* (*)(uint8_t*, hud8::SafeString*)>(0x8ad8e8)(part + 0x30, &ss);
        if (pane) mk8dx::Fn<void (*)(uint8_t*, int)>(0x8ade74)(pane, v);
    }
    static void MultiNames(uint8_t* sel, bool v) {                                   /* N_Player_00..03 of 0x16 (+0x728) */
        uint8_t* m = sel ? *(uint8_t**)(sel + 0x728) : nullptr; char nm[] = "N_Player_00";
        for (int i = 0; i < 4; i++) { nm[10] = '0' + i; SetPane(m, nm, v); }
    }
    static void OpenNames(uint8_t* sel) {
        uint8_t* nmp = Names(); if (!nmp) return;
        int32_t id = kNamesId; mk8dx::Fn<void (*)(int32_t*, int)>(0x8b21dc)(&id, 0);  /* like 0x4b7d3c */
        SetPane(nmp, "N_Chara_00", false); SetPane(nmp, "N_ConSuppo_00", false);    /* grid and B_MP stay those of 0x16 */
        MultiNames(sel, false); namesOpen = true;
        Logging.Log("[mk8dx-8p] p4: 8pl names page %p open, Multi names hidden", nmp);
    }
    static void CloseNames(uint8_t* sel) {
        if (namesOpen) { int32_t id = kNamesId; mk8dx::Fn<void (*)(int32_t*)>(0x8b258c)(&id); namesOpen = false; }
        MultiNames(sel, true);
    }
}
#define CFG8_ADD(N, B, I) HOOK_DEFINE_INLINE(Cfg8Add##N) { static void Callback(exl::hook::InlineCtx* ctx) { \
    if (ctx->X[I] - 4 < 4) { ctx->X[B] = cfg8::Base(); cfg8::hits++; } } };
CFG8_ADD(B8I9, 8, 9) CFG8_ADD(B8I27, 8, 27) CFG8_ADD(B8I28, 8, 28) CFG8_ADD(B8I21, 8, 21) CFG8_ADD(B9I21, 9, 21)
#define P4_SLOTFIX(N, T, C) HOOK_DEFINE_INLINE(P4SlotFix##N) { static void Callback(exl::hook::InlineCtx* ctx) { \
    if (ctx->X[T] - ctx->X[C] >= 0x80 && cur8::Wide((const uint8_t*)ctx->X[C])) ctx->X[T] += 0x80; } };
P4_SLOTFIX(Gift, 9, 8)   /* 0x4b1d40 */   P4_SLOTFIX(Enter, 8, 9)   /* 0x4b885c */   P4_SLOTFIX(Vt93, 8, 0)   /* 0x4ba460, 0x4ba600 */
HOOK_DEFINE_INLINE(CharaWinPosHook) {              /* 0x469760 str w8,[sp,#0x10] in 0x4694fc: w8 = CharaParts id for +0x8c0 (w20) */
    static void Callback(exl::hook::InlineCtx* ctx) { uint32_t c = ctx->W[20]; if (c > 4 && c <= 8 && p4::Names()) ctx->W[8] = p4::kNamesId; }
};
HOOK_DEFINE_INLINE(NamesCreateIdHook) {            /* 0x4be8fc str w8,[sp,#0x4c] onCreate CharaParts: id 0x12 -> Multi branch */
    static void Callback(exl::hook::InlineCtx* ctx) { if (ctx->W[8] == (uint32_t)p4::kNamesId) ctx->W[8] = 0x16; }
};
HOOK_DEFINE_TRAMPOLINE(CharselExitHook) {          /* 0x4bb6a0 vt84 (0x8bb368 -> vt+0x290): exit of the selection */
    static void Callback(uint8_t* page) {
        uint8_t* l = *(uint8_t**)(page + 0x168); int32_t dest = l ? *(int32_t*)(l + 0xc) : -1;   /* like 0x8ba5a0 */
        Orig(page);
        if (*(int32_t*)(page + 0xe8) != 0x2e || !p4::namesOpen) return;
        if ((dest >= 0x28 && dest <= 0x2b) || cw8::SlotOfId(dest) >= 0) return;            /* variants window: no exit */
        p4::CloseNames(page);
        cur8::SetWide(page, false, 0);
        Logging.Log("[mk8dx-8p] p4: selection exit towards 0x%x, names page closed, Multi names visible", dest);
    }
};
HOOK_DEFINE_TRAMPOLINE(Model3DSlotHook) {          /* 0x13d424(mgr, slot, flag): +0xc8[slot] used before the check (0x13d428) */
    static void Callback(uint8_t* m, int32_t slot, bool f) {
        if (m && (uint32_t)slot >= 4 && slot >= *(int32_t*)(m + 0xc0)) {
            static int n; if (n++ < 8) Logging.Log("[mk8dx-8p] p4: 0x13d424 slot %d skipped (models %d)", slot, *(int32_t*)(m + 0xc0));
            mk8dx::Fn<void (*)(void*)>(0x148108)(nullptr);                                   /* like the out-of-limit branch 0x13d46c */
            return;
        }
        Orig(m, slot, f);
    }
};
HOOK_DEFINE_TRAMPOLINE(BtnPlayerHook) {            /* 0x43ce4c(btn, slot): frame slot+1 and +0x88 (item+0x58) only bits 0..3 */
    static void Callback(uint8_t* b, int32_t s) {
        Orig(b, s);
        if (s >= 4 && s < 8) *(uint32_t*)(b + 0x88) = (*(uint32_t*)(b + 0x88) & ~0xffu) | (1u << s);
    }
};
```
Changes to the existing hooks:
```cpp
// CharaSelBaseCtorHook (0x4bc844), after the step 2 code:
        if (p4::on) *(uint8_t**)(self + 0xce8) = nullptr;                       /* set at every onEnter */
// MenuPagesSetupHook (0x40476c), right after cw8::ready = false (before the cw8 returns):
        p4::reg = false; p4::namesOpen = false;
        if (p4::on) {
            uint8_t* tab = mk8dx::Fn<uint8_t* (*)()>(0x8bcc5c)();
            uintptr_t fcp = *(uintptr_t*)(mk8dx::Base() + 0x1307ad0);           /* -> 0x409070 (CharaParts) */
            uintptr_t frv = *(uintptr_t*)(mk8dx::Base() + 0x1307d68);           /* hud8 RaceView factory (entry after a 5-8 race) */
            int32_t id = p4::kNamesId; uintptr_t f = *(uintptr_t*)(tab + 0x8 + id * 8);
            if (fcp != mk8dx::Base() + 0x409070 || *(uintptr_t*)(tab + 0x8 + 0x16 * 8) != fcp || *(uint8_t**)(tab + 0x448 + 0x16 * 8) != self)
                Logging.Log("[mk8dx-8p] p4: 0x40476c does not register CharaParts 0x16, no names page");
            else if (f && f != fcp && f != frv) Logging.Log("[mk8dx-8p] p4: id 0x%x occupied (factory %lx)", id, f - mk8dx::Base());
            else {
                *(uintptr_t*)(tab + 0x8 + id * 8) = fcp; *(uint8_t**)(tab + 0x448 + id * 8) = self;
                mk8dx::Fn<void (*)(uint8_t*, int32_t*, int)>(0x8b3cb0)(self, &id, 0xa);   /* layer 0xa like 0x4048a4 */
                p4::reg = true; Logging.Log("[mk8dx-8p] p4: 8pl CharaParts names page registered (id 0x%x)", id);
            }
        }
// CharaPartsLayoutNameHook (0x4be854): with p4::on 0x16 stays Multi, 0x12 is 8pl
        int32_t pid = page ? *(int32_t*)(page + 0xe8) : -1;
        if (p4::on && pid == p4::kNamesId) return sel8::kPageLyt8;
        if (p4::on && pid == 0x16) { sel8::built = 4; return r; }               /* r = Orig(page) = Multi */
        /* ... old MK8DX_LYT8 code unchanged ... */
// CharaPartsSlotCountHook (0x4beb04): at the top
        if (p4::on && *(int32_t*)(page + 0xe8) == p4::kNamesId) { if (ctx->W[20] == 4) ctx->W[20] = 8; return; }
// CharaPartsCreateHook (0x4be8d0): condition  (id == 0x16 && built > 4) || (p4::on && id == p4::kNamesId)
// CharselEnterHook (0x4b74a4):
    static void Callback(uint8_t* page) {
        int n = menu8::LocalCount(); bool multi = *(int32_t*)(page + 0xe8) == 0x2e;
        p4::one = MK8DX_SEL1ROUND && p4::on && multi && padui::active8 && cur8::on && cw8::ready && n > 4 && n <= 8 && p4::Names();
        if (p4::on) {
            if (multi) *(int32_t*)(page + 0x8c0) = p4::one ? 8 : 4;              /* 0x4bcc70: Multi = 4 */
            *(uint8_t**)(page + 0xce8) = p4::one ? p4::Names() : *(uint8_t**)(page + 0x728);
        }
        sel8::round = (!p4::one && sel8::TwoRounds()) ? 1 : 0; padui::round2 = false;
        if (p4::one) cur8::SetWide(page, true, n);                              /* before Orig: cursor loop 0x4b7af0 with 8 slots */
        Orig(page);
        if (!p4::one) { bool w = cur8::on && padui::active8 && multi && (MK8DX_P3TEST || *(int32_t*)(page + 0x8c0) > 4);
                        cur8::SetWide(page, w, n); }
        if (p4::on && multi) { if (p4::one) p4::OpenNames(page); else p4::CloseNames(page); }
        if (p4::one) Logging.Log("[mk8dx-8p] p4: single-turn selection, N=%d, +0x8c0=8, names %p", n, *(uint8_t**)(page + 0xce8));
        /* ... existing P2 / A2 logs ... */
    }
// KartEnterHook (0x4c0898), before Orig:
        if (p4::namesOpen) p4::CloseNames(*(uint8_t**)(page + 0x3b8));          /* safety: kart+0x3b8 = selection page */
// CharselFrameHook: in the log every 600 frames add  p4::one, *(void**)(page+0xce8), cfg8::hits
```

## 8. Installation (exl_main, after the blocks step 1, step 2, A1-M1, S5.4 and step 3; all or nothing)
```cpp
    /* step5b step 4: requires steps 1-3, A1-M1 (hooks 0x4be854/0x4beb04/0x4be8d0) and S5.4 (CharselEnterHook) installed */
    if (MK8DX_SEL1ROUND && !MK8DX_P3TEST && sel8::m2 && cw8::active && cur8::on && sel8::s54 && sel8::a1) {
        bool ok = true;
        for (const p4::C& c : p4::kClamp)    if (*reinterpret_cast<uint32_t*>(base + c.off) != c.orig) { ok = false; Logging.Log("[mk8dx-8p] p4: unexpected word at %x", c.off); }
        for (const p4::C& c : p4::kNames)    if (*reinterpret_cast<uint32_t*>(base + c.off) != c.orig) { ok = false; Logging.Log("[mk8dx-8p] p4: unexpected word at %x", c.off); }
        for (const p4::C& c : p4::kFactory)  if (*reinterpret_cast<uint32_t*>(base + c.off) != c.orig) { ok = false; Logging.Log("[mk8dx-8p] p4: unexpected factory at %x", c.off); }
        for (const p4::A& a : p4::kCfgAdd)   if (*reinterpret_cast<uint32_t*>(base + a.off) != a.word) { ok = false; Logging.Log("[mk8dx-8p] p4: unexpected add at %x", a.off); }
        for (const p4::H& h : p4::kHookWords) {                       /* the first 9 entries are new; the others are already hooked */
            if (&h - p4::kHookWords >= 9) break;
            if (*reinterpret_cast<uint32_t*>(base + h.off) != h.word) { ok = false; Logging.Log("[mk8dx-8p] p4: unexpected hook at %x", h.off); }
        }
        if (ok) {
            p4::on = true;                                            /* before the menu construction: ctor and registration */
            exl::patch::RandomAccessPatcher rp;                        /* 1) words: 50 clamps, 19 +0x728 -> +0xce8, 3 factories 0xcf0 */
            for (const p4::C& c : p4::kClamp)   rp.Write<uint32_t>(c.off, c.repl);
            for (const p4::C& c : p4::kNames)   rp.Write<uint32_t>(c.off, c.repl);
            for (const p4::C& c : p4::kFactory) rp.Write<uint32_t>(c.off, c.repl);
            rp.Flush();
            for (const p4::A& a : p4::kCfgAdd) {                       /* 2) 38 inline hooks on the config adds */
                if (a.base == 8 && a.idx == 9)       Cfg8AddB8I9::InstallAtOffset(a.off);
                else if (a.base == 8 && a.idx == 27) Cfg8AddB8I27::InstallAtOffset(a.off);
                else if (a.base == 8 && a.idx == 28) Cfg8AddB8I28::InstallAtOffset(a.off);
                else if (a.base == 8 && a.idx == 21) Cfg8AddB8I21::InstallAtOffset(a.off);
                else if (a.base == 9 && a.idx == 21) Cfg8AddB9I21::InstallAtOffset(a.off);
            }
            P4SlotFixGift::InstallAtOffset(0x4b1d40); P4SlotFixEnter::InstallAtOffset(0x4b885c);
            P4SlotFixVt93::InstallAtOffset(0x4ba460); P4SlotFixVt93::InstallAtOffset(0x4ba600);
            CharaWinPosHook::InstallAtOffset(0x469760); NamesCreateIdHook::InstallAtOffset(0x4be8fc);
            CharselExitHook::InstallAtOffset(0x4bb6a0); Model3DSlotHook::InstallAtOffset(0x13d424); BtnPlayerHook::InstallAtOffset(0x43ce4c);
            Logging.Log("[mk8dx-8p] p4: single-turn selection ready (50 clamps, 19 names, 38 cfg8, object 0xcf0, names page 0x%x)", p4::kNamesId);
        } else Logging.Log("[mk8dx-8p] p4: step 4 NOT activated, two-turn selection");
    }
```
- `sel8::s54` and `sel8::a1` are two new flags, to be set to true in the existing blocks S5.4 and A1-M1. The factories already have the step 2
  word (0x52819d00), which the check verifies.
- Order: the words and the Flush come before the inline hooks. No hook falls on a patched word: the hooks are on `add`, `ldr`
  and `str`, the patches on `cmp` and `ldr #0x728`. The collisions with the addresses of `main.cpp` are 0 [VERIFIED `p4_verify.py`]. Everything
  in exl_main, before the menu builds the pages.
- `MK8DX_P3TEST` must stay 0: with 1 `Cur8TestEventHook` discards the events of P5-P8.

## 9. (g) Test in Eden
**Log at startup**: `p4: single-turn selection ready …`, no `unexpected word/add/hook` lines. On entering the menu:
`p4: 8pl CharaParts names page registered (id 0x12)`, `A1: layout CharaParts = mn_Page_Lyt_CharaParts_8pl` (only for 0x12) and the
`cw8: …` lines of step 2. After an 8-player race and the return to the menu: `registered` again (the RaceView entry of hud8 is accepted), never `occupied`.

**1P, 2P, 3P, 4P** (expected identical to vanilla and to the last build):
- selection, moving, cancelling, confirming, choosing variants (Yoshi/Inkling/Link), kart, rules, race, return;
- `+0x8c0 = 4` and `+0xce8 == +0x728` in the periodic log;
- no `p4: names page … open` line, no `0x13d424 slot … skipped`, `cfg8::hits = 0`;
- Multi layout, large panels at the corners, 3D previews.

**3P after an 8-player session**: normal Multi selection, Multi names visible (CloseNames turned N_Player back on).

**8P** (8 controllers), after step 3 already tested:
1. `p4: single-turn selection, N=8, +0x8c0=8, names 0x…`, `p4: 8pl names page … open`,
   `cur8: cursor … of page 0x2e with 8 slots (N=8)`.
2. On screen [HYPOTHESIS]: the Multi grid with **8 8pl name panels** in two columns at the sides (scale 0.67) in place of the 4 large ones, and
   **8 coloured cursors**.
3. Everyone moves their own cursor; the panel of their own slot updates name and colour. P5-P8 without 3D preview, with the line
   `0x13d424 slot 4..7 skipped`.
4. P5's confirmation on a character with variants: `CharaList` variants window id 0x01 (`cw8: 0x2c -> 0x1`) positioned on N_Window_04;
   P5 chooses the colour with their own controller.
5. Independent confirmations; P6's B after confirmation → goes back to "choosing".
6. When all 8 are in state 7 → kart page (`p4: selection exit towards 0x31…`), with the 4 Multi panels visible.
7. Two-turn kart as today (`A2: kart page, turn 1`, `kart turn 2`). Then `A2 kart Multi -> forward`: **e0..e7 with `type=0`,
   character/variant chosen by each (P1..P8 in the order of the locals), parts ≠ -1, `sB+0x188[0] = 8`**. In race, the 8 right
   characters.
8. B from the kart → single-turn selection again: names page reopened and cursors 5-8 on the character saved in the shadow.

**5P/6P/7P**: +0x8c0 = 8 and slots N..7 "empty" (panel like slot 3 of the Multi in 3P). The advance happens with N confirmations.

Diagnostics:
- `cfg8::hits` must grow only in 5-8P.
- Watchpoint on `cfg+0x1fc4..+0x1fd3` (the table after +0x1fb4) while only P5 moves: it must not trigger.
- Breakpoint at 0x4697dc with x8 = 0: it must never be reached with count > 4.

## 10. Risks
| risk | prob. | mitigation |
|---|---|---|
| a config access with a clamp brought to #8 not covered by cfg8 writes into the next table | low: the uses of every `csel` are verified up to the redefinition (`p4_cfg_uses.txt`) | watchpoint on the neighbouring tables; clamps not brought to #8 = vanilla |
| the names page 0x12 drawn over the grid, or the grid of 0x12 visible | medium | N_Chara_00 and N_ConSuppo_00 hidden after opening; the order of 0x8bd18c inserts the page before the pages with the same priority [HYPOTHESIS] |
| menu memory: one more 8pl CharaParts (layout and textures) in all modes | medium | log of the ctor 0x4be890 and of the creation; alternatively register 0x12 only after choosing 5P-8P (requires a late creation, not verified) |
| Multi panels of the kart with old names (the selection writes into the names page) | high, aesthetic only | step 5: kart on the names page |
| 3D models 0..3 in the Multi positions overlapping the 8pl panels | medium | option `MK8DX_P4_HIDE3D` (0x14a7ac(i,false)) |
| colours of the panels and buttons of P5-P8 (frame slot+1 = 5..8) | medium, aesthetic | screenshot; frame fix in BtnPlayerHook and in 0x4be55c |
| P5-P8 do not control the variants window (scanner or masks) | medium | vt93 of the CharaList sets the bit and the focus per frame [VERIFIED]; key log in PadCalcAllHook; if needed, bits in the SwitchBtn (§6) |
| 0x4104a8 (preload) with 8 entries beyond capacity | low | it already has a limit (0x410510 `csel hi`); log of the capacity +0x38 |
| profile and Mii missing in the variants window of P5-P8 (ProfileToCharaWinHook) | certain, aesthetic | step 6 |
| null +0xce8 read before the first onEnter | very low (no static path) | the ctor zeroes it: a possible access gives a low-address crash, easy to recognise in the log |
| 1-4P different | low | all the hooks trigger only with index or count > 4, or id 0x12; +0xce8 = +0x728 |

## 11. Capacity
Step 4 adds **47 JIT entries**: 44 inline (38 cfg8 + 4 kPageSlotFix + 2) and 3 trampolines. Today the distinct installations are 139
(`grep InstallAtOffset`, some alternatives to each other); after step 4 they will be about 186, out of a maximum of 0x10000 / 200 = **327**. The
inline pool (0x8000 / 24 B ≈ 1365 entries) is enough [VERIFIED hook_impl.cpp:56-59, inline_impl.cpp:19-24]. The patched words are 72.
