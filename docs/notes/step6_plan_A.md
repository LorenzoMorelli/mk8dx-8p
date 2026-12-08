# Step 6 – plan A: "PC=0" crash in race with 8 locals (manager M, locals array of 4)

Main 4.0.1 (BID 158C0C73...), offset = `../img/main.bin`. Convention: **[VERIFIED]** = read in the disassembly
(address cited) or in the debugger log; **[HYPOTHESIS]**; **[TO BE VERIFIED AT RUNTIME]**.
Annotated extracts in `step6_data/`:

| file | content |
|---|---|
| `a_m_class.asm` | new M (0x9c190), ctor 0xa8c00, initialization +0xa0/+0xe0, vt+0xa8, vt+0xc0 |
| `a_reg_ac290.asm` | kart registration 0xac290 (unbounded write into +0xa0, clamp of +0xe0) |
| `a_loops_locals.asm` | all readers of +0xa0[] and +0xe0[] (0xaa16c, 0xaa888, 0xab4a8, 0xb1f54), audio pan 0x7586c |
| `a_clobber_c0_d8.asm` | writers of +0xc0/+0xc8/+0xd0/+0xd8 (scalar pointers right after the array) |
| `a_f0_views.asm` | +0xf0 view→kart, 0xaa068, 0x84278, 0x76bf0 (4 unrolled viewports) |
| `a_descr.txt` | descriptor d = K+0x258: vtable, methods vt[0]/vt[0x58]/vt[0x98]/vt[0xa0] |
| `a_patches.txt` | 15 patches of option A: original word (read from main.bin) → new (verified with llvm-objdump) |

## 0. Summary

The crash is fully explained as follows [VERIFIED]: `M+0xa0` is a **K\*[4]** array filled without limit by
0xac364 (`str x19,[x9,x8,lsl #3]`, x8 = M+0x104). With 8 locals, locals 4..7 end up in +0xc0, +0xc8, +0xd0,
+0xd8, which are **other members** (scalar K pointers) rewritten every frame; +0xd8 is zeroed at 0xaa3dc
(in 0xaa38c, called by 0xaa16c *before* the loop). The loop 0xaa1ac-0xaa1f4 (`i < M+0x104` = 8) reads
K = [M+0xd8] = 0 for i = 7: Eden returns 0 on unmapped reads (gdb: "Cannot access memory at 0x250",
x20 = 0, x8 = 0, x21 = 7), so `d = [0+0x258] = 0`, `vt = 0`, `blr [0+0xa0] = 0` → PC = 0. On hardware it would be
a data abort at 0xaa1b8. The same array is read, always with `i < +0x104`, also by 0xaa888, 0xab4a8 (M vt+0xd0)
and 0xb1f54 (CPU kart): all of them would have given the same problem right afterwards.

Recommended fix: **option A** (relocation of +0xa0 and +0xe0 at the end of M by enlarging the allocation to
0x3080): 15 one-word patches + 2 small trampolines (ctor, registration). The +0xf0 array (view→kart) must **not**
be touched now: it is limited upstream by 0x76bf0, which only knows 4 viewports (§1.4).

## 1. Classes M and K

### 1.1 Who creates whom [VERIFIED]
- **G** = "race" object with a list of subsystems (vtable 0x11b6768, GOT 0x12fb760; vptr 0x11b6778).
  0x9c044 (G vt+0xa8, references `BGM_COURSE_IN_Cnsw18`) creates the subsystems with `0x5faae0(size, 8)` and puts them in
  G+0x58[G+0x64]: G+0x848 (0x70 B, ctor 0xa8584), **G+0x850 = M** (0x2978 B, ctor 0xa8c00, at 0x9c190-0x9c1e8),
  G+0x858 (0x550, 0xb80ac), G+0x860 (0x550, 0xb7504), G+0x868 (0x70, 0x95d34), G+0x870 (0x590, 0x8db94),
  G+0x878 (0x1080, 0x7eaa4), G+0x880. Every subsystem has +0x28 = G.
