# Step 5 – A1: character selection class and loading of the 6pl/8pl layout (static plan)

Main 4.0.1 (BID 158C0C73…), offset = decompressed main `../img/main.bin`; IPS = offset + 0x100.
[VERIFIED] = read in the disassembly in this session (addresses cited); [HYPOTHESIS] = deduced;
[TO BE VERIFIED AT RUNTIME] = to be checked in Eden. No change to the project code.
Raw data in `step5_data (unpublished data)/a1_*`:

| file | content |
|---|---|
| `a1_layout_load.asm` | 0x4be854, table 0x12797f0, slots 13/14/15, "%s.bflyt", onCreate CharaParts 0x4be8d0, 0x8bbf04/0x5917a4/0x591a9c, FindPane |
| `a1_crash_4bd9a4.asm` | ips_B crash chain, function 0x4bd9a4 (bind of the L_Name part), unchecked deref 0x4bdf30 |
| `a1_904_reloc.txt` | 72 accesses to the +0x904 array (charasel, kart page, gift page) and 39 clamps, with original and new word |
| `a1_slot_limits.txt` | slot counters, +0x660, pages 0x28+i (17 sites), queues +0x928, per-player arrays of the config |
| `a1_fields_660_a28.txt` | histogram of the class's accesses at offsets +0x660..+0xa28 |

## 0. Summary

1. **The page that loads the layout is not the 0xa28 B class.** The layout is loaded by the **CharaParts** page
   (id 0x14/0x15/0x16, ctor class 0x4be890, vptr 0x1279040). Its slot 13 (0x4be854) returns the name
   `mn_Page_Lyt_CharaParts_{Single,WiFi,Multi}`. The 0xa28 B class (page id 0x2c/0x2d/0x2e) has as name
   `cm_Page_Dummy` (slot 13 = 0x8baa34). It works on the part of the CharaParts page (`[+0x728]+0x1d0`).
2. **`mn_CharaKartSlct_Multi` (0xeeb5b4) is the name of a pane, not a file name.** 0x4be8d0 passes it to
   0x8bbf04, which looks for the Parts pane with that name in the page layout (0x5917a4, comparison on 0x18 bytes).
   The part's file is resolved from the `prt1` of the Page_Lyt ("%s.bflyt", 0x591a9c). In
   `mn_Page_Lyt_CharaParts_6pl/8pl` the pane is still called `mn_CharaKartSlct_Multi` and points to the files
   `mn_CharaKartSlct_6pl/8pl`. **It is therefore enough to change the Page_Lyt name (hook of slot 13). The string
   0xeeb5b4 must not be touched.**
3. **ips_B crash explained** [VERIFIED static, exact PC TO BE VERIFIED]. ips_B also renamed 0xeeb5b4.
   The pane was not found, so the part stayed without a layout and the same held for the child parts
   L_Name_0i. The L_Name bind (0x4bd9a4, reached from 0x8ae384 → slot 6 → thunk 0x4be078) looks for
   `T_Name_00`, gets NULL and dereferences it unchecked at **0x4bdf30**. "0x4bd9dc" is the function
   start (wrong) that fstart.py attributes to that PC: the instruction at 0x4bd9dc is an `orr`, it cannot
   fault.
4. **With the right name (H-A1a) and w20 = 6/8 (H-A1b), the 6pl/8pl layout loads with no known static crashes.**
   All the panes looked up by name exist in the 6pl/8pl files (L_Name_0i, L_Chara_00..47, B_MP_00,
   N_ConSuppo_00, T_Name_00 in `mn_L_SlctName_02`) or are looked up null-safe
   (L_CameraPlay_0i, L_Entry_0i).
5. **Raising the *active* slots (+0x8c0) to 6/8 is much more than relocating +0x904.** These are sized for 4:
   - +0x904 (4×8): 72 accesses and 39 clamps, spread over **three** classes (selection, kart via `[+0x3b8]`, gifts);
   - +0x928 (4 queues of 0x28 B);
   - +0x660 (4 transitions to pages 0x28..0x2b);
   - the **per-player character window pages 0x28..0x2b**: 17 sites compute `0x28+i`, and with i ≥ 4
     they get a wrong page and then NULL;
   - **7 per-player int[4] arrays in the config** (cfg+0x1fb4..+0x2014).

   The ips_A clamp 0x4bc630 was wrong: it indexes +0x660, not +0x904.
