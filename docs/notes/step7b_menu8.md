# Step 7b – "Native" 8-player menu: descriptor count, Shutter/LocalRoom crash, N = 8 plan

Date: 4 Nov 2026. Static analysis only (`img/main.ann.asm`, `img/main.bin`) plus the Eden logs already present in `step7b_data/`.
Eden and GDB were not used and `src/` was not modified.
Verification: `step7b_data/menu8_verify.py` -> `step7b_data/menu8_verify.txt` (**128 OK, 0 FAIL**). The script checks the 4-byte words,
recomputes the targets of `bl`/`b`, verifies the vtable qwords and the strings, and encodes the proposed new words.
Labels: **[V]** = verified (disassembled or existing log), **[H]** = hypothesis.

---

## 0. Summary
- **Q1.** In mode 5, `0x86f074` counts the consecutive valid descriptors up to a maximum of 4 (otherwise 12). In the menu, however, what stops
  the count is not that 4: it is the **type 4 ("end of list") in descriptors 4..7**. These descriptors come from `0x869a14`, which walks
  the 16 entries of raceMgr and assigns k = 0,1,..
  (`rm+0x1cc[k]`, `entry+0x22c`, `settingsB.desc[k]`). The result is then copied as is into settings A (`0x7e6e54`, count
  included). To have 8 "native" descriptors two things are therefore needed: (1) the mode 5 limit raised to 8 in **three** inline copies
  (0x86edd4, 0x86f080, 0x86f4ec); (2) **valid entries 4..7** at the moment `0x869a14` builds the menu settings.
- **Q2.** The NULL resfile does **not** come from the character loader. The actor that crashes is the background of the local room
  (`UI3D/LocalRoom/LocalRoom.szs`, animation `Shutter`/`LocalRoom_ftp`), entry +0xc18 of the viewer. It is loaded by the generic
  resource manager (`0x8aba80()+0x220`) in the **HeapResident** heap, a **100 MiB (0x6400000)** sub-heap that the owner of the viewer
  (0x425c70) carves out of the **current heap**, the same heap from which `0x891984` takes the loaders, **after** the init of the
  KartDirector. The existing logs show the threshold:
  - with 8 slots prepared at init **0x5f40dc8 = 95.25 MiB** remain (eden_log_7b1_crash_viewer) and it crashes;
  - with 4 slots **0x696fb88 = 105.4 MiB** remain (7b15/7b16/7b17) and it does not crash.

  So HeapResident does not fit (0x605130 returns NULL at 0x6051ec). Winning hypothesis: **(c) memory budget** of the scene
  heap. (a) (no access to sys/slot) and (b) (archive id 0, no fixed-capacity table on the path) are excluded.
- **Q3.** Native flow N = 8:
  - cap 4 -> 8 (3 words);
  - valid entries 4..7 before the menu's `0x869a14` (1 trampoline);
  - **memory budget**: reduced HeapResident, if the measurement shows margin, or a bigger scene heap.

  With this, KartResHook, ResReqHook, ResWaitHook, PrepareLoaders/kickSched, the scheduler limitation, the three Force8 and
  DirGroupInitHook can be removed, as well as the descriptor copy in KartDirInitHook.
- **Q4.** A log-only startup with 4 trampolines: 0x605130, 0x425c70, 0x8805f4, 0x891984. Plus a decisive test that does not crash:
  a dummy block of 10.2 MiB, freed and followed by a new attempt if HeapResident fails.

---

## 1. Q1 – `0x86f074`, who fills the descriptors, consumers

### 1.1 What `0x86f074(settings)` counts [V]
The pseudocode, with desc i = `settings+0x30+i*0x1c` and the fields `+0..+0xc` (character/kart/wheels/glider), `+0x10` h, `+0x14` type, `+0x18`:
```
lim = (settings+8 == 5) ? 4 : 12          // 0x86f078 cmp w10,#5 / 0x86f080 orr w11,#4 / 0x86f098 csel
+0x180 = +0x184 = +0x188[0..4] = 0         // 0x86f08c..0x86f094
for i < lim:                              // 0x86f138 cmp x9,x10
   if desc[i].type == 4: return           // 0x86f0ac/0x86f0b0/0x86f0b4: end of list
   if one of the 4 fields == -1: +0x180 = 0; return   // 0x86f0c0.. / 0x86f14c (count reset!)
   +0x180++ ; if type in {0,2}: +0x184++ ; +0x188[type<5?type:0]++
```
- The same loop appears **inline in two other functions**:
  - 0x86edb4 (0x86edcc/0x86edd4/0x86edec, called from 0x7e6e18);
  - 0x86f474 (0x86f4e8/0x86f4ec/0x86f4f4, the function that writes desc[k]).

  The three limit words are `321e03eb` (`orr w11,wzr,#4`) at **0x86edd4, 0x86f080, 0x86f4ec** [V].
