# Step 7 B – Model lists 12 → 16 records and Body/Wing ring 5 → 9: exact plan

Date: 4 Nov 2026. Static analysis only of `img/main.ann.asm` / `img/main.bin` (4.0.1). Eden and GDB were not used, `src/` was not
touched. Mandate: `step7b_records.md` §4. Every word, target and encoding cited here is verified by
`step7b_data/records_verify.py` → `step7b_data/records_verify.txt`: **525 OK, 0 FAIL** (385 words with disassembly, jump targets,
30 vtable/GOT qwords, 12 strings, encodings of the 5 new words, memory layout and calculations).
Labels: **[V]** verified in the disassembly, **[D]** measured data (log `eden_log_cache_meas1.txt`), **[H]** hypothesis.

---

## 0. Summary
- **There are 8 lists, not 7 [V].** There is a "SmartCacheList" at **sys+0x6b88** (12 × 0x88, called *TireSub* here) between Tire and
  0x71f0. Every loading buffer L has **one handle for each of the 8 lists** (vtable from the GOT 0x13105d8..0x1310610).
- Every list is `[12 records][1 entry or ring][cursor]`, followed immediately by the next list; Arm ends exactly at 0x9a50 = end of sys.
  No room in place [V].
- **Chosen option: records 0..11 stay where they are; records 12..15 of every list go at the end of sys, enlarged from 0x9a50 to
  0xb4f0** (2 words: the two `new`s). No site that reads records 0..11 today changes. Accesses to indices 12..15 go through
  hooks that compute `sys + EXT_L + (i−12)·stride`.
- The sites with absolute offsets are many (unrolled searches and preloads, 0x8845f4 with 144 accesses, 0x3dbff0, 0x881d80/0x881fa0 with
  72 writes, ctor, Stable init): **relocating records 0..11 would touch all of them**. With the extension at the end they stay intact
  and only the 12..15 part is added.
- The unrolled searches and preloads (14 functions) are **reimplemented with N = 16** in trampolines that call the game's functions
  (acquire per record). If the extension is not ready, `Orig` is called. The rest is solved with inline hooks at the exact points (19)
  and 4 trampolines on the ring.
- **Memory [D+V]:** +56.5 MiB in BackgroundLoad (~0.5 MiB left free after Stable, so it must be enlarged), +13.2 MiB in DriverBodySE
  (= [sys+0x4ee0], ~16 KiB free, must be enlarged), +27.6 MiB in CourseResource for the ring at 9 (~1 MiB free). **Total ≈ 97 MiB.**
- **Correction to `step7b_cache.md` §3 [V]:** the ring does **not** survive in the race. 0x881ae8 (exit of the KartDirector, `b` from
  0x13f610) calls 0x881d80/0x881fa0, which destroy the 5 entries and zero rec+0x98..+0xc0 of the 12 records.

---

## 1. Reconstruction of the lists [V]

### 1.1 Layout in sys (base ctor 0x880c8c, Arm ctor 0x881770)
| list | base | records | end of records | after the records | record cursor | heap name (Stable) | heap/record | parent |
|---|---|---|---|---|---|---|---|---|
| Driver | 0x5060 | 12 × 0xc0 | 0x5960 | 1 entry 0x90 (vt GOT 0x1310418) | +0x990 | `(Stable) Driver:%d` | 0x500000 | [sys+0x4ed0] BackgroundLoad |
| Emblem | 0x59f8 | 12 × 0xb0 | 0x6238 | 1 entry 0x80 | +0x8c0 | `Emblem` | 0x2147a | same |
| Tire | 0x62c0 | 12 × 0xb0 | 0x6b00 | 1 entry 0x80 | +0x8c0 | `Tire` | 0x100000 | same |
| **TireSub** | 0x6b88 | 12 × 0x88 | 0x71e8 | – | +0x660 | `SmartCacheList noname:%d` | 0x1e6666 | **[sys+0x4ee0] = DriverBodySE [D]** |
| 0x71f0 | 0x71f0 | 12 × 0x80 | 0x77f0 | – | +0x600 | `SmartCacheList noname:%d` | 0x166666 | [sys+0x4ee0] |
| Body | 0x77f8 | 12 × 0xc8 | 0x8158 | ring 5 × 0x98 | +0xc58 (ring +0xc5c) | `Body` | 0x533333 | BackgroundLoad |
| Wing | 0x8458 | 12 × 0xc8 | 0x8db8 | ring 5 × 0x98 | +0xc58 (+0xc5c) | `Wing` | 0x1b3333 | same |
| Arm | 0x90b8 | 12 × 0xc0 | 0x99b8 | 1 entry 0x90 | +0x990 (= 0x9a48) | `Arm` | 0x119999 | same |

The single entries after Driver/Emblem/Tire/Arm are only constructed. The record pointer that would point to them (rec+0x90 / +0x80)
is zeroed by the Stable init and nobody writes it [V: no other access to +0x900/+0x840 in the loader region].

### 1.2 Record fields (offsets from the record) [V]
| list | key | heap | parts/resource | ref | loaded | used | name (FixedSafeString: ptr, buffer) | ring |
|---|---|---|---|---|---|---|---|---|
| Driver | +8,+0xc | +0x10 | +0x18..+0x28 | +0x30 | +0x34 | +0x35 | +0x38 (ptr +0x40 → +0x4c) | +0x90 |
| Emblem, Tire | +8,+0xc | +0x10 | +0x18 | +0x20 | +0x24 | +0x25 | +0x28 (+0x30 → +0x3c) | +0x80 |
| TireSub | +8,+0xc, byte +0x10 | +0x18 | +0x20 | +0x28 | +0x2c | +0x2d | +0x30 (+0x38 → +0x44) | – |
| 0x71f0 | +8 | +0x10 | +0x18 | +0x20 | +0x24 | +0x25 | +0x28 (+0x30 → +0x3c) | – |
| Body, Wing | +8,+0xc,+0x10 | +0x18 | +0x20..+0x30 | +0x38 | +0x3c | +0x3d | +0x40 (+0x48 → +0x54) | +0x98..+0xb8 entries, +0xc0 &cursor |
| Arm | +8,+0xc,+0x10, byte +0x14 (u16 key: <0x100 → only 2 words) | +0x18 | +0x20,+0x28 | +0x30 | +0x34 | +0x35 | +0x38 (+0x40 → +0x4c) | +0x90 |