6. **Recommended plan in two stages.**
   - **A1-M1** (right away, low risk): H-A1a + H-A1b + log. The 8pl/6pl layout appears with 4 active slots
     (+0x8c0 = 4) and kart at 4.
   - **A1-M2**: relocation of +0x904 (114 words + 3 factories + ctor hook). It must be done together with the
     extensions of +0x928, +0x660, of pages 0x28+i and of the config before raising +0x8c0. Prerequisite:
     A2/A3 for pages and config.

## 1. Layout loading

### 1.1 Chain [VERIFIED]
```
CharaParts page (id 0x14 Single / 0x15 WiFi / 0x16 Multi = [this+0xe8])
  vt slot 9  0x7240d8 init: x21 = vt+0xc0 (accessor, slot 24 = 0x8bab3c)
             0x724254 ldr [vt+0x68] (slot 13) -> name ; 0x724260..0x724270 SafeString::format("%s.bflyt" = 0xef5f56)
             0x724278 vt+0xd0 (slot 26) layout build with the accessor
  vt slot 13 0x4be854: w8 = [x0+0xe8]-0x14 ; >2 -> NULL ; otherwise ldr x0,[0x12797f0 + w8*8]
  vt slot 14 0x72561c and slot 15 0x725628: ldr x1,[vt+0x68]; br x1  (forwarding to slot 13)
  vt slot 73 0x4be8d0 onCreate: for state 0x16 allocates the part (0xb8 B, GOT 0x13093a8) and
             0x8bbf04(page, part+0x30, &{"mn_CharaKartSlct_Multi"}, &0) ; [+0x1d0] = part ; w20 = 4 (0x4bea58)
```
- **Table 0x12797f0**: three `char*` (0xeeb52f, 0xeeb54d, 0xeeb569) with RELATIVE relocations to
  0xd845a0/0xd845b8/0xd845d0. They are pointers to strings, not to structures. No other reference to the three
  strings or to the table (adrp xref: none; qword search: only table and relocations).
- **Accessor**: 0x8bab3c creates the accessor (0x50 B, global resources 0x8b6d60/0x8b36cc). Then it asks for slot 15
  (`vt+0x78`) and attaches the archive with that name (`vt+0x40(&name)` of 0x8b6d60(), then 0x733c20). The same
  name via slot 15 is used at 0x7257c4; via slot 14 at 0x7258a0 (`[[x21+0x20]+0xb30]`). They are all lookups
  of resources by archive/layout name of the page.
- **Archive directory**: 0x404410 registers `UI/cmn/menu` (0xee76c5) and `UI/%s/menu` with 0x8b5b00. The
  `<name>.szs` archives of the RomFS (`/UI/cmn/menu/mn_Page_Lyt_CharaParts_8pl.szs` etc., step6_romfs) are loaded by
  name [strong HYPOTHESIS: no static list of names in the main; the 6pl/8pl files have no strings in the main
  and yet ips_B got past the loading and fell in the bind].

### 1.2 Resolution of the parts (prt1) [VERIFIED]
- 0x8bbf04: if the name is not empty, `0x8bb01c(page, page+0x28, &name)`. This visits the layout parts
  (0x5917a4: list +0x48/+0x50, compares 0x18 bytes with `node-0x28`, returns `node-0xe0` = Parts pane) and
  recurses into the sub-layouts. The part's layout is `pane+0xf0` (with RTTI check 0x130daa0). If the pane
  is not there, `x22 = 0` and `0x8ad8e0` saves handle+0x10 = NULL. **No error: the part stays empty.**
- 0x8bc0c4 does the same for the child parts (parent = handle of a part; 0x8bb01c with NULL layout → cbz →
  NULL).
- The sub-layout files are built in nw::lyt: 0x591a9c/0x591b98 do `SNPrintf("%s.bflyt", name
  from prt1)` and `accessor vt+0x40('blyt', name)`.