- **Callers of 0x86f074** [V, grep]:
  - 0x869a14 (12 unrolled reset calls);
  - 0x3bc010 (race: type 3 -> 4);
  - the setters for entries 0x42022c/0x4202f4/0x420ac0/0x420b88/0x420c50 (tail call), used by the selection;
  - 0x8821c0/0x8823e0 (sys).
- **Effect of raising the mode 5 limit to 8:**
  - By itself it **changes nothing in the menu**, because descriptors 4..7 are of type 4 and the loop stops there. Vanilla at 4 stays
    identical, provided entries 4..7 are not valid when the menu builds its settings (log 7b17_4p: `init desc4..7 =
    -1 -1 -1 -1 0 4 2`).
  - It matters only if descriptors 4..7 are valid: then +0x180 = 8 in settings B and, after the copy, in A.
- **Warning:** at 0x86f14c a single field at -1 in a descriptor with type ≠ 4 is enough to reset the **whole** count. For this reason entries
  4..7 must be made valid with parts ≥ 0, not just with type ≠ 4.

### 1.2 Who fills the descriptors [V unless indicated]
1. **Settings B** (`0x86f7d4` = `[0x7e741c()+0x10]`). It is written by **`0x869a14(rm)`**, the only caller of 0x86f474 (only xref
   0x869c14):
   - it zeroes entry+0x22c, `rm+0x1cc[0..11] = -1` and the 12 types = 4 (0x869a34..0x869bbc);
   - then, for the 16 entries (0x869cd8 `cmp x24,#0x10`), it accepts those with `+0x44 ≠ 2`, parts `+0x210..+0x21c ≠ -1`,
     `+0x224 (type) ≠ 4` and `+0x50 == 0` (0x869c68..0x869cb4);
   - for each accepted entry it writes `entry+0x22c = k`, `rm+0x1cc[k] = index` (clamp 12, 0x869be0) and `desc[k] = entry+0x210`
     (0x86f474, which recomputes the count with the limit 4/12).

   **This loop has no limit at 4**: with 8 valid entries it produces 8 descriptors and consistent `rm+0x1cc[0..7]`. The 4 is only in
   0x86f4ec.
   - Called by the sequence `0x8ac6a4` (`b 0x869a14` at 0x8ac704, x0 = this+0x800 = raceMgr), which in turn is called by
     0x7e6100 [V].
   - That **this** is the call that prepares the menu settings is [strong H], to be confirmed (§4).
2. **Values "0 0 0 0 0 type 0 2".** These are the zeroed parts of entries 0..3:
   - `0x490828` zeroes them **unrolled over 4** (0x490850..0x490958: 0x4202f4/0x420ac0/0x420b88/0x420c50 with entries 0..3);
   - `+0x18 = 2` is the default of the ctor (0x86ecc8) or comes from 0x86f4c0 (`settings+0x27 == 0 -> 2`).

   Entries 4..7 at that point have type 4 (discarded). The type of the entries is decided in the selection page (0x4bb000..:
   16 entries at type 4, then type 0 for the connected pads, with clamp `cmp x21,#4` at 0x4bb108, already patched by the mod to 8).