The only self-pointer of the record is the name pointer. The ring entry (0x98) has the same layout as Body up to +0x94.

### 1.3 All the sites that depend on the 12 records [V]
| group | sites | access | list |
|---|---|---|---|
| construction | 0x880c8c (inline, strides 0xc0/0xb0/0x88/0x80/0xc8), 0x881770 (Arm); resets 0x88340c/0x883570/0x883680/0x883790/0x8838f4/0x883a58, called **only** by the ctor | sys+absolute / list+absolute unrolled | all |
| Stable heap | 0x3da428 → 0x3dac38, 0x3daf80, 0x3db2c0, 0x3db600, 0x3db958, 0x3dbcb0 (list in x0, `cmp x23,#0xc`); TireSub and 0x71f0 **inline** in 0x3da428 (0x3da930..0x3daa84, 0x3daab4..0x3dabf4, sys+i·stride+absolute) | | 6 + 2 |
| handle search | 0x88e6f4, 0x88ecfc, 0x88f0c0, 0x88f5b4, 0x88fb0c, 0x88fecc, 0x890374, 0x890944 (single caller: the lookup) | list+absolute, 12 unrolled checks, modulo 12 with smull 0x2aaaaaab | 8 |
| index→record lookup | 0x88e63c, 0x88f4f4, 0x8902b4, 0x89087c (`cmp w8,#0xc` + csel + madd, sys-absolute offset 0x5078/0x7818/0x8478/0x90d8) | sys+i·stride+absolute | Driver, Body, Wing, Arm |
| release by index | 0x88ea40, 0x88f92c, 0x8906ec, 0x890d14 (refcount at sys+i·stride+0x5090/0x7830/0x8490/0x90e8) | same | same |
| release by key | 0x88efc0..0x88f018, 0x88f3a4..0x88f3f0, 0x88fd6c..0x88fdc0, 0x890168..0x8901b4 (loop of 12 from sys+absolute) | sys+absolute | TireSub, Emblem, 0x71f0, Tire |
| preload (vt+0xa0 0x3dc340) | 0x3dc4f0, 0x3dc6ec, 0x3dc8e8, 0x3dcb0c, 0x3dcd08, 0x3dcf2c (unrolled, linear scan `cmp x9,#0xb`, "used" filter) | list+absolute | 6 (not TireSub/0x71f0) |
| clear "used" | 0x8845f4 (single caller 0x3df244): **144 unrolled accesses** sys+0x5070..0x8d2d | sys+absolute | 6 |
| set "used" (vt+0x98 0x3dbff0) | 6 loops of 12 with sys+absolute base (0x3dc01c..0x3dc304) | sys+absolute | 6 |
| ring | 0x884f2c/0x8852b8 (cycle 0x885284/0x885610, `cmp x8,#0x960`: rec+0x98..+0xc0); teardown **0x881d80/0x881fa0** (72 unrolled `str xzr` on rec+0x98..+0xc0 + 5 entries) | list+absolute | Body, Wing |
| part 0 | 0x89d668/0x89dae4 (vt+0x10 of the record): reads only rec+0x98..+0xc0 | relative to the record | Body, Wing |
| acquire | 0x3dd1d4, 0x3dd350, 0x3dd478, 0x3dd60c, 0x3dd734, 0x3dd8c8, 0x89333c, 0x89353c, 0x893218, 0x893448 | relative to the record | – |
| destruction | the sys dtor 0x8818d4 does not touch the records. 0x881ae8 tears down only the ring | – | – |

**Search for missing sites [V]:**
- immediates 0x5060..0x9a50 in all functions that call 0x8ace44 or that lie in 0x3d0000..0x3e0000 / 0x880000..0x8a8000;
- `add #N, lsl #12` forms: none;
- tables with pointers to the handles.

The other hits (0x3c5390, 0x3d0d20.., 0x8a6580, 0x8ddab0, 0x89fff8..) concern other objects.

**Absolute offsets that are hard to move: yes, many** (the "sys+absolute" rows of the table). This is the reason for the choice in §2: they
are not moved.

---

## 2. Where to put 16 records

| option | what changes | sites to touch | risk | lifetime |
|---|---|---|---|---|
| A. Whole lists (16 contiguous records) in mod memory | all accesses to records 0..11 redirected | all of §1.3 (also 0x8845f4 with 144 accesses, 0x881d80/0x881fa0 with 72, 6+2 Stable loops, ctor with 16 constructions) | one missed site breaks 4P too | static |
| B. Whole lists at the end of the enlarged sys | as A | as A | as A | that of sys |
| **C. Records 12..15 at the end of the enlarged sys (chosen)** | +0x1aa0 B at the end; 0..11 unchanged | only the points where they are born, searched, read by index or where 12 records are scanned | a missed site touches only indices 12..15 (used only under pressure) | that of sys |
| D. Records 12..15 in static mod memory | as C, without the 2 words of the `new` | as C | must be tied to the sys instance | static |
| E. Records 12..15 with a separate `new` | as C | as C + allocation | no advantage | to be managed |