- **M**: vtable 0x11b7610 (GOT 0x12fb970), vptr 0x11b7620 = main+0x11b7620 (= 0x8129e620 in the dump with base
  0x800e7000). **Only** allocation: 0x9c190 `mov w0,#0x2978` (52852f00) + 0x9c19c `bl 0x5faae0` + 0x9c1a4
  `bl 0xa8c00` (only caller of the ctor). sizeof(M) = **0x2978**.
- **K**: vtable 0x11b7748 (GOT 0x12fb980), vptr 0x11b7758. Ctor 0xabb8c(K, kart) called only from 0x16cef8 in
  0x16ce98, with `0x5faae0(0x1700, 8)` (sizeof(K) = 0x1700); 0x16ce98 is called from 0x16cc04 in 0x16cacc with
  x0 = unit+0x40 (kart index of KartUnit, STRUCTS) and the result goes into unit+0x28. K+0x28 = M (0x16cf00),
  K is inserted in the list M+0x50 (0x16cf10-0x16cf4c, M+0x60++). So **one K per kart (12)**, component of
  KartUnit.
- Meaning [strong HYPOTHESIS]: M = per-race manager of karts on the "presentation" side (LOD/update: splits the Ks into
  two lists +0x70/+0x88 with budget min(+0x110, +0x60) against +0x10c views in 0xaa38c; computes the distances from the
  locals in 0xaa888/0xb1f54 and sets timer K+0x208 = 0x78). K = controller per kart (K+0x260 object 0x2438 B
  ctor 0xbcb5c, K+0x50 object 0x128 B 0xa37c4).

### 1.2 Crash chain [VERIFIED]
`0x6263c0 → 0x621b34 → 0x9abb0` ("Director" base, vt+0x118 at 0x9ac58) `→ 0x9e148` (G vt+0x118; loop
0x9e270 over the subsystems G+0x58 with 0x7a9140 = vt+0x30) `→ 0xa8720` (**M vt+0x30 = M::calc**; 0xa874c is in
the middle of the function) `→ vt+0xc8 = 0xaa16c` → `blr` at 0xaa1c8.
M::calc 0xa8720: if !M+0x6c → vt+0xc8 (0xaa16c), then for each K of the list +0x50 `vt+0x30`, then `vt+0xd0`
(0xab4a8). 0xaa16c calls in order 0xaa208 (views, +0xf0), 0xaa38c (LOD lists, zeroes +0xd8), 0xaa888
(locals vs others), 0xaae94 (+0xd0), then the crash loop (counts in +0x108 the locals with `!d->vt[0xa0]` and
0x1422ac(d)).

### 1.3 Who calls 0x9d4a0 and 0xac290 – correction to the brief
- **0x9d4a0 is not M's**: it is in G's vtable (slot 0x11b6830 = G vt+0xb8). It writes **G+0x104** = settingsA+0x180
  (0x9d4bc-0x9d4c0), G+0x115, G+0x114, calls G+0x878 (0x94be0, 0x95318) and frees G+0x848/+0x860/+0x870 if they are not
  needed [VERIFIED]; moment: race start [HYPOTHESIS]. M+0x104 instead is only the counter of registered locals:
  written by 0xac3a4 (++), zeroed by 0xa8d44 (M vt+0xa8) [VERIFIED]. In the dump M+0x104 = 8 → 8 registrations.
- **0xac290 = K vt+0x20** (slot 0x11b7778). The direct caller was not identified (virtual dispatch from the
  framework); it is executed once per K at actor init [HYPOTHESIS], indirectly confirmed by the dump
  (8 locals registered out of 12 Ks, K7 with +0x1640 = 1).

### 1.4 Members of M sized on locals / views

