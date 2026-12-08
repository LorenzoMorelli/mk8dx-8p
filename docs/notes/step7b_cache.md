# Step 7b – Menu model cache ("ModelSmartCacheList"): limits of 5 and 12 with 8 KartUnits

Date: 4 Nov 2026. Static analysis only (`img/main.ann.asm`, `img/main.bin`). Eden and GDB were not used and `src/` was not
modified. Verification: `step7b_data/cache_verify.py` -> `step7b_data/cache_verify.txt` (**189 OK, 0 FAIL**: 4-byte words,
`bl` targets, GOT/vtable qwords, strings and encoding of the proposed new word).
Labels: **[V]** = verified in the disassembly, **[H]** = hypothesis, **[D]** = data already measured in Eden (provided or in the logs).

---

## 0. Summary
- **The "5 caches" are not 5 model caches. They are a ring of 5 shared resfiles**, one per list, added to
  **12 records** with their own heap [V].
  - Each "ModelSmartCacheList" has **12 records of 0xc8**. They are keyed by 3 words and have a refcount per handle.
    Startup (0x3da428, "Stable" list) creates them with their own heap taken from sys+0x4ed0.
  - Only in the menu, 0x884bd8 adds a **ring of 5 entries of 0x98**: heap "ModelSmartCacheList(Menu) noname:%d" with parent
    [sys+0x320]. Lists involved: **Body** (sys+0x77f8, entries of 0x533333) and **Wing** (sys+0x8458, entries of 0x1b3333).
  - In part 0 of the record (0x89d668 / 0x89dae4) the **model's resfile lives in the ring entry**. The record
    builds the model on top of it in its own heap.
- **The ring does not protect entries in use [V].**
  - The comparison is made only on key0 (= body id [strong H]).
  - The entry's refcount is in practice 0/1: it only goes up in 0x89b290 and only goes down when the entry is evicted.
  - When the 5 entries are full, the victim is `(cursor+1) mod 5`, chosen round-robin. The refcount is decremented blindly and
    0x89b290 does **freeAll + memset 0** of the heap (0x8ad040) before loading the new body.
  - Every model built on that resfile is thus left without valid data. Moreover, **already built records are reused by key
    without rebuilding them** (0x3dd478). A KartUnit that returns to an already seen combination receives a model whose resfile has been
    rewritten, and the "m_Body" lookup returns 0xFFFF (0x68fffc). This is **exactly the observed failure** [strong H: the
    path is V, the trigger must be measured].
  - Sizing: the loads are serialised (one slot at a time), so 5 = 4 visible bodies + 1 loading,
    i.e. "4+1". With 8 units **9 = 8+1** is needed.
- **Trigger condition [H]:** the ring only works if the 8 players show **more than 5 different bodies** (different key0).
  If everybody has the same kart, the ring never evicts and the cause is another one. The first measurement (§4.3) is precisely this.
- **Second limit, only at 8P [V structure, H effect]: 12 records per list against 16 buffers.** There are 7 lists (Driver,
  Emblem, Tire, sys+0x71f0, Body, Wing, Arm) and each has 12 records. Every loading buffer L keeps its handle until the next
  reload. The count:
  - in 4P: 4 slots × 2 buffers = 8 ≤ 12;
  - in 8P: 8 × 2 = **16 > 12**.

  With more than 12 distinct locked keys (refcount > 0), the lookup returns **-1** and the handle is left without a resource
  (NULL). It does not give corrupted resfiles, but probably leads to a "kart without driver" or to a fallback model (the coins?) [H].
- **Memory:** bringing the two rings to 9 entries costs **+0x1b99998 (27.6 MiB)**. In [sys+0x320] (CourseResource) about
  2.8 MiB remain [D], so CourseResource must be enlarged (0x3d57f0: 0xe404000 → 0x10004000) or another parent must be used, after
  measuring it (§3).

---

## 1. Q1 – Structure of the lists and limits

### 1.1 sys object [V]
- `new(0x9a50)` at 0x3de9f4. The derived ctor is 0x3da070 (vt 0x1264980, GOT 0x1307280; base vt 0x12d1d90, base ctor 0x880c8c).
  The pointer is saved in mgr+0x808: `0x8ace44()` = `[0x8aba80()+0x808]`.
- At startup 0x881ce8 creates the **BackgroundLoad** heap of **0x13b00000** in sys+0x4ed0 (0x881d10/0x881d3c), then calls vt+0x90 =
  **0x3da428**, which creates all the "Stable" lists: 12 records per list, each with its own heap taken from sys+0x4ed0.