**Choice C.**
- It touches the minimum and leaves all existing paths unchanged.
- Records 12..15 have the same lifetime as the sys object and are addressed like the original ones (sys + constant).
- They stay inside the game's object: 2 words at the `new`, +6.8 KB in the startup heap.
- **D is equivalent** (same hooks, no words at the `new`) if one prefers not to touch the size.

Layout of the extension [V, script §5]:

| area | sys+ | delta in the lookup/release (index zeroed by the csel) |
|---|---|---|
| Driver 12..15 | 0x9a50..0x9d50 | 0x49f0 + (i−12)·0xc0 |
| Emblem | 0x9d50..0xa010 | 0x4358 + (i−12)·0xb0 |
| Tire | 0xa010..0xa2d0 | 0x3d50 + (i−12)·0xb0 |
| TireSub | 0xa2d0..0xa4f0 | 0x3748 + (i−12)·0x88 |
| 0x71f0 | 0xa4f0..0xa6f0 | 0x3300 + (i−12)·0x80 |
| Body | 0xa6f0..0xaa10 | 0x2ef8 + (i−12)·0xc8 |
| Wing | 0xaa10..0xad30 | 0x25b8 + (i−12)·0xc8 |
| Arm | 0xad30..0xb030 | 0x1c78 + (i−12)·0xc0 |
| entries 5..8 of the Body / Wing ring (S4) | 0xb030 / 0xb290 (4 × 0x98 each) | – |
| **new size** | **0xb4f0** | |

`Rec(L,i) = i < 12 ? sys+BASE_L+i·S_L : sys+EXT_L+(i−12)·S_L`.

**Searches: reimplementation or patch?**
- Every search has 12 unrolled checks with fixed offsets, the modulo 12 in 3 instructions (smull/asr/msub) and `cmp #0xc` in 2-3 places.
  Records 12..15 are not contiguous and there is no room for 4 more checks.
- Word patches are not enough. A trampoline with the same sequence at N = 16 calls the same acquires of the game and keeps the cursor
  and the order. There are 14 small, regular functions, with a single parameterised model (`LD` table below).

---

## 3. Exact patches and hooks per sub-goal

### Common descriptor (C++)
```cpp
struct LD { uint32_t base, S, ext, cur, heap, loaded, ref, used, name, nameBuf; int key; uintptr_t acq, pre; int w3; bool idx; };
//              base    S     ext     cur   heap ld   ref  used name buf  key      acq(search)  acq(preload) w3 index
LD Driver  = {0x5060,0xc0,0x9a50,0x990, 0x10,0x34,0x30,0x35,0x38,0x4c, K2,     0x3dd1d4, 0x3dd1d4, 0, true };
LD Emblem  = {0x59f8,0xb0,0x9d50,0x8c0, 0x10,0x24,0x20,0x25,0x28,0x3c, K2,     0x89333c, 0x3dd350, 1, false};
LD Tire    = {0x62c0,0xb0,0xa010,0x8c0, 0x10,0x24,0x20,0x25,0x28,0x3c, K2,     0x89353c, 0x3dd60c, 1, false};
LD TireSub = {0x6b88,0x88,0xa2d0,0x660, 0x18,0x2c,0x28,0x2d,0x30,0x44, K2B,    0x893218, 0,        0, false};
LD L71f0   = {0x71f0,0x80,0xa4f0,0x600, 0x10,0x24,0x20,0x25,0x28,0x3c, K1,     0x893448, 0,        0, false};
LD Body    = {0x77f8,0xc8,0xa6f0,0xc58, 0x18,0x3c,0x38,0x3d,0x40,0x54, K3,     0x3dd478, 0x3dd478, 0, true };
LD Wing    = {0x8458,0xc8,0xaa10,0xc58, 0x18,0x3c,0x38,0x3d,0x40,0x54, K3,     0x3dd734, 0x3dd734, 0, true };
LD Arm     = {0x90b8,0xc0,0xad30,0x990, 0x18,0x34,0x30,0x35,0x38,0x4c, KARM,   0x3dd8c8, 0x3dd8c8, 0, true };
// Match: K1 k0==r+8; K2 +k1==r+0xc; K2B +byte k[8]==byte r+0x10; K3 +k2==r+0x10;
//        KARM: u16 k[0xc] < 0x100 ? K2 : (K3 && (k[0xc]&0xff)==byte r+0x14)   (0x89098c..0x8909e8, 0x3dcf70..)
```
Flag `ext::ready` = the words of the `new` have been verified and written **and** CtorExt has run on this sys instance. All the
following hooks call `Orig` (or do nothing, if inline) when `!ready`.

### S0 – measurements only (no patch)
| offset | word | type | purpose |
|---|---|---|---|
| 0x881ce8 | d100c3ff | trampoline | `MaxAlloc(CurHeap())` at entry: free in the parent of BackgroundLoad (x2 = 0 at 0x881d20) |
| 0x3da428 | d10383ff | trampoline | after `Orig`: `MaxAlloc([sys+0x4ed0])`, `MaxAlloc([sys+0x4ee0])` (expected ~0.5 MiB and ~16 KiB [D]) |
| 0x3d5794 | d10103ff | trampoline | `MaxAlloc(x1)` = parent of DriverBodySE/CourseResource (2.7 GiB at startup [D]); repeat in the race |
| 0x88ecfc, 0x88f0c0, 0x88fb0c, 0x88fecc | d10103ff, d100c3ff ×3 | trampoline (log) | NULL returns of the 4 "pointer" lists (not measured today) |