- Page_Lyt (step6_panes_401 lines 62/66/72 and `.str`): Multi = `RootPane, mn_CharaKartSlct_Multi` → file
  `mn_CharaKartSlct_Multi`; 8pl = same pane name → file `mn_CharaKartSlct_8pl`; 6pl likewise.

### 1.3 Other uses of the name as a key [VERIFIED]
| key | where | effect of the replacement with 6pl/8pl |
|---|---|---|
| Page_Lyt name (slot 13) | 0x7240d8 (.bflyt file), slot 14/15 → 0x8bab3c/0x7257c4/0x7258a0 (archive/resource) | consistent: all go through slot 13 |
| `mn_CharaKartSlct_Multi` (pane) | only 0x4be9d8 (onCreate CharaParts) | **do not change**: the pane has the same name in the three Page_Lyt |
| `mn_CharaKartSlct_MultiBG` | 0x4bf144 (slot 13 of the BG page 0x19) | stays MultiBG (an 8plBG does not exist); independent [HYPOTHESIS] |
| L_Entry_0i, L_Name_0i, L_CameraPlay_0i | 0x4be8d0, count w20 | §4 |
| animations (`In`,`Out`,`Color`,`Loop`,`Ptn`,`In_Win`…) | 0x8ad158 by name, null-safe if the resource is missing | the names in the 8pl/SlctName_02 FLANs have not been compared [TO BE VERIFIED AT RUNTIME: no crash, possibly a stopped animation] |
No layout cache indexed by name was found in the path. The name is a `const char*` read at
every build.

### 1.4 Proposal H-A1a – Page_Lyt name (trampoline on 0x4be854)
Signature: `const char* GetLayoutName(Page* this)` (slot 13, leaf, first instruction `d10043ff sub sp,sp,#0x10`).
```cpp
namespace sel8 {
    static constexpr const char* kPageLyt6 = "mn_Page_Lyt_CharaParts_6pl";
    static constexpr const char* kPageLyt8 = "mn_Page_Lyt_CharaParts_8pl";
    /* layout capacity: 1-4 -> 4 (vanilla), 5-6 -> 6, 7-8 -> 8 */
    static int Slots() { int n = menu8::LocalCount(); return n >= 7 && n <= 8 ? 8 : (n >= 5 ? 6 : 4); }
}
HOOK_DEFINE_TRAMPOLINE(CharaPartsLayoutNameHook) {           /* 0x4be854, slot 13 CharaParts page */
    static const char* Callback(uint8_t* page) {
        const char* r = Orig(page);
        if (page && *(int32_t*)(page + 0xe8) == 0x16) {       /* Multi only */
            int s = sel8::Slots();
            if (s == 8) r = sel8::kPageLyt8; else if (s == 6) r = sel8::kPageLyt6;
            static const char* last;
            if (r != last) { last = r;
                Logging.Log("[mk8dx-8p] A1: layout CharaParts = %s (N=%d)", r, menu8::LocalCount());
                mk8dx::LogBacktrace("A1 layout", __builtin_frame_address(0), 6); }
        }
        return r;
    }
};
/* exl_main: CharaPartsLayoutNameHook::InstallAtOffset(0x4be854); */
```
The strings live in the module's `.rodata` and last for the whole process. Slot 13 is called several times
(0x724254 and the forwards 14/15): the returned value is identical at every call as long as N does not change.
**Main risk** [TO BE VERIFIED AT RUNTIME]: *when* page 0x16 is built. Pages are
registered in 0x40476c (factories from 0x1307ad0.., calls 0x8b3cb0/0x8bcc5c). If the layout is built
only once (on entering the menu) and not at every entry into the selection, at build time N has the
previous value. The log with backtrace of H-A1a tells it immediately. In that case it would be necessary to force
the destruction and rebuilding of pages 0x16/0x2e (outside A1).

## 2. Why ips_B crashes [VERIFIED static]