| list | sys offset | records | heap per record | creation | lookup |
|---|---|---|---|---|---|
| Driver | 0x5060 | 12 × 0xc0 | 0x500000 | 0x3dac38 | 0x88e6f4 |
| Emblem | 0x59f8 | 12 × 0xb0 | 0x2147a | 0x3daf80 | 0x88f0c0 |
| Tire | 0x62c0 | 12 × 0xb0 | 0x100000 | 0x3db2c0 | 0x88fecc |
| ? | 0x71f0 | – | – | ctor 0x881524 | 0x88fb0c |
| **Body** | **0x77f8** | 12 × 0xc8 | 0x533333 | 0x3db600 | **0x88f5b4** |
| **Wing** | **0x8458** | 12 × 0xc8 | 0x1b3333 | 0x3db958 | 0x890374 |
| Arm | 0x90b8 | 12 × 0xc0 | 0x119999 | 0x3dbcb0 | 0x890944 |

Total Stable ≈ 0xa98f5ac (169.6 MiB) inside BackgroundLoad. Arm ends at 0x90b8+0x998 = **0x9a50 = end of sys**.

### 1.2 Body/Wing list (0xc60 bytes) [V]
| offset | content |
|---|---|
| +0x000..+0x960 | **12 records × 0xc8**. Ctor at 0x8815f0..0x881640, step 0xc8, end 0x8158 = 0x77f8+0x960 |
| +0x960..+0xc58 | **5 entries × 0x98** (ring), ctor 0x88629c / 0x886460 |
| +0xc58 | record cursor (modulo-12 round, 0x88f6ec/0x88f808); the ctor zeroes it (0x881654: sys+0x8450) |
| +0xc5c | ring cursor (modulo 5); 0x884f2c zeroes it (0x884f60) |
| +0xc60 | start of the next list (Body+0xc60 = 0x8458 = Wing, Wing+0xc60 = 0x90b8 = Arm) |

**Record (0xc8):**
- +0 vt: Body 0x12d22e8 (GOT 0x1310468), Wing 0x12d2348;
- +0x8/+0xc/+0x10 key. For the Body [strong H, from the same key in the race preload 0x3dc3c8] it is (desc+0 = body,
  desc+0xc = character, byte desc+0x10 = variant);
- +0x18 own heap (Stable);
- +0x20/+0x28/+0x30 resources of parts 0..2;
- +0x38 refcount (number of handles);
- +0x3c loaded, +0x3d used;
- +0x40 FixedSafeString<64> (name);
- **+0x98..+0xb8 = 5 pointers to the ring entries**, **+0xc0 = &ring cursor**. They are written by 0x884f2c (loop 0x885260,
  `cmp x8,#0x960`, 12 records); 0x3db600 zeroes them at startup (0x3db674/0x3db67c).

**Entry (0x98, base class of the record):** vt 0x12d2330 (GOT 0x1310528, vt[0] = 0x89b3b8), key +0x8..+0x10 (ctor -1), +0x18 heap,
+0x20.. resfile, +0x38 refcount, +0x3c loaded, +0x40 name.

**Can it be extended in place to 9? No [V].**
- Right after the 5 entries there are the cursors and then the next list.
- In the record, after +0xc0 the next record begins.
- The code is unrolled for 5: 0x89d668 reads rec+0x98, +0xa0, +0xa8, +0xb0 and +0xb8 one by one, and the modulo is `cmp #3 / csinc` +
  `cmp #5` (0x89d97c..0x89d988, Wing 0x89ddf8..0x89de04).
- The 4 extra entries must therefore go **outside the object** (mod memory), and part 0 of the records must be reimplemented with N = 9.
  Relocating sys is not needed.

