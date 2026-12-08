# Step 5 – sub-goal B: raceMgr with 8 locals and input players 4..7 (static plan)

Main 4.0.1 (BID 158C0C73…), offset in the decompressed main `../img/main.bin`; IPS = offset + 0x100.
Static analysis only (2 Nov 2026). Convention: **[VERIFIED]** = read in the disassembly in this session
(addresses cited), **[HYPOTHESIS]** = deduced, **[TO BE VERIFIED AT RUNTIME]** = needs a log in Eden.
Raw data in `step5_data (unpublished data)/`:

| file | content |
|---|---|
| `b_racemgr_layout.asm` | alloc 0x238 (0x8ac370), ctor 0x8689b8, vtable, init 0x868b0c, reset 0x868a80, 0x86b0bc, getter 0x86ebf8/0x86e8e4, slot setter 0x86af68, slot allocator 0x86a7f4 |
| `b_fill_869180.asm` | 0x869180 complete, 0x864fcc, 0x8650e4, 0x8651c4/0x865238, 0x86a594, the 5 fills of +0x17c |
| `b_locals_readers.txt` | all the accesses to raceMgr+0x178..+0x1cb and +0x214..+0x237 found + contexts of the external readers |
| `b_unrolled_racemgr.asm` | functions unrolled over locals 0..3: 0x868f00, 0x868fec, 0x8652f8/0x8653cc, 0x86a998, 0x86aac8, 0x86ac30, 0x86ad18/0x86adec, 0x86a430/0x86a48c, +0x214/+0x224, 0x551b28 |
| `b_pim_sites.asm` | PIM: ctor, vtable, init 0x7c5d88, initPlayers 0xca3e0, G4-G9, 0x7ce168, findFree 0x7c63a0/0x7c5f7c, 0x7c6484, 0x619268, 0x7ce38c, 0x7ce8c4, GamePlayer (vtable, state machine) |
| `b_entry200_readers.txt` | readers of entry+0x200 (GamePlayer*) and NULL handling |
| `b_rmtrack_py.txt`, `b_offscan_py.txt`, `b_ctxr_py.txt` | scripts used (heuristic tracker of raceMgr/entry/PIM registers, offset scan, contexts) |

---

## 0. Summary

1. **Why +0x178 stays 4 with 8 entries** [VERIFIED]: there is no `cmp #4` in the fill nor upstream. The menu
   calls `0x869180(rm, 8, 1, 0)`; for entries k..7 it runs `0x8650e4(e, &0)` → `0x864fcc(e, &type=0)` →
   `gp = 0x86a594(rm, e+0x48)`. 0x86a594 looks for a free GamePlayer **only among indices 0..3** (unrolled) and
   `PIM+0x50` holds only 4 players anyway: for the 5th entry it returns NULL and 0x864fcc **demotes the entry to type 1
   (CPU)** (0x865024 `orr w8,#1` → 0x86502c `str w8,[x19,#0x44]`). The fill counts only `entry+0x44 == 0`
   (0x86963c) ⇒ 4 locals. With 8 human entries the fill without a limit would overflow into +0x18c: today it does not happen
   precisely because 0x86a594 stops at 4.
2. **raceMgr layout** [VERIFIED]: **0x238 B** object (0x8ac370 `mov w0,#0x238`), ctor 0x8689b8.
   `+0x178` n locals, `+0x17c int[4]` local→entry, **`+0x18c` slot→entry: 16 words zeroed by the setter but only 12
   slots used** (allocator 0x86a7f4: slots 0..11; readers 0x8821c0: `cmp x22,#0xc`), `+0x1cc int[12]` local→kart,
   `+0x1fc/+0x1fd` bytes, `+0x200..+0x213` flags (atomic +0x204/+0x208/+0x20c), **`+0x214 int[4]` and `+0x224 int[4]`
   per local index**, ending at 0x238. No free padding.
3. **Recommended strategy: (b) "in-place relocation of the slot map"**: `+0x17c` becomes `int[8]`
   (+0x17c..+0x19b) **without moving it**; the slot→entry map goes from +0x18c to **+0x19c int[12]** (+0x19c..+0x1cb),
   that is exactly in the space that the 5 `memset(+0x17c, 0xff, 0x50)` already cover. Cost: **8 immediate patches +
   1 `cmp` + 1 REPLACE hook (0x86af68) + 1 ctor trampoline**. No allocation changes; all the ~25 direct readers
   `+0x17c[i]` with a loop over `+0x178` become correct by themselves. (a) (side table) leaves those readers
   reading the slot map as if it were local→entry: discarded.
4. **Input players 4..7** (G1-G9 of the step 3 plan): all sites confirmed with original words. Corrections:
   G8 concerns **two** functions with variable index (0x7ce38c, w1 = local index; 0x7ce8c4, w1 = npad) and no others
   (only callers of 0x619268 with variable w2); 0x7c4e50 does not touch the players; creating 8 GamePlayers in 1P is inert
   (same state as players 1..3 in 1P: bound to the "misc" controller, state 0).
5. **0x86a594**: the pseudocode of step4_menu_plan §5.3 must be corrected: the loop is over **all 16 entries with `j !=
   entryId`** (not `j < entryId`) and without a check of `+0x50`. Useful invariant: **type 0 ⇒ entry+0x200 != NULL**
   (0x864fcc), so readers without a NULL check are safe.
6. Order: B1 (slot map) → B2 (PIM at 8) → B3 (0x86a594 at 8: from here +0x178 = 8) → B4 (raceMgr unrolled
   functions). B3 must **not** be activated without B1 (overflow into +0x18c) nor without B2.

---

## 1. raceMgr +0x178 / +0x17c

### 1.1 Chain that produces +0x178 = 4 [VERIFIED]

```
0x4d99bc  0x869180(rm, w1=N, w2=1, w3=0)                       (b_fill_869180.asm)
0x8691a4    0x7e73ec()+0x17c == 1 -> return                     (special mode, not ours)
0x8691bc    w22 = 0x868f00(rm)  (compaction, returns n locals <= 4) ; N<0 -> N = w22 (never: all callers N>=1)
0x869254    for i in [w22, N): 0x8650e4(e[i], &0, 0, 0) ; 0x864b58(e[i], 0)
0x8692c4..  for i in [N, 16): 0x864fcc(e[i], &2)  (assenti) ; 0x8694dc: for i<16 0x865238(e,0); i<N: 0x8651c4(e, slot=i)
0x869604    0x869040(rm)  (+0x22c of the entries, +0x1cc local->kart, clamp 12)
0x86960c    memset(rm+0x17c, 0xff, 0x50) ; +0x178 = 0
0x869634    for each entry: type (+0x44)==0 -> +0x17c[+0x178++] = e+0x48, e+0x4c = local index ; otherwise e+0x4c=-1
            se e+0x230 >= 0 -> +0x18c[e+0x230] = e+0x48
```
`0x8650e4` (0x865110-0x86511c) releases the entry with `0x864fcc(e,&2)` and at the end (0x8651c0) calls again
`0x864fcc(e, type)`. In `0x864fcc` (0x864fd8-0x86502c): type 0 and `e+0x200 == NULL` → `gp = 0x86a594(e+0x38, e+0x48)`
(0x864ffc-0x865004), `e+0x200 = gp`, `0x7ce99c(gp, e+0x208)`; **if gp == NULL the type becomes 1** (0x865024).
`0x86a594` (§3) returns NULL when the player indices 0..3 are already taken ⇒ entries 4..7 become CPUs.