| offset | type | content | writers | readers | extendable in place? |
|---|---|---|---|---|---|
| +0xa0 | K\*[4] | Ks of the locals in registration order | ctor 0xa8d14/0xa8d24 (=0); 0xac360/0xac364 (index = +0x104, **unbounded**) | 0xac36c; 0xaa1b0/0xaa1b4 (crash loop); 0xaaa20/0xaaa24 (x25) + 0xaaa2c/0xaaa3c/0xaaa88/0xaab0c/0xaabb0; 0xaad58/0xaad7c/0xaae30 ([0], only if +0x104==1); 0xab4d0/0xab4f0.. (vt+0xd0); 0xb2070/0xb2074 (K 0xb1f54, `mov w14,#0x14` = 0xa0/8) | **no**: +0xc0..+0xd8 are 4 different K pointers |
| +0xc0 | K\* | "best" local (+0x1644 minimum) | 0xac39c (if count==0), 0xaaa30 | 0xaaa10, 0xa09fc (G) | – |
| +0xc8 | K\* | last K with +0x1644 == 0 | 0xa8ed8, 0xaac58, 0xaacb8 | – | – |
| +0xd0 | K\* | chosen in 0xaae94 | 0xab050 | 0xaa0c8 (0xaa0bc, called from 0x84140/0x84150) | – |
| +0xd8 | K\* | chosen by distance | 0xaa3dc (=0 every frame), 0xab230, 0xab39c, 0xab464 | 0xab118, 0xab1a4, 0xab2fc, 0xab388 | – |
| +0xe0 | s32[4] | local i → kart id (K+0x1624) | ctor 0xa8d18/0xa8d30 (=-1); 0xac374-0xac380 (`cmp w8,#4; csel` → i≥4 writes [0]) | 0xaa9e4-0xaa9f0 (`cmp x26,#4`), 0xaad9c ([0]) | no (+0xf0 right after) |
| +0xf0 | s32[4] | view → kart id | 0xaa2c8 (`stp x8,x8` = -1 ×4 every frame), 0xaa2fc ([0]), 0xaa350-0xaa35c (`cmp w0,#4`) | 0xaa06c-0xaa078 (0xaa068, `cmp w1,#4`) | no (+0x100 n karts, +0x104 n locals) |
| +0x100 | s32 | n K in list (copy of +0x60) | 0xa8ef0 | 0x76ecc | – |
| +0x104 | s32 | n registered locals | 0xac3a4, 0xa8d44 | 0xaa19c, 0xaa1e8, 0xaa9b0, 0xaabf8, 0xaace0, 0xab4b0, 0xac350, 0xac35c, 0xac368, 0xac394, 0xb1898, 0xb2054, 0xb48c4, 0xb4bec | – |
| +0x108 / +0x10c | s32 | n active locals (0xaa16c) / n views with kart (0xaa208) | 0xaa1a4.., 0xaa2d0.. | 0xaa3c4, 0x8427c (`1..4`, `cmp w8,#3`) | – |

Notes [VERIFIED]:
- There are no fixed-index accesses 1..3 (+0xa8/+0xb0/+0xb8) on M: the occurrences in 0xa7cec/0xa7d2c/0xa7d60 are
  vtable dispatches (x8 = vtable).
- Searches done: all `ldr xN,[xM,#0x850]` of the binary (105, only 5 touch fields of M: 0x76ecc, 0x8427c,
  0xa09fc, 0xac350, 0xac35c), the `ldr [K+0x28]` in 0x60000-0x200000 (readers of +0x104: 0xb1898, 0xb2054, 0xb48c4,
  0xb4bec), the external callers of M's methods (0xa9ff8 ← 0x7733c/0x773bc/0x8d174/0xa09b8; 0xaa034 ← 0x76ee8/
  0x966f8; 0xaa068 ← 0x84308; 0xaa0bc ← 0x84140/0x84150), the idiom `add xN,xM,#0xa0` + `[xN,x,lsl #3]` over the whole
  binary (only 0xaa1b0, 0xac360) and `mov wN,#0x14` + `[x,xN,lsl #3]` (only 0xb2070), and `cmp #4` followed by
  `#0xe0]/#0xf0]` (only the sites in the table; 0x76f20/0x926e0/0x94168 are other classes). The fields +0xe0/+0x100/+0x108
  read via `[x+0x28]` in 0x83c84/0x841b4/0x841cc/0xaa8c8/0xa8d74 belong to **G**, not to M.
