# Step 6d – Cause of the flashes in the 8-player race (static analysis + measurement plan, main 4.0.1)

Sources: `../img/main.ann.asm`, `../img/main.bin`, `step6c_flash.md` (§1-7), `step6b_plan.md` (§1 segments),
`step2_crash8v.md`, `step2_draworder.md`, `STATE.md`, `STRUCTS.md`, `src/program/main.cpp` (read-only).
Verification: `step6d_data (unpublished data)/root_verify.py` -> `root_verify.txt`: **118 OK, 0 FAIL** (93 of the first draft + 25 of §7).
**Update 4 Nov evening: B1 ruled out by M1, C ruled out by T2. New main lead in §7.**
Other scripts: `step6d_data/xrefs.py` (adrp+add -> address), `step6d_data/nvnslots.py` -> `nvn_slots.txt`
(NVN name -> GOT slot from the loader 0x582c94; matches the slots already used by the mod 0x130b2c0/2c8/2d8).
Labels: [V] verified (static or log), [I] hypothesis/inference, [D] data from the user.

## 0. Summary
1. [V] The game records the GPU commands of **all layers** in segments that take memory from a **fixed budget per core and per
   frame** of the layerSystem (D = ls+0x80; 3 cores, 2 buffers, sizes `cfg+0x38/+0x40` read at 0x704ae8/0x704af0).
2. [V] The budget has no protection: each segment receives `min(size - used, 4 MiB)` **signed** (0x68505c/0x685078).
   When the budget runs out, `AddCommandMemory` receives at least 0x200 bytes (0x62dd9c), and a negative size becomes a huge
   unsigned number (0x62dda4). The NVN out-of-memory callback is `ret` (GOT 0x130c610 = 0x62ddf4).
3. [V] The game already keeps the **peak** usage per core: D+0x118 for the commands and D+0x120 for the control, updated at 0x684ef0.
   Measuring it costs one read per frame.