There are no clamps upstream: 0x4d99a8 writes `cfg+0x1fa4 = w21` and passes `w1 = w21` (0x4d99b4). The 10 callers of
0x869180 pass constant N 1/2/4 or w21 (0x4d9588 4, 0x4d99bc N, 0x4d9b84 1, 0x4d9ce0 1, 0x4d9e3c 2, 0x4d9fa4 1,
0x4da10c 2, 0x4f9e6c 4, 0x4fa260 4, 0x868b08 1) [VERIFIED]: **N < 0 never happens**, so the return value of
0x868f00 serves only as the starting index of the loop 0x869254.

### 1.2 Object layout [VERIFIED]

| offset | type | meaning | evidence |
|---|---|---|---|
| alloc | 0x238 B | `0x5faae0(0x238, 8)` + ctor 0x8689b8, saved in sub0+0x800 | 0x8ac370-0x8ac3dc |
| +0x38/+0x40/+0x4c | children list (task) | cap 16 | 0x868b3c-0x868c34 |
| +0x50/+0x54/+0x58 | FixedPtrArray<16> entry, inline buffer +0x60 | `0x5fb28c(rm+0x50,16,rm+0x60)` | 0x8689f0-0x8689fc |
| +0xe8/+0xf0 | PtrArray<16> 0x120 B objects, inline buffer +0xf8 | | 0x868a00-0x868a18 |
| +0x178 | s32 | n locals (0 in the ctor) | 0x868a24 (x19=rm+0xe8 → +0x90) |
| +0x17c..+0x19b | 8 × s32 = -1 in the ctor | **locals 0..3 + first 4 words of the slot map** | 0x868a40-0x868a4c (stur x9 to x19+0x94..+0xac) |
| +0x18c..+0x1c8 | 16 × s32 | slot→entry; setter 0x86af68 zeroes 16, writes `+0x18c[slot]` (0x86b0b4) | 0x86af68-0x86b0b8 |
| +0x1cc..+0x1fb | 12 × s32 | local→kart (0x86e8e4 `cmp #0xb`; 0x869040 clamp 12) | 0x86e8f4, 0x869108-0x86916c |
| +0x1fc / +0x1fd | u8 | flags (0 / 1 in the ctor); +0x1fd = "rebind by index" (0x86aeb8) | 0x868a28-0x868a2c |
| +0x200..+0x213 | | +0x204/+0x208 atomic flags read by 0x86b0bc; +0x20c written atomically by 0x862008 | 0x86b0cc, 0x86b164, 0x862008 |
| +0x214..+0x223 | 4 × s32 | per-local option (getter 0x425888 clamp >3 → 0, setter 0x4258c8, 0x8653cc → gp+0x37c/+0x6e4) | 0x4258a0, 0x865444 |
| +0x224..+0x233 | 4 × s32 | per-local option with toggle (0x119790/0x1197c0 `cmp #3`) | 0x11979c, 0x1197cc |
| +0x234..+0x237 | 4 B | not written by the ctor (the last `str xzr` covers +0x22c..+0x233) | 0x868a50/0x868a5c |

vtable ([0x130fe10]+0x10 = 0x12cf8a8): vt+0x28 = 0x868a80 (reset → `0x869180(rm,1,0,0)`), vt+0x70 = 0x868b0c (creates the
16 entries of 0x2b0 B, ctor 0x86459c, `e+0x28 = rm`), **vt+0x90 = 0x86b0bc** (flag +0x204 → 0x86adec, +0x208 → 0x86ad18),
vt+0x98 = 0x86b198 (`ret`).

Note STRUCTS/step1: the ctor "0x7eae0" cited in step 1 for +0x1cc is actually 0x07eaa4, **another class**
(base ctor 0x0797bc, vtable 0x12fb2a0, float fields): raceMgr+0x1cc is set to -1 by 0x869040, not by a ctor.

### 1.3 All the accesses to +0x178, +0x17c..+0x188 and +0x18c [VERIFIED]

Method: heuristic register tracker (`b_rmtrack_py.txt`: return value of `bl 0x8ace28`, methods with
x0 = raceMgr, mov/add/csel propagation, entry = `[rm+0x58][i]`) + offset scan in the functions that
call 0x8ace28 or in 0x864000-0x870000 (`b_offscan_py.txt`). Complete list in `b_locals_readers.txt`.

**Writers**: the 5 fills (memset 0x50 + loop): 0x868db8/0x868e00/0x868e30, 0x868e6c/0x868eb4/0x868ee4,
0x86960c/0x869654/0x869684, 0x869974/0x8699bc/0x8699ec, 0x86b8c8/0x86b910/0x86b940; ctor 0x868a40-0x868a4c;
slot setter 0x86af68 (+0x18c..+0x1c8) and 0x86b0b4.

**Readers of +0x178** (11 outside the fills):

| site | use | with 8 locals |
|---|---|---|
| 0x388d0c | telemetry (play report) | value 8 in the report |
| 0x38d3e0/0x38d3f8 | telemetry: "is entry x21 a local?" loop i<+0x178 over +0x17c[i] | OK with (b) |
| 0x420d6c | `>= 2` → 0x86593c | unchanged |
| 0x420eb4, 0x7c904c | `== 1` (0x7c9084 SetNpadHandheldActivationMode) | unchanged |
| 0x88538 | `== 3` → mode 3, otherwise 4 | 8 → "4" branch |
| 0x501ef8/0x501f14 | loop over +0x17c[i]: minimum of entry+0x58[...]+8 | OK with (b) |
| 0x50e190/0x50e1b4, then 0x50e2c4 | loop: best local, then +0x17c[w19] | OK with (b) |
| 0x53b018/0x53b03c, then 0x53b0cc | same | OK with (b) |
| 0x551b6c/0x551b90 | loop over +0x178 but per-local array **u64[4] at x19+0x10 with clamp `cmp x21,#4; csel → 0`** (0x551bc4, 0x551bec, 0x551c0c) | **locals 4..7 overwrite index 0** (in memory, not out of bounds): race page, step 6 |