- K+0x162c = local index (0xac354), read only by 0xb48d0/0xb4bf8 for 0x7586c (audio pan: idx > 3 or n outside
  2..4 → 0.0, harmless).
- +0xf0: the value written is the view index returned by 0x76bf0(obj, kart), which compares the kart only with the
  viewports 0..3 of the Scene (Scene+0x40/+0x4c, +0x58/+0x64, +0x70/+0x7c, +0x88/+0x94; otherwise -1). So
  w0 ≤ 3 and the write at 0xaa35c never leaves the array until views 4..7 are given to the game logic.
  In the dump +0xf0 = {0,-1,-1,-1}, +0x10c = 1: "one view" branch (0x878e40 true, 0xc8f48 → kart 0) [VERIFIED log].

## 2. Fix for 8 locals

### 2.1 Option A – relocation at the end of M (RECOMMENDED)
New layout: **M+0x3000 = K\*[8]** (ex +0xa0), **M+0x3040 = s32[8]** (ex +0xe0), sizeof(M) = **0x3080**.
0x3000 is chosen because `add xD,xN,#0x3,lsl #12` is encodable in one word (0x2978 is not); `ldr x,[#0x3000]`
(imm 0x600×8) and `ldrsw/str w,[#0x3040]` (imm 0xc10×4) too. Full table in `step6_data/a_patches.txt`:

| # | offset | orig | new | new instruction |
|---|---|---|---|---|
| SZ | 0x9c190 | 52852f00 | 52861000 | `mov w0,#0x3080` (new M) |
| A1 | 0xac360 | 91028289 | 91400e89 | `add x9,x20,#0x3000` (registration) |
| A2 | 0xaa1b0 | 91028276 | 91400e76 | `add x22,x19,#0x3000` (crash loop) |
| A3 | 0xaaa24 | 91028139 | 91400d39 | `add x25,x9,#0x3000` (0xaa888) |
| A4 | 0xab4d0 | 9102800e | 91400c0e | `add x14,x0,#0x3000` (vt+0xd0) |
| A5-7 | 0xaad58, 0xaad7c, 0xaae30 | f94052c8 | f95802c8 | `ldr x8,[x22,#0x3000]` |
| A8 | 0xb2070 | 5280028e | 5280c00e | `mov w14,#0x600` (K 0xb1f54) |
| A9 | 0xb2094 | d1004dcf | d117fdcf | `sub x15,x14,#0x5ff` (same loop, i+1) |
| E1 | 0xac374 | 7100111f | 7100211f | `cmp w8,#8` |
| E2 | 0xac380 | b900e109 | b9304109 | `str w9,[x8,#0x3040]` |
| E3 | 0xaa9e4 | f100135f | f100235f | `cmp x26,#8` |
| E4 | 0xaa9f0 | b980e108 | b9b04108 | `ldrsw x8,[x8,#0x3040]` |
| E5 | 0xaad9c | b980e2ca | b9b042ca | `ldrsw x10,[x22,#0x3040]` |

Plus two trampolines (the heap of 0x5faae0 is not guaranteed to be zeroed; the ctor initializes only the old offsets):