### 1.3 All the loops and limits [V]
| site | limit | role |
|---|---|---|
| 0x884f2c: 0x8850e4 / **0x885250** | `cmp #5` | creates the 5 entries (branch with name / noname branch) |
| 0x8852b8: 0x885470 / 0x8855dc | `cmp #5` | same for Wing |
| 0x885284 / 0x885610 | `cmp x8,#0x960` | 12 records: rec+0x98..+0xc0 = entries 0..4 + &cursor |
| 0x89d6a0..0x89d7d0 (Wing 0x89db1c..) | 5 unrolled reads | looks for the entry with equal key0 and refcount ≥ 1 |
| 0x89d814..0x89d968 | 5 unrolled branches | first entry with +0x3c = 0 → 0x89b290 |
| 0x89d970..0x89da18 (Wing 0x89ddec..) | modulo 5 | victim = (c+1) mod 5, refcount−−, 0x89b290 |
| 0x88f5b4 (and 0x890374, 0x890944, 0x88e6f4..) | `cmp #0xc` + 12 unrolled checks | lookup, then free record, then round on refcount ≤ 0 |
| 0x88f4d4, 0x890290, 0x890858, 0x88f914 | `cmp #0xc` + csel | record index in the handle (≥ 12 → 0) |
| 0x3db600 / 0x3db958 / 0x3dbcb0 | `cmp #0xc` | creation of the record heaps (startup) |
| 0x883790 / 0x8838f4 | 12 unrolled | zeroing of the records in the ctor |
| 0x3dbff0 / 0x3dc340 | `cmp #0xc` | preload and race marks |

No 4-loops in the lists. The destruction of the entries does not exist as a separate function: 0x884f2c **recreates them at every menu init**
overwriting entry+0x18. The release goes through the destruction of the parent [H].

---

## 2. Q2 – Assignment, reuse and path to the model without m_Body

### 2.1 From the handle to the record [V]
- The loading buffer L (ctor 0x890ddc, one per slot and per buffer: sys+0x160/+0x168) contains one handle per list. The
  Body handle is at L+0x3e0, vt 0x12d2a20: +0x28 = lookup 0x88f44c, +0x30 = release 0x88f898.