**Readers of +0x17c..+0x188 at fixed index (unrolled to 4: they see only locals 0..3)**:
0x3858fc, 0x386e80, 0x387234, 0x38c31c (telemetry, only +0x17c = local 0); 0x50f288-0x50f2f4; 0x518a38/0x518a60;
0x534e10-0x534ed0; 0x541b50-0x541bc8; 0x543ce0, 0x543f6c (local 0); 0x868f14-0x868f80 (compaction, §1.5);
0x869704 (local 0); 0x86a48c-0x86a54c; 0x86a9bc-0x86aa70; 0x86aae0; 0x86ad28-0x86adac; 0x86ae00-0x86ae8c.
**Indexed by variable**: 0x4236dc (w22 = argument), 0x86a450 (index from 0x86a48c), 0x86ec20 (getter 0x86ebf8),
0x551d28 (loop `cmp x26,#4` at 0x551d60), 0x552210, 0x553024, 0x5532e0, 0x553660, 0x553c2c (race pages: computed
index, loops up to 4 in the same functions [HYPOTHESIS: step 6 HUD]); 0x86ab60 / 0x86ac68 (loops of 4, §1.5).

**Callers of 0x86ebf8** (12, all UI pads, already blocked by `cmp #3` before the call): 0x8be050, 0x8be080,
0x8be0d4, 0x8be140, 0x8be1b4, 0x8be264, 0x8be304, 0x8be390, 0x8be408, 0x8be6c4, 0x8be79c, 0x8beb98.

**Readers of +0x18c (slot map)**: only 0x88236c and 0x882408 (functions 0x8821c0/0x8823e0: loop over slots
0..11, `cmp x22,#0xc` at 0x8823d4) besides the setter 0x86af68. No other access to +0x190..+0x1c8 on raceMgr
(the other `[x,#0x190]` of the scan are system+0x190 or settings).

### 1.4 The two strategies

**(a) side table + REPLACE 0x86ebf8 + repair of +0x18c** (step4_menu_plan §5.1): the fill
keeps writing +0x17c[4..7] inside +0x18c[0..3] and +0x178 = 8; all the direct readers with a loop over +0x178
(0x38d3f8, 0x501f14, 0x50e1b4, 0x53b03c, 0x551b90) would read for i ≥ 4 the repaired slot map (= entries of
slots 0..3 = locals 0..3 duplicated); 0x86a998/0x86ad18/0x86adec would have to be rewritten on the table anyway; the
repair must be done after each of the 5 fills. **Discarded**.

**(b) relocation** – variants:
- (b1) move +0x17c[8] to the end of an enlarged object (0x238 → 0x258): ~45 sites to re-patch + the 5 memsets
  would no longer cover the array. Discarded.
- **(b2) RECOMMENDED: +0x17c stays where it is and becomes int[8]; the slot map goes from +0x18c to +0x19c as int[12].**
  The slots are 0..11 by construction (0x86a7f4 marks a `byte[12]` on the stack and returns 0..11 or -1; the slot
  written by 0x8651c4 is `i < N ≤ 8`), so int[12] is enough and ends at +0x1cb, before +0x1cc (local→kart).
  The 5 memset 0x50 already cover +0x17c..+0x1cb = locals[8] + slots[12]. No change to the object size.

### 1.5 Patches and hooks for (b2) [VERIFIED: words read in the main]