```cpp
namespace race8 {                                  /* kart manager M (G+0x850), step6_plan_A */
    constexpr uintptr_t kA0 = 0x3000, kE0 = 0x3040; /* K*[8], s32[8]; sizeof(M) 0x2978 -> 0x3080 (patch SZ) */

    HOOK_DEFINE_TRAMPOLINE(KartMgrCtorHook) {      /* 0xa8c00 M::M(M*) */
        static void Callback(uint8_t* m) {
            Orig(m);
            memset(m + kA0, 0, 8 * sizeof(void*));
            memset(m + kE0, 0xff, 8 * sizeof(int32_t));   /* -1 like the ctor at 0xa8d18 */
            Logging.Log("[mk8dx-8p] R0: M=%p created, size 0x3080", m);
        }
    };

    HOOK_DEFINE_TRAMPOLINE(KartRegisterHook) {     /* 0xac290 = K vt+0x20 (K*) */
        static void Callback(uint8_t* k) {
            Orig(k);
            if (!k[0x1640]) return;                                  /* not a local: no registration */
            uint8_t* g = *(uint8_t**)(k + 0x60);   if (!g) return;   /* like 0xac348 */
            uint8_t* m = *(uint8_t**)(g + 0x850);  if (!m) return;
            int n = *(int32_t*)(m + 0x104), i = n - 1;
            /* mirror in the old array for any readers that slipped through (vanilla semantics, max 4) */
            if (i >= 0 && i < 4) {
                ((uint8_t**)(m + 0xa0))[i] = ((uint8_t**)(m + kA0))[i];
                ((int32_t*)(m + 0xe0))[i]  = ((int32_t*)(m + kE0))[i];
            }
            Logging.Log("[mk8dx-8p] R1: M=%p local %d/%d K=%p kart=%d id=%d", m, i, n, k,
                        *(int32_t*)(k + 0x1620), *(int32_t*)(k + 0x1624));
            if (n > 8) Logging.Log("[mk8dx-8p] R1: ERROR %d locals > 8 (array +0x3000 overflows)", n);
        }
    };

    static void Install() {
        struct P { uintptr_t off; uint32_t orig, repl; const char* what; };
        static const P kM[] = {
            {0x9c190, 0x52852f00, 0x52861000, "R SZ new M 0x2978 -> 0x3080"},
            {0xac360, 0x91028289, 0x91400e89, "R A1 reg +0xa0 -> +0x3000"},
            {0xaa1b0, 0x91028276, 0x91400e76, "R A2 0xaa16c"},   {0xaaa24, 0x91028139, 0x91400d39, "R A3 0xaa888"},
            {0xab4d0, 0x9102800e, 0x91400c0e, "R A4 vt+0xd0"},   {0xaad58, 0xf94052c8, 0xf95802c8, "R A5"},
            {0xaad7c, 0xf94052c8, 0xf95802c8, "R A6"},           {0xaae30, 0xf94052c8, 0xf95802c8, "R A7"},
            {0xb2070, 0x5280028e, 0x5280c00e, "R A8 0xb1f54 base"}, {0xb2094, 0xd1004dcf, 0xd117fdcf, "R A9"},
            {0xac374, 0x7100111f, 0x7100211f, "R E1 cmp #8"},    {0xac380, 0xb900e109, 0xb9304109, "R E2 +0x3040"},
            {0xaa9e4, 0xf100135f, 0xf100235f, "R E3 cmp #8"},    {0xaa9f0, 0xb980e108, 0xb9b04108, "R E4"},
            {0xaad9c, 0xb980e2ca, 0xb9b042ca, "R E5"},
        };
        exl::patch::RandomAccessPatcher rp;                 /* input::Patch writes immediately: verify everything first */
        for (const P& p : kM)
            if (rp.Read<uint32_t>(p.off) != p.orig) { Logging.Log("[mk8dx-8p] R: %s does not match, M not relocated", p.what); return; }
        for (const P& p : kM) input::Patch(p.off, p.orig, p.repl, p.what);
        KartMgrCtorHook::InstallAtOffset(0xa8c00);
        KartRegisterHook::InstallAtOffset(0xac290);
    }
}
```
Note: `input::Patch` (main.cpp:540) writes the word immediately; for this reason Install first checks all the
original words and then writes (all or nothing): a partial relocation is worse than none.
The patches must be installed at startup (before G creates M), like the other module patches.

### 2.2 Option B – shadow table with hooks (not recommended)
It would need: an inline at 0xac360 (x9 → shadow table for count ≥ 4) and inlines at 0xac374/0xac380; REPLACE of 0xaa16c
(small, feasible) and of 0xab4a8 (small); but also the rewrite of **0xaa888** (0x60c B, with 1-local branch,
distances, timer +0x208, +0xc0) and of the loop in **0xb1f54** (K method, minimum distance from the locals), plus handling the
corruption of +0xc0..+0xd8 that would remain if 0xac364 were not diverted. More C++ code replicating game logic,
more points of divergence. Option A leaves the original code intact (only base and limits moved).