*(game disassembly extract removed)*
- "Prepare Thread" coincides with the page onCreate (preparation thread). "Null panel" coincides
  with `T_Name_00`. fstart.py gives 0x4bd9dc as the function start for 0x4bdf30 (a1_crash_4bd9a4.asm), but the
  function starts at 0x4bd9a4.
- Even with `menu_8pl_mod.sarc` the pane string stayed renamed, so the crash is the same.
- With the original pane name `T_Name_00` exists in `mn_L_SlctName_01` (Multi) and in `mn_L_SlctName_02`
  (used by 6pl/8pl; panes in `romfs-tmp/menu4/*.panes`).
- **Minimal fix: no patch on the code.** Do not rewrite 0xeeb5b4; change only the Page_Lyt name
  (H-A1a). No dummy panes or `cbz` are needed.

### 2.1 Lookups by name of panes present in Multi but absent in 6pl/8pl [VERIFIED]
Pane differences (step6_panes_401 lines 45/50/55): 6pl/8pl do **not** have `L_CameraPlay_00..03`, while they
have N_Player/L_KartSlot/L_KartPartsOKWin/L_Name/N_Window for 6/8 slots. `L_Entry_0i` is missing in all three.

| name | site | check | outcome with 6pl/8pl |
|---|---|---|---|
| L_CameraPlay_0i (i < w20) | 0x4bee5c..0x4beeb0: 0x8ad8e8 → 0x8ade74(pane, 0) | 0x8ad8e8 returns 0 if layout/pane are missing; 0x8ade74 `cbz x0` | no effect |
| L_CameraPlay_00 | 0x4e4f7c, 0x52d10c, 0x5488ac | other pages (they do not use the CharaKartSlct part) | – |
| L_Entry_0i (state 0x15/0x16) | 0x4beb68: 0x8bc0c4 | empty part, also in vanilla Multi | unchanged |

No other absent name: L_Chara_00..47 (0x4b56c0, 48 in all three), B_MP_00 (0x4b582c → 0x434a2c with
`cbz x1`), N_ConSuppo_00 (0x4bf0a4, null-safe), L_KartSlot_%02d / L_KartPartsOKWin_%02d (kart page
0x4bfdd0, present 0..7). N_Player_0i and N_Window_0i of the CharaKartSlct are not looked up by the code (the
only xrefs to "N_Player_00"/"N_Window_00", 0x469700/0x442c00/0x46970c, belong to other classes): they are moved only by the
layout animations [HYPOTHESIS].

## 3. Structure of the character selection class (alloc 0xa28)

### 3.1 Hierarchy and vtable [VERIFIED]
- Factories 0x4091b8/0x4091e4/0x409210 (`mov w0,#0xa28` at 0x4091c4/0x4091f0/0x40921c, operator new 0x5fa960,
  then ctor 0x4bc80c/0x4bcad8/0x4bcc4c), registered as pages 0x2c/0x2d/0x2e in 0x40476c
  (0x404e78/0x404ec8/0x404f18).
- Base ctor 0x4bc844 (vtable GOT 0x1309338 → 0x1278c28, vptr 0x1278c38). Single +0x8c0 = 1 (0x4bc830), WiFi
  2 (0x4bcafc), **Multi 4 (0x4bcc70 `321e03e8`)**.
- Slots (vptr): 13 = 0x8baa34 → `"cm_Page_Dummy"` (0xf0d48b), hence no layout of its own; 73 = onCreate
  (Single 0x4bc99c, WiFi 0x4bcb10, **Multi 0x4bcc84**, base 0x4b5688); 84 = 0x4ba77c (= "slot 86" of step
  4, which counted from the start of the vtable symbol).
- Multi onCreate 0x4bcc84: +0x728 = page 0x16 (CharaParts, RTTI cast 0x1308d00), +0x730 = page 0x19
  (BG), then 0x4b5688. This creates 48 parts L_Chara_%02d (0x450 B) under `[[+0x728]+0x1d0]+0x30`, in
  +0x740[48], and binds B_MP_00 (+0x738).