4. [I] In the original game the race never records more than 2 3D views per frame: 1P and 2P at full rate, 4P on alternate frames.
   With 4, 6 or 8 views per frame the per-core budget may not be enough. At that point the final segments of a core write beyond
   their block: into the buffer of the other frame of the same core (possibly still being read by Eden's GPU), or into the block of the
   next core, which contains the commands recorded earlier in the same frame (§2.3).
5. [I] The observed signature matches. The defect grows with the views per frame (S1 > S0 > S2 > 4P = never). "Last writer wins": the last views
   overwrite the commands of the first ones, so in S1 only view 7 is saved. It is intermittent, because it
   depends on the frame parity and on the content. It appears when the pause opens, which adds layers and captures in that frame.
   It depends on the memory layout, because the victim of the overrun of the last block (beyond the command pool) and of the
   control memory (beyond the CPU block in the heap) is the next allocation.
6. Leads in order: **B1** overrun of the per-core command/control budget (~45%); A2 recreation/aliasing of the texture pool
   temporaries with Eden's texture cache (~15%); C CPU/GPU synchronisation of the emulator exposed by the load (~10%); B1'
   two threads with the same core index opening overlapping segments (~8%); D2 per-frame list R+0x4d00 without limit (~5%);
   D1 out-of-bounds writes by the mod (~5%); other (~12%).
7. [V] **Statically ruled out:** (i) GPU blocks of the 8-view models: the size is computed after `Initialize`, with
   ViewCount already 8 (0x69bc5c); (ii) exhaustion of the texture pool: it produces a crash (0x64aa40 -> access to `[0+0x20]`), not
   wrong colours; (iii) the segment capacity, 0x1000 entries (0x666ab8).
8. First 3 tests (§5): **M1** log of the budget and the peaks (2 trampolines, 1 call per frame); **T1** budget ×2 with HALF8=1 (S1:
   today 7 magenta cells out of 8, stable, so it is the clearest switch); **T2** Eden with `use_asynchronous_gpu_emulation=false`
   (no code).
9. The detail "+6.8 KB to sys" (§7 of step6c) is not explained directly. With B1 only the victim of the
   overrun would change, not the frequency. Moreover the frequency judged by eye is noisy: M1 replaces the eye with a counter.

## 1. What remains after step6c (starting point)
- [D] The S0/S1/S2 tests rule out time-slicing as the cause. The law "more views per frame = more flashes" remains; the original 4P
  never gets it wrong with 2 views per frame.
- [V step6c] The per-view structures of R (AutoExposure, HDRCompose, groups, DLM, FinalImage `[R+0x4218]`) are allocated with
  numViews = 8 and indexed with a clamp. No "per view" capacity is smaller than 8.
- So the saturated resource is not "per view" but **per frame**: it is consumed in proportion to the views recorded in the frame. I
  looked for the engine's per-frame containers (agl/gsys) that each view consumes. The largest, shared by all layers, is the
  segments' command memory (§2).

## 2. Lead B1 – Command/control budget per core and per frame (probability ~45%)

### 2.1 Creation [V]
```
0x704bd0 -> 0x6668a4(ls, cfg) ... 0x666ac4: 0x684c28(D = ls+0x80, cmd = cfg+0x38, ctrl = cfg+0x40, cap = 0x1000, nbuf = cfg+0x48, heap)
  cfg+0x38 = [obj+0x4e8] (0x704ae8), cfg+0x40 = [obj+0x4f0] (0x704af0), cfg+0x48 = 2 (0x704b24/0x704b2c)   values: to be measured (M1)
0x684c28: cmd rounded to 4 (0x684c48); command pool = cmd*nbuf*3 (0x684c54/0x684c68, memory pool 0x626fb0 at 0x684ca8)
          filled with 0xBEEF2929 (0x684cd4/0x684ce0); control (CPU) = ctrl*3 from the heap (0x5fac1c at 0x684c80)
          for each core c (0..2, cmp #3 at 0x684e48), block p = D+0x88+c*0x28:
             +0x08 (D+0x90) blocks[nbuf] of 0x18 {pool, offset, ..}   +0x10 used (D+0x98)   +0x14 size = cmd (D+0x9c)
             +0x18 (D+0xa0) ctrl base = D[0x78] + c*ctrl             +0x20 ctrl used (D+0xa8) +0x24 ctrl size (D+0xac)
          blocks in the pool in sequence: core0/buf0, core0/buf1, core1/buf0, core1/buf1, core2/buf0, core2/buf1 [I: a single pool,
          D+0x50 = 0 -> w19 always 0 at 0x684e20-0x684e2c]
          D+0x100 = 0x1000 segment entries (0x684ec8), D+0x108 entries 0x188 B
```
### 2.2 Per-frame use [V]
```
0x667358 (job construction, once per frame) -> 0x6671f0: 0x684ef0(D, flip)
   peak: D+0x118 = max(D+0x118, used c) and D+0x120 = max(.., ctrl used c) for c = 0..2; clears used and seq (D+0x80);
   if flip: D+0x111 = (D+0x111 + 1) % nbuf  (flip conditioned on ls+0x1b8 & 0x300 == 0x100, 0x6671c8-0x6671e0)
0x684fa4(D, ctx, name, id) opens a segment:
   c = TLS-1 or GetCurrentCoreNumber (0x684fe0/0x684ff0, no limit to 3)
   seq = D+0x80 ++ (atomic); entry = seq < cap ? D[0x108]+seq*0x188 : entry 0 (0x685040)
   free = size - used (SIGNED, 0x68505c); given = free < 4 MiB ? free : 4 MiB (0x685074/0x685078)
   commands: block[D+0x111] + used  (0x6850a4 -> 0x62dbf4); control: ctrl base + ctrl used (0x685088 -> 0x62db40)
   BeginRecording 0x62dd24: SetMemoryCallback(0x62ddf4 = ret), AddControlMemory, AddCommandMemory(size > 0x200 unsigned ?
   size : 0x200)  (0x62dd9c/0x62dda4)
0x685110 closes: used += commands used (0x685188), ctrl used += seg+0x14c (0x6851a0), no check.
```
### 2.3 What happens when the budget runs out [I, to be measured]
- Small free amount (< 0x200): the segment receives 0x200 bytes anyway, beyond its own block.
- Negative free amount (a previous segment has already overrun): the negative size is compared unsigned with 0x200 and passed
  on as is. NVN believes it has huge memory and no longer calls the callback. In any case the callback is `ret` and adds no memory.
- Destination of the extra bytes: the block that follows in the pool. core0/buf0 -> core0/buf1, i.e. the previous or next frame,
  which with Eden's asynchronous GPU may still be being read. core0/buf1 -> core1/buf0, i.e. the commands recorded **earlier**
  in the same frame by the other core. core2/buf1 -> **outside the pool**, onto the next GPU allocation.
- Control memory: the CPU block `ctrl*3`. Core 2 overruns beyond the block, into the heap, i.e. onto the object allocated afterwards
  at startup. This is an effect that depends on the memory layout.
- Why "only the last view correct" in S1: the views recorded last on a core are the ones that overrun, and they write over the commands
  already recorded in the next block (the first views of the other core). Their commands remain intact, the overwritten ones
  do not. In Eden's GPU a dirtied command stream produces random state: wrong render targets, textures or descriptors, hence
  white or magenta cells, cyan silhouettes and "blocky" textures (format or tiling misread).
- Why the original game never does it: in a race it records at most 2 3D views per frame (4P time-slicing). The budget was
  tuned for that load. With 8 locals the views per frame become 4, 6 or 8, and in addition there are 4 extra HUD pages and their 2D
  layers.
- Pause [D]: opening it adds captures and the pause layout in the same frame, so it is a command peak. Consistent.
- Asynchronous shaders "much worse" [weak I]: the commands recorded by the guest do not change. The timing may change: with the GPU not
  blocking on compilations, the CPU records the next frame while the GPU is still reading the dirtied buffer. Not proven.
- "+6.8 KB to sys" [weak I]: with B1 the size of sys does not change the per-frame use, it only changes what comes after the pool and after the
  control block. It must first be confirmed with a counter (M1) that the frequency really changes; judging an
  intermittent defect by eye is noisy.

### 2.4 Variant B1' – two threads with the same core index (probability ~8%) [I]
The index is `TLS-1`, or, for threads without TLS, the current core. A thread without TLS on the same core as a worker opens
segments with the same index. If it is preempted in the middle of a segment, the two segments start from the same `used`: overlapping commands,
"last wins", and the phenomenon grows with the jobs per frame. Measured with M2.

## 3. Other leads

### A2 – Texture pool temporaries and Eden's texture cache (~15%) [V mechanism, I effect]
- Pool = global object main+0x1355170 (GOT 0x1306018). Entries of 0x228 B (+0x650 number, +0x658 entries), acquire 0x64a680.
  The acquire looks for a free entry with an identical shape (format +0xa8, type +0x32, sizes +0x38/+0x3a, ...). If it does not find one,
  it **recreates** the least recently used free entry with a new shape (0x64a9c4 -> 0x64b134) and new GPU memory (0x6631d4,
  free-list allocator, optional 64 KiB alignment at 0x663310).
- With more views per frame more temporaries are needed at the same time. Every frame entries are recreated, so textures of different shape
  are born at the same GPU addresses. On hardware this is legitimate; in Eden's (yuzu) texture cache the overlaps of different format or tiling
  may be rebuilt from stale guest memory: coloured blocks, magenta.
- Exhaustion of the pool is ruled out as a silent cause: a failed allocation leads to 0x64b650 (dump) and then to an access to
  `[0+0x20]` in 0x64b558, i.e. a crash [V].
- Measurement M3: count of recreations per frame, read from the pool state (no hook in the hot path).

### C – Emulator: asynchronous GPU and synchronisation (~10%) [I]
- Eden v0.2.1 is not available as source. The bottleneck is VulkanWorker (STATE), so the emulated GPU lags behind
  the CPU. Any CPU write to memory that the GPU has yet to read (commands of the other frame's buffer, multi-buffered uniform
  buffers, cache) becomes visible only with heavy loads like 8 views.
- T2 (Eden setting) separates C+B1 (in flight) from B1 (same frame, other core).

### D2 – Per-frame list R+0x4d00 without limit (~5%) [V code, I effect]
- `0x6ce848(X, ?, p)`: `X[0x760][X[0x758]++] = p` with atomic index and **no check** (0x6ce864). Capacity 0x400
  (0x6cda68), cleared per frame by 0x6ce7cc (called at 0x6ab8f8), sole producer 0x69a4d8 (R's model calc, flags
  0x2/0x4).
- Beyond 0x400 it writes into the heap after the array: it is a defect that depends on the memory layout. It is not clear that it scales with the
  views (it seems per model). Measurement M4 and switch T4.

### D1 – Out-of-bounds writes by the mod (~5%) [V code reading]
Re-read the points that write per-view data:
- RlmCtorHook, 3D layers 14..17 and 2D 18..21: own allocations.
- PerFrame: rect of `sub[0..3]` and of its own layers, `+0xde4` bit 0x6.
- HALF8/GROUPFIX: `cnt >= used` verified.
- RenderSceneCreateHook and ModelCreateHook: temporary ViewCount during Orig, then restored.
- Layer3DPrioHook: only `+0x88`.
- order8: only the id.
- RacePageCtorHook and AddVpObjects: own 9-entry buffers.
- Lakitu: reallocated array.
- DrawObjHook: in race only Orig.

No write beyond a capacity found. Still unverified are the uses of the viewport index 5..8 returned by
LocalSlotToVpHook in HUD code that indexes arrays of 5. It concerns 2D, not the 3D tints, but it must be kept in mind.

### Ruled out or downsized [V]
- GPU blocks of the 8-view g3d models: `0x69bc5c bl 0xa721c4` (size) and the pool 0x626fb0 come **after** `Initialize`
  (0x69bc3c) and inside the Orig of our ModelCreateHook, so they are sized for 8 views.
- Segment capacity: 0x1000 entries (0x666ab8). The fallback to entry 0 (0x685040) requires more than 4096 segments per frame.
  The maximum should be logged anyway (M1).
- Per-view structures of R: all at numViews (step6c §1).

## 4. Questions of the brief, short answers
- (a) The per-view GPU resources created by the game for views 4..7 have the right capacity [V step6c + §3]. The texture pool is
  shared and has no silent failure; it may recreate temporaries every frame (A2, to be measured). No view reads targets of
  other views in the analysed code [I].
- (b) **Yes: there is a per-frame capacity consumed by every view and without protection**, the command and control memory of the segments
  per core (B1). When it runs out there is no clean failure: it overwrites.
- (c) Game memory pool: commands `flags 4,1` (0x684c98/0x684c9c), optional 64 KiB alignment in the GPU allocator. An alignment effect
  in Eden is not ruled out, but no hint links it to the number of views per frame.
- (d) No out-of-bounds writes found in the mod (D1). The game has a list without limit (D2).

## 5. Measurements and switches (ordered by information/cost)
All the code goes into `src/program/main.cpp` (block "step 6d"), with the options in `scripts/build.sh` like the others
(`-DMK8DX_SEGMUL=..` etc.). The installations with word check go in `exl_main`. The hooks on 0x684c28 must be
installed before the layerSystem starts; exl_main runs before the game's main, so that is fine.

### 5.1 M1 – Budget, peaks and overruns per frame (B1) – FIRST TEST
Cost: 1 trampoline at startup and 1 per frame (0x684ef0, render thread, no hot path). Decisive outcome in one race.
```cpp
/* ==== step 6d (step6d_flash_root.md) ==== */
#ifndef MK8DX_SEGMUL
#define MK8DX_SEGMUL 1      /* T1: command/control memory per core x N (1 = game) */
#endif
#ifndef MK8DX_SEGDIV
#define MK8DX_SEGDIV 1      /* T1': / N (counter-test in 4P without extra views) */
#endif
namespace seg6d {
    static uint8_t* D;                                   /* ls+0x80 */
    static uint64_t ctrlEnd; static uint64_t canary[4];   /* 4 qwords after the control block (close in the heap) */
    static uint32_t frames, maxUsed[3], maxCtrl[3], maxSeq, overCmd[3], overCtrl[3], nearCmd[3], noFlip, canaryHits;
}
HOOK_DEFINE_TRAMPOLINE(SegInitHook) {      /* 0x684c28 d10303ff (D, cmd/core, ctrl/core, cap, nbuf, heap, x6) */
    static void Callback(uint8_t* D, uint64_t cmd, uint64_t ctrl, uint32_t cap, uint32_t nbuf, void* heap, void* x6) {
        uint64_t c = cmd * MK8DX_SEGMUL / MK8DX_SEGDIV, t = ctrl * MK8DX_SEGMUL / MK8DX_SEGDIV;
        Orig(D, c, t, cap, nbuf, heap, x6);
        seg6d::D = D;
        uint8_t* cb = *(uint8_t**)(D + 0x78);
        if (cb) { seg6d::ctrlEnd = (uint64_t)cb + 3 * t; memcpy(seg6d::canary, (void*)seg6d::ctrlEnd, sizeof seg6d::canary); }
        Logging.Log("[mk8dx-8p] 6d seg: D=%p cmd/core %#lx->%#lx ctrl/core %#lx->%#lx cap=%u nbuf=%u | D+9c=%#x D+ac=%#x ctrl=%p end=%#lx heap=%p",
                    D, cmd, c, ctrl, t, cap, nbuf & 0xff, *(uint32_t*)(D + 0x9c), *(uint32_t*)(D + 0xac), cb, seg6d::ctrlEnd, heap);
    }
};
HOOK_DEFINE_TRAMPOLINE(SegFrameHook) {     /* 0x684ef0 b9409809 (D, flip): end of frame, BEFORE the used counters are cleared */
    static void Callback(uint8_t* D, bool flip) {
        using namespace seg6d;
        if (D == seg6d::D) {
            bool over = false;
            for (int c = 0; c < 3; c++) {
                uint8_t* p = D + 0x88 + c * 0x28;
                uint32_t u = *(uint32_t*)(p + 0x10), s = *(uint32_t*)(p + 0x14), cu = *(uint32_t*)(p + 0x20), cs = *(uint32_t*)(p + 0x24);
                if (u > maxUsed[c]) maxUsed[c] = u;
                if (cu > maxCtrl[c]) maxCtrl[c] = cu;
                if (u > s) { overCmd[c]++; over = true; } else if (u + 0x10000 > s) nearCmd[c]++;
                if (cu > cs) { overCtrl[c]++; over = true; }
            }
            uint32_t seq = *(uint32_t*)(D + 0x80); if (seq > maxSeq) maxSeq = seq;
            if (!flip) noFlip++;
            if (ctrlEnd && memcmp(canary, (void*)ctrlEnd, sizeof canary)) { canaryHits++; memcpy(canary, (void*)ctrlEnd, sizeof canary); }
            frames++;
            static uint32_t loggedOver;
            if ((frames % 300) == 0 || (over && loggedOver++ < 20))
                Logging.Log("[mk8dx-8p] 6d seg f=%u views=%d seq=%u(max %u) | used %#x/%#x/%#x max %#x/%#x/%#x size %#x | ctrl max %#x/%#x/%#x size %#x"
                            " | over cmd %u/%u/%u ctrl %u/%u/%u near %u/%u/%u | game peaks %#lx/%#lx | noflip %u canary %u",
                            frames, proto::active ? 4 + proto::Used() : 4, seq, maxSeq,
                            *(uint32_t*)(D + 0x98), *(uint32_t*)(D + 0xc0), *(uint32_t*)(D + 0xe8), maxUsed[0], maxUsed[1], maxUsed[2], *(uint32_t*)(D + 0x9c),
                            maxCtrl[0], maxCtrl[1], maxCtrl[2], *(uint32_t*)(D + 0xac),
                            overCmd[0], overCmd[1], overCmd[2], overCtrl[0], overCtrl[1], overCtrl[2], nearCmd[0], nearCmd[1], nearCmd[2],
                            *(uint64_t*)(D + 0x118), *(uint64_t*)(D + 0x120), noFlip, canaryHits);
        }
        Orig(D, flip);
    }
};
/* exl_main:
    if (*reinterpret_cast<uint32_t*>(base + 0x684c28) == 0xd10303ff) SegInitHook::InstallAtOffset(0x684c28);
    if (*reinterpret_cast<uint32_t*>(base + 0x684ef0) == 0xb9409809) SegFrameHook::InstallAtOffset(0x684ef0);   */
```
Note: `proto::Used()` and `proto::active` are defined before this block (namespace proto, start of the file). The block must therefore be
placed after `proto`.

Protocol (same lead, synchronous shaders, counters instead of the eye):
1. Original 4P (4 locals), one race. Expected: `over` = 0 and peak < size. The margin `size - max` is the game's reserve.
2. 8 locals with HALF8=1 (S1), 30 s. If B1 is true: `over` grows at almost every frame on at least one core.
3. 8 locals with HALF8=2 (S2): sporadic overruns, coinciding in time with the flashes. Note the time of the flashes, or
   record them with a button.
4. Repeat 2 in the builds MENU3D8=0 and MENU3D8=1 complete. If the `cmd/core` or `ctrl/core` logged at 0x684c28 differ between the builds,
   the bisection of step6c §7 is explained: the budget would depend on memory. If they are the same, only the victim matters
   (`canary`, `end=`).

Interpretation: `over > 0` in 8P and `= 0` in 4P implies B1 very probable, to be closed with T1. `over = 0` and `near = 0` even
in S1 rules out B1 and moves on to A2 (M3) and C (T2).

### 5.2 T1 – Budget switch (B1) – SECOND TEST
- Build: `MK8DX_HALF8=1 MK8DX_SEGMUL=2` (then 3 if the M1 log still shows `over`), 8 locals, same track. Expected with B1:
  the 7 magenta cells of S1 become correct again. Then `HALF8=0` (normal build): the flashes also disappear.
- Memory cost: `cmd*2*3*(MUL-1)` of GPU memory plus `ctrl*3*(MUL-1)` of CPU from the startup heap. Read `cmd/core` in the log:
  with values of a few MiB it is +10..20 MiB. If the allocation fails (crash in the fill 0x684ce4) use MUL=3/2, i.e.
  `cmd*3/2` (for example `-DMK8DX_SEGMUL=3 -DMK8DX_SEGDIV=2`).
- Counter-test (T1'): original 4P with `MK8DX_SEGDIV=k`, with k chosen from the 4P peak of M1 so that `size/k` is smaller
  than the peak. Expected with B1: the same white/magenta flashes appear in 4P, with no extra views.
- Definitive fix if confirmed: fixed SEGMUL, reduced to the minimum necessary and active only with the 8P mod. It is an extension
  of the same game resource (budget ×N as ×N views), with no patches on the flow. Alternatively, or in addition, HALF8=2 (4 views
  per frame, like 4P) halves the consumption.

### 5.3 T2 – Eden, synchronous GPU (C and B1 "in flight") – THIRD TEST (no code)
- Eden closed, in `switch_env/eden/user/config/qt-config.ini`: `use_asynchronous_gpu_emulation=false` plus the line
  `use_asynchronous_gpu_emulation\default=false`. Same race (normal build, then S1). At the end restore the previous value.
- Reading the outcome:
  - Flashes gone or much reduced: the dirtied data is "in flight" (the other frame's buffer read late by the GPU), i.e. C,
    or B1 on the block core0/buf0 -> buf1.
  - No change in S1: corruption within the same frame (B1 on the next core's block, or A2).
- Variant: GPU accuracy "High/Extreme" (`gpu_accuracy`), useful only for A2.

### 5.4 M2 – Overlapping segments on the same core index (B1')
Two trampolines in the segment path: a few hundred calls per frame, only atomic operations, no log there.
```cpp
namespace seg6d {
    static volatile int32_t openN[8]; static volatile uint64_t owner[8];
    static volatile uint32_t sameThread, crossThread, badIdx;
    static inline uint64_t Tid() { uint64_t v; asm volatile("mrs %0, tpidrro_el0" : "=r"(v)); return v; }
    static inline int IdxOf(uint8_t* D, int32_t seq) {
        if (seq < 0) return -1;
        uint32_t cap = *(uint32_t*)(D + 0x100); uint8_t* e = *(uint8_t**)(D + 0x108);
        uint8_t* s = (uint32_t)seq < cap ? e + seq * 0x188 : e;            /* like 0x685040 */
        return s ? s[0x180] : -1;
    }
}
HOOK_DEFINE_TRAMPOLINE(SegOpenHook) {      /* 0x684fa4 d10203ff (D, ctx, name, id) -> seq or -1 */
    static int32_t Callback(uint8_t* D, void* ctx, void* name, int32_t id) {
        int32_t r = Orig(D, ctx, name, id);
        int i = seg6d::IdxOf(D, r);
        if (i < 0) return r;
        if (i >= 3) __atomic_fetch_add(&seg6d::badIdx, 1, __ATOMIC_RELAXED);
        i &= 7;
        if (__atomic_fetch_add(&seg6d::openN[i], 1, __ATOMIC_ACQ_REL) > 0) {
            if (seg6d::owner[i] == seg6d::Tid()) __atomic_fetch_add(&seg6d::sameThread, 1, __ATOMIC_RELAXED);
            else __atomic_fetch_add(&seg6d::crossThread, 1, __ATOMIC_RELAXED);
        }
        seg6d::owner[i] = seg6d::Tid();
        return r;
    }
};
HOOK_DEFINE_TRAMPOLINE(SegCloseHook) {     /* 0x685110 f81d0ff5 (D, ctx, seq) -> entry */
    static void* Callback(uint8_t* D, void* ctx, int32_t seq) {
        int i = seg6d::IdxOf(D, seq);
        void* r = Orig(D, ctx, seq);
        if (i >= 0) __atomic_fetch_sub(&seg6d::openN[i & 7], 1, __ATOMIC_ACQ_REL);
        return r;
    }
};
/* exl_main:
    if (*reinterpret_cast<uint32_t*>(base + 0x684fa4) == 0xd10203ff) SegOpenHook::InstallAtOffset(0x684fa4);
    if (*reinterpret_cast<uint32_t*>(base + 0x685110) == 0xf81d0ff5) SegCloseHook::InstallAtOffset(0x685110);
   in SegFrameHook, in the log line: crossThread, sameThread, badIdx */
```
`crossThread > 0` (especially if it grows with the views) indicates B1'. `sameThread > 0` must be compared with 4P: if it is also in the original
game, it is normal nesting (step segment inside the Draw) and must be interpreted with the given memory (§2.2).
`badIdx > 0` indicates an index ≥ 3, i.e. a per-core block read beyond the 3 (D+0x100.. is cap/entries): certain corruption.

### 5.5 M3 – Texture pool recreations (A2), without hooks
Once per frame, in `SegFrameHook` before `Orig`, from reading the pool only:
```cpp
namespace pool6d { static uint64_t key[512], mem[512]; static uint32_t recreate, maxUsedEntries, nLast; }
static void Pool6dScan() {
    uint8_t* pool = (uint8_t*)(mk8dx::Base() + 0x1355170);          /* GOT 0x1306018 -> global object */
    uint32_t n = *(uint32_t*)(pool + 0x650); uint8_t* e = *(uint8_t**)(pool + 0x658);
    if (!e) return;
    uint32_t used = 0;
    for (uint32_t i = 0; i < n && i < 512; i++, e += 0x228) {
        uint64_t k = (uint64_t)*(uint16_t*)(e + 0xa8) | (uint64_t)*(uint16_t*)(e + 0x32) << 16 |
                     (uint64_t)*(uint16_t*)(e + 0x38) << 32 | (uint64_t)*(uint16_t*)(e + 0x3a) << 48;
        uint64_t m = *(uint64_t*)(e + 0x180);
        if (pool6d::key[i] && (pool6d::key[i] != k || pool6d::mem[i] != m)) pool6d::recreate++;
        pool6d::key[i] = k; pool6d::mem[i] = m;
        used += e[0x1e9] & 1;
    }
    pool6d::nLast = n; if (used > pool6d::maxUsedEntries) pool6d::maxUsedEntries = used;
}
/* SegFrameHook: Pool6dScan(); and in the log line: pool6d::nLast, pool6d::maxUsedEntries, pool6d::recreate */
```
Reading: in the original 4P, at steady state, `recreate` must stay practically still. If it grows at every frame in 8P (especially in S1),
A2 goes up: Eden receives new textures at the same addresses every frame. The fields `+0x38/+0x3a` are sizes [I]; the key compares
format, type and memory as well anyway, so a change really indicates a recreation.

### 5.6 M4/T4 – Per-frame list of R without limit (D2)
```cpp
namespace rl6d { static int32_t max0, max1, cap; static uint32_t over; }
HOOK_DEFINE_TRAMPOLINE(RListResetHook) {   /* 0x6ce7cc a9be4ff4 (X = R+0x4d00, w1): per-frame clearing */
    static void Callback(uint8_t* X, uint32_t w1) {
        int32_t a = *(int32_t*)(X + 0x758), b = *(int32_t*)(X + 0x768); rl6d::cap = *(int32_t*)(X + 0x75c);
        if (a > rl6d::max0) rl6d::max0 = a; if (b > rl6d::max1) rl6d::max1 = b;
        if (a > rl6d::cap || b > rl6d::cap) rl6d::over++;
        Orig(X, w1);
    }
};
/* exl_main: if (*reinterpret_cast<uint32_t*>(base + 0x6ce7cc) == 0xa9be4ff4) RListResetHook::InstallAtOffset(0x6ce7cc);
   log in SegFrameHook: rl6d::max0, max1, cap, over */
#ifndef MK8DX_RLIST_CAP
#define MK8DX_RLIST_CAP 0   /* T4: 0 = game (0x400); otherwise new capacity of the list R+0x4d00+0x758 (and +0x768 that copies it) */
#endif
HOOK_DEFINE_INLINE(RListCapHook) {         /* 0x6cda6c `orr w3,wzr,#0x8` after `orr w1,wzr,#0x400` (0x6cda68) */
    static void Callback(exl::hook::InlineCtx* ctx) { if (MK8DX_RLIST_CAP) ctx->W[1] = MK8DX_RLIST_CAP; }
};
/* exl_main: if (MK8DX_RLIST_CAP && *reinterpret_cast<uint32_t*>(base + 0x6cda6c) == 0x321d03e3) RListCapHook::InstallAtOffset(0x6cda6c); */
```
T4 is needed only if M4 shows `over > 0`. Without overruns this lead is ruled out.

### 5.7 Observation with the debugger (optional, only if M1 confirms)
Write watchpoint (Eden `use_gdbstub=true` plus the line `\default=false`, then set back to false) on the first qword after the
control block (`end=` in the log of 0x684c28) and on the first qword after the command pool. The PC of the first write (inside the
guest's NVN library) confirms the overrun and indicates the victim. The address is cold, so the watchpoint does not weigh on the
hot path.

## 6. First 3 tests (operational summary)
1. **M1** (§5.1): paste SegInitHook and SegFrameHook. Do one original 4P race, then 8P HALF8=1, then 8P HALF8=2, with synchronous
   shaders. Look at `over`, `near`, `max` against `size`, and `cmd/core`.
2. **T1** (§5.2): `MK8DX_HALF8=1 MK8DX_SEGMUL=2`. If the magenta cells of S1 disappear, the cause is B1. Then the normal build with
   fixed SEGMUL.
3. **T2** (§5.3): `use_asynchronous_gpu_emulation=false` on the normal build and on S1 (no code). It separates "in flight" corruption
   from "same frame" corruption.

If M1 is negative (no overrun, ample margin), move on to M3 (pool), M2 and M4 in the same round: the code is already in the
M1 block.

## 7. Outcomes of M1/T2 (4 Nov evening) and new lead

### 7.1 Outcomes [D, coordinator; build 1b24778, default Eden settings, Mario Kart Stadium]
| test | result |
|---|---|
| M1, 0x684c28 | cmd/core 0x300000, ctrl/core 0x100000, cap 4096, nbuf 2 |
| M1, 4P race (22 fps, no flashes) | used per frame 0x5000..0x1d000; command peaks 0xd0e40/0x9f23c/0xa8188, control 0x20d60/0x32e08/0x2cad8 |
| M1, 8P race (7-8 fps, continuous flashes) | views=8, seq=40, used 0x33158/0x317fc/0x35cb0; over the whole session over 0, ctrl 0, near 0, canary 0, noflip 1 |
| T2, `use_asynchronous_gpu_emulation=false` | flashes the same or worse (3-4 fps) |

- **B1 ruled out [V runtime]:** the usage stays below 30% of the budget and there is no overrun.
- **C ruled out [V runtime]:** with the synchronous GPU the defect remains, so it is not a CPU write on "in flight" data. It is a
  deterministic error in the **order of the commands of the frame itself**: the GPU executes what it is given, but receives wrong data.
- The key datum remains: in S1 only the last view drawn is correct. This is the signature of "a resource used at two different
  GPU times, between which another view reuses it".

### 7.2 New main lead A2' – GPU memory of the temporaries freed on release and reused in the same frame (~40%)
Mechanism [V static]:
- `0x64b024` (242 callers) jumps to `0x64b028` = release of the texture pool (main+0x1355170). The release **immediately frees the
  GPU memory of the entry** (`0x64b0f0 bl 0x663608`, then `entry+0x180 = 0` at 0x64b0fc) and marks the entry free (0x64b110). With bit4 of
  `pool+0x29` it goes through a deferred list (+0x718), but it frees anyway (0x64b080 -> 0x64b0f0).
- Every acquire, even when it finds a free entry with the same shape, takes **new memory** from the first-fit free-list
  allocator (`0x64aa00 str x0,[x23,#0x180]` after 0x6631d4).
- So, within a frame, the temporaries of a view occupy the GPU addresses just freed by another view, with different shape,
  format and sizes. The order is that of **CPU** recording (2 cores, pool mutex). The GPU instead executes the segments
  **ordered by id**: first all the GPUCalcs (id 1..32, 0x6841d4; for Layer3D step 1 is active, 0x68d700), then the Draw
  bands per slot.

Why "only the last view is correct" [I]:
- A view that uses a temporary in two different bands (for example acquired in its GPUCalc or in a step and read in a later
  pass) or between two segments that the GPU executes in a different order from the CPU sees the area rewritten by the views
  recorded afterwards. Only the last one recorded is not overwritten by anyone.
- With 2 views per frame (original 4P) the two views run concurrently on the 2 cores and never swap memory: never defects.
  With 4 per frame the swap depends on the cores' timing: scattered flashes. With 8 it is systematic.
- Alternatively, with the same root, Eden's texture cache: images with different format and tiling at the same address in the
  same frame are invalidated or rebuilt from guest memory. This explains the "blocky" textures and the magenta colours.
  This too is independent of synchronous or asynchronous GPU.
- It explains the sensitivity to layout and timing: the first-fit addresses depend on the allocator state and the cores' timing
  changes the reuse order. +6.8 KB on sys is enough to shift timings and allocations.

Updated probabilities: **A2' 40%**; single per-frame resource written by the CPU per view in a post-processing object without
array (Bloom/Glare, step6c §6.2) 15%; Eden's texture cache as an autonomous cause 10%; B1' core index 8% (M2 is still useful and
cheap); D2 list R+0x4d00 4%; D1 mod 5%; B1 0% and C <3% (measured); other 15%.

Verified and ruled out in this round [V]:
- PrevFrameBuffer per view: object `R-post+0x428`, entries 0x760, count = numViews, i.e. 8 (0x6d4998 -> 0xae19ac, 0xae1cfc).
- AutoExposure parameters: written with inline `UpdateUniformBuffer` (0x62f8c8 -> slot 0x130b3d8), therefore ordered in the command
  stream and not a shared CPU write.

### 7.3 M5 – Decisive measurement: reuse of pool addresses in the same frame (A2')
An inline hook at the common exit of the acquire (0x64ac44 `mov x0,x23`, word `aa1703e0`). The reset and the log are in SegFrameHook
(§5.1, already in the build), once per frame.
```cpp
namespace pool6d2 {
    struct U { uint64_t pool; uint32_t off, size; uint64_t key; };
    static U tab[512]; static volatile int n;
    static volatile uint32_t acq, alias, same, fAlias, frames, aliasFrames;
    static inline uint64_t Key(uint8_t* e) {
        return (uint64_t)*(uint16_t*)(e + 0xa8) | (uint64_t)*(uint16_t*)(e + 0x32) << 16 |
               (uint64_t)*(uint16_t*)(e + 0x38) << 32 | (uint64_t)*(uint16_t*)(e + 0x3a) << 48;
    }
}
HOOK_DEFINE_INLINE(PoolAcqExitHook) {      /* 0x64ac44 aa1703e0 `mov x0,x23`: common exit of 0x64a680, x23 = entry */
    static void Callback(exl::hook::InlineCtx* ctx) {
        using namespace pool6d2;
        uint8_t* e = (uint8_t*)ctx->X[23]; if (!e) return;
        uint8_t* m = *(uint8_t**)(e + 0x180); if (!m) return;            /* block: +0x18 size, +0x20 pool, +0x28 offset */
        uint64_t pool = *(uint64_t*)(m + 0x20); uint32_t off = *(uint32_t*)(m + 0x28), sz = (uint32_t)*(uint64_t*)(m + 0x18);
        uint64_t k = Key(e);
        __atomic_fetch_add(&acq, 1, __ATOMIC_RELAXED);
        int cnt = n < 512 ? n : 512;
        for (int i = 0; i < cnt; i++) {
            U& u = tab[i];
            if (u.pool == pool && off < u.off + u.size && u.off < off + sz) {       /* address already used in this frame */
                if (u.key != k || u.off != off) __atomic_fetch_add(&alias, 1, __ATOMIC_RELAXED);
                else __atomic_fetch_add(&same, 1, __ATOMIC_RELAXED);
                break;
            }
        }
        int i = __atomic_fetch_add(&n, 1, __ATOMIC_RELAXED);
        if (i < 512) tab[i] = { pool, off, sz, k };
    }
};
/* in SegFrameHook, before Orig (start of the new frame):
       { using namespace pool6d2; frames++; if (alias) aliasFrames++; fAlias = alias;
         if ((frames % 300) == 0 || (alias && aliasFrames < 10))
             Logging.Log("[mk8dx-8p] 6d pool f=%u views=%d acq=%u reuse-same-shape=%u alias-diff-shape=%u frame-with-alias=%u",
                         frames, proto::active ? 4 + proto::Used() : 4, acq, same, alias, aliasFrames);
         acq = alias = same = 0; n = 0; }
   exl_main: if (*reinterpret_cast<uint32_t*>(base + 0x64ac44) == 0xaa1703e0) PoolAcqExitHook::InstallAtOffset(0x64ac44); */
```
Reading (synchronous shaders):
- Original 4P: `alias` about 0 at steady state (the 2 views do not swap memory).
- 8P S1: `alias` > 0 at every frame.
- 8P S2: `frame-with-alias` grows in jumps, together with the flashes.

If in 8P `alias` stays 0, A2' is ruled out and we move on to the Bloom/Glare lead (§7.6).
Note: exlaunch's inline stub saves X0..X30 (`ctx->X[23]`); the site is a `mov` without flags, no problem with NZCV.

### 7.4 T3 – Switch: temporaries' memory freed only at frame start (confirms A2')
The frees called from the pool release (return to main+0x64b0f4) are postponed to the start of the next frame. Within a frame
every temporary therefore has its own address and no view reuses another's memory. From one frame to the next the addresses
repeat identically, because the free happens all at once and the allocation redoes the same sequence.
```cpp
#ifndef MK8DX_POOLDEFER
#define MK8DX_POOLDEFER 0   /* T3: 1 = free of the pool temporaries' memory postponed to frame start (8-player race only) */
#endif
namespace pdefer { struct F { void* alloc; void* blk; uint32_t w2; }; static F q[2048]; static volatile int n; static uint32_t maxN, lost; }
HOOK_DEFINE_TRAMPOLINE(GpuFreeHook) {      /* 0x663608 a9bd57f6 (allocator, block, w2): free of the GPU allocator */
    static void Callback(void* alloc, void* blk, uint32_t w2) {
        if (MK8DX_POOLDEFER && proto::active &&
            (uintptr_t)__builtin_return_address(0) == mk8dx::Base() + 0x64b0f4) {   /* called from the release 0x64b0f0 */
            int i = __atomic_fetch_add(&pdefer::n, 1, __ATOMIC_RELAXED);
            if (i < 2048) { pdefer::q[i] = { alloc, blk, w2 }; return; }
            __atomic_fetch_add(&pdefer::lost, 1, __ATOMIC_RELAXED);                 /* queue full: free immediately */
        }
        Orig(alloc, blk, w2);
    }
};
static void PoolDeferFlush() {             /* from SegFrameHook before Orig: jobs of the previous frame finished */
    int n = pdefer::n < 2048 ? pdefer::n : 2048;
    if (!n) return;
    uint8_t* pool = (uint8_t*)(mk8dx::Base() + 0x1355170);
    mk8dx::Fn<void (*)(void*)>(0x618088)(pool + 0x6a0);                         /* same lock as the release (0x64b048) */
    for (int i = 0; i < n; i++) GpuFreeHook::Orig(pdefer::q[i].alloc, pdefer::q[i].blk, pdefer::q[i].w2);
    mk8dx::Fn<void (*)(void*)>(0x618098)(pool + 0x6a0);
    if ((uint32_t)n > pdefer::maxN) pdefer::maxN = n;
    pdefer::n = 0;
}
/* exl_main: if (*reinterpret_cast<uint32_t*>(base + 0x663608) == 0xa9bd57f6) GpuFreeHook::InstallAtOffset(0x663608);
   SegFrameHook: PoolDeferFlush(); log of pdefer::maxN and pdefer::lost every 300 frames */
```
- Expected outcome with A2': in **S1** (`MK8DX_HALF8=1 MK8DX_POOLDEFER=1`) the 7 magenta cells become correct again; then the normal build
  without flashes. With `POOLDEFER=0` the defect returns. It is the switch.
- Risks:
  - More GPU memory is needed in the frame: the sum of the temporaries of 8 views instead of the instantaneous maximum. If the allocator is not enough,
    the acquire fails and crashes (0x64aa40 -> dump 0x64b650): try first with S2 (4 views), then S1.
  - The free in the bit4 branch (list +0x718) also goes through 0x64b0f0 and is therefore postponed: this is intended.
  - `GpuFreeHook::Orig` called from outside the hook: in exlaunch `Orig` is a static member, so it is legitimate.
  - The signature of 0x663608 has 3 register arguments (x0, x1, w2 at 0x64b0ec); no arguments on the stack.
- If T3 fixes it: the definitive fix is this same one, restricted to the 8-player race. Or one must find which step uses a
  temporary beyond its release (M6) and extend only that one.

### 7.5 T5 – Inverted GPU order (separates "last on the GPU" from "last on the CPU"), minimal cost
In `order8::Rank` (existing code), as first line:
```cpp
#ifndef MK8DX_6D_ORDER
#define MK8DX_6D_ORDER 0   /* T5: 1 = extra 3D bands (14..17) BEFORE 3D Sub0..3 on the GPU */
#endif
    if (MK8DX_6D_ORDER == 1) { if (slot >= 2 && slot <= 5) return slot + 4; if (slot >= 14 && slot <= 17) return 2 + (slot - 14); }
```
Bijection: 0,1 | extra -> 2..5 | Sub0..3 -> 6..9 | the rest unchanged. In S1:
- If the correct cell moves from view 7 to view 3 (Sub3, now last on the GPU): the GPU order matters, i.e. a resource
  overwritten on the GPU (A2' or Eden's cache).
- If it stays view 7: the CPU recording order matters, i.e. data written by the CPU per view and read later (lead §7.6).

### 7.6 If M5 gives alias = 0: post-processing objects with a single state
step6c §6.2 pointed to Bloom (`[R+0x3c48]`, flag `+0x798`) and the effects 0xac3cbc/0xacb034/0xac8a80 without per-view arrays.
The switch is a toggle per effect in `proto::PerFrame`, one per build, in S1:
- `ae[0x840] = 0` with `ae = *(uint8_t**)(R + 0x3c60)` (AutoExposure, M7 of step6c);
- `bl[0x798] = 0` with `bl = *(uint8_t**)(R + 0x3c48)` (Bloom, flag [I]).

If one of the two makes the tint disappear in the 7 cells, look in its object for the per-frame CPU buffer. The offsets `+0x798` and
`+0x3c48` are those of step6c (not re-verified here).

### 7.7 Recommended order
1. **M5** (an inline hook and two lines in SegFrameHook) together with **T5** (one line, separate build), in S1.
2. **T3** `POOLDEFER=1` in S2, then in S1, then in the normal build.
3. Only if 1 and 2 are negative: §7.6 and M2 (§5.4).

## 8. Uncertain points (first draft)
- Real values of `cfg+0x38/+0x40` (`[obj+0x4e8]/[obj+0x4f0]` at 0x704ae8): not found statically (gfx configuration object).
  M1 gives them. I do not know whether they depend on the free memory, as the bisection of step6c §7 would require.
- Behaviour of the guest's NVN when the callback adds no memory: it is assumed that it keeps writing beyond. It might instead
  stop recording (commands lost): the visual effect would be similar and M1 sees it as `near` instead of `over`.
- Layout of the blocks in the pool: a single pool (`D+0x50 = 0`) is deduced from the code and not verified at runtime.
- The "asynchronous shaders much worse" signal and the sensitivity to the +6.8 KB are not explained directly by B1.
- The hypotheses on Eden (texture cache and overlaps, GPU delay) have no confirmation in the sources, which are not available.
- The buffer flip is conditional (0x6671c8-0x6671e0): if in a race it did not fire at every frame, every frame would rewrite the buffer
  being read. M1 counts it (`noflip`).

## 9. Files
- `step6d_data (unpublished data)/root_verify.py` -> `root_verify.txt` (118 OK, 0 FAIL): sites of the segment manager, callbacks, texture pool,
  R list, model blocks, jobs/segments, strings in the mod.
- `step6d_data (unpublished data)/nvnslots.py` -> `nvn_slots.txt`: GOT slots of the NVN functions (SetMemoryCallback 0x130b0f0,
  AddCommandMemory 0x130b100, AddControlMemory 0x130b108, BeginRecording 0x130b140, ...).
- `step6d_data (unpublished data)/xrefs.py`: references adrp+add/ldr to data addresses.

## 10. Outcomes of M5/T3 in Eden (4 Nov 2026, evening)
- M5 (PoolAcqExitHook 0x64ac44): `alias-diff-shape` > 0 in almost every frame **even in the menu and in the 4-player race** (7-10 per frame,
  no flashes); in the 8-player race 44 in the recorded frame. The reuse of pool addresses with different shape in the same frame is normal.
- T3 (MK8DX_POOLDEFER=1, GpuFreeHook 0x663608): postponed frees active in the 8-player race (max 176 per frame, 0 lost), flashes still frequent
  (perhaps slightly fewer), 8-9 fps, no crash. => A2' very unlikely as the sole cause.
- Remaining: T5 (inverted GPU order in S1), §7.6 (switching off AutoExposure/Bloom/Glare one at a time in S1), B1', D1, D2.

## 11. Outcome of T5 and analysis Sub0..3 versus extra

### 11.1 Data [D, coordinator]
| test | GPU order | result |
|---|---|---|
| S1 (HALF8=1) | Sub0..3, then extra 4..7 | P1-P7 magenta, P8 correct |
| S1 + T5 (MK8DX_6D_ORDER=1) | extra 4..7, then Sub0..3 | P1-P4 fixed magenta, P5-P7 always correct, P8 rare flashes |
| S0 (normal build, phases 0,0,1,1, 4..7 always) | Sub, then extra | P3/P4 (Sub2/Sub3, phase 1) white |
| original 4P | – | never defects |

Reading:
1. The Sub0..3 are wrong in S1 whatever the order.
2. The extras are wrong only if drawn **after** the Subs: the Subs leave something dirty that contaminates the later views.
3. An extra drawn before the Subs, in the same frame, is correct. So the contamination **does not pass from one frame to the
   next**: it is put right at frame start (or by Begin) and rewritten by the Subs.
4. P8, the last extra, is saved in normal S1 and has rare flashes in T5. It is the only point still unexplained.

### 11.2 What statically distinguishes a Sub from an extra [V]
- **RLM, per frame** (0x3cd194, only on the 4 slots `mgr+0x9bc+i*0x20`, i.e. only the Subs; loop `cmp x20,#0x80`):
  - `layer+0xde4` bit 0x4 = `mgr+0x9d6+i*0x20` (0x3cd1e0-0x3cd1f8);
  - rect from `mgr+0xa38[mgr+0x9d0+i*0x20]` and aspect `proj+0xb0`;
  - switch-on = `mgr+0x9d4 && !mgr+0xc72`.

  The extras do not pass through here. The mod copies onto the extras only the bits 0x2/0x4 of Sub0 (COPY_DE4).
- **Per-view target setup** 0x6b5334(R+0x3fd0, ctx, view, ..) reads **layer** flags and passes them to 0x6f86e0 (target and clear
  of the view's FinalImage entry):
  - bit0 = `R+0x3fd0+0x320 != 0`;
  - bit1 = `layer+0xde4` bit 0x4 (0x6b5398-0x6b53c0);
  - bit2 = clear (`layer+0x83 & 3`, colour `layer+0x8c`; or 0x6bd968);
  - bit3 = `layer+0x1089` bit 0x4, with the conditions at 0x6b53e4-0x6b5434 (R+0xd18 bit2, cfg+0x1570, cfg+0xac0, R+0x8e8,
    R+0xa40 > 0, view+0x388 bit2).
- **Flag `layer+0x1089`:** cleared by the Layer3D ctor (0x68d160). Bit0 read by R's calc (0x6aba84/0x6aba9c), bit1 by the getter
  0x68d564, bit2 by the setup (0x6b5424). For the Layer3Ds I found no writers: the writes with `mov #0x1089` are in objects
  of other classes (0x3e.., 0x42..), so for the Subs the value must be measured.
- **View index:** 0x68d4f4(layer, R) -> 0x6ab220 assigns the **first free view** (`view+0x390 == 0`). The Subs, attached
  first, take views 0..3 of R; the extras take 4..7 (RlmAttachHook). Everything R or the game do for "view 0..3"
  (groups 0..3 of 0x3cd5c8, 0x87e538 per local, FinalImage/AutoExposure entries 0..3, cache) follows the index, not the layer.
- Base ctor of the layers 0x66446c: `+0x80 = 0`, `+0x82..+0x9b = 0` (so `+0x83 = 0`, no clear), the same for Subs and extras.

Two explanations remain compatible with T5, and the tests below separate them:
- **(X) Cause tied to R's view index 0..3:** state for views 0..3 configured for 4P (time-slicing, cache, per-frame entries),
  with side effects on the GPU in the views drawn afterwards.
- **(Y) Cause tied to the layer or the RLM slot:** flags `+0xde4`, `+0x1089`, `+0x81`, `+0x83`, or the slot config
  `mgr+0x9bc..` of the Subs, which activates in the target setup a branch (bit1/bit3 of 0x6f86e0) that leaves a shared target bound or
  written.

### 11.3 M7 – Comparison of the Sub and extra state (log only, first step)
In `proto::PerFrame`, after the cameras block and only with `view8::split`, at frame 300 and then every 1800:
```cpp
if (R && (frames == 300 || frames % 1800 == 0)) {
    uint8_t** s3 = *reinterpret_cast<uint8_t***>(m + 0x128);
    int nv = *(int32_t*)(R + 0xf0); uint8_t* views = *(uint8_t**)(R + 0xf8);
    for (int i = 0; i < 8; i++) {
        uint8_t* ly = i < 4 ? s3[i] : layer[i - 4]; if (!ly) continue;
        int v = (int8_t)ly[0x1088];
        uint8_t* vw = (v >= 0 && v < nv && views) ? views + v * 0x3e0 : nullptr;
        uint8_t* g = *(uint8_t**)(R + 0x4230); g = (g && v >= 0) ? g + v * 0x410 : nullptr;
        uint8_t* sl = i < 4 ? m + 0x9bc + i * 0x20 : nullptr;
        Logging.Log("[mk8dx-8p] 6d M7 %s%d ly=%p view=%d fl78=%x 80..83=%02x %02x %02x %02x clr8c=%08x de4=%04x 1089=%02x 218=%p c10=%p"
                    " | view388=%02x view390=%p | g408/409=%02x/%02x | slot vp=%d l3d=%d rect=%d 9d4..9d7=%02x %02x %02x %02x",
                    i < 4 ? "Sub" : "Ext", i, ly, v, *(uint32_t*)(ly + 0x78), ly[0x80], ly[0x81], ly[0x82], ly[0x83], *(uint32_t*)(ly + 0x8c),
                    *(uint16_t*)(ly + 0xde4), ly[0x1089], *(void**)(ly + 0x218), *(void**)(ly + 0xc10),
                    vw ? vw[0x388] : 0xee, vw ? *(void**)(vw + 0x390) : nullptr, g ? g[0x408] : 0xee, g ? g[0x409] : 0xee,
                    sl ? *(int32_t*)sl : -1, sl ? *(int32_t*)(sl + 4) : -1, sl ? *(int32_t*)(sl + 0x14) : -1,
                    sl ? sl[0x18] : 0, sl ? sl[0x19] : 0, sl ? sl[0x1a] : 0, sl ? sl[0x1b] : 0);
    }
    uint8_t* F = R + 0x3fd0;                                   /* x20 of 0x6b5334 */
    Logging.Log("[mk8dx-8p] 6d M7 R: F+d18=%02x F+8e8=%02x F+a40=%.3f F+320=%p R+4239=%02x R+5d01=%02x | mode=%d", F[0xd18], F[0x8e8],
                *(float*)(F + 0xa40), *(void**)(F + 0x320), R[0x4239], R[0x5d01], *(int32_t*)(m + 0xbd8));
}
```
The offsets 0xd18/0x8e8/0xa40/0x320 are relative to `F = R+0x3fd0` (register x20 in 0x6b5334, called as in step6b §2a)
[I: that x0 of 0x6b5334 is R+0x3fd0 is deduced from the FinalImage chain of step6b].

Reading: every field that differs between Sub and extra (in particular `de4`, `1089`, `81`, `83`/`8c` and `9d4..9d7`) is a candidate for
T7. With `view` one also sees whether the assignment is really Sub = 0..3, extra = 4..7.

### 11.4 T6 – Subs switched off in S1 (separates "Sub as source" from "views afterwards")
In `proto::PerFrame`, after the block H6b-A (lines `if (active) {...}`):
```cpp
#ifndef MK8DX_6D_SUBOFF
#define MK8DX_6D_SUBOFF 0   /* T6: 1 = 3D Sub0..3 off in the 8-player race (diagnosis) */
#endif
if (MK8DX_6D_SUBOFF && active) {
    uint8_t** s3 = *reinterpret_cast<uint8_t***>(m + 0x128);
    for (int i = 0; i < 4; i++) if (s3 && s3[i]) mk8dx::Fn<EnableFn>(0x6651a8)(s3[i], false);   /* 0x3cd194 switches them on again the next frame */
}
```
Expected outcome in S1 (`MK8DX_HALF8=1 MK8DX_6D_SUBOFF=1`): P1-P4 black or frozen. Then:
- **P5-P8 all correct:** the contamination originates in the drawing of the Subs. Move on to T7/T8.
- **P5-P7 still magenta:** the contamination does not come from the drawing of the Subs but from something that runs anyway for views 0..3
  of R (calc, GPUCalc, time-slicing): lead (X).

Note: PerFrame runs after 0x3cc218, which contains 0x3cd194, and before the construction of the frame's jobs. If bit 0 of `+0x78`
does not stay off until drawing, move the write into Layer3DPrioHook (0x68d474, called at job construction, §2 of
step2_draworder).

### 11.5 T8 – Swap of R's view indices (separates X from Y), medium cost
In RlmAttachHook, after the loop that attaches the extras, with an option: the Subs are detached, the extras are attached first (they take
views 0..3) and then the Subs are re-attached (4..7). The setter 0x68d4f4 assigns the first free view (0x6ab220); with `nullptr` it detaches
and frees the view (0x6ab2d0).
```cpp
#ifndef MK8DX_6D_SWAPVIEW
#define MK8DX_6D_SWAPVIEW 0   /* T8: 1 = extras on R views 0..3, Sub0..3 on views 4..7 (diagnosis, split race only) */
#endif
/* in RlmAttachHook::Callback, after the for that attaches proto::layer[j]: */
if (MK8DX_6D_SWAPVIEW && r && n >= 8 && view8::split && rlm::sceneType == 3) {
    uint8_t** s3 = *reinterpret_cast<uint8_t***>(mgr + 0x128);
    auto set = mk8dx::Fn<proto::RSetFn>(0x68d4f4);
    for (int i = 0; i < 4; i++) set(s3[i], nullptr);
    for (int j = 0; j < proto::Extra; j++) set(proto::layer[j], nullptr);
    for (int j = 0; j < proto::Extra; j++) Logging.Log("[mk8dx-8p] 6d T8: extra %d -> view %d", j, (int)set(proto::layer[j], r));
    for (int i = 0; i < 4; i++)          Logging.Log("[mk8dx-8p] 6d T8: Sub%d -> view %d", i, (int)set(s3[i], r));
}
```
Reading in S1:
- **The magenta cells follow the indices 0..3**, i.e. the cells P5-P8 become wrong and the Subs become correct (or at least those
  drawn first): lead (X), R's state for views 0..3. Next step: compare with M7 R's per-view entries
  (`view+0x388`, groups, FinalImage) between 0..3 and 4..7.
- **The magenta cells stay on the Subs:** lead (Y), layer flags or RLM slot. Next step: T7.

Risk: the game may assume "view i = local i" (CPU cameras, 0x87e538, DLM). It is only diagnosis; a crash must be treated as an invalid
outcome, not as evidence.

### 11.6 T7 – Flags of the Subs made equal to those of the extras (lead Y)
After M7, for each field that differs, a single build that forces it on the Subs every frame in PerFrame (after Orig of 0x3cc218,
which rewrites `+0xde4`):
```cpp
#ifndef MK8DX_6D_SUBFLAGS
#define MK8DX_6D_SUBFLAGS 0   /* T7: bit 1 = de4 bit 0x4 to 0; bit 2 = 1089 to 0; bit 4 = 83 to 0; bit 8 = 81 to 0xff */
#endif
if (MK8DX_6D_SUBFLAGS && active) {
    uint8_t** s3 = *reinterpret_cast<uint8_t***>(m + 0x128);
    for (int i = 0; i < 4; i++) { uint8_t* ly = s3[i]; if (!ly) continue;
        if (MK8DX_6D_SUBFLAGS & 1) *(uint16_t*)(ly + 0xde4) &= ~0x4;
        if (MK8DX_6D_SUBFLAGS & 2) ly[0x1089] = 0;
        if (MK8DX_6D_SUBFLAGS & 4) ly[0x83] = 0;
        if (MK8DX_6D_SUBFLAGS & 8) ly[0x81] = 0xff; }
}
```
The target values must be taken from the extras measured with M7. The example above assumes extras with `de4` bit 0x4 = 0, `1089 = 0`,
`83 = 0`, `81 = 0xff`. With COPY_DE4=1 the extras copy bit 0x4 from Sub0, so for bit 0x4 also try `MK8DX_COPY_DE4=0`.

### 11.7 Updated probabilities and order
| lead | probability |
|---|---|
| (X) R's state for views 0..3 tuned for 4P (time-slicing, cache, per-frame entries) | 40% |
| (Y) layer flags or RLM slot of the Subs that activate a branch of the target setup with an effect on the later views | 35% |
| Post-processing objects with a single state (§7.6) | 10% |
| Other | 15% |

A2' (T3), B1 and C are ruled out. Order of the tests:
1. **M7** and **T6**, in the same S1 build.
2. **T8**.
3. **T7**, on the fields indicated by M7.

### 11.8 Uncertain points
- The bit1/bit3 branch of 0x6f86e0 is not decoded.
- The reason why P8 is saved in S1 is open (position in the segment or in the core, or end of the effect).
- The writers of `layer+0x1089` for the Layer3Ds have not been found.
- No "flow-faithful" fix can be proposed before M7/T6/T8.

Verification: `root_verify.py` -> **145 OK, 0 FAIL** (27 checks added for §11).

## 12. Decoding of view+0x388 (after M7) and test T9

### 12.1 Warning on M7
The M7 lines were recorded during **loading**, not in the race (T6 blocked the start). In that phase the Subs are
off (`fl78=c204c2`, bit0 = 0) and the extras are not. So the differences `0x32` / `0x33` / `0x37` describe loading, not the
race. The static rules below say anyway how they would be in the race.

### 12.2 Bits of view+0x388 (R view, stride 0x3e0) [V]
| bit | meaning | writer | main readers |
|---|---|---|---|
| init | u16 `0x388/0x389 = 0x130` (0x388 = 0x30: bit4 and bit5 at 1; 0x389 = 0x01) | 0x6bc8d4/0x6bc8d8 (view ctor) | – |
| bit1 (0x02) | "view computed in this frame": every frame `&= ~7; |= 2` | 0x6bcd44-0x6bcd50 (0x6bcd30, from R's calc 0x6aba34) | – |
| bit0 (0x01) + bit3 (0x08) | **active view** and "final image to be produced": `|= 9` if layer attached, `+0x82` != 0, not in pause (de4 bit5 + `+0x218`) and enabled (`g.408 != 1`) | 0x6bcdf4/0x6bcdfc | bit0: calc and draw (0x6aba3c, 0x6ad94c, 0x6ae8dc, ...); bit3: 0x6af778 (FinalImage), cleared at 0x6af7e4 |
| **bit2 (0x04)** | **main view of the frame: only one** | 0x6abd40-0x6abd6c (R's calc) | 0x6adad0 (0x6d084c), **0x6b56b4** (post-processing `[F+0x2a0]` 0x640310, only on the main one), **0x6cf15c** (0x66972c on `R+0x4d00+0x450`, only the main one), **0x6cf274** -> 0x66a380 (the main one processes all the objects; the others skip those with `+0xa10 == 2`), 0x6cf5b8, 0x6b5420 (bit3 of the target flags) |
| bit4 / bit5 | from init (0x30) | – | 0x6b3e34/0x6b40c8 (bit4), 0x6cbf0c (bit5) |

**Choice of the main view [V]** (0x6aba60-0x6abab4, with `[x25]` initialised to 0xff):
- In index order 0..n-1, among the **active** views, the **first** becomes the main one.
- A later one replaces it only if its layer has `+0x1089` bit0 and a slot (`layer+0x84`) greater than or equal to that of the
  current main one (0x6aba74-0x6aba8c). With bit0, the reference becomes 0x80000000 (0x6abab0) and no other replaces it.
- Bit2 is set only on that view (0x6abd68). `layer+0x1089` is 0 for all the Layer3Ds (ctor 0x68d160), so:
  - original 4P: main = view 0 in even frames, view 2 in odd ones (the first of the 2 active ones);
  - 8-player race, S1 and S0: **main = view 0 (Sub0)** in all frames, or view 2 in the odd frames of S0;
  - loading with Subs off: main = view 4 (Ext4). It is the `0x37` of M7, and explains why Ext4/P5 behaved differently
    also for the coins ("per frame" work done by the main view).

### 12.3 Link with T5 [I, strong]
The main view does in its **own** Draw job (its own band of ids) a piece of work shared for the frame:
- 0x640310 on the post-processing object `[F+0x2a0]` (0x1a30 B, init 0x640078);
- 0x66972c and the type 2 objects of the list of `R+0x4d00+0x450` (per-view objects of 0xbc0 B in 0x68881c);
- the branch of 0x6d084c.

T5 coincides with "everything the GPU draws **from the main view's band onwards** is wrong":
- normal S1: Sub0 (main), Sub1..3 and Ext4..6 wrong; Ext7, the last, correct.
- T5 (extras first): Ext4..7 correct (before the main one), then Sub0 (main) and Sub1..3 wrong.
- S0: in odd frames the main one is view 2. Sub2/Sub3 (P3/P4) and the extras drawn afterwards are at risk; P3/P4 are
  exactly the white cells observed.

Not explained:
- Why the view drawn last is saved (Ext7 in S1, only rare flashes in T5). Hypothesis: the main one's work leaves
  something dirty that gets fixed in the next band or expires.
- Why in the original 4P the view drawn after the main one (1 or 3) is not contaminated. Hypothesis: the shared work depends
  on the number of active views or of R views (8 instead of 2/4); or, with 2 views in parallel on 2 cores, the reuse does not happen
  in the same way.

### 12.4 T9 – Switch: move the main view to the last view drawn
The game's own mechanism is used (`layer+0x1089` bit0, the only reader of bit0 is the selection 0x6aba84/0x6abaa0). It goes in
`proto::PerFrame`, every frame, after the cameras block:
```cpp
#ifndef MK8DX_6D_MAINVIEW
#define MK8DX_6D_MAINVIEW -1   /* T9: index of the extra (0..3) that becomes R's main view (layer+0x1089 bit0); -1 = game */
#endif
if (MK8DX_6D_MAINVIEW >= 0 && active)
    for (int j = 0; j < Used(); j++) {
        uint8_t& f = layer[j][0x1089];                         /* bit0 read only by 0x6aba88/0x6abaa0 (selection) */
        f = (j == MK8DX_6D_MAINVIEW) ? (f | 1) : (f & ~1);
    }
```
Tests in S1 (`MK8DX_HALF8=1`):
- **T9a `MK8DX_6D_MAINVIEW=3`** (main = Ext7, the last drawn). Expected with the "main view" lead: P1-P7 correct,
  at most P8 wrong.
- **T9b `MK8DX_6D_MAINVIEW=0`** (main = Ext4, normal order). Expected: P1-P4 correct, P5..P7 wrong from Ext4's band
  onwards.
- If neither changes anything, the lead is ruled out: the contamination is not tied to the main view.

Side effects [I]: the frame's shared work (probes and lights of the list `R+0x4d00`, post `[F+0x2a0]`) would be produced
after the other views, so the others see the previous frame's data: a one-frame delay, acceptable for diagnosis. The bit
also stays outside the race, but `active` limits it to the split race.

### 12.5 M8 – Confirmation in the race (log only)
In `proto::PerFrame`, with `active && on3` (Sub0 on, therefore in the race and not in loading), every 600 frames:
```cpp
{
    int nv = *(int32_t*)(R + 0xf0); uint8_t* vws = *(uint8_t**)(R + 0xf8);
    char b[200]; int q = 0, mainIdx = -1;
    for (int v = 0; v < nv && v < 8 && vws; v++) {
        uint8_t f = vws[v * 0x3e0 + 0x388];
        if (f & 4) mainIdx = v;
        q += snprintf(b + q, sizeof b - q, "%d:%02x ", v, f);
    }
    Logging.Log("[mk8dx-8p] 6d M8 view388 %s| main=%d", b, mainIdx);
}
```
Expected in S1 without T9: main = 0 and all views `0x3b` (0x30|0x8|0x2|0x1, with bit3 still at 1 if the log arrives before
FinalImage) or `0x33`, and view 0 with bit 0x04. With T9a: main = 7.

### 12.6 Fix, if T9a confirms
The game's rule ("main = first active view") with 8 views puts the shared work in Sub0's band, before the
other 7. The minimal fix is to give bit0 of `+0x1089` to the last view drawn (the last extra in use, `Used()-1`) only in the
8-player race: it is the same lever the game offers for choosing the main one, no code patch.

Before making it definitive we must understand why the main view's work dirties the later views. The next static step is
0x640310 (`[F+0x2a0]`) and 0x66972c, looking for resources indexed per view or with a count tied to 4.

### 12.7 Updated probabilities
| lead | probability |
|---|---|
| "Main view" work (bit2) that contaminates its own band and the later ones | 45% |
| (X) other R state for views 0..3 | 20% |
| (Y) layer flags: M7 shows identical layers, therefore less probable | 10% |
| Other | 25% |

Verification: `root_verify.py` -> **176 OK, 0 FAIL** (31 checks added for §12).

## 13. Outcome of T9a in Eden (4 Nov 2026, evening)
S1 (`MK8DX_HALF8=1`) + `MK8DX_6D_MAINVIEW=3`: M8 in the race `0:33 1:33 2:33 3:33 4:33 5:33 6:33 7:37 | main=7` (the layer+0x1089 lever
works). On screen: all the cells flash intermittently (no longer fixed magenta), P5 rarely. Comparison with S1 without T9: P1-P7 fixed
magenta, P8 correct. => the main view has an influence (from fixed to intermittent corruption) but is not the sole cause.
Next static step: what the main view's shared work does (0x640310 on [F+0x2a0], 0x66972c on R+0x4d00+0x450, type 2 objects in
0x66a380, branch 0x6d084c) and which resource remains shared between the views; tests §7.6 (effects switched off one at a time).

## 14. T10: main view's work and effects switched off (4 Nov 2026) [V static + D runtime]
Static: the main view (view+0x388 bit2) alone does 0x640310 (post `[F+0x2a0]`, inline uniform + DrawElements), 0x6d084c
(`[R+0x4d00+0x418]`, cfg+0x560), 0x66972c (lights `[E+0x450]`) and the type 2 objects in 0x66a380. All the per-view arrays are created
with numViews: FinalImage `[F+0x248]` (0x3d68), lights (+0x178/+0x180, entries 0xbc0, from 0x685a50 with count = numViews), post (+0x16f8, 0x1c8),
Bloom `[F+0x280]` (effect base 0xacda48: +0xc = n, +0x10 = buffer, +0x18 mask; entries +0x588 of 0xf58).
Option `MK8DX_6D_FXOFF` (bitmask, default 0) and measurement M9 (log only):
| test | result |
|---|---|
| M9 | nv=8, FinalImage 8, post 16f8=0 and +0x218=0 (in the race 0x640310 does nothing), Bloom c=8 buffer=8, 18 lights of 8 entries all of type 2, `[R+0x3c60]` = 0 (AE offset of step6c wrong) |
| S1 + FXOFF=0x3f / 0x22 | race stuck on the loading screen (5.9 fps below): cause 0x6d084c skipped |
| S1 + FXOFF=0x20 (Bloom off) | **all 8 cells correct** |
| normal build + Bloom off | no white/magenta, **black** flashes remain |

## 15. Cause: texture descriptor ring exhausted in the 8-player race (4 Nov 2026) [V static + V runtime]
Mechanism [V static]:
- Graphics device, ctor 0x6044a8(dev, cfg): `dev+0xb0 = [cfg+8]` = texture descriptors, `dev+0xb4 = 0x1000` samplers (0x6044f8); the descriptor
  memory pool is sized from these (0x604640) and initialised at 0x604710 (nvnTexturePoolInitialize). Called from 0xa83fbc
  with `[cfg+8] = [sys+0xe4]`.
- Dynamic ring (0x628a88-0x628b4c): base = `0x60476c(dev)` (static descriptors, 256), size = power of 2 <= `dev+0xb0 - base`.
- Registration 0x6290bc (nvnTextureBuilderSetStorage/nvnTextureInitialize in the pool's acquire 0x64b558 -> 0x634a44, RegisterTexture at
  0x6291a8): atomic cursor `+0x194`; before occupying slot `i` it frees slot `i + size/2` if it has 0 references (0x62914c); if it
  finds no free slots in a whole round it returns **0** (0x629204). AddRef/Release: 0x62922c / 0x629264.
- With id 0 the texture (pool temporaries: Bloom and post-processing) is sampled with descriptor 0: white/magenta cells, or black with
  fewer effects.

Measurements M10 (log-only hook on 0x6290bc, per-frame counters in SegFrameHook) and T11 (hook on the ctor 0x6044a8):
| condition | game descriptors | ring | in use (+0x19c) | registrations/frame | failed |
|---|---|---|---|---|---|
| 4P race | 8492 | 8192 | ~7400 | ~24 | 0 |
| 8P race | 8492 | 8192 | ~8180 (full) | ~100 | 3447 -> 15794 (~15/s) |
| 8P race, `MK8DX_6D_TEXDESC=16640` | 16640 | 16384 | ~8250 | ~107 | **0** |
Verification by the user with 16640 (normal build, Bloom on): no graphical defect in an 8-player race.

It explains all the previous data: it grows with the views and models (8P: 1461 models against 669), sensitive to startup allocations
(number of live textures), "only the last view correct" in S1 (the temporaries recorded last find the slots just freed),
T3 useless (it is not the memory), Bloom off = fewer registrations.

Fix (game flow, extended limit): `GfxDeviceCtorHook` 0x6044a8 raises `[cfg+8]` to **16640** before creation
(`MK8DX_6D_TEXDESC`, default 16640, 0 = game value); memory pool and ring are sized by the original code. Cost: about
+256 KiB of memory for the descriptors. Always active (also in 1-4P: only a larger ring).
To do: 1P/4P regression, complete 8-player race, remove/reduce the 6d diagnostic options if no longer needed.