### 2.3 Comparison
| | A (relocation) | B (shadow) |
|---|---|---|
| sites | 15 words + 2 trivial trampolines | 3 inline + 2 REPLACE + 2 complex rewrites |
| game code reimplemented | none | 0xaa888, 0xb1f54, 0xaa16c, 0xab4a8 |
| 1-4P | identical (clamp 4→8 does not change i<4; mirror in the old array) | identical if the rewrites are exact |
| residual risk | reader of the old array that slipped through (covered by the mirror up to 4) | rewrite errors |

## 3. Descriptor d = K+0x258 [VERIFIED]
- Origin (0xac2a4-0xac2f8): sys4 = `0x7e7434()+0x190+4*8` (subsystem 4, the same one with +0x218 = G used at
  0xa8e90/0xaa910); O = [sys4+0x238]; **d = O+0x50[kart]** (kart = K+0x1620, clamp 12 at 0xac2e8). It is not "table+0x50
  of each one": it is the array of 12 pointers to O+0x50.
- d: vtable 0x11ba508 (GOT 0x12fc3f0), ctor 0x141a5c(d, kart): d+0x48 = `0x13d6f8(O, kart)+0x8` =
  [[O+0xc8]+kart*8]+0x8 (kart info object). Methods: **vt[0] 0x141e3c** = [d+0x48]+0xa8 (kart id → K+0x1624);
  **vt[0x58] 0x141ef0** = u8 [d+0x48]+0xd0 (human local → K+0x1640); **vt[0xa0] 0x141f80** = bit0 of
  [d+0x48]+0x1cf (status flag, [HYPOTHESIS] arrived/out of race); vt[0x98] 0x141f70 = bit6 of +0x1cd; 0x1422ac =
  bit1 of +0x1cd.
- Existence for locals 4..7: from the dump the d of K7 (0x2165f5c280) has vptr 0x812a1518 = main+0x11ba518 =
  vtable 0x11ba508+0x10 → valid; K11 (CPU) likewise. All the Ks were registered with their own d before the crash
  [VERIFIED log]. In the registration path there are no other arrays of 4: 0x8e414([G+0x878], K) is a `ret`
  (empty function) [VERIFIED]; 0xbcb5c (0x2438 object for K) and 0xa37c4/0xa380c do not depend on the local count
  [HYPOTHESIS, not read in depth].

## 4. After the crash: other limits of 4 on the race path
With option A the rest of M is fine: 0xaa1ac-0xaa1f4 (count +0x108), 0xaa888 (8 locals vs CPU, +0xc0),
0xab4a8 (OR of the flags K+0x164b/0x164c/0x164f/0x1650 → M+0x121..+0x124), 0xb1f54 (CPU: minimum distance from the locals)
all iterate over +0x3000[0..7]. Subsequent limits (in order of likelihood of appearing):

1. **Views 4..7 unknown to the game logic** [VERIFIED static]: 0x76bf0 only knows viewports 0..3 of the
   Scene → for the karts of locals 4..7 K+0x1628 = -1, M+0x10c ≤ 4, LOD lists (0xaa38c) computed as in 4P. Expected
   effect cosmetic (detail/update of karts seen only by the extra views). To be tackled with the views/HUD:
   then +0xf0 must also be relocated (0xaa2c8 reset ×8 with a pre-0xaa208 hook, 0xaa2fc, 0xaa350/0xaa35c, 0xaa06c/
   0xaa078) and 0x84278 (`cmp w8,#3` on 1..+0x10c, only with G+0x108 == 0x27).
2. **0x76dfc** (object G+0x888, from 0x9e260): per-view blocks 4 × 0x140 with `cmp x8,#4; csel` at 0x76f20, loop
   `i < obj+0x6c` [VERIFIED]. If obj+0x6c stays 4 no problem; if > 4, the blocks beyond the 4th overwrite the 0
   [TO BE VERIFIED AT RUNTIME: value of [G+0x888]+0x6c].