### 3.2 Map of the relevant fields (a1_fields_660_a28.txt) [VERIFIED]
| offset | type | meaning | per slot? |
|---|---|---|---|
| +0x1a8 | u32 | UI pad mask (page base): bit i per slot (0x4b80c4..), bit 4 = special pad (0x4b57b4 `orr #0x10`) | bit, u32 is enough |
| +0x660/+0x688/+0x6b0/+0x6d8 | 4 × 0x28 | transitions to pages 0x28..0x2b (0x4b7a38..0x4b7a94); +0x700 fifth transition | **yes, 4** |
| +0x728/+0x730/+0x738 | ptr | CharaParts page 0x16, BG page 0x19, B_MP object | no |
| +0x740 | ptr[48] | L_Chara parts (characters, not players) | no |
| +0x8c0 | s32 | number of slots (34 reads) | counter |
| +0x8c4/+0x8c5/+0x8c8 | u8/u8/s32 | page state | no |
| +0x8d0 | object 0x8b4010 | input receiver (0x8bb2b8), +0x8f0 = 4 (0x4b5794) = UI pad 4 [HYPOTHESIS] | no |
| +0x900 | s32 | first free slot/cursor (-1) | index |
| **+0x904** | 4 × {s32 state, s32 value} | per-slot state: 3 = slot of a local player (i < N, 0x4b80c4), 1 = slot beyond N (0x4b81dc), 0 = beyond +0x8c0 (0x4b81f8..); ≥ 5 opens page 0x28+i (0x4ba874), 7 = confirmed (0x4ba914) [meanings HYPOTHESIS] | **yes, 4** |
| **+0x928** | 4 × 0x28 | per-slot queue: +0 ptr→inline data (+0x14), +8 capacity 2, +0xc head, +0x10 count (ctor 0x4bc924..0x4bc988) | **yes, 4** |
| +0x9c8..+0x9d0 | u8 | flags | no |
| +0x9cc | s32 | current slot (0x4b94d8, clamp 0x4b94dc) | index |
| +0x9d8 | ptr | object 0x20 B (0x3fce0c) | no |
| +0x9e0..+0xa20 | 9 × s32[2] | copy per pad 0..1 (loop 0x4b77c0 `cmp x26,#1`, clamp 2 at 0x4b7894) of cfg+0x1fb4.. | only 2 pads: **not** to be extended |

### 3.3 Array +0x904: relocation [VERIFIED static]
Complete list with words in `a1_904_reloc.txt`: **72 accesses** and **39 clamps**.
- **Accesses**: 14 in the gift page (13 unrolled at 0x4b111c..0x4b11cc, plus 0x4b1d2c), 35 in the class and
  23 in the kart page (`ldr x8,[x19,#0x3b8]` = page 0x2e).
- **Clamps**: the 17 of ips_A minus 0x4bc630 (16, including 0x4b1d20 of the gift page and 0x4b80f4) plus the 23
  of the kart page (0x4c04cc..0x4c451c): 16 + 23 = 39.

The forms to patch:
- `ldr/str wT,[xB,#0x904]` → `#0xa28` (e.g. `b9490508 → b94a2908`), `#0x908 → #0xa2c`; unrolled `#0x90c/#0x914/#0x91c → #0xa30/#0xa38/#0xa40`;
- `add xD,xB,#0x904` → `#0xa28` (`91241114 → 9128a114` etc.), `add …,#0x908 → #0xa2c`;
- clamp `cmp xI,#4` → `#8` (`f100129f → f100229f`, `7100111f → 7100211f` …);
- factories `52814500 → 52814d00` (0xa28 → 0xa68) at 0x4091c4/0x4091f0/0x40921c;
- **hook after the base ctor 0x4bc844**: zero +0xa28..+0xa67. The ctor zeroes only +0 of the 4 old entries
  (0x4bc958..0x4bc964); the allocator does not guarantee zeroed memory [HYPOTHESIS].

Assessment:
- **At the tail (+0xa28)** is the only safe position. After +0x923 there is immediately +0x928 (internal pointers of the
  queues): it cannot be widened in place. All the immediates stay encodable (imm12: 0xa40/4 = 0x290;
  add 0xa2c < 0x1000).