| # | offset | original | new | notes |
|---|---|---|---|---|
| B1a | 0x868e30 | `b9018d8b` str w11,[x12,#0x18c] | `b9019d8b` str w11,[x12,#0x19c] | fill 1 |
| B1b | 0x868ee4 | `b9018d8b` | `b9019d8b` | fill 2 |
| B1c | 0x869684 | `b9018d8b` | `b9019d8b` | fill 3 (0x869180) |
| B1d | 0x8699ec | `b9018d8b` | `b9019d8b` | fill 4 (0x869760) |
| B1e | 0x86b940 | `b9018d8b` | `b9019d8b` | fill 5 (0x86b19c) |
| B1f | 0x86b0b4 | `b9018d01` str w1,[x8,#0x18c] | `b9019d01` | tail of the setter (redundant if B1h is REPLACE; patch it anyway) |
| B1g | 0x88236c | `b9818d1a` ldrsw x26,[x8,#0x18c] | `b9819d1a` | slot reader 0..11 |
| B1g' | 0x882408 | `b9818d15` ldrsw x21,[x8,#0x18c] | `b9819d15` | slot reader 0..11 |
| B1i | 0x86ec08 | `71000e7f` cmp w19,#3 | `71001e7f` cmp w19,#7 | local→entry getter at 8 (inert as long as the UI pads do `cmp #3`, sub-goal A) |

The new words are `STR/LDRSW (imm)` with imm12 = 0x19c/4 = 0x67 (same registers).

**B1h – REPLACE 0x86af68** `void(rm, int id, int slot)` (first word `b9418c08`): the original zeroes the 16 words
+0x18c..+0x1c8 equal to `id` and then, if `slot != -1`, writes `+0x18c[slot] = id` (0x86b0a8-0x86b0b4). With the map
moved, the last 4 words would fall on +0x1cc..+0x1d8 (local→kart): it must be replaced.
```cpp
HOOK_DEFINE_REPLACE(SlotSetHook) {                       /* 0x86af68 */
    static void Callback(uint8_t* rm, int32_t id, int32_t slot) {
        int32_t* s = (int32_t*)(rm + 0x19c);             /* slot -> entry, 12 voci */
        for (int i = 0; i < 12; i++) if (s[i] == id) s[i] = -1;
        if (slot != -1) {
            if (slot >= 0 && slot < 12) s[slot] = id;
            else Logging.Log("[mk8dx-8p] B: slot %d out of 0..11 (id %d)", slot, id);
        }
    }
};
```
**B1j – trampoline on the ctor 0x8689b8** (after `Orig`): `memset(rm + 0x19c, 0xff, 0x30)`. The original ctor sets
-1 on +0x17c..+0x19b (now: locals 0..7) but not on +0x19c..+0x1cb (as it already did not on +0x1a0..+0x1cb); the
first `0x869180` (vt+0x28 → 0x868a80) zeroes everything anyway. Prudence, zero cost.

**B1k – 0x868f00 (compaction, unrolled over +0x17c..+0x188)**: called from 0x8691bc (always, arg2=1 in the menu) and
from 0x8698a0 (0x869760, results). The return value serves as the starting index in 0x869180 (0x869254: the
entries [return, N) are **recreated** with 0x8650e4); with the return stuck at 4, re-entering the menu with 8 locals the
entries 4..7 would be recreated every time and the holes among 4..7 would not be compacted. REPLACE (first word
`f81d0ff5`), same logic extended to 8:
```cpp
HOOK_DEFINE_REPLACE(CompactLocalsHook) {                 /* 0x868f00 */
    static int Callback(uint8_t* rm) {
        auto swap = mk8dx::Fn<void (*)(uint8_t*, int, int)>(0x868cfc);   /* (rm, a, b): scambia e riempie */
        int k = 0;
        for (int i = 0; i < 8; i++) {
            int32_t id = ((int32_t*)(rm + 0x17c))[i];      /* rileggere: 0x868cfc riscrive l'array */
            if (id < 0) continue;
            if (id != k) swap(rm, k, id);
            k++;
        }
        for (int j = 0; j < 16; j++) {
            if ((uint32_t)j >= *(uint32_t*)(rm + 0x50)) continue;
            uint8_t* e = ((uint8_t**)*(uintptr_t*)(rm + 0x58))[j];
            if (e && (uint32_t)*(int32_t*)(e + 0x4c) <= 7) mk8dx::Fn<void (*)(uint8_t*)>(0x8653cc)(e);
        }
        return k;
    }
};
```
(equivalent to the original for ≤ 4 locals: 0x868f14-0x868f9c does `id>=0 && id!=k → 0x868cfc(rm,k,id); k++`, and
0x868fa0-0x868fd4 calls 0x8653cc for `e+0x4c <= 3`.)

**B1l – same thresholds elsewhere**: `cmp w8,#3` → `#7` (`71000d1f` → `71001d1f`) at **0x86901c** (0x868fec, from 0x4d8d54)
and **0x86b970** (tail of 0x86b19c). 0x8653cc for a local 4..7 reads `+0x214[e+0x4c]` with clamp `cmp #3` (0x865444)
→ value 0: harmless (§2).

**Other functions unrolled over the locals** (B4, after B2/B3; details and pseudocode in §5):
0x86a998 (rebind by local index), 0x86ad18 / 0x86adec (gp+0x76d), 0x86aac8 (`cmp x20,#4` at 0x86ac14), 0x86ac30
(`cmp x20,#0x10` at 0x86acdc), 0x86a48c (gp+0x73c == 0xb).

---

## 2. raceMgr +0x214 (0x8653cc, `cmp #3` at 0x865444) [VERIFIED]

- `+0x214 int[4]` (+0x214..+0x223), immediately followed by `+0x224 int[4]` (+0x224..+0x233); the ctor zeroes +0x214..+0x233
  (0x868a30-0x868a70, x19 = rm+0xe8: `+0x12c..+0x14b`). After that only +0x234..+0x237 remain: **no space to
  extend them in place**.
- Accesses to +0x214: getter **0x425888(i)** (`cmp w20,#3; b.hi → 0`, 0x4258a0), setter **0x4258c8(i, &v)** (`cmp
  w20,#4; csel → index 0`, 0x4258e8), 0x425928 (loop over cfg+0x1fa4 with the same clamp, 0x4259c8), 0x387f40
  (telemetry, local 0), 0x8652f8/0x8653cc (`cmp w8,#3` at 0x865384/0x865444 → gp+0x37c and gp+0x6e4).
  Callers of the setter: 0x4abf1c/0x4abf40/0x4abf64/0x4abf88 with `w0` = 0,1,2,3 constants (0x4abf18, 0x4abf38, 0x4abf5c,
  0x4abf80): **no write with index ≥ 4** ⇒ no corruption of index 0.
  Getter: 0x43a014.. (constants), 0x4abd30.., 0x4e5f98/0x4e67e0/0x4e7d3c/0x51ba68 (`w0 = 0`), 0x51c690 (`[x19+0xc8]`),
  0x4443f4 (w20).
- +0x224: 0x119790/0x11979c (read, `cmp w20,#3`) and 0x1197c0/0x1197cc (write of the toggle `eor #1`).
- Meaning [HYPOTHESIS]: options per local player (pause/selection: smart steering, auto-accelerate or
  similar); value 0 = default, which is also what the game returns for indices > 3.

**Proposal for B: do not extend**. With B1l locals 4..7 go through 0x8653cc and receive 0 (gp+0x37c = gp+0x6e4 = 0),
i.e. the default value; the setter never receives indices ≥ 4. If later (step 6, pause menu for 8) it were needed,
the way is to enlarge the allocation (0x8ac370 `52804700` mov w0,#0x238 → `52804b00` mov w0,#0x258) and move
+0x214[8] to +0x238 and +0x224[8] to +0x258… (0x258 + 0x20): ~12 sites (0x4258a0/0x4258ac, 0x4258e8/0x4258f4,
0x4259c8/0x4259d4, 0x865384/0x865390, 0x865444/0x865450, 0x119790/0x11979c, 0x1197c0/0x1197cc) – postponed.

---

## 3. 0x86a594 – GamePlayer assignment [VERIFIED, fully disassembled in b_fill_869180.asm]

```
0x86a594(rm x0, entryId w1):
  for k in 0..3 (4 cicli srotolati 0x86a59c / 0x86a5d8 / 0x86a618 / 0x86a658):
     used[k] = exists j in 0..15, j != entryId, with gp = [rm+0x58][j]+0x200 != NULL e gp+0x768 == k
              (no check on j < rm+0x50 nor on NULL entry: the 16 entries always exist, vt+0x70 0x868b0c)
  k = first unused index (0x86a6a0-0x86a6d8), if all used -> NULL (0x86a6ac cbnz w8 -> 0x86a6f8)
  pim = 0x8ace0c(); return (k < pim+0x50) ? pim+0x58[k] : NULL      (0x86a6dc-0x86a6f8)
```
Single caller: 0x865004 in 0x864fcc (type 0 with e+0x200 == NULL). 0x864fcc is called from 17 sites (0x4a8b64,
0x8647bc, 0x864874, 0x86511c, 0x8651c0, 0x8651dc, 0x865c20, 0x869494, 0x8694b8, 0x869870, 0x869904, 0x869944,
0x869f4c, 0x86a154, 0x86a1d8, 0x86a358, 0x86b8b4), but 0x86a594 is reached only when type 0 is requested:
in the menu from the `0x8650e4(e,&0)` of 0x869180 (entries [k, N)) and from 0x8651c4 (puts back the current type).

Check of the pseudocode of step4_menu_plan §5.3: field +0x768 = player index [VERIFIED: 0x7cdfac
`str w1,[x0,#0x768]`, called with 0..3 from 0xca508/0xca584/0xca600/0xca67c]; PIM+0x58 = buffer of the
FixedPtrArray [VERIFIED: 0x86a6ec]. **Error**: the inner loop is not `j < entryId` but `j != entryId` over 16.

**B3 – REPLACE 0x86a594** (first word `aa1f03e9`):
```cpp
HOOK_DEFINE_REPLACE(AssignGamePlayerHook) {               /* 0x86a594(rm, entryId) */
    static void* Callback(uint8_t* rm, uint32_t entryId) {
        uint8_t* pim = mk8dx::Fn<uint8_t* (*)()>(0x8ace0c)();
        uint32_t pc = *(uint32_t*)(pim + 0x50); void** pl = *(void***)(pim + 0x58);
        uint8_t** e = *(uint8_t***)(rm + 0x58);
        for (uint32_t k = 0; k < 8; k++) {
            bool used = false;
            for (uint32_t j = 0; j < 16 && !used; j++) {
                if (j == entryId || !e[j]) continue;
                uint8_t* gp = *(uint8_t**)(e[j] + 0x200);
                used = gp && *(int32_t*)(gp + 0x768) == (int32_t)k;
            }
            if (!used) return k < pc ? pl[k] : nullptr;      /* like the original: first free, NULL if beyond the count */
        }
        return nullptr;
    }
};
```
With a PIM of 4 players the result is identical to the original; with a PIM of 8 and ≤ 4 locals as well (first free index).

**Readers of entry+0x200 and gp == NULL** (`b_entry200_readers.txt`, 54 sites): all the external readers check
NULL (`cbz`): 0x387f28, 0x423700, 0x86eafc (→ -1), 0x875120, 0x8752f8, 0x876358, 0x877934, 0x8697b4, 0x865a30,
0x865a8c, UI pad 0x8be100, 0x8be16c, 0x8be1e0, 0x8be290, 0x8be330, 0x8be3bc, 0x8be434, 0x8be6f0, 0x8be7c8,
0x8bebc4, raceMgr 0x86a4b0-0x86a570, 0x86a5ac.., 0x86a7b0, 0x86ac80, 0x864fec, 0x865044, 0x86506c, 0x86531c,
0x8653e0, 0x8646e8, 0x864700. Without a check: 0x864730/0x864748/0x864764 (0x8646bc: only if `e+0x44 == 0` and
`e+0x40 ∈ {1,2,3}`), 0x865a58 (after the `cbz` of 0x865a34), 0x86ab04 (local 0), 0x86aca4/0x86acc8 (after `cbz` at
0x86ac80), 0x8649f0 (copy in the swap). **Invariant [VERIFIED]: type 0 ⇒ gp != NULL** (0x864fcc demotes to
type 1), so the paths without a check are safe even with locals 4..7, provided that B3 never returns an
invalid pointer (with the PIM count as the limit: true).

With the demoted entry (today): entries 4..7 are CPUs (type 1), `e+0x4c = -1`, +0x178 = 4: this is exactly the state
observed in step 4.

---

## 4. Input players 4..7 (G1-G9) [VERIFIED]

### 4.1 Initialisation sequence
*(excerpt of the game's disassembly removed)*
Order confirmed by the step 3 log (`eden_log_3b_ctrl8.txt`: "controller list 10/12" before "PIM tables 16
entries"): **0xca3e0 runs after 0x7c53ec**.

### 4.2 Sites

| # | site | original word | status | proposal |
|---|---|---|---|---|
| G1 | PIM+0x50 FixedPtrArray<4>: ctor 0x7c4dc4 `0x5fb28c(pim+0x50, 4, pim+0x60)` (0x7c4df4-0x7c4e08); +0x80 byte right after the buffer (0x7c5330, 0xca718, 0xca7bc, 0x7c63bc) | – | confirmed | in the G3 trampoline: `static void* pl8[8]`, copy of the 4 ptrs, `PIM+0x58 = pl8`, `PIM+0x54 = 8` |
| G2 | 0xca3fc `mov w0,#0x28` / 0xca410 `mov w8,#5` | `52800500` / `528000a8` | confirmed | `52800900` (0x48) / `52800128` (9) |
| G3 | GamePlayer creation (0xca4b0-0xca52c, ×4) | – | confirmed | trampoline 0xca3e0 (first word `f81d0ff5`), after `Orig` |
| G4 | 0x7c5340(pim, bit, set) (from 0x535304, 0x535d8c, 0x7e4fcc); 0x7c6218 (from 0x861e54); 0x7c62bc (from 0x86b13c) | `f9402c09` / `f9402c08` / `f9402c08` | players 0..3 without count | trampolines, after `Orig` same operation on 4..count-1 |
| G5 | 0x7c5044(pim, w1, int* x2) (from 0x8aba58) | `f81e0ff3` | confirmed | trampoline after `Orig` |
| G6 | 0x7c60c0(pim, w1) (from 0xcb698, 0xcb808) | `a9be4ff4` | confirmed | trampoline |
| G7 | 0x7c5794 (0x7ce168 on 0..3) / 0x7c58d0 (0x7ce2fc on 0..3, then 5× ControllerMgr vt+0xb0 at 0x7c5a00-0x7c5a54) | `f81e0ff3` / `f81e0ff3` | confirmed (PimReset2/PimReset1 hooks already present) | after `Orig`: same call on 4..count-1 |
| G8 | 0x7ce38c (w1 = local index, `mov w20,w1` 0x7ce3b0; variable order at 0x7ce47c, 0x7ce5a0, 0x7ce630, 0x7ce740; constant order 4 = handheld at 0x7ce3f0, 0x7ce514, 0x7ce6d8, 0x7ce7ec) and 0x7ce8c4 (w1 → 0x7ce8f0) | `a9ba6ffc` / `f81d0ff5` | **only these two** (the other 19 callers of 0x619268 have constant w2) | trampolines: `if (4 <= w1 && w1 < 8) w1++` |
| G9 | 0xca878 (+0x180 = 0x01010101), 0xca03c (+0x184..+0x187 = orders 0..3 connected, only with handheld active) | – | confirmed | do not touch |

`getControllerByOrder` 0x619268(mgr, id, n): n-th controller with `+0x138 == id` in list order
[VERIFIED 0x619278-0x619298]. With H1 the order 0x11 is: 0..3 = npad 0..3, **4 = handheld**, 5..8 = npad 4..7 ⇒ for
local index/npad 4..7 the order +1 is needed. Without G8, local 4 would be bound to the **handheld** and locals 5..7
to npad 4..6. In 0x7ce8c4 w1 comes from 0x7c6484 (npad of the swapped controller, `cmp #8` at 0x7c64d4/0x7c64dc:
never the handheld) ⇒ the same remapping applies.

### 4.3 Pseudocode (main.cpp style)
```cpp
namespace pim8 {
    static void* pl[8];
    inline uint8_t* Pim() { return mk8dx::Fn<uint8_t* (*)()>(0x8ace0c)(); }
    inline int Count(uint8_t* p) { return *(int32_t*)(p + 0x50); }
    inline uint8_t* Player(uint8_t* p, int i) { return ((uint8_t**)*(uintptr_t*)(p + 0x58))[i]; }
}
HOOK_DEFINE_TRAMPOLINE(InitPlayersHook) {                     /* 0xca3e0 (PIM vt+0xc8) */
    static void Callback(uint8_t* pim) {
        Orig(pim);
        int n = *(int32_t*)(pim + 0x50);
        for (int i = 0; i < n && i < 8; i++) pim8::pl[i] = pim8::Player(pim, i);
        *(void***)(pim + 0x58) = pim8::pl; *(int32_t*)(pim + 0x54) = 8;           /* G1 */
        for (int idx = n; idx < 8; idx++) {                                         /* G3: come 0xca4b0-0xca52c */
            uint8_t* p = mk8dx::Fn<uint8_t* (*)(size_t, int)>(0x5faae0)(0x7b8, 8);
            if (!p) { Logging.Log("[mk8dx-8p] B: GamePlayer %d alloc failed", idx); break; }
            mk8dx::Fn<void (*)(void*)>(0xcb5b4)(p);
            *(uint8_t**)(p + 0x28) = pim; *(uintptr_t*)(p + 0x30) = *(uintptr_t*)(pim + 0x30);
            int32_t& cnt = *(int32_t*)(pim + 0x4c);                                 /* child list +0x38/+0x40 (G2: cap 9) */
            void** buf = *(void***)(pim + 0x40);
            void** slot = (*(int32_t*)(pim + 0x38) > cnt) ? &buf[cnt] : &buf[0];
            if (!*slot) { *slot = p; cnt++; } else Logging.Log("[mk8dx-8p] B: PIM children list full (%d)", cnt);
            mk8dx::Fn<void (*)(void*, int)>(0x7cdfac)(p, idx);                     /* +0x768 = idx */
            int32_t& c = *(int32_t*)(pim + 0x50);
            if (c < *(int32_t*)(pim + 0x54)) pim8::pl[c++] = p;
        }
        Logging.Log("[mk8dx-8p] B: PIM players %d/%d, children %d/%d", *(int32_t*)(pim + 0x50), *(int32_t*)(pim + 0x54),
                    *(int32_t*)(pim + 0x4c), *(int32_t*)(pim + 0x38));
    }
};
/* G4 */
HOOK_DEFINE_TRAMPOLINE(PimBitHook) {                          /* 0x7c5340(pim, bit, set) */
    static void Callback(uint8_t* pim, uint32_t bit, uint32_t set) {
        Orig(pim, bit, set);
        for (int i = 4; i < pim8::Count(pim); i++) { uint32_t& f = *(uint32_t*)(pim8::Player(pim, i) + 0x270);
            f = (set & 1) ? (f | (1u << bit)) : (f & ~(1u << bit)); }
    }
};
HOOK_DEFINE_TRAMPOLINE(PimSet8Hook) {                         /* 0x7c6218: |= 8 on +0x270 and +0x610 */
    static void Callback(uint8_t* pim) { Orig(pim);
        for (int i = 4; i < pim8::Count(pim); i++) { uint8_t* p = pim8::Player(pim, i);
            *(uint32_t*)(p + 0x270) |= 8; *(uint32_t*)(p + 0x610) |= 8; } }
};
HOOK_DEFINE_TRAMPOLINE(PimClr8Hook) {                         /* 0x7c62bc: &= ~8 */
    static void Callback(uint8_t* pim) { Orig(pim);
        for (int i = 4; i < pim8::Count(pim); i++) { uint8_t* p = pim8::Player(pim, i);
            *(uint32_t*)(p + 0x270) &= ~8u; *(uint32_t*)(p + 0x610) &= ~8u; } }
};
/* G5 – replica of 0x7c5050-0x7c532c for i >= 4 */
HOOK_DEFINE_TRAMPOLINE(PimFlagsHook) {                        /* 0x7c5044(pim, bool w1, int* x2) */
    static void Callback(uint8_t* pim, uint32_t w1, int32_t* x2) {
        Orig(pim, w1, x2);
        bool b0 = ((uint32_t)(*x2 - 7) < 2) || !(w1 & 1);
        uint8_t v = 0;
        if (w1 & 1) v = *(uint8_t*)(mk8dx::Fn<uint8_t* (*)()>(0x86f7bc)() + 0x26);   /* settingsA+0x26 */
        for (int i = 4; i < pim8::Count(pim); i++) {
            uint8_t* p = pim8::Player(pim, i); uint32_t& f = *(uint32_t*)(p + 0x270);
            f = b0 ? (f | 1) : (f & ~1u); f &= ~6u;
            mk8dx::Fn<void (*)(void*)>(0x7ce140)(p);
            p[0x39b] = v; p[0x275] = v;
        }
    }
};
/* G6 */
HOOK_DEFINE_TRAMPOLINE(PimOrderHook) {                        /* 0x7c60c0(pim, w1) -> bool */
    static bool Callback(uint8_t* pim, int32_t w1) {
        bool r = Orig(pim, w1);
        if (!r || w1 < 0) return r;
        for (int i = 4; i < pim8::Count(pim); i++) {
            uint8_t* p = pim8::Player(pim, i);
            bool waiting = (*(bool (**)(void*))(*(uintptr_t*)p + 0x90))(p);        /* 0xcc3ec: state == 1 */
            int32_t o = *(int32_t*)(p + 0x778);
            if (waiting && o != -1 && o < w1) return false;
        }
        return r;
    }
};
/* G7: appended to the existing PimReset2Hook (0x7c5794) / PimReset1Hook (0x7c58d0), after Orig */
    for (int i = 4; i < pim8::Count(pim); i++) if (uint8_t* p = pim8::Player(pim, i)) mk8dx::Fn<void (*)(void*)>(0x7ce168 /* o 0x7ce2fc */)(p);
/* G8 */
HOOK_DEFINE_TRAMPOLINE(BindByLocalHook) {                     /* 0x7ce38c(gp, idx, a, b, c) */
    static void Callback(void* gp, int32_t idx, uint32_t a, uint32_t b, uint32_t c) { Orig(gp, (idx >= 4 && idx < 8) ? idx + 1 : idx, a, b, c); }
};
HOOK_DEFINE_TRAMPOLINE(BindByOrderHook) {                     /* 0x7ce8c4(gp, n, x2) */
    static void Callback(void* gp, int32_t n, void* x2) { Orig(gp, (n >= 4 && n < 8) ? n + 1 : n, x2); }
};
```
G8 must be installed **only if H1 created the 4 controllers** (list = 10); otherwise order 5..8 does not exist and +1
would make things worse.

### 4.4 Inline buffer +0x60 [VERIFIED]
No direct access to PIM+0x60..+0x7f as players: the tracker (`PIM` from 0x8ace0c) finds only +0x50 (16
sites) and +0x58 (65 sites, all `ldr x8,[pim,#0x58]` → element); the scan of 0x7c4dc4-0x7c6a34 and 0xc9f00-0xcb5b4
finds `#0x60]`/`#0x68]`/`#0x70]`/`#0x78]` only as vtable or NpadDevice slot (0xcaa18, 0xcab74) and stack frame, and
`+0x80` as a "disabled" byte (0xca718, 0xca7bc, 0x7c63bc, 0x7c5330). After G1 the inline buffer stays with 4
obsolete pointers never read. 0x386480 reads only `[+0x58][0]` (player 0). The PIM is not destroyed during the
game [HYPOTHESIS]: if it were, the FixedPtrArray does not free the buffer (it was inline).

### 4.5 8 GamePlayers always (even in 1P): inert [VERIFIED static]
- 0x7c4e50 (base per-frame, called by 0xca050) touches only the per-position tables 0..6 and the +0x138 entries
  (0x7c5008-0x7c5030): no players. 0xca03c touches only the controllers of order 0..4 and +0x184..+0x187.
- GamePlayer (vtable 0x11b8c50): per-frame vt+0x30 = **0xcb608**, state machine on +0x78c (table 0xf23128:
  0→0xcb640, 1→0xcb67c, 2→0xcb6dc, 3→0xcb738, 4→0xcb7dc, 5→end, 6→0xcb7f0, 7→0xcb854, 8→0xcb8a4). State 0:
  becomes 1 only if `+0x744 != 0` or `+0x774 != 0` (0xcb640-0xcb674). At creation `0x7cdfac` sets +0x744 = 0 and
  calls vt+0x70 = 0xcbf64 → `0x7ce0e8` (+0x774 = 0, +0x778 = -1, +0x76d = 1) + `0x7ce168` (reattach to misc) and
  state +0x78c = 0; +0x774 is set to 1 only by 0x865a14 (reconnection request of an **entry**, which players 4..7 do not have in 1P).
  Common tail 0xcbc40: `0x7c86c0(p+0x38)` and `0x7cdfcc` → 0x7cdfd0: if `+0x760 == NULL` or `+0x770 == PIM+0xb0`
  (misc controller) it goes to the "no input" branch (0x7cdfe4-0x7cdffc).
- The reattach 0x7ce168 (G7) binds each player to the controller at position `PIM+0xb0` = **misc** (0x7c6550):
  it is the state in which players 1..3 are today in 1P. "Ready" (vt+0x80 = 0xcc3b0) = state ∉ {0,1}.
- findFreeController 0x7c63a0 (generic over the whole list, 0x7c63f4-0x7c6468) is called by the GamePlayers only
  in states 1/6/8 (0xcb6d8→0xcbb88, 0xcb838, 0xcb95c): players 4..7 in state 0 do not take controllers.
- The extended 0x86a594 always returns the first free index: in 1-4P the indices 4..7 are never assigned.
- Cost: 4 × 0x7b8 B of heap and 4 more calls to 0xcb608 per frame [HYPOTHESIS: the children of the +0x38 list are
  updated by the task framework; to be confirmed with the log of §6].

---

## 5. Link GamePlayer 4..7 ↔ NpadController npad 4..7 (positions 6..9)

### 5.1 Mechanisms [VERIFIED]
1. **By local index** (deterministic): `0x86a998(rm, a, b)` (single caller 0x86aecc in 0x86adec, only if
   `rm+0x1fd`): `0x7c58d0` (PIM reset: all to misc) then, for the unrolled locals 0..3,
   `0x8652f8(entry, i, a, b, 0)` → `0x7ce38c(gp, i, …)` → `getControllerByOrder(0x11, i)` → vt+0xc0 (0xcc0a8 →
   0xcbec4 assigns; NULL → vt+0x70 reset). `rm+0x1fd` is written by the title screen (0x4d744c in 0x4d71c8,
   "SE_SYS_DECIDE_TITLE", followed by 0x86aac8) and zeroed by 0x4d6ba0. 0x86adec is called by 0x86b0bc
   (raceMgr vt+0x90) when the atomic flag `rm+0x204` is 1; it first sets gp+0x76d = 1 for locals 0..3
   (0x8654a0). 0x86ad18 (flag +0x208) puts it back to 0 (0x865494).
2. **Swap from the title**: 0x86aac8 (from 0x4d7454): `0x7c6484` swaps the npad assignment of local 0 with that
   of the pad that pressed (nn::hid::SwapNpadAssignment, excluding npad 8), `0x7c5794` (reattach), then for i < 4
   (`cmp x20,#4` at 0x86ac14) `0x86548c → 0x7ce8c4(gp, order)` or `0x8652f8(e, i, 1, 0, 0)`.
3. **Free reconnection**: 0x865a14(entry, w1) (from 0x86a930, 0x8be35c) sets gp+0x774 = 1, +0x778 =
   local index → state 1 → `0x7c60c0` (G6: precedence by local index) → `0x7c63a0` (first free controller in
   the whole list with the mask key) → vt+0xe8 0xcab98 assigns.

### 5.2 Applet take_over / left_justify
After `0x49ea60(N, N, 1, 0)` Eden connects pads 0..N-1 to npad 0..N-1 (step 3 §3). The NpadControllers in positions
0..3 and 6..9 become connected; no GamePlayer changes by itself: one of the three mechanisms above is needed.
**Who raises `rm+0x204` was not found statically** (no write `#0x204` on raceMgr outside 0x86b0bc; the
only atomic writer found is 0x862008 on `rm+0x20c`, from 0x4da8d8) → [TO BE VERIFIED AT RUNTIME]. If after
the applet 0x86a998 is not called, players 4..7 bind only with mechanism 3 (pressing a key),
which with G6 and the generic findFreeController works for 8.

### 5.3 B4 – extensions of the unrolled functions (after B1-B3)
```cpp
HOOK_DEFINE_TRAMPOLINE(RebindByIndexHook) {                   /* 0x86a998(rm, a, b) */
    static void Callback(uint8_t* rm, uint32_t a, uint32_t b) {
        Orig(rm, a, b);                                         /* PIM reset (with G7 also 4..7) + locals 0..3 */
        for (int l = 4; l < 8; l++) {
            int32_t id = ((int32_t*)(rm + 0x17c))[l];
            if (id < 0 || (uint32_t)id >= *(uint32_t*)(rm + 0x50)) continue;   /* l'originale passerebbe NULL */
            uint8_t* e = ((uint8_t**)*(uintptr_t*)(rm + 0x58))[id];
            if (e && *(void**)(e + 0x200)) mk8dx::Fn<void (*)(void*, int, uint32_t, uint32_t, uint32_t)>(0x8652f8)(e, l, a & 1, b & 1, 0);
        }
    }
};
/* 0x86adec(rm, a, b) BEFORE Orig and 0x86ad18(rm) (before or after): gp+0x76d = 1 / 0 for locals 4..7 */
    for (int l = 4; l < 8; l++) if (uint8_t* e = Entry(rm, l)) mk8dx::Fn<void (*)(void*)>(0x8654a0 /* 0x865494 */)(e);
```
| # | offset | original | new | effect |
|---|---|---|---|---|
| B4a | 0x86ac14 | `f100129f` cmp x20,#4 | `f100229f` cmp x20,#8 | 0x86aac8: rebinds also locals 4..7 (array +0x17c read via x21 = rm+0x17c, OK with B1) |
| B4b | 0x86acdc | `f100429f` cmp x20,#0x10 | `f100829f` cmp x20,#0x20 | 0x86ac30 (from 0x4ad500): considers locals 4..7; the array on the stack is protected by `cmp w22,#1` (0x86acb4). Optional |
| B4c | 0x86a48c | `b9817c08` (first word) | trampoline | if `Orig == -1` look for `gp+0x73c == 0xb` among locals 4..7 and return the index. Optional (0xb = controller type [HYPOTHESIS]) |

### 5.4 Order so that after the applet (N=8) the 8 locals have GamePlayer and controller
1. Start: H1 (controllers 4..7) → PIM init → **0xca3e0 + G1/G2/G3** (8 players, children 9) → tables (+0x130 on 10).
2. Title: 0x4d71c8 → `rm+0x1fd`, 0x86aac8 (B4a, G8 on 0x7ce8c4).
3. 8p: `0x869180(rm,8,1,0)` → 0x868f00 (B1k) → `0x8650e4` on entries k..7 → **0x86a594 (B3)** → gp 0..7 → +0x178 = 8,
   +0x17c = {0..7}, slots at +0x19c (B1).
4. Character selection: 0x4ba77c → 0x8be248 (H4 for UI pad 4) → applet (8,8).
5. Controller change → (rm+0x204) → 0x86b0bc → 0x86adec (+0x76d) → 0x86a998 (B4) → 0x7c58d0 (G7) → 0x8652f8/0x7ce38c
   with G8 → controller npad l → state ≥ 2 → "ready" for the UI pad that reads it (UI pads 4..7 = sub-goal A).
   Alternatively mechanism 3 (key pressed).

---

## 6. Summary of the B changes (in order) and verification

### 6.1 List
| phase | type | offset | original → new / signature | depends on |
|---|---|---|---|---|
| B1a-e | patch | 0x868e30, 0x868ee4, 0x869684, 0x8699ec, 0x86b940 | `b9018d8b` → `b9019d8b` | – |
| B1f | patch | 0x86b0b4 | `b9018d01` → `b9019d01` | – |
| B1g | patch | 0x88236c, 0x882408 | `b9818d1a` → `b9819d1a`, `b9818d15` → `b9819d15` | – |
| B1h | REPLACE | 0x86af68 | `void(rm, int id, int slot)`, first word `b9418c08` | B1a-g (same build) |
| B1i | patch | 0x86ec08 | `71000e7f` → `71001e7f` | B1 |
| B1j | trampoline | 0x8689b8 (ctor, first word `f81e0ff3`) | after Orig `memset(rm+0x19c,0xff,0x30)` | B1 |
| B1k | REPLACE | 0x868f00 | `int(rm)`, first word `f81d0ff5` | B1 |
| B1l | patch | 0x86901c, 0x86b970 | `71000d1f` → `71001d1f` | B1 |
| B2 | patch | 0xca3fc, 0xca410 | `52800500` → `52800900`, `528000a8` → `52800128` | – |
| B2 | trampoline | 0xca3e0 | `void(pim)` G1+G3 | B2 patch, H1 |
| B2 | trampolines | 0x7c5340, 0x7c6218, 0x7c62bc, 0x7c5044, 0x7c60c0 | G4/G5/G6 (§4.3) | G3 |
| B2 | hook extension | 0x7c5794, 0x7c58d0 | G7 after Orig | G3 |
| B2 | trampolines | 0x7ce38c, 0x7ce8c4 | G8 remap 4..7 → +1 | H1 (list 10) |
| B3 | REPLACE | 0x86a594 | `void*(rm, uint32 entryId)` | **B1 and B2** |
| B4 | trampolines | 0x86a998 (after), 0x86adec (before), 0x86ad18 | §5.3 | B1-B3 |
| B4 | patch | 0x86ac14 (`f100129f`→`f100229f`), 0x86acdc (`f100429f`→`f100829f`, optional) | | B1-B3 |

All the patches with `input::Patch` (check of the original word). The REPLACEs/trampolines must be installed only if
the patches of the respective group succeeded (as for H1/H3). **B3 without B1 = overflow into +0x18c (and with B1h
missing, also corruption of +0x1cc..+0x1d8)**.

### 6.2 1-4P regression risks and verification
| change | risk | how to verify |
|---|---|---|
| B1 (slot map +0x19c) | active in **every** game: a forgotten reader of +0x18c would read locals 4..7 (= -1 in 1-4P) instead of the slots | log after each fill (hook 0x869180): `+0x178`, `+0x17c[0..7]`, `S[0..11]`; expected in 1P/4P: S = {0..N-1, -1…}; complete 1P/4P race; results screen (0x8821c0 reads S) and "next race" (0x869760) |
| B1h | signature different from the original if w2 were outside 0..11 | log "slot outside 0..11" (must not appear) |
| B1k | re-entering the menu: identical compaction for ≤ 4 | 4P → back → 2P: `+0x17c` = {0,1,-1…} |
| B2 G1/G3 | 8 players always; children list 9 | InitPlayersHook log ("players 8/8, children 9/9"); 1P race: no player 4..7 with state ≠ 0 (periodic log) |
| B2 G4-G7 | operations repeated on players bound to misc | inert by analogy with players 1..3 in 1P; regression title→1P, pause, disconnection of a pad during the 2P race (reconnection = G6) |
| B2 G8 | remapping only for 4..7 | 2P/4P: log "bind local i → npad" unchanged for i = 0..3 |
| B3 | ≤ 4 locals: same result | log in AssignGamePlayerHook (entryId → k) in 1P/2P/4P |
| B4 | rebinds 4..7 only if present | 4P: no extra call (locals 4..7 = -1) |

### 6.3 [TO BE VERIFIED AT RUNTIME] and proposed logs
1. **+0x178 = 8**: extend the MenuEventHook log to `+0x17c[0..7]` and `S = rm+0x19c[0..11]` (expected for 8p:
   8 / {0..7} / {0..7,-1,-1,-1,-1}).
2. **Per-frame update of players 4..7** (children of the +0x38 list [HYPOTHESIS]): per-player counter in a
   trampoline on 0xcb608 (GamePlayer vt+0x30), print every 600 frames `idx=+0x768 state=+0x78c ctrl=+0x760
   npad=ctrl+0x178 pos=+0x770`.
3. **Who calls 0x86a998 after the applet**: log in 0x86b0bc (values of +0x204/+0x208 before Orig, rm+0x1fd) and in
   RebindByIndexHook; log in BindByLocalHook (idx in, order used, controller returned → npad).
4. **"Ready" of locals 4..7**: with A not yet done, H4 looks only at the connection; as an alternative to H4 one can
   use `gp = entry(local k)+0x200 && vt+0x80(gp)` (0xcc3b0) for k = 4..N-1 once B1-B4 are active.
5. **Initialisation order** (already seen in step 3) to be reconfirmed with the InitPlayersHook log after
   "controller list 10/12".
6. Known side effects outside B (step 6): 0x551b28 (race page, per-local array u64[4] with clamp →
   locals 4..7 write index 0), unrolled readers of §1.3 (they see only 4 locals), +0x214/+0x224 at 4 (§2).