Also:
- fix `cachediag::Report`: today it reads +0x3c/+0x24 with the list stride also for Driver and Arm. `LD.loaded`/`LD.ref` must be used.
  The "Arm −1 … 0/0" line of the 7b log is therefore unreadable;
- a per-menu-frame counter: per list, number of records with ref > 0 (maximum) and number of handles;
- `MaxAlloc([sys+0x320])` after 0x884bd8.

Questions answered by S0:
1. Which lists reach 12 locked (TireSub and 0x71f0 included)?
2. Does the parent of BackgroundLoad hold +58 MiB?

### S1 – enlarged sys and construction of records 12..15 (2 words + 1 trampoline)
| offset | before | after |
|---|---|---|
| 0x3de9f4 | `52934a00 mov w0,#0x9a50` | `52969e00 mov w0,#0xb4f0` |
| 0x8ac240 | `52934a00 mov w0,#0x9a50` | `52969e00 mov w0,#0xb4f0` |

These are the only two `new`s of sys [V, script §4]. All or nothing.

**CtorExt**, trampoline on **0x880c8c** (`d10203ff`), signature `void(uint8_t* sys)` (callers 0x3da08c and 0x8ac24c):
```cpp
Orig(sys);
if (!sizeOk) return;                                   // words of the new not applied: do not write beyond 0x9a50
for (LD& L : all8) for (int e = 0; e < 4; e++) {
    uint8_t* r = sys + L.ext + e * L.S;
    memcpy(r, sys + L.base + 11 * L.S, L.S);           // record 11 just constructed (the ctor resets are no-ops: heap = 0)
    *(uint8_t**)(r + L.name + 8) = r + L.nameBuf;      // only self-pointer (ctor: 0x881164/0x881180, 0x881280/0x8812a0, ...)
}
// S4: entries 5..8 like entry 4: memcpy(sys+0xb030+e*0x98, sys+0x77f8+0x960+4*0x98, 0x98); *(+0x48) = self+0x54  (same for Wing 0xb290/0x8458)
ext::sys = sys; ext::ready = true;
```
Test: normal startup, log of the 8×4 copies, 4P unchanged (the extensions are not used yet).

### S2 – heap of records 12..15 (1 trampoline + 1-2 words)
**StableExt** = the same trampoline as S0 on **0x3da428** (vt+0x90 of sys, called by 0x881d48). After `Orig`, it repeats the body of the
original loop for i = 12..15 (0x3db670..0x3db7c0 for Body; analogous 0x3daca8.., 0x3daff0.., 0x3db330.., 0x3db9c8.., 0x3dbd20..;
inline 0x3da930.. and 0x3daab4..):
```cpp
for L in {Driver,Emblem,Tire,Body,Wing,Arm}: parent=[sys+0x4ed0], size = 0x500000/0x2147a/0x100000/0x533333/0x1b3333/0x119999,
                                             fmt "ModelSmartCacheList(Stable) %s:%d" (0xee6646), %s = "Driver".. (x4 of 0x3da7c4..0x3da87c)
for L in {TireSub, L71f0}:                   parent=[sys+0x4ee0], size = 0x1e6666 / 0x166666, fmt "SmartCacheList noname:%d" (0xee668e)
  for i in 12..15: r = Rec(L,i);
    zero the ring: Driver/Arm r+0x90; Emblem/Tire r+0x80; Body/Wing r+0x98..+0xb8  (0x3dacac, 0x3daff4, 0x3db334, 0x3db674/67c, 0x3db9cc, 0x3dbd24)
    name: format fmt(%s, i) into the name buffer of r (cap 0x40, like the copy 0x3db6bc..0x3db76c)
    h = 0x605128(size, r+L.name, parent, 8, 1, 0)        // 0x3db77c..0x3db78c
    *(void**)(r+L.heap) = h;
    if (h) { 0x8ad040(h); r[L.loaded] = 0; parts/resource = 0; }   // 0x3db798..0x3db7a8
    *(int*)(r+L.ref) = 0; r[L.used] = 0;                           // 0x3db7b8/0x3db7bc
  log MaxAlloc(parent) before/after; if h == NULL the record keeps heap 0 and all searches skip it (like the original)
```

Memory words (chosen with S0):
| offset | before | after | when |
|---|---|---|---|
| 0x3d57b8 | `52a04f20 mov w0,#0x2790000` (+ movk 0xe000 at 0x3d57bc) | `52a06a00 mov w0,#0x3500000` → DriverBodySE **0x350e000** (+0xd70000, margin 0x3ccd0) | always with S2 (~16 KiB free [D]) |
| 0x881d10 | `52a27600 mov w0,#0x13b00000` | `52a2ea00 mov w0,#0x17500000` (+0x3a00000, margin 0x17ae1c) | if `MaxAlloc([sys+0x4ed0])` after Stable < 0x38851e4 + 24 headers (expected: yes, ~0.5 MiB [D]) **and** the parent measured at 0x881ce8 has ≥ 58 MiB |

### S3 – searches and accesses at N = 16 (18 trampolines, 19 inline, 0 words)
**Search16** – 8 trampolines, signature `R(uint8_t* list, const void* key, void* x2)`, R = `int32_t` (Driver, Body, Wing, Arm) or pointer:

| offset | word | list | notes |
|---|---|---|---|
| 0x88e6f4 | d10103ff | Driver | replaces `CacheDriverHook` |
| 0x88ecfc | d10103ff | TireSub | |
| 0x88f0c0 | d100c3ff | Emblem | |
| 0x88f5b4 | d10183ff | Body | replaces `CacheBodyHook` |
| 0x88fb0c | d100c3ff | 0x71f0 | |
| 0x88fecc | d100c3ff | Tire | |
| 0x890374 | d10183ff | Wing | replaces `CacheWingHook` |
| 0x890944 | d10183ff | Arm | replaces `CacheArmHook` |