- 0x892338(L, desc) → 0x895a44: **first releases** (vt+0x30, which decrements the record's refcount and zeroes +0xa8), **then looks up**
  (vt+0x28).
- 0x88f5b4(list, key) follows this order:
  1. record with +0x18 ≠ 0, loaded and equal key;
  2. otherwise the first with +0x3c = 0;
  3. otherwise a modulo-12 round from the cursor +0xc58, which only chooses records with **refcount ≤ 0** (0x88f744).

  If it finds nothing it returns **-1** (0x88f840). The handle saves the index in +0x98 and takes `rec+0x20+part*8`
  (0x88f4f4); with -1 it stays NULL.
- 0x3dd478(record, key): **if refcount ≠ 0 or if the key is equal and the record is loaded, it does not rebuild** and only does
  refcount++. Otherwise it runs 0x8ad040 on the record's heap and calls vt+0x10 for parts 0..2.

### 2.2 Part 0 of Body/Wing: shared ring (0x89d668 / 0x89dae4, only if rec+0x98 ≠ 0, i.e. in the menu) [V]
1. **Lookup:** takes the entry with `ref ≥ 1 && entry.key0 == rec.key0` (priority e4 > e3 > … > e0). It uses it without
   incrementing anything: `vt+0x18(rec, x2+0x88, entry+0x20)`, i.e. builds the record's model from the **entry's resfile**.
2. **Free entry** (+0x3c = 0): `0x89b290(entry, key, path, 1)`: loads and does ref++.
3. **Eviction:** `c = cursor; c = (c > 3) ? 0 : c+1` (up to 5 attempts for a non-null entry). If `ref ≥ 1` then `ref−−`
   (0x89da20), then `0x89b290`, then `cursor = c`. In 0x89b290:
   - if ref (after the decrement) is ≠ 0, it does not reload and returns the resfile **of the other body**;
   - if it is 0, it does **0x8ad040 (freeAll + memset 0 of the whole entry heap)** and then loads the new body.
4. If everything fails: vt[0] loads into the record's heap (fallback).

The entry's refcount only goes up in 0x89b290 and only goes down on eviction. The reuse of step 1 does not touch it and no record release
decrements it (record vt: +0x8 = 0x88645c = `ret`). It is therefore 0 or 1 and **does not count the users** [V on the paths
found]. The eviction does not look at who uses the entry.

### 2.3 Failure path [path V, trigger H]
Situation: P1..P8 have at least 6 different bodies (key0), and only one is loaded at a time.
1. Player a shows the combination Ka = (body Ba, character, variant). Record Ra has part 0 built on the resfile
   of entry ej (Ba).
2. Other players change and load new bodies. After 5 round-robin evictions it is ej's turn: `ref 1→0`, then 0x8ad040 (memset), then Bnew.
   The resfile under Ra's model (in use or only in cache with refcount 0 but "loaded") is now another body or is zeroed.
3. Player a goes back to Ka, or another player chooses Ka. 0x88f5b4 finds Ra by key and 0x3dd478 **does not rebuild**.
   The handle receives Ra's part: the callback 0x16f08c → 0x16eddc → 0x16e0cc → 0x1724c0 → **0x122cd4 looks up "m_Body"** in
   a model whose material dictionary points to rewritten data → **0x68ff80 = 0xFFFF → 0x68fffc jumps to 0**. The
   thread 0x618610 dies and sys+0x5050 stays at 5 [D]. It can happen to **any** unit, even 1 or 2 [D].
   - With the subsequent guards: "float as pointer" reads and crash later on (0x16e13c → 0xd6318 → 0x690ea8 → 0x6dd30c) [D],
     consistent with a resfile that belongs to another body.
4. **Why 4P holds and 8P does not:**
   - in 4P the visible bodies are at most 4 and the loads are serialised: 4 + 1 = 5 entries, so in character selection the ring
     does not evict a body in use (the fifth entry serves whoever changes);
   - in 8P 8 + 1 are needed. With 5 entries, every round of 8 loads evicts bodies still visible or in cache.

   If the bodies are all equal, the ring uses a single entry and **never evicts**: to be measured (§4.3).

### 2.4 Another structure with the same "8 > 4" effect: 12 records per list [V structure, H effect]
- The buffers with locked handles in the menu are slots × 2:
  - in 4P they are 8;
  - in 8P they are 16, all with double buffer at cur = 1 and both d38 ≠ 0 [D, log 7b13].
- In the menu 0x884bd8 calls 0x892018 on the 12 defaults sys+0xf8.. (0x884c10..0x884c6c) [V]: probably releases them [H], so they do not lock records.
- When L[1-cur] of slot k reloads, it first releases its own handle and then looks up. The other 15 stay locked: if the distinct
  locked keys are ≥ 12, 0x88f5b4 returns -1 and the part is NULL.
- It applies to **all 7 lists**: with 8 different characters Driver runs out before Body.
- Expected effect: no corruption, but kart without driver or without body, then a probable fallback (coins seen in P6-P8) [H]. If
  the kart gets a fallback model without the m_Body material, we reach **the same crash of 0x122cd4**. This too must be
  distinguished with the logs (§4.3).
- Remedy in the original flow: records from 12 to **16** for each list. They are embedded arrays followed by the next list and
  the index is limited to 12 in about 15 sites. The work is much bigger and is worth tackling only if the measurement requires it.

---

## 3. Q3 – Memory
- **Parent of the menu entries = [sys+0x320]** (0x884d00) [V]. Nobody writes to sys+0x320 with a direct `str` (search over
  all of main), so the value comes from an indirect path [H]. That it is the **"CourseResource"** heap is told by the measurement already
  made [D].
  - CourseResource is born in **0x3d5794** (`obj+0x10`, 0x3d5814/0x3d5818, size **0xe404000** from 0x3d57f0/0x3d57f8), after
    "DriverBodySE" 0x279e000 (0x3d57e4) and with the same parent x1. 0x3d5794 is a virtual method (vt 0x1264050, d50758) without
    direct `bl`.
- **Cost of the ring:**
  - original: 5×0x533333 + 5×0x1b3333 = **0x227fffe (34.5 MiB)**;
  - at 9 entries: 0x3e19996 (62.1 MiB);
  - **difference: +0x1b99998 (27.6 MiB)** plus the heap headers (a few KiB).
- **Where to take it** (to be measured first with `MaxAlloc`, i.e. vt+0x80(h, 8) as in `m3d8::MaxAlloc`):
  1. **Enlarge CourseResource**: 0x3d57f0 `52a1c800` → **`52a20000`** (movz w0,#0x1000,lsl#16; the movk 0x3d57f8 `72880000` stays)
     = **0x10004000** (+0x1c00000 = 28 MiB). A 28 MiB margin is needed in the parent of 0x3d5794, unknown today. Effect also in
     race: a bigger CourseResource is harmless if the parent can hold it [H].
  2. Create the 4 extra entries with parent **sys+0x4ed0 (BackgroundLoad, 0x13b00000)**. It contains about 169.6 MiB of Stable records
     plus the object sys+0x4ca8 (0x703333); the free space is to be measured. The heaps stay alive for the whole game, like the Stable
     records: no lifetime problems, but 27.6 MiB stay occupied also in race.
  3. Menu scene heap (already brought to 0x10000000): right lifetime, free space to be measured.
- **Other CourseResource users in the menu:** in the menu the 10 entries use it plus what was there before (about 190 MiB already occupied
  when 2.8 MiB remain) [D/H]. I did not find the static list of the other users; a log of the free space before and after 0x884bd8 is needed.
  In race it is used by the course and maybe by the same entries: the rec+0x98 pointers are not zeroed outside the menu [V: no other
  writer], so in race 0x89d668 keeps using the menu ring. The extra entries must have the **same lifetime** as the 5
  originals (same parent, created at the same point).

---

## 4. Q4 – Minimal "original flow" plan (ring from 4+1 to 8+1)

### 4.1 Patches/hooks (words verified in `cache_verify.txt`)
1. **`CacheRingCreate`**, trampoline on **0x884f2c** (`d10383ff`) and **0x8852b8** (`d10383ff`):
   - calls `Orig(list, size, parent, 0, 0)`;
   - if the 8P option is active and `list ∈ {sys+0x77f8, sys+0x8458}`, it prepares `ext[l][0..3]`, i.e. 4 entries of 0x98 in the
     mod memory, as 0x88629c does:
     - vt = `[GOT 0x1310528]+0x10`, key = -1, +0x18..+0x3d = 0;
     - heap = `0x605128(size, &name, parent, 8, 1, 0)` with name "ModelSmartCacheList(Menu) noname:5..8", then `0x8ad040(heap)`;
     - the parent is the same `parent` (§3, option 1) or the alternative parent chosen after the measurement.
   - If 0x605128 returns NULL, the entry stays with heap = 0 and the replacement function skips it (log).
2. **`CacheRingPart0`**, trampoline on **0x89d668** (`d101c3ff`) and **0x89dae4** (`d101c3ff`), only for part 0 in the menu.
   Only game functions are used (0x89b290, vt+0x18, vt[0]); the algorithm is the same, with N = 9:
   ```cpp
   // E[0..4] = rec+0x98..+0xb8 (originals), E[5..8] = ext[l][0..3]; cur = *(int*)rec[+0xc0]
   if (part != 0 || !*(void**)(rec+0x98) || !mod8) return Orig(rec, part, x2);
   void* path = x2 + 0x88; Entry* hit = nullptr;
   for (int i = 0; i < 9; i++) if (E[i] && E[i]->ref >= 1 && E[i]->key0 == rec->key0) hit = E[i];   // last one wins
   if (hit) return rec->vt18(rec, path, hit->res);
   for (int i = 0; i < 9; i++) if (E[i] && E[i]->heap && !E[i]->loaded && Fn89b290(E[i], &rec->key, path, 1)) return rec->vt18(rec, path, E[i]->res);
   int c = *cur; Entry* v = nullptr;
   for (int t = 0; t < 9 && !v; t++) { c = (c > 7) ? 0 : c + 1; v = E[c]; }
   if (v) { if (v->ref >= 1) v->ref--; void* r = Fn89b290(v, &rec->key, path, 1); *cur = c; if (r && v->res) return rec->vt18(rec, path, v->res); }
   return rec->vt0(rec, path, 1);
   ```
   Note: the comparison and the cursor stay those of the game (key0, round). Only the limit 5 → 9 is extended, as requested. The
   cursor stays in list+0xc5c (rec+0xc0).
3. **Memory**: 0x3d57f0 `52a1c800` → `52a20000` (CourseResource 0x10004000), **only if** the log shows that the parent of
   0x3d5794 has at least 28 MiB free. Otherwise the alternative parent in point 1 is used.
4. For now nothing on 12 → 16 records: it is done only if the log of §4.3 shows failed lookups.

### 4.2 Risks
- **Lifetime and race:**
  - if 0x884f2c is called again (new entry into the menu), the extra entries must be recreated like the originals. With the same
    parent destroyed as a whole, the old pointers stay dangling until recreation;
  - in race, rec+0x98 ≠ 0 stays [V], so the replacement also works there on 9 entries. It is harmless if the heaps are alive, but with
    the CourseResource parent it must be checked on entering the race. Caution: apply the replacement only with
    KartDirector+0xe9 = 1 and use Orig otherwise. **Warning:** Orig with cursor > 4 stays valid, because the game does
    `c > 3 ? 0 : c+1`.
- **Thread:** 0x89d668 runs in the loading thread (0x618610). The mod must not do heavy logging or allocate there.
- **Wing:** same logic, but its heaps are 0x1b3333; use the `size` passed.
- **If the cause is §2.4** (records), the ring of 9 is not enough: 12 → 16 records are also needed, or fewer distinct locked keys.
- **Memory in race** with the enlarged CourseResource parent: to be verified on the first 8-player race.

### 4.3 What to measure (logs only, no GDB)
1. **Ring trigger.** Log of the trampoline 0x89d668/0x89dae4 (part 0), printed after Orig:
   - record index `(rec - list)/0xc8` and 3-word key;
   - branch taken: reuse / free entry / **eviction** / fallback;
   - the 5 entries (key0, ref, loaded) and the cursor.

   "Epoch" counter per entry in the mod: +1 when key0 changes.
2. **Use of expired resfiles.** Log-only trampoline on 0x3dd478 (`f81c0ff7`). When it returns without rebuilding
   (refcount ≠ 0, or equal key and loaded), compare the epoch of the entry used by that record (saved at point 1) with
   the current one. **"STALE" before the crash = cause confirmed.**
3. **Record exhaustion.** Trampoline on 0x88f5b4, 0x890374, 0x890944 and 0x88e6f4 (`d10183ff`/`d10103ff`): log when
   they return -1, with the list and the 12 refcounts.
4. **Keys:** body (desc+0) and character (desc+0xc) of each slot in 0x88259c (already hooked). If the distinct bodies are ≤ 5,
   the ring is ruled out.
5. **Memory:** `MaxAlloc([sys+0x320])` before and after 0x884bd8. `MaxAlloc(x1)` on entering 0x3d5794. `MaxAlloc([sys+0x4ed0])`
   in the menu.
6. **After the fix:** same stress with 8 cursors. Expected:
   - 0 STALE events, 0 returns of -1, 0 MatFind 0xFFFF;
   - sys+0x5050 never stuck at 5 for more than 120 frames;
   - ring cursor cycling over 0..8.

---

## 5. Summary
1. The "5 caches" are a **ring of 5 shared resfiles** (heap "Menu noname:%d" in [sys+0x320]) only for **Body** (sys+0x77f8, entries
   0x533333) and **Wing** (sys+0x8458, 0x1b3333). It is created by 0x884f2c/0x8852b8 (`cmp #5` at 0x885250/0x8855dc), at 0x960+i*0x98
   in the list. The pointers are in the **12 records** (rec+0x98..+0xb8, +0xc0 = &cursor at list+0xc5c) [V].
2. Each list also has **12 records of 0xc8** with own heap (Stable, startup 0x3da428 from BackgroundLoad 0x13b00000), a 3-word key and a
   refcount per handle. The lookup 0x88f5b4 (12, round over records with refcount ≤ 0) returns -1 if all are
   locked [V].
3. Part 0 of the record (0x89d668/0x89dae4) builds the model on the **resfile of the ring entry**: key0 = body
   [strong H]. The eviction is round-robin (modulo 5, 0x89d97c..), with refcount decremented blindly and **freeAll + memset** of the heap
   (0x89b290 → 0x8ad040), without checking who uses the entry [V].
4. Already built records are reused without rebuilding them (0x3dd478). If their entry has been evicted, the model points to a
   rewritten resfile and **0x122cd4 does not find m_Body** (0x68fffc, index 0xFFFF): this is exactly the observed failure, on
   any unit.
5. Sizing: the loads are serialised, so 5 = 4 visible + 1 loading. **At 8 you need 9.**
6. Trigger to be measured: the ring only evicts with **more than 5 distinct bodies** among the 8 players.
7. Second limit only at 8P: 16 buffers with handles (8 slots × 2) against **12 records** in **all** 7 lists. It gives NULL, not
   corruption, but with a fallback it can lead to the same crash. To be distinguished with the logs; it is extended only if needed (big
   work).
8. It cannot be extended in place: the Wing list immediately follows the Body (+0xc60) and the code is unrolled for 5. 4 extra entries
   in the mod and part 0 reimplemented with N = 9 are needed (trampolines on 0x884f2c, 0x8852b8, 0x89d668 and 0x89dae4, all `d10383ff`/`d101c3ff`).
9. Memory: **+27.6 MiB** (0x1b99998). CourseResource has about 2.8 MiB free, so it must be enlarged (0x3d57f0 `52a1c800` →
   `52a20000`, 0x10004000) if the parent can hold it; alternatively BackgroundLoad or the scene heap is used, after a `MaxAlloc`
   measurement.
10. Next session: log-only build (§4.3, points 1-5). If STALE events appear, §4.1 is applied; if -1 appear,
    12 → 16 records are planned.