- Alternative "hook of the ~30 functions": worse (logic to rewrite).
- Alternative "index ≥ 4 in a shadow array of the module": impossible with immediate patches, because
  the address is `base + i*8 + imm`.
- **All-or-nothing** application: first verify all 114 words and then patch (table in C++, §5).
  With the relocation active and +0x8c0 = 4 the behavior stays identical to vanilla (same 4 entries, only
  moved). This allows testing it in isolation in 1-4P.
- Old area +0x904..+0x923 after the relocation: unused. It can be filled with a canary and
  checked at runtime (or GDB watchpoint) to discover missed accesses [TO BE VERIFIED AT RUNTIME].

### 3.4 The other limits at 4 (a1_slot_limits.txt) [VERIFIED except where noted]
| limit | sites | why it blocks +0x8c0 > 4 | proposal | risk |
|---|---|---|---|---|
| +0x660 transitions (4+1) | 0x4b7a38..0x4b7a94 (unrolled), 0x4bc630 clamp → `add x1,x8,#0x660` | with i ≥ 4 `0x8ba5fc` would receive +0x700/+0x728.. | relocate at the tail together with +0x928 (8 × 0x28) with init in the ctor hook, or unchanged clamp + hook of 0x4bc61c for i ≥ 4 | high |
| character window pages 0x28..0x2b | 17 sites `add wX,wY,#0x28` → `bl 0x8bf0ec` (0x4b4a30 … 0x4bc59c) | i ≥ 4 → id 0x2c.. (selection pages) → NULL cast → e.g. 0x4ba8d8 `ldr w8,[x8,#0x120]` | 4 new 0x310 B pages (factory 0x40918c, ctor 0x4b27c4, +0x1e8 = index) on free ids + inline hook on the 17 sites (id 0x2c+k → new id) | high (A2) |
| +0x928 queues (4 × 0x28) | ~35 accesses (madd #0x28), clamp 0x4b91e4, 0x4bb28c, 0x4bc4f0, also from the window page 0x4b4f0c, 0x4b53c8 | index ≥ 4 → 0 (code) or outside array (with #8) | relocate at the tail (8 × 0x28 = 0x140) **rewriting the +0 pointer of each entry** | high |
| config cfg+0x1fb4/+0x1fc4/+0x1fd4/+0x1fe4/+0x1ff4/+0x2004/+0x2014 (7 × int[4]) | ~50 sites (`cmp #4; csel`), writers 0x4b7770, 0x4b9db8, 0x4b9eb4, 0x4bbf2c, 0x4bbfc0, 0x4bc238, 0x4c1df0/0x4c1ea4/0x4c1f58 | i ≥ 4 → index 0: the choices of players 5-8 overwrite those of player 1 | shadow array in the module, or enlarge the config (A3: who copies these choices into the raceMgr for the race) | high |
| CharaParts L_Name (dynamic, count w20) | 0x4b7cdc/0x4b50b8/0x4b54f8: `cmp idx,count; b.ls → NULL`, then **0x4be3b0 not null-safe** (0x4be3c0 `ldr x8,[x19,#0x70]`) | if +0x8c0 > w20, NULL deref | invariant: **+0x8c0 ≤ w20** | medium |
| kart page +0x39c | 0x4c4c70 (Multi = 4) and 25 accesses to `[+0x3b8]+0x904` | kart slots 4..7 | after M2: +0x39c = Slots() in the kart onCreate (0x4c4cxx → 0x4bfdd0) | medium |
| 0x422efc (4 iterations), special pad 0x4b82a4 `orr w0,wzr,#4`, UI pads 4..7 | step 4 §5.2 | input of players 5-8 | step 5.2 | – |

No other per-slot array in the class, with one correction with respect to step 1. **+0x218 (stride 8, count
up to 8) and +0x2a8/+0x268 (stride 16) of 0x4b11cc/0x4b19a4 belong to the "gifts/unlocks" page**
(0x4b09dc: `mn_L_CharaSlct_Gift_00_0`, `PresentBox`, `UnlockChara`, `mn_GiftBG_00`, 3D models 0x8ca144).
That page creates up to 8 gifts (x22 = 8 if +0x208 == 0, 0x4b0b9c) and hides those ≥ 4 (0x4b0ba8
`cmp x23,#4` → 0x725ad0 + SetVisible off). So its structures are sized at 4 + 4 hidden and
are not player slots. Only its read of +0x904 needs relocating.

## 4. Panes per slot [VERIFIED]

| who | name (built by copying "X_00" and changing the last digit) | iterations | where stored | for 8 slots |
|---|---|---|---|---|
| CharaParts 0x4be8d0 | L_Entry_%02d (0x4beb20) | w20 (0x4bea58 = 4) | PtrArray +0x1d8/+0x1e0 (capacity w20, 0x4beb14) | w20 = 8 (absent, null-safe) |
| CharaParts 0x4be8d0 → 0x4bef20 | L_Name_%02d (0x4bec94) | w20 | PtrArray +0x1e8/+0x1f0 (capacity w20, 0x4bec88) | w20 = 6/8: present 0..5 / 0..7 |
| CharaParts 0x4be8d0 | L_Name colors (0x4bed2c `and w20,#7`: only 2 or 4) | – | – | with 6/8 no color set [TO BE VERIFIED visually] |
| CharaParts 0x4be8d0 | L_CameraPlay_%02d (0x4bee60) | w20 | none (only SetVisible off) | absent, null-safe |
| CharaParts 0x4be8d0 | +0x1a8 mask | w20 > 3 → `orr #0xf` | – | bits 4..7 not set (u32 OK) |
| kart page 0x4bfdd0 | L_KartSlot_%02d (0x4bfe90), L_KartPartsOKWin_%02d (0x4c0178), L_Body/L_Tire/L_Glider_00 | +0x39c (Multi 4, 0x4c4c70) | PtrArray +0x3c0/+0x3d0/+0x3e0/+0x3f0/+0x450 (capacity +0x39c) | +0x39c = 6/8 after M2 |
| selection class 0x4b5688 | L_Chara_%02d (characters) | 48 fixed | +0x740[48] | unchanged |
| N_Player_0i, N_Window_0i | no lookup in the code | – | – | layout/animations only |

The name pattern (`"L_Name_0" + ('0'+i)`, 0x4becbc) holds up to 9 slots: 8 is fine.

### 4.1 Proposal H-A1b – w20 of the CharaParts page (inline hook at 0x4beb04)
0x4beb04 (`91076260 add x0,x19,#0x1d8`) is the confluence point after the three branches (0x4be9bc/0x4bea5c/0x4beafc)
and before any use of w20. x19 = page.
```cpp
HOOK_DEFINE_INLINE(CharaPartsSlotCountHook) {                 /* 0x4beb04, onCreate CharaParts */
    static void Callback(exl::hook::InlineCtx* ctx) {
        uint8_t* page = (uint8_t*)ctx->X[19];
        if (*(int32_t*)(page + 0xe8) != 0x16) return;          /* Multi only */
        int s = sel8::Slots();
        if (s > 4 && ctx->W[20] == 4) {
            ctx->W[20] = s;
            Logging.Log("[mk8dx-8p] A1: CharaParts slot %d (N=%d)", s, menu8::LocalCount());
        }
    }
};
/* exl_main: CharaPartsSlotCountHook::InstallAtOffset(0x4beb04); */
```
It must use the **same** `Slots()` as H-A1a, with the same N (6pl layout with w20 = 6, 8pl with 8). If the two
values diverge, 0x4bef20 looks for L_Name_06/07 in the 6pl: absent pane, hence NULL T_Name_00 and the **same
crash as ips_B**. For safety Slots() is computed once in H-A1a, stored (`sel8::built`) and H-A1b
uses that value.

## 5. Summary: ordered changes

### A1-M1 – 6pl/8pl layout with 4 active slots (recommended right away)
1. **H-A1a** trampoline 0x4be854 (§1.4): `const char* (uint8_t* page)`. For state 0x16 and N 5-6/7-8
   it returns `mn_Page_Lyt_CharaParts_6pl/8pl` and stores `sel8::built = 6/8`.
2. **H-A1b** inline 0x4beb04 (§4.1): `w20 = sel8::built` if the state is 0x16 and `built > 4`.
3. **No** patch on 0xeeb5b4 / 0xeeb569; no patch on +0x8c0 (stays 4 at 0x4bcc70) nor on +0x39c.
4. Log: H-A1a (name, N, backtrace), H-A1b. Optional: trampoline on 0x4be8d0 that after `Orig` logs
   `[+0x1d0]` and `*(u64*)([+0x1d0]+0x40)` (part layout ≠ 0), `[+0x1e8]` (number of L_Name) and, for each
   L_Name, `[obj+0x40]` ≠ 0.

   Expected outcome in Eden with 5p/8p: selection with the 6pl/8pl graphics, 4 active cursors, no crash. With 2-4
   players everything identical (H-A1a/H-A1b pass to `Orig`).

### A1-M2 – relocation of +0x904 (testable alone, behavior unchanged with +0x8c0 = 4)
```cpp
namespace sel8 {
    struct P { uint32_t off, orig, repl; };
    static const P kReloc904[] = {               /* 72 accesses + 39 clamps + 3 factories: a1_904_reloc.txt */
        {0x4091c4, 0x52814500, 0x52814d00}, {0x4091f0, 0x52814500, 0x52814d00}, {0x40921c, 0x52814500, 0x52814d00},
        {0x4b111c, 0xb9490509, 0xb94a2909}, /* ... */ {0x4c451c, 0xf100129f, 0xf100229f},
    };
    static bool ApplyAll(const P* t, size_t n, const char* what) {   /* all or nothing */
        for (size_t i = 0; i < n; i++)
            if (*(uint32_t*)(mk8dx::Base() + t[i].off) != t[i].orig) {
                Logging.Log("[mk8dx-8p] %s: unexpected word at %x, no patch", what, t[i].off); return false; }
        for (size_t i = 0; i < n; i++) input::Patch(t[i].off, t[i].orig, t[i].repl, what);
        return true;
    }
}
HOOK_DEFINE_TRAMPOLINE(CharaSelBaseCtorHook) {               /* 0x4bc844 base ctor */
    static void Callback(uint8_t* self) {
        Orig(self);
        for (int i = 0; i < 8; i++) { *(int32_t*)(self + 0xa28 + 8 * i) = 0; *(int32_t*)(self + 0xa2c + 8 * i) = 0; }
        for (int i = 0; i < 0x20; i += 4) *(uint32_t*)(self + 0x904 + i) = 0xA1A1A1A1;   /* canary old area */
    }
};
```
For input::Patch a log is needed only in case of error, otherwise it produces 114 lines. The canary check
goes into the existing periodic log (ControllerMgrCalcHook) reading page 0x2e via 0x8bf0ec.

### A1-M3 – active slots 6/8 (depends on A2/A3)
Order: +0x928 and +0x660 relocated at the tail (beyond +0xa68, redo the factories); 4 new window pages and
remapping of the 17 `0x28+i` sites; per-player arrays of the config (shadow); then **+0x8c0 = sel8::built**
(trampoline on 0x4bcc84 before `Orig`), always ≤ w20. Then +0x39c kart (kart onCreate), 0x422efc and the UI pads
4..7 (step 4 §5.2).

### To be verified at runtime
1. When 0x4be854 is called for page 0x16 (entering the selection or building the menu). Whether N is already known
   depends on this (backtrace of the H-A1a log).
2. That `[+0x1d0]+0x40` (part layout) ≠ 0 with 6pl/8pl and that the T_Name_00 of the L_Names are found (no
   crash at 0x4bdf30).
3. That the archive `mn_Page_Lyt_CharaParts_8pl` and the part `mn_CharaKartSlct_8pl` load by name from the
   RomFS (no resource error in the Eden log).
4. Appearance: L_Name colors with 6/8 (0x4bed2c skips them), animations of the 8pl FLAN, inactive slots 4..7
   (initial state of the panels).
5. After M2: canary intact in 1-4P and no difference in behavior; watchpoint on +0x904..+0x923.
6. Mask +0x1a8 and UI pads: with +0x8c0 = 4 unchanged.