```cpp
if (!ready) return Orig(list, key, x2);
K kc = *key;                                                      // copy on the stack like the original (8/12/16 bytes)
for i<16: r=Rec(i); if (heap(r) && loaded(r) && Match(r,key))      // 1. same key
              return idx ? (ACQ(r,&kc,x2,0), i) : ACQ(r,&kc,x2,W3);   //    index returned without looking at the outcome (0x88f7a0)
for i<16: r=Rec(i); if (heap(r) && !loaded(r)) {                   // 2. first free (heap == 0 → skip, 0x88f630)
              res=ACQ(r,&kc,x2,W3); return idx ? ((res&1) ? i : -1) : res; }
int c = *(int*)(list+CUR);                                        // 3. round from the cursor
for k<16: j=(c+k)%16; r=Rec(j); if (heap(r) && ref(r) <= 0) {
              *(int*)(list+CUR) = (c+1)%16;                       //    c+1, not j+1 (0x88f7ec..0x88f808)
              res=ACQ(r,&kc,x2,W3); return idx ? ((res&1) ? j : -1) : res; }
log(list, 16 ref); return idx ? -1 : nullptr;
```

**Pre16** – 6 trampolines, signature `void(uint8_t* list, const void* key, void* x2)`:
| offset | word | list |
|---|---|---|
| 0x3dc4f0 | d100c3ff | Driver |
| 0x3dc6ec | d100c3ff | Emblem |
| 0x3dc8e8 | d10103ff | Body |
| 0x3dcb0c | d100c3ff | Tire |
| 0x3dcd08 | d10103ff | Wing |
| 0x3dcf2c | d10103ff | Arm |

```cpp
if (!ready) return Orig(...);
for i<16: if (heap&&loaded&&Match) return;                         // already present
for i<16: if (heap&&!loaded) { PRE(r,&kc,x2,1); return; }
for i<16: if (heap && ref<=0 && !used) { PRE(r,&kc,x2,1); return; }    // linear scan, no cursor (0x3dc60c..0x3dc640)
```

**IdxL/IdxR** – 8 inline hooks, executed before the instruction. With i ≥ 12 the `csel` has already zeroed the index, so it is enough to add the
delta from §2: `if (12 <= i && i < 16) X8 += (EXT_L − BASE_L) + (i−12)·S_L`.
| offset | word | instruction | handle / index |
|---|---|---|---|
| 0x88e63c | f9683d08 | `ldr x8,[x8,#0x5078]` | X20, [+0x90] (Driver lookup) |
| 0x88f4f4 | f97c0d08 | `ldr x8,[x8,#0x7818]` | X20, [+0x98] (Body lookup) |
| 0x8902b4 | f8696908 | `ldr x8,[x8,x9]` (x9 = 0x8478) | X20, [+0x98] (Wing lookup) |
| 0x89087c | f8696908 | `ldr x8,[x8,x9]` (x9 = 0x90d8) | X20, [+0x98] (Arm lookup) |
| 0x88ea40 | b9400109 | `ldr w9,[x8]` refcount | X19, [+0x90] (Driver release) |
| 0x88f92c | b9400109 | same | X19, [+0x98] (Body) |
| 0x8906ec | b9400109 | same | X19, [+0x98] (Wing) |
| 0x890d14 | b9400109 | same | X19, [+0x98] (Arm) |

The `cmp w8,#0xc` (0x88e61c, 0x88f4d4, 0x890290, 0x890858, 0x88ea28, 0x88f914, 0x8906d4, 0x890cfc) stay: no word patch.

**PtrR** – 4 inline at the exit of the release by key. The end of the loop is recognised by the pointer equal to the last + stride; with a
match the pointer stays on the record:
| offset | word | list | register / value at end of loop | key in the handle (X19) |
|---|---|---|---|---|
| 0x88f018 | f9002e7f `str xzr,[x19,#0x58]` | TireSub | X9 == X0+0x6bb4+0x660 | +8, +0xc, byte +0x10 |
| 0x88f3f0 | f900527f `str xzr,[x19,#0xa0]` | Emblem | X8 == X0+0x5a1c+0x840 | +8, +0xc |
| 0x88fdc0 | f9002a7f `str xzr,[x19,#0x50]` | 0x71f0 | X8 == X0+0x7214+0x600 | +8 |
| 0x8901b4 | f900527f `str xzr,[x19,#0xa0]` | Tire | X8 == X0+0x62e4+0x840 | +8, +0xc |

Callback: if the loop ended without finding anything, look in records 12..15 for a `heap && loaded && Match`. At the first one found:
`if (ref−1 >= 0) ref−−` (like 0x88f408..0x88f414), then stop.

**UsedClr** – inline at **0x884ae8** (`aa1f03f4`, after the 144 zeroings of 0x8845f4 and before the vt+0x98 round). X19 = sys. For the 6
lists and records 12..15: `if (heap) used = 0`.

**UsedSet** – 6 inline at the exit of the loops of 0x3dbff0. `X8 == 12` means "not found": a match sets `w8 = 1`
(0x3dc2d0..), Arm sets `x8 = sys+i·0xc0`. Callback: first record 12..15 with `heap && loaded && Match(registers)` → `used = 1`.
| offset | word | list | key in the registers (still live) |
|---|---|---|---|
| 0x3dc068 | 294257f4 | Driver | W20 (rec+8), W21 (+0xc) |
| 0x3dc0bc | b9400274 | Emblem | W20, W21 |
| 0x3dc128 | b9400674 | Body | W20, W21, W22 (+0x10) |
| 0x3dc180 | 29415674 | Tire | W20, W21 |
| 0x3dc1e8 | 29405674 | Wing | W20, W21, W22 |
| 0x3dc308 | 910023e0 | Arm | W23 == 1 ? (W20, W21, W22, byte W19 vs +0x14) : (W20, W21) |