3. **0x551b28** (race page): +0x10 + i*8 with `cmp x21,#4; csel` (0x551bc4/0x551bec/0x551c0c), count +0x30 =
   raceMgr+0x178 (= 8) [VERIFIED]: locals 4..7 overwrite entry 0 (no overflow: +0x30 comes right after).
4. **0x49c938** (ready/applet in race): checks only the unrolled pads 0..3 (0x49c9a4-0x49ca14) and then
   `0x49ea60(n, n)` with n = +0x1628 [VERIFIED]: no crash, locals 4..7 are not checked.
5. Per-player audio 0x13e59c (table 0x131f32c, +0xc0 objects ≤ 4) and pan 0x7586c (harmless, §1.4)
   [0x7586c VERIFIED; 0x13e59c only the beginning read, limit from the step 4 catalog].
6. From the step 1/5 catalog, **not re-read here**: fixed HUD pages RaceView0..3 (enum 103-106) and RaceViewFront0..3
   (108-111); raceMgr +0x214/+0x224 s32[4] (getters with clamp); unrolled readers of raceMgr+0x17c (§1.3 of
   step5_plan_B). The per-local HUD pages are the main candidate for the next crash (a reader looking for
   page 103+i for i ≥ 4) [HYPOTHESIS].

Ordered list of interventions to start a race with 8 humans: (1) option A on M; (2) relaunch with the GDB stub
attached to find the next stop; (3) depending on where it stops: HUD RaceView (postponed), 0x76dfc if
obj+0x6c > 4, 0x551b28 (relocation of the +0x10 array to 8, same technique); (4) only afterwards, +0xf0/0x76bf0 together
with the extra views (step 2) passed to the game logic.

## 5. Summary

Changes (installation order, at module startup):
1. 15 `input::Patch` patches of the §2.1 table (SZ, A1-A9, E1-E5), all or nothing.
2. `HOOK_DEFINE_TRAMPOLINE` on **0xa8c00** `void(M*)`: after Orig zeroes M+0x3000[8], M+0x3040[8] = -1.
3. `HOOK_DEFINE_TRAMPOLINE` on **0xac290** `void(K*)`: after Orig, if K+0x1640, mirrors new[i] → old
   +0xa0[i]/+0xe0[i] for i < 4 and logs (M, i, n, K, kart, id).
4. No change to +0xf0 for now (limit upstream in 0x76bf0).

1-4P risks: with ≤ 4 locals the behaviour is identical (same indices, clamp 4→8 inactive, old array kept
equal by the mirror). Residual risks: (a) reader of the old array not found statically → sees the same
vanilla values up to 4 locals, but for locals 4..7 nothing; (b) +0x708 bytes in the race heap [TO BE VERIFIED: no
allocation error]; (c) other objects with the size of M copied/assumed – none found (a single `new`).

Runtime checks:
- Log `R0` (once per race) and `R1` (8 lines, i = 0..7, kart/id consistent with raceMgr+0x17c) in Eden's log.
- GDB: break after the init (or a log trampoline on 0xaa16c every 600 frames) and dump of M+0x3000..+0x303f (8 valid
  Ks, vptr main+0x11b7758), M+0xc0..+0xd8 (K pointers or 0 on +0xd8, no longer the locals), M+0x104 = 8,
  M+0x3040[0..7] = ids of the locals (in the current dump +0xe0[0] = 7 was wrong).
- GDB `rwatch` on the 4 qwords of the old M+0xa0 during an 8P race: every hit = a reader that slipped through (address to
  add to the table). Remember `set breakpoint always-inserted on` (stub bug, CLAUDE.md).
- 8P race up to the finish line; if it stops, chain with `fpchain` as in gdb_crash1_race8.txt.
- Regression: complete 1P, 2P, 4P race with results (with the slot map +0x19c of step 5 always active).