3. **Settings A** (`0x86f7bc` = `[0x7e7404()+0x10]`, the KartDirector's). It is a **full copy** made by `0x7e6e54(dst, src)`:
   12 descriptors (0x7e6ee4 `cmp x10,#0x150`) and `+0x180..+0x19c` copied, **not recomputed** (0x7e6f38/0x7e6f3c). It is called
   from 0x3d6c38 (`+0x708 <- +0x710`) [V]. That it is "A <- B" at scene change is [strong H]: of the 1413 callers of 0x86f7bc none
   writes the descriptors.
   - **Consequence:** the loop to raise "to 8" is not an `i < 4` loop of the menu. They are (a) the cap 0x86f4ec and its two copies, and
     (b) the validity of entries 4..7 when 0x869a14 runs for the menu.

### 1.3 Consumers of settings A +0x180 / descriptors in the menu [V]
There are **119 reads of `A+0x180` in 116 functions**. They were found by a scan `bl 0x86f7bc` -> `ldr [x0,#0x180]` within 25 instructions. It is not in the verification script, it can be redone with a
grep. The ones relevant to the menu:

| consumer | site | use | with A+0x180 = 8 |
|---|---|---|---|
| KartDirector init 0x13d778 | 0x13d7b8/0x13d7bc | `dir+0xc0` = n KartUnit, array `+0xc8` | 8 KartUnit without hook (the KartWork heap remains 0x13da24/0x13da28) |
| 0x884bd8(sys,e9,A,n) | 0x13d98c, 0x884c90 `cmp x22,#0xc` | prepares the loaders of slots i < n with type 0 | prepares slots 0..7 (+10.2 MiB, see Q2) |
| 0x8843a8(sys,i) | loop 0x13dab4.. | waits for the bit of slot i | slots 4..7 requested, wait satisfied |
| handler dg+0x218 (0x86d918) | 0x86d938 | PtrArray<n> (+0x60/+0x68, read at 0x182cf0) | 8: no `KartMgrInitHook` |
| handler dg+0x240 (0x2a9c) | 0x2b08 | array +0xe0/+0xe8 (read at 0x150f04) | 8: no `KartMgr240InitHook` |
| handler dg+0x228 (0xcefb4) | 0xcefd0 | array | 8: no `KartMgr228InitHook` |
| scheduler 0x3deee8 | 0x13d540 (dir+0xc0), 0x3df0f8 `rm+0x58[rm+0x1cc[i]]` | one load at a time | with `rm+0x1cc[4..7]` valid the limitation is no longer needed |
| 0x8821c0 (request) | copies `sys+0x4d1c` <- **B**.desc[0..11] | requested descriptor | unchanged (B) |
| object config 0x13e59c | 0x13e634..0x13e6f4 unrolled over 4 | preset/type of the menu-kart objects | the `MenuKartCfgHook` trampoline **remains** |
| pedestal viewer | 4 entries at +0x568, accessories without check | — | the guards remain (they do not depend on +0x180) |

Other readers in the menu areas to check when A+0x180 becomes 8:
- 0x39d8b8/0x39d92c/0x39d988/0x39e90c/0x39e980/0x39f868;
- 0x3a60a4/0x3a6620/0x3a70e8/0x3a72a8/0x3a7490/0x3a7838;
- 0x3b1ff8/0x3b4024/0x3b40b0;
- 0x7d8b58/0x7d8cb8/0x7d905c, 0x7f3c3c/0x7f3dc8, 0x86c308..0x86d1e0.

Today they see 4. With the native flow they will see 8, which is the desired behaviour. It must however be checked that none indexes a fixed
array of 4: risk R2, §3.3.

---

## 2. Q2 – Why preparing slots 4..7 at init breaks LocalRoom/Shutter

### 2.1 Where the actor gets the resfile from [V]
1. The owner of the viewer, `[0x398898()+0x270]`, has the ctor **0x425c70**:
   - `owner+0x50 = 0x605128(0x6400000, "HeapResident", parent = NULL -> current heap, align 8)` (0x425c9c/0x425cac/0x425cc0/0x425cc4);
     `owner+0x58 = 0`;
   - right after it creates the viewer (0x425cf0 -> 0x42fc84) and initialises it (0x425cfc -> 0x430154).
2. `0x430154` calls vt+0x10/vt+0x48 of the entries; the last one is **viewer+0xc18** (0x430218/0x430220). Its vtable is 0x1267518:
   - +0x00 = 0x430fa0 (returns 1);
   - +0x30 = 0x430fb4 -> **"UI3D/LocalRoom/LocalRoom.szs"**;
   - +0x38 -> "LocalRoom";
   - +0x48 = 0x42f20c (loads);
   - +0x50 = 0x42f38c (animations "Shutter" 0xee89b2, "LocalRoom_ftp" 0xee89ba).

   It is the background of the local lobby, not a character actor.
3. Generic loader `0x4298f8`:
   - heap = `vt+0 ? owner+0x50 : owner+0x58` (0x429a14/0x429a1c): **HeapResident**;
   - `params+0x18 = heap` (0x429a2c);
   - `model = 0x8806c4(params, &resfile)` (0x429a30); then `vt+0x50(this, resfile)` (0x429a3c/0x429a48).
4. `0x8806c4`:
   - `resfile = 0x8805f4(params)`; `*out = resfile` even if NULL (0x8806ec);
   - **if it is NULL the model is also NULL** (0x8806f0).
5. `0x8805f4`:
   - uses the **generic** resource manager `0x8acdd0() = 0x8aba80()+0x220` (0x88060c);
   - request with `heap = params+0x18` (0x880620), then `0x13ff50` (0x880668); NULL -> NULL (0x88066c);
   - in `0x13ff50`, with a NULL heap the current heap is used (0x13fffc);
   - archive id 0 indicates the ROM. `0x894d78` has only 9 mounted archives (clamp 0x894e5c), but id 0 does not go through there.
6. `0x42f38c` calls `0x68f2dc(model, &resfile, 1, ..., heap = owner+0x50)` (0x42f3d4/0x42f3e8) -> 0x6920e8 -> 0x6921d4:
   `0x6a8230(resfile[0])` (0x692258/0x69225c) = `[NULL+0x180]`. Then 0x42f454 `blr` NULL.

   The model itself is NULL (point 4), consistent with the crash before 0x68f364.

### 2.2 The four hypotheses
- **(a) resource of the character loader / slot ≥ 4: excluded [V].** The path (0x4298f8 -> 0x8806c4 -> 0x8805f4 -> 0x13ff50)
  uses `0x8aba80()+0x220`, not `+0x808` (sys) nor `+0x800` (rm). No slot index. The sentence "in the menu slots 4..7 are needed by
  other actors" (STRUCTS.md, step7b_plan §7 #3) **is wrong**: it must be corrected.
- **(b) fixed-size pool: not found [V for the path, H for the internals].**
  - archive id 0 (ROM), no handle table;
  - `0x891984` creates sub-heaps: vt+0x20 at 0x8919c8 and the "DriverModelResource%d"/"EmblemTexResource%d" with 0x8958b8 -> 0x605130;
  - it does not register entries in the generic manager.
- **(c) heap: WINNING [V for the numbers, strong H for the exact chain].**
  - HeapResident = **100 MiB taken from the current heap** (the same heap `0x21626339e8` from which `0x884bd8`/`0x891984` take the
    loaders and `0x13da50` the KartWork). It is created **after** the init of the KartDirector.
  - `0x605130` returns NULL if the parent fails to allocate the size (vt+0x30 at 0x6051e4, `cbz` at 0x6051ec).
  - Existing logs (max allocatable of the current heap right after the KartDirector init):

    | test | slots prepared at init | free after init | ≥ 0x6400000? | outcome |
    |---|---|---|---|---|
    | 7b1_crash_viewer (n = 8, type 0) | 8 | **0x5f40dc8** (95.25 MiB) | no (0x4bf238 = 4.75 MiB missing) | LocalRoom crash |
    | 7b15/7b16/7b17 (ResReqHook n -> 4) | 4 | **0x696fb88** (105.4 MiB) | yes (+5.4 MiB) | OK |
    | vanilla (KartWork 0x1864000) | 4 | 0x696fb88 + 0x1864000 = 0x7fd3b88 ≈ 129.8 MiB [computed] | yes (+29.8) | OK |

  - Accounts of the current heap (max allocatable 0xa484410 = 164.5 MiB on entry):
    - 4 slots = 10.2 MiB (0xa484178 -> 0x9a513b8);
    - mod KartWork = 48.8 MiB;
    - HeapResident = 100 MiB.

    **With 8 slots: 20.4 + 48.8 + 100 = 169.2 MiB > 164.5.** The case "only 0x891984, without loading anything" crashes the same way because
    the cost is precisely the sub-heaps created by 0x891984. Preparing the slots at the first frame of the 8 selection works because
    HeapResident already exists.
  - [H] It remains to clarify how the allocations fail with HeapResident NULL. 0x5faba8 and 0x13ff50 fall back to the current heap, which
    however is almost full. And with only ~5.4 MiB free after HeapResident, the 10.2 MiB of PrepareLoaders in sel8 should be missing,
    while the logs show d38 ≠ 0. Probably memory is freed in the meantime (title resources). It is measured in §4.
- **(d) other:** nothing that explains the threshold. In particular the refcount `[NULL+0x180]` holds for any missing resfile.

### 2.3 How a native 8 menu would do it
The menu code has no structural limit (the descriptor loops go up to 12/16). The constraint is the **scene heap budget**:
- 8 KartUnit = KartWork of ~48.8 MiB instead of 24.4;
- 8 pairs of loaders = +10.2 MiB;
- HeapResident fixed at 100 MiB.

[H] On Switch 2 the build will have bigger heaps. On Switch 1 **~5 MiB more are needed, with a margin of 8-10**, taken from one of these sources:
1. **Smaller HeapResident** (0x425c9c `52a0c800` -> for example `52a0b400` = 90 MiB, or `52a0b800` = 92 MiB), **only if**
   the measurement of its peak usage leaves ≥ 10 MiB free. It is the smallest patch and it is global (valid for all menus);
2. **bigger scene heap** at its creation, if the parent has room. Eden reports mem 3213552/3363840 KiB, i.e. ~147 MiB
   free in the process [V log]. Creation site to be found with the log in §4. It is the solution most faithful to "more RAM on Switch 2";
3. (not recommended) loaders 4..7 or KartWork in another heap (HeapResident itself): it moves the problem and changes its lifetime.

---

## 3. Q3 – "Original flow N = 8" patch plan

### 3.1 Minimal patches
| # | site | original word [V] | new | effect |
|---|---|---|---|---|
| P1a | 0x86f080 | `321e03eb` orr w11,wzr,#4 | `321d03eb` orr w11,wzr,#8 | mode 5 cap = 8 in 0x86f074 |
| P1b | 0x86f4ec | `321e03eb` | `321d03eb` | same in 0x86f474 (write of desc[k], used by 0x869a14) |
| P1c | 0x86edd4 | `321e03eb` | `321d03eb` | same in 0x86edb4 (0x7e6e18) |
| P2 | trampoline **0x869a14** (`f81b0ff9`) | — | before `Orig`, only with option 8 active and `B+8 == 5`: for entries 4..7 with type 4, sets parts `+0x210..+0x21c = 0`, `+0x220/+0x221 = 0`, type `+0x224 = 0`, `+0x50 = 0`; checks `+0x44 ≠ 2` and `+0x230 == index` | 0x869a14 assigns k = 0..7: `rm+0x1cc[0..7]`, `entry+0x22c` and B.desc[0..7] valid and consistent; with P1 B+0x180 = 8, then A by copy |
| P3 | 0x425c9c | `52a0c800` (100 MiB) | after the measurement: `52a0b400` (90 MiB) or `52a0b800` (92 MiB); alternatively scene heap +8..10 MiB | HeapResident created with 8 slots prepared at init |
| P4 | KartWorkSizeHook 0x13da28 | (existing) | remains | KartWork for 8 KartUnit (0x13da24 chooses only based on e9) |

If P2 turns out to be too invasive (entries 4..7 at type 0 in the menu change +0x184 = humans), the variant **P2'** can be used. It hooks
0x869a14 *after* `Orig` and completes by hand what the loop would have done for k = 4..7:
- `rm+0x1cc[k] = k`, `entry[k]+0x22c = k`;
- `0x86f474(B, k, entry[k]+0x210)` with the parts of player k, or 0 if empty (desc type 0).

It has the same result, but the entries stay intact.

### 3.2 What is removed from the current patches
- **KartResHook** (0x89fc4c): `rm+0x1cc[4..7]` is valid from init, so `0x89fc4c(4..7)` returns the slot's own. The sharing of H1 disappears
  (step7b_loader §3).
- **ResReqHook** (0x884bd8) and **ResWaitHook** (0x8843a8): descriptors 4..7 of type 0 are requested and waited for normally.
- **PrepareLoaders / kickSched / forced unit+0x350**: slots 4..7 are prepared by the original init.
- **MenuSchedHook**:
  - the limitation to 4 units is no longer needed (0x3df0f8 reads valid entries);
  - the reset `this+0x8d4` is no longer needed.
- **KartMgrInitHook, KartMgr240InitHook, KartMgr228InitHook, DirGroupInitHook (Force8)**: A+0x180 is already 8.
- **KartDirInitHook**: away with the copy of descriptors 0..3 -> 4..7 and the forcing of +0x180; only the log remains.
- What remains instead:
  - KartWorkSizeHook;
  - MenuKartCfgHook (0x13e59c unrolled over 4) and MenuPresetHook;
  - the viewer guards (4 entries);
  - the extra views/layers, the view bits, the layer+0xde4 fix;
  - MatFind/MatUse as a safety net;
  - Model3DSlotHook (0x13d424).

### 3.3 Residual risks
- **R1 (high)** – memory budget: without P3 the menu crashes at startup (LocalRoom). With P3 the scene heap, after HeapResident, remains
  still very tight: 5.4 MiB or less, against the 29.8 of vanilla. Other menu panels/actors loaded later (online,
  shop, album) could exhaust it. The minimum free on all pages must be measured.
- **R2 (medium)** – A+0x180 = 8 in the menu reaches all 116 readers. Those listed in §1.3 may have fixed arrays at 4. Today only 3
  have been exercised (dg). Test: a startup with a log of the entries into those functions (first words only) and a static scan of
  their `cmp #4`/`csel lo` before activating P1.
- **R3 (medium)** – with P2 entries 4..7 are "humans" (+0x184 = 8) already in the menu. This affects the rules that count local
  players (buttons, online). It is mitigated with P2', which leaves the entries intact.
- **R4 (low)** – P1 applies to **every** mode 5. With fewer than 8 valid entries the count stays the number of valid entries (type 4 = end),
  so vanilla 1-4P does not change, provided entries 4..7 are not valid from a previous race when the menu is built
  (log 7b17_4p: not valid).
- **R5** – the KartUnit k of 4..7 uses entry k = player k. In sel8 `entry+0x230 = 4..7` [V log]; at menu init it must be verified
  (`rm+0x18c[k]`, `entry+0x230`), otherwise 0x8821c0 sets `sys+0x2d8[k] = -1` (H3 of step7b_loader).

---

## 4. Q4 – A log-only startup (no navigation)
Build with option 8 active **as it is today** (4 slots at init, no crash), plus the log-only trampolines below. Each one does
`Orig` and then logs; it is limited to the first ~200 events.
1. **0x605130** (`f81b0ff9`), heap creation:
   - arguments: size x0, name `*(char**)(x1+8)`, parent x2 (or current heap if 0);
   - `MaxAlloc(parent)` before and after, return x0, LR;
   - log all the cases with size ≥ 1 MiB or size = 0. It serves to find who creates the scene heap `…339e8` and its parent, and to
     confirm that "HeapResident" comes out ≠ NULL with 4 slots.
2. **0x425c70** (`d10103ff`), ctor of the viewer owner:
   - before: `CurHeap()` and `MaxAlloc(CurHeap())`. Is it the same heap as the KartDirector? Margin with respect to 0x6400000;
   - after: `owner+0x50`, `MaxAlloc(owner+0x50)`.
3. **0x8805f4** (`f81d0ffc`), resfile loading:
   - request: path `*(char**)(x0+0x8)` (archive SafeString at params+0x0/+0x8), `params+0x18` heap, `params+0x10` archive
     id;
   - outcome: return; with a NULL return also log `MaxAlloc(heap)` and `MaxAlloc(CurHeap())`.
4. **0x891984** (`a9ba6ffc`):
   - arguments: L, heap x1, `MaxAlloc(heap)` before and after;
   - at the end of the call: `L+0xd38`, LR (0x884bd8 or PrepareLoaders).
5. **0x869a14** (`f81b0ff9`), before and after `Orig`:
   - B (`0x86f7d4()`): `+8`, `+0x180`, `+0x184`;
   - for entries 0..7: `+0x44 +0x50 +0x210..+0x21c +0x224 +0x22c +0x230`;
   - `rm+0x1cc[0..7]`, LR.

   It confirms that it is the one that builds the menu settings and shows the state of entries 4..7 at that moment.
6. **0x7e6e54** (`a9be4ff4`): dst/src, `src.settings+8`, `+0x180` and the A/B pointers (`0x86f7bc()`, `0x86f7d4()`). It confirms "A <- B".
7. A probe 600 frames after entering the menu (MenuFrame):
   - `MaxAlloc(owner+0x50)`, i.e. the margin of HeapResident: it decides P3;
   - `MaxAlloc(CurHeap of the KartDirector)`.

**Decisive test without crash, in the same startup:** in KartDirInitHook, after `Orig`, allocate from the current heap a dummy block of
**0xA40000** (10.25 MiB = the 4 extra slots; vt+0x30 of the heap, alignment 8). Then, in the 0x605130 trampoline:
- if the name is "HeapResident" and the return is NULL: log `HEAPRESIDENT_FAIL`, free the dummy block (free of the same heap through its vtable; the offset is
  to be derived before the build, it is not verified here) and call `Orig` again;
- log the second outcome.

Reading the results:
- `FAIL` at the first attempt, `OK` at the second, no crash: cause (c) confirmed, it is a matter of memory only and not of the state of the
  loaders;
- `OK` already at the first attempt and LocalRoom loaded: (c) disproved, we go back to (b)/(d) using the logs of 0x8805f4.