**RingFill / RingDown** – 4 trampolines:
| offset | word | signature | after `Orig` |
|---|---|---|---|
| 0x884f2c | d10383ff | `void(list, int size, void* parent, x3, const char* name)` (Body) | for i = 12..15: `r+0x98+8k = list+0x960+k·0x98` (k = 0..4), `r+0xc0 = list+0xc5c` (like 0x885268..0x885290) |
| 0x8852b8 | d10383ff | same (Wing) | same |
| 0x881d80 | a9be4ff4 | `void(list)` (Body, from 0x881c90) | for i = 12..15: zero r+0x98..+0xc0 (like 0x881e8c..0x881f84) |
| 0x881fa0 | a9be4ff4 | same (Wing, from 0x881c9c) | same |

Acceptance test S3, stress with 8 cursors:
- 0 returns of −1/NULL in all 8 lists;
- 0 guards 0x68fffc;
- sys+0x5050 never stuck for more than 120 frames;
- maximum locked per list ≤ 15;
- 4P: previews and timings the same.

### S4 – Body/Wing ring 5 → 9 (2 trampolines + extension of 4 + 1 word)
Continuation of `step7b_cache.md` §4.1 with the relocation: **entries 5..8 do not fit in the record.** rec+0xc8 is already the next
record and records 12..15 have the same layout. They therefore go in a table per list at the end of sys: Body 0xb030, Wing 0xb290
(4 × 0x98), built by CtorExt.
- **RingFill** (0x884f2c/0x8852b8), in addition after `Orig`: for k = 5..8, entry `v`:
  - name `"ModelSmartCacheList(Menu) noname:%d"` (0xf0cf7e, k; with x4 ≠ NULL the named branch, not used by 0x884d24/0x884d40);
  - `h = 0x605128(size, v+0x40, parent, 8, 1, 0)` (0x885214..0x885224) → v+0x18;
  - if h: `0x8ad040(h)`, v+0x3c = 0, v+0x20/+0x28/+0x30 = 0;
  - v+0x38 = 0, v+0x3d = 0.
- **RingDown** (0x881d80/0x881fa0), in addition: for entries 5..8:
  - `if (ref−1 >= 0) ref−−`;
  - `if (v+0x18) { vt+0x20(heap); v+0x18 = 0; *(char*)[v+0x48] = 0; }` (like 0x881d98..0x881dc8).
- **Part0x9**, trampolines on **0x89d668** (Body) and **0x89dae4** (Wing) (`d101c3ff`, vt+0x10 of the record, qword 0x12d22f8 / 0x12d2358).
  The pseudocode is that of `step7b_cache.md` §4.1, with `E[0..4] = rec+0x98..+0xb8` and `E[5..8] = sys+0xb030/0xb290 + k·0x98`
  (the list is known from the hook). The cursor stays `*(int*)rec[+0xc0]` and `Orig` is used if `part ≠ 0 || rec+0x98 == 0 || !ready`.
  The original's modulo is `c > 3 ? 0 : c+1` (0x89d97c, `cmp #5` at 0x89d988); at 9 it becomes `c > 7 ? 0 : c+1`.
- **Memory:** 0x3d57f0 `52a1c800 mov w0,#0xe400000` → `52a20000 mov w0,#0x10000000` (with movk 0x4000 at 0x3d57f8: CourseResource
  0xe404000 → **0x10004000**, +28 MiB, margin 0x66668).
  - [sys+0x320] = CourseResource (0x210720b020 in the log), ~1 MiB free after the 10 entries: 0x2b6e88 before Wing:4 − 0x1b3333 [D].
  - The parent (0x2104a00000) had 2.7 GiB free at startup [D]; it must be re-measured in the race.
- **Lifetime [V].** The entries are born in 0x884bd8 (menu KartDirector, e9 = 1, which sets sys+0x4f1a = 1 at 0x884c04) and die in
  0x881ae8 (`b` from 0x13f610 at the KartDirector exit, only if 0x4f1a ≠ 0), which also zeroes the pointers in the records.
  - In the race rec+0x98 = 0, so part 0 uses vt[0] (heap of the record) and Part0x9 always calls `Orig`.
  - Entries 5..8 follow the same cycle thanks to RingFill/RingDown. No dangling pointers between two menus.

Acceptance S4:
- with more than 5 distinct bodies among the 8 players, no eviction of an entry used by a visible record (epoch/STALE log of
  `step7b_cache.md` §4.3);
- cursor over 0..8;
- `MaxAlloc([sys+0x320])` after RingFill > 0.

### Count
| sub-goal | word patches | trampolines | inline |
|---|---|---|---|
| S0 measurements | 0 | 7 (3 + 4 pointer searches, log only) | 0 |
| S1 structure | 2 | 1 | 0 |
| S2 heap | 1 (+1 conditional) | 0 (reuses 0x3da428 of S0) | 0 |
| S3 N = 16 | 0 | 18 (8 Search16, 6 Pre16, 4 Ring) | 19 (8 Idx, 4 PtrR, 1 UsedClr, 6 UsedSet) |
| S4 ring 9 | 1 | 2 (+ extension of the 4 Ring) | 0 |

---

## 4. Memory [V calculations, D free]
| destination | needed | free today | action |
|---|---|---|---|
| BackgroundLoad [sys+0x4ed0] (0x13b00000, 0x607aa8, parent = current heap at 0x881d20) | 0x38851e4 = 56.5 MiB (6 lists × 4) | ~0.5 MiB after Arm:11 (0x1a1a20 − 0x119999) | 0x881d10 → 0x17500000 (+58 MiB) if the parent has them (S0 measurement at 0x881ce8) |
| DriverBodySE [sys+0x4ee0] (0x279e000, 0x3d57b8) | 0xd33330 = 13.2 MiB (TireSub + 0x71f0) | ~16 KiB (0x16a8a0 − 0x166666) | 0x3d57b8 → 0x350e000; parent 0x2104a00000 |
| CourseResource [sys+0x320] (0xe404000) | 0x1b99998 = 27.6 MiB (ring) | ~1 MiB | 0x3d57f0 → 0x10004000 (S4) |
| startup heap of sys | +0x1aa0 B | – | S1 |

**Total ≈ 97.3 MiB**, always occupied (startup), also in the race. Measurements first:
1. `MaxAlloc(CurHeap)` at 0x881ce8 (parent of BackgroundLoad);
2. `MaxAlloc` of BackgroundLoad and of [sys+0x4ee0] after 0x3da428;
3. `MaxAlloc(x1)` at 0x3d5794;
4. `MaxAlloc([sys+0x320])` in the menu;
5. repeat 1-4 in the first 8-player race after S2/S4.

Like `m3d8::MaxAlloc` (vt+0x80(h, 8)).

---

## 5. Risks, order and acceptance
**Order.** One commit per step, each behind the flag `MK8DX_P7_REC16` (default 0), all or nothing with the word check:
1. **S0** measurements;
2. **S1** structure (the test: startup and 4P identical);
3. **S2** heap (the test: log of 32 heaps created, positive `MaxAlloc`, 4P identical);
4. **S3** N = 16 (stress at 8, acceptance §3);
5. **S4** ring 9.

S3 without S4 is already testable: it separates the "−1" problem from the "eviction" one. The CACHE_DIAG trampolines on 0x88e6f4/0x88f5b4/0x890374/0x890944
must be removed in S3, because the same addresses become Search16 (which logs).

**Risks:**
1. **Zero margin at 16 [H].** 8 slots × 2 buffers = 16 handles. During a search the caller's own is already released, so 15 locked +
   1 free. If something else holds a ref (default sys+0xf8, preload), it returns −1. The S0 measurement ("maximum locked") tells.
   *Option for the user to choose:* N = 20 (same scheme, 8 records at the end, +0x1aa0 B and another ~97 MiB).
2. **Memory:** 97 MiB more always allocated; the parent of BackgroundLoad is unknown until measured.
   *Option:* create heaps 12..15 in another parent. It is a deviation from the flow, to be proposed only if the measurement requires it.
3. **Behaviour in 4P:** with N = 16 4P also uses records 12..15 when 0..11 are all loaded (more cache, same
   image). *Option:* N = 12 when the menu is not at 8. Not recommended: the loaded records 12..15 would stay invisible to the
   searches until going back to 8.
4. **TireSub/0x71f0:** meaning unknown [H] (key with 1 or 3 fields; handles in every L). If S0 shows that they do not exceed 12 locked,
   *option:* leave them at 12 and save 13.2 MiB and the word 0x3d57b8.
5. **Ctor consistency:** CtorExt writes beyond 0x9a50. It must run **only** if the two words of the `new` are written (flag `sizeOk`
   set at install time), otherwise it corrupts the heap.
6. **Missed sites:** an unknown reader of the records by index would see record 0 (csel) for indices 12..15. The search in §1.3
   found none. The Search16 logs (returned index ≥ 12) and those of the existing guards would flag it.
7. **Threads:** Search16 runs in the loading thread (0x618610), UsedClr/UsedSet in the main thread, like the original. No
   allocations or heavy logs in the callbacks (log with counter, like cachediag).

**Final acceptance measurements (8P, 8 cursors, at least 5 minutes):**
- 0 searches −1/NULL (8 lists);
- 0 `guard: 0x68fffc` and 0x11dc0c;
- sys+0x5050 never ≠ 0 for more than 120 frames;
- correct previews, no coins;
- after S4, 0 STALE events;
- maximum locked per list and `MaxAlloc` in the logs;
- 4P unchanged (same control test as the default build).

## 6. Uncertain points
- Parent of BackgroundLoad and its free space (x2 = 0 → current heap at 0x881d20) [H], measured in S0.
- Real use of the TireSub/0x71f0 lists by the handles of L [H].
- Margin 16 against the refs that are not handles (preload, default sys+0xf8) [H].
- The −1 of Arm in the 7b log (sys+0x5050 = 1, "0/0") must be re-read with the right offsets: diag with Body offsets.
- `0x60c6c4` (name formatting) was not analysed: for the name `snprintf` into the buffer (cap 0x40) is enough; the name is only needed
  by the heap.
- The pseudocode of Part0x9 reuses the verified analysis of `step7b_cache.md` §2.2 (prologues and key points re-verified here).

---

## 7. S0 result in Eden (4 Nov 2026, log `step7b_data/eden_log_rec_s0.txt`, mod lines only)
Build `MK8DX_P7_MENU3D8=1` with the S0 measurements only (cachediag with 8 lists and correct fields, 4 pointer searches, memory at 0x881ce8,
0x3da428, 0x3d5794, 0x884bd8). Stress: character selection at 8 with 8 cursors (karts not tried).

**Locked records (ref > 0) per list [D]:**
| list | max locked | failed searches |
|---|---|---|
| Driver, Emblem, TireSub, Body, Wing | **12/12** (f≈2894) | 1-2 each, right after |
| Tire | 3 (only changed characters) | 0 |
| L71f0 | 0 (never used in the menu) | 0 |
| Arm | 5, max 8 loaded | 2, **with 4 free records** |
- At the time of the -1 the sum of the refcounts is **15** (e.g. Driver `4 1 1 1 1 1 1 1 1 1 1 1`) = 16 handles (8 slots × 2) − the one just
  released: with 16 records there always remains at least 1 free record (N = 16 is enough, with margin 1).
- Right after: guard 0x68fffc (m_Body) and `sys+0x5050 = 5 STUCK` forever (loading thread dead): cause confirmed.
- **Arm -1 is not exhaustion:** in the "free record" branch (0x8909fc..0x890c64) -1 = acquire 0x3dd8c8 failed (`tst w0,#1; csinv`), with
  records 8..11 free and not loaded. Probably a combination without an Arm model (normal in the original too) [H]; it does not depend on the 12.
- Effect seen by the user: previews not matching the names (Toadette above "Diddy Kong", coins below Mario/Ludwig) and, after the thread
  block, P7 variants window without a frame and choice stuck (probably waiting for the model [H]).

**Memory [D]:**
| heap | free measured | needed | conclusion |
|---|---|---|---|
| parent of BackgroundLoad = **startup TaskHeap 0x15b00000** (0x211852aad0, created at 0x603290 like the menu one) | 0x14b2d190 before, **0x102d170 (16 MiB) after BackgroundLoad** | +58 MiB | not enough: also enlarge the startup TaskHeap |
| BackgroundLoad [sys+0x4ed0] after 0x3da428 | 0x88080 (0.5 MiB) | +56.5 MiB | 0x881d10 → 0x17500000 |
| DriverBodySE [sys+0x4ee0] | 0x4218 | +13.2 MiB | 0x3d57b8 → 0x350e000 |
| parent of DriverBodySE/CourseResource (`sead::SystemManagers` 0xb04ffa78) | 0x9f8f0fc0 (2.5 GiB) after 0x3d5794 | +41.6 MiB | holds |
| parent of the startup TaskHeap (0x2118211948) | 0x9c7d5530 (2.4 GiB) | +58 MiB | holds |
| [sys+0x320] CourseResource in the menu | 0x2383ca0 → 0x103b30 after the ring | +27.6 MiB | 0x3d57f0 → 0x10004000 |
Eden with `memory_layout_mode=0` (4 GB, like Switch 1): the free amounts in GiB are those of the console [H].

## 8. S1-S3 result in Eden (4 Nov 2026)
Build `MK8DX_P7_MENU3D8=1` (REC16 = 1 by default with the previews; `MK8DX_P7_REC16=0` turns it off). Log: `step7b_data/eden_log_rec_s3_stress8.txt`.
- Startup: 4 words + 30 sites verified, sys 0x9a50 -> 0xb4f0, records 12..15 built in 8 lists, **32 heaps created, 0 failed**
  (startup TaskHeap 0x15b00000 -> 0x19500000 in HeapCreateHook, BackgroundLoad 0x17500000, DriverBodySE 0x350e000). After: BackgroundLoad
  0x202e40 free, DriverBodySE 0x40dd8, startup TaskHeap 0x1647170 (before 0x102d170).
- Stress at 8 (characters and karts): **0 failed searches** in Driver/Emblem/Tire/TireSub/L71f0/Body/Wing, **0 m_Body guards**, sys+0x5050
  never stuck (max 42 frames), Driver/Emblem/TireSub/Body/Wing up to **16/16 locked** without -1. Previews follow the choices.
- Arm: -1 only as a failed acquire with free records (see §7), unchanged.
- The **coins** remain in cells P6-P8 (they do not depend on the records): to be analysed separately (S4 ring? fallback model).
- **4P stuck after the character choice (does not go to kart selection)**: does NOT depend on REC16 (same with `MK8DX_P7_REC16=0`);
  absent with `MK8DX_P7_MENU3D8=0` and with the 5 words of the 8-player flow off (`MK8DX_P7_FLOW8=0`). With the 8-player flow the menu in 4P has
  settings+0x180 = 8, KartDirector n = 8 and entries 4..7 valid (type 0, random characters); without it, 4/4 and descriptors 4..7 type 4.
  Log: `eden_log_flow8_4p_blocco.txt` / `eden_log_flow0_4p_ok.txt`. Regression of ada67de (4P was then verified only on the previews).

## 9. S4 result in Eden (4 Nov 2026)
Body/Wing ring with 9 entries (`MK8DX_P7_RING9`, default 1 with REC16): entries 5..8 at sys+0xb030 / 0xb290 (CtorExt), created and torn down like the
originals (RingFill/RingDown), part 0 reimplemented at N = 9 (0x89d668 / 0x89dae4), CourseResource 0x10004000 (0x3d57f0 `52a20000`).
- **Correction to the plan:** part 0 of Wing is NOT identical to that of Body: path `x2+0x138` (0x89dc58 `9104e054`, Body 0x89d7dc
  `add x20,x2,#0x88`) and loading of the entry **0x89bc70** (0x89dd00/0x89dd34/0x89dd70/0x89dda4/0x89ddd8/0x89ded0; Body 0x89b290).
  With the Body values Wing always ended up in the vt[0] fallback (log: 0/0/46/46).
- Startup: 4+4 entries created, 0 failed; CourseResource free after the ring 0x10b6e88 (Body) / 0x16a070 (after Wing).
- Stress at 8 (karts, gliders): Body reuse/free/eviction/fallback 4/5/0/0, Wing 7/2/0/0 (after the fix), 0 searches -1 (Arm aside),
  0 guards, 0 crashes. The **coins in P6-P8 remain**: they depend on neither lists nor ring (analysis in step7b_coin.md).
