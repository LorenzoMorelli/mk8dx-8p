# Step 6b – Plan: why cells 5-8 cover the full-screen 2D (main 4.0.1)

Static analysis (offset = decompressed main `../img/main.bin`, disassembly `../img/main.ann.asm`). No change
to `src/`, Eden not run. Extracts: `step6b_data/d_segment_ids.asm`, `d_segment_mgr.asm`,
`d_segment_sort_submit.asm`, `d_finalimage.asm`. Labels: [VERIFIED] = read in the asm; [HYPOTHESIS].
It starts from the conclusions of `step6_plan_C.md` §5-7 and from the 6C/6n experiments that already failed.

## 0. Short answer
- **The GPU order of the layers is NOT the order of the jobs on the CPU: it is the order of the SLOT** [VERIFIED].
  Each Draw job records its commands in command buffer **segments** (0x684fa4) labelled with an **id**
  `seg+0x160`; the id is `slot*258 + 0xffff` (0x680f8c, 4th argument of 0x683ecc) plus 1..257 for the internal
  rendering steps. At the end of the frame, after waiting for the workers, **0x66767c sorts the segment list of each
  display by increasing id** (0x684590 → heapsort 0x689cec, cmp 0x684a64 = `a.id - b.id`) and 0x6845f8 submits them in that order.
- Consequence: the extra 3Ds (slots 14..17, id 69147.. — the same "id 69147" of the 6m log) are executed by the GPU
  **after 2D Main (slot 10), 2D Front (12) and 2D Overlay (13)**, so they cover the minimap and the 3-2-1; the extra 2Ds
  (slots 18..21) come even later, and that is why the HUD of cells 5-8 is seen above the cells.
  It also explains all the previous results:
  - job priority (Layer3DPrioHook) without effect: the priority only orders the execution on the CPU;
  - 6C (extras drawn inside the Sub0 job) without effect: the hook called `Orig(..., ex, ex.slot*258+0xffff)`,
    that is with the id of slot 14..17, and the segments are reordered by id;
  - R groups (6n) without effect; Sub0/Sub1 at prio 5 in the dumps without visible consequences;
  - in pause the extras were above the captured image (slot > 13) until bit 0x2 hid them.
- **Proposed fix (E1)**: remap the id passed to 0x683ecc (and to 0x684148) based on a "rank" of the slot
  that puts 3D Sub4..7 right after 3D Sub0..3 and 2D Sub4..7 right after 2D Sub0..3. The hook on 0x683ecc is already there
  (LayerDrawJobHook): it is enough to change the `id` argument. No static patch.
- Hypotheses a)/b) of the brief (composition/post-process step of R after the 2D, different target or depth/stencil):
  **not needed** to explain the phenomenon. FinalImage of R (0x6b55a8) writes into the display target inside the
  segments of the layer (same id band). Depth/stencil not verified: to be resumed only if E1 fails.

## 1. Command segments and their ids [VERIFIED]
### 1.1 Ids assigned by the job (`d_segment_ids.asm`)
| job (0x680f2c, switch on `job+0x18`) | call | id (4th argument / w3) |
|---|---|---|
| 0 Draw | 0x683ecc(display, ctx, layer, id) | `layer+0x84 * 0x102 + 0xffff` (0x680f80-0x680f8c: `madd w3,w8,w9,w10`, word 0x1b092903) |
| 1 SubDraw | 0x684148(display, ctx, layer, id) | same formula (0x681078-0x681088); does something only if `display+0xcb0` has 0x840, then step with id+1 |
| 2 Begin | 0x684fa4(D, ctx, name, **0**) → 0x6839b0 | 0 (0x680fd4 `mov w3,wzr`) |
| 3 End | 0x684fa4(D, ctx, name, **0x201ff**) → 0x684170 | 0x201ff = 131583 (0x681008-0x68100c) |
| 4 GPUCalc | 0x6841d4(display, ctx, layer, slot+1) | 1..32 (0x681064-0x681068) |
Inside 0x683ecc: segment with id `w23` (0x683f3c / 0x683f78), then the steps (0x683c5c, `w6 = id+1`; each step
opens a segment with id `base + step index`, 0x683d68-0x683d78) and a last segment with `vtbl[0x20]() + id`
(0x684060-0x684080). Band of a layer: `[slot*258+0xffff, slot*258+0xffff+257]`; the slot bands are
contiguous (no gap between slot 5 and slot 6).

### 1.2 Segment manager D = `display+0xc60` (`d_segment_mgr.asm`)
- 0x684fa4(D, ctx, name, id): core = TLS or `nn::os::GetCurrentCoreNumber`; `seq = D+0x80` (atomic increment);
  entry `D+0x108 + seq*0x188` (capacity `D+0x100`, beyond → entry 0 with csel at 0x685040); per-core memory
  `D + core*0x28 + 0x88..0xb0`; writes `seg+0x158` name, **`seg+0x160` id**, `+0x168 = 0`, `+0x170` tick,
  `+0x180` core; `0x6265b8(ctx, seg)` redirects the drawing context to the segment (ctx+0xf0 = seg,
  ctx+0xc0 = ctx+0x108).
- 0x685110(D, ctx, seq): closes the segment (0x62ddf8), updates the per-core counters, `seg+0x178` end tick.
- 0x6838ec(display, ctx, seg, layer): if `seg+0x24` bit0 (non-empty segment): `seg+0x168 = layer`; if layer is null
  or `layer+0x79` bit2 (0x483/0x4c3 → yes for all layers in race) → **push** into `display+0xfd0[display+0xfc8++]`
  (atomic, hence in the order of completion on the CPU).

### 1.3 Sorting and submission (`d_segment_sort_submit.asm`)
```
0x703bdc: ... post code 0/1/2, wait for workers 0x62222c/0x6223f0 (0x704374) ... 0x7043b0 bl 0x66767c(ls)
0x66767c: if (ls+0x1bc == 1) for display in ls+0x38[0..ls+0x30): 0x684590(display)
0x684590: heapsort 0x689cec(&display+0xfc8, cmp = [0x130cc10] = 0x684a64)
0x684a64: return a->id(+0x160) - b->id(+0x160)
0x6845f8(display, cmd, flag) (from 0x66771c ← 0x705c24/0x705f08): copies the non-empty segments of +0xfd0 into +0xff0
          in the same order and submits them in sequence (display+0x9: 0 → 0x62e2bc; 1/2 → [0x130b150](cmd, 1, seg+0x30))
```
- 0x689cec is byte for byte identical (60 words compared) to the heapsort 0x5fb66c used for the jobs, which with
  `b.prio - a.prio` gives decreasing priority → with `a.id - b.id` it gives **increasing id** [VERIFIED].
- `ls+0x1bc == 1` is the same condition required by 0x667358 to build the jobs (0x667398): if the jobs exist
  (0x683ecc has a single caller, 0x680f94, and the 6m log shows it executed) the sorting is active [VERIFIED
  statically; deduction for the runtime].
- Resulting order in race (8 views, current slots):
  Begin(0) → GPUCalc(1..22) → 3D Sub0..3 (2..5) → 2D Sub0..3 (6..9) → **2D Main (10)** → 2D Front (12) →
  2D Overlay (13) → **3D Sub4..7 (14..17)** → 2D Sub4..7 (18..21) → End(0x201ff).
  3D Back (0), 2D Back (1) and 3D Extra (11) are off (`fl78` 4c0/4c2, log run11/6m).
- [HYPOTHESIS strong] the submission 0x66771c happens in the same frame after 0x66767c (callers 0x705c24/0x705f08,
  not reconstructed in full). It does not change the conclusion: the submitted order is the sorted one.

## 2. R and target (points a and b of the brief)
- a) Drawing of a view of R: everything inside the Draw job of the Layer3D: CalcView/step → FinalImage 0x68d2c4 →
  0x6af7f8(R, ctx, view) → 0x6b55a8(R+0x3fd0, ctx, view entry R+0xf8+v*0x3e0, R+0x39c8, flag)
  (`d_finalimage.asm`): per-view entry `[[R+0x3fd0+0x248]+0x10] + v*0x3d68` (csel on entry 0 if `v >= [..+0x8]`,
  0x6b55e4-0x6b55ec), bind of the target `entry+0x30` (0x61a498), viewport `entry+0x10` (0x61e104), state 0x61a824,
  copy draw 0x64cf48 from the texture `entry+0xd78`; then 0x6f7a6c and 0xafee4c(R+0x3fd0+0x250, ...). It is a step
  of the rendering steps, hence inside the id band of the layer [VERIFIED]. No "after the 2D" step found.
- b) Target of the 2D Main: same `info+0x10 = display+0x10` as the 3Ds (plan C §3) [VERIFIED]. Depth/stencil of the 2D
  not analysed: not necessary, the id band is enough to explain the effect [HYPOTHESIS excluded for parsimony].
- Still open (not related to the 2D): `[[R+0x3fd0+0x248]+0x8]` (per-view entries of the FinalImage buffers). If it is 4,
  views 4..7 use entry 0 (same buffers as Sub0). On the GPU the bands are sequential and each view does
  render+copy in its own band, so there is no ordering conflict; to be logged anyway (E2).

## 3. Experiments (in order of probability/cost)

### E1 – Remapping of the band ids (fix) [site VERIFIED, effect HYPOTHESIS strong]
Sites:
| offset | original word | first instruction | signature | status |
|---|---|---|---|---|
| 0x683ecc | `d10283ff` | `sub sp, sp, #0xa0` | `void Draw(uint8_t* display, void* ctx, uint8_t* layer, int id)` | already hooked (LayerDrawJobHook) |
| 0x684148 | `b94cb008` | `ldr w8, [x0, #0xcb0]` | `void SubDraw(uint8_t* display, void* ctx, uint8_t* layer, int id)` | new, optional (no-op without 0x840) |
Rank: slots 0..5 → 0..5; extra 3D 14..17 → 6..9; 2D Sub 6..9 → 10..13; extra 2D 18..21 → 14..17;
2D Main/3D Extra/Front/Overlay 10..13 → 18..21; slots ≥ 22 unchanged (bijection on 0..21, no collision).
Maximum id: `31*258 + 0xffff + 257 = 73790 < 0x201ff` (End stays last) [VERIFIED arithmetic].
```cpp
/* Step 6b E1: the GPU order of the layers = increasing id of the segments (0x684a64), id = slot*258+0xffff (0x680f8c).
   Rank: the extra layers right after the corresponding ones of the game (step6b_plan.md §3). */
#ifndef MK8DX_SLOT_REMAP
#define MK8DX_SLOT_REMAP 1
#endif
#define MK8DX_DRAW_IN_SUB0 0            /* 6C is no longer needed: each extra goes back into its own job */
namespace order8 {
    static int Rank(int slot) {
        if (slot >= 0 && slot <= 5)   return slot;               /* 3D Back, 2D Back, 3D Sub0..3 */
        if (slot >= 14 && slot <= 17) return 6 + (slot - 14);   /* 3D Sub4..7 */
        if (slot >= 6 && slot <= 9)   return 10 + (slot - 6);    /* 2D Sub0..3 */
        if (slot >= 18 && slot <= 21) return 14 + (slot - 18);   /* 2D Sub4..7 */
        if (slot >= 10 && slot <= 13) return 18 + (slot - 10);   /* 2D Main, 3D Extra, 2D Front, 2D Overlay */
        return slot;                                             /* 22..31 unchanged */
    }
    static int Id(const uint8_t* ly, int id) {
        if (!MK8DX_SLOT_REMAP || !proto::active || !ly) return id;
        int slot = *(const int32_t*)(ly + 0x84);
        if (id != slot * 258 + 0xffff) return id;                /* only the job's standard id */
        return Rank(slot) * 258 + 0xffff;
    }
}
HOOK_DEFINE_TRAMPOLINE(LayerDrawJobHook) {               /* 0x683ecc(display, ctx, layer, id) */
    static void Callback(uint8_t* disp, void* ctx, uint8_t* ly, int id) {
        static unsigned long n;
        int nid = order8::Id(ly, id);
        if (nid != id && (n++ % 3600) == 0)
            Logging.Log("[mk8dx-8p] order: slot %d id %d -> %d", *(int32_t*)(ly + 0x84), id, nid);
        Orig(disp, ctx, ly, nid);
    }
};
HOOK_DEFINE_TRAMPOLINE(LayerSubDrawJobHook) {            /* 0x684148(display, ctx, layer, id) */
    static void Callback(uint8_t* disp, void* ctx, uint8_t* ly, int id) { Orig(disp, ctx, ly, order8::Id(ly, id)); }
};
// exl_main:
//   if (*reinterpret_cast<uint32_t*>(base + 0x683ecc) == 0xd10283ff) LayerDrawJobHook::InstallAtOffset(0x683ecc);
//   if (*reinterpret_cast<uint32_t*>(base + 0x684148) == 0xb94cb008) LayerSubDrawJobHook::InstallAtOffset(0x684148);
```
Minimal variant E1' (only the extra 3Ds, extra 2Ds unchanged): `Id()` returns `0xffff - (4 - j) * 258` for
`ly == proto::layer[j]` (bands 64503..65534: after GPUCalc ≤ 32 and before slot 0; 3D Back/2D Back off in race).
- Expected signal in Eden: minimap and 3-2-1 whole above cells 5-8; HUD 5-8 still visible (2D Sub4..7 after the extra
  3Ds); in pause/results the extras are no longer above the 2D Overlay image even without bit 0x2
  (they end up in the capture of the 2D Front like the Subs). With E1 (not E1') the HUD 5-8 also no longer goes above
  pause/results. Log `order: slot 14 id 69147 -> 67083`.
- Risk: low. The id enters only `seg+0x160` (0x6850c4) and the comparison 0x684a64 [VERIFIED in 0x684fa4];
  every Draw re-sets target and viewport at the start (0x667d10, 0x61e104, 0x68ca44 → 0x61e344), so moving
  a whole band is safe, as the vanilla 3D/2D alternation is. If `proto::active` changes mid-frame, a single
  frame has the mixed order. No effect without 5-8 locals (gate on `proto::active`).
- If E1 changes nothing: the list is not sorted (ls+0x1bc ≠ 1 or different submission) → E0.

### E0 – Log of the submitted segments (decisive diagnostic, one build with E1 off and on)
Site: **0x6845f8** `a9bb67fc` (`stp x28, x25, [sp, #-0x50]!`), `void Submit(uint8_t* display, void* cmd, uint32_t flag)`.
At this point `display+0xfd0` is already sorted (0x66767c runs first, §1.3).
```cpp
namespace order8 { static volatile int dumpReq; }      /* PerFrame: if (frames == 600) order8::dumpReq = 1; (and at the 1st pause frame) */
HOOK_DEFINE_TRAMPOLINE(SegSubmitHook) {                /* 0x6845f8(display, cmd, flag) */
    static void Callback(uint8_t* disp, void* cmd, uint32_t flag) {
        if (order8::dumpReq > 0 && disp) {
            order8::dumpReq--;
            int n = *(int32_t*)(disp + 0xfc8);
            uint8_t** seg = *(uint8_t***)(disp + 0xfd0);
            uint8_t* D = *(uint8_t**)(disp + 0xc60);
            Logging.Log("[mk8dx-8p] seg: display=%p n=%d mode=%d D.seq=%d D.cap=%d ls1bc=%d", disp, n, disp[0x9],
                        D ? *(int32_t*)(D + 0x80) : -1, D ? *(int32_t*)(D + 0x100) : -1, proto::ls ? proto::ls[0x1bc] : -1);
            for (int i = 0; seg && i < n && i < 96; i++) {
                uint8_t* s = seg[i]; if (!s) continue;
                uint8_t* ly = *(uint8_t**)(s + 0x168);
                Logging.Log("[mk8dx-8p] seg[%d] id=%d slot=%d core=%d pieno=%d dt=%lu", i, *(int32_t*)(s + 0x160),
                            ly ? *(int32_t*)(ly + 0x84) : -1, s[0x180], s[0x24] & 1,
                            (unsigned long)(*(uint64_t*)(s + 0x178) - *(uint64_t*)(s + 0x170)));
            }
        }
        Orig(disp, cmd, flag);
    }
};
// exl_main: if (*reinterpret_cast<uint32_t*>(base + 0x6845f8) == 0xa9bb67fc) SegSubmitHook::InstallAtOffset(0x6845f8);
```
- Expected without E1: increasing ids, slots 2..5, 6..9, 10, 12, 13, then 14..17, 18..21. With E1: 14..17 right after 5.
- Fields: `+0x160/+0x168/+0x170/+0x178/+0x180/+0x24` [VERIFIED in 0x684fa4/0x685110/0x6838ec];
  `D+0x80` sequence counter and `D+0x100` capacity [VERIFIED the use; per-frame reset HYPOTHESIS]: if
  `D.seq` exceeds `D.cap` the extra segments fall back on entry 0 (csel 0x685040) → corruption; with 8 extra layers
  it is worth checking once.
- Note: do not hook 0x684590 (first instruction `adrp`, word 90006441).

### E2 – L2 log of the jobs of a frame (requested; now secondary)
Site: **0x680f2c** `a9bd57fc` (`stp x28, x21, [sp, #-0x30]!`), `void JobExec(uint8_t* job)` (vtbl[0] of the jobs,
vtable 0x12b4c10). Job fields [VERIFIED 0x680e30/0x680eec/0x680f44-0x680f5c]: `+0x18` type (0 Draw, 1 SubDraw,
2 Begin, 3 End, 4 GPUCalc), `+0x20` layer (null for Begin/End), `+0x28` display, `+0x30` priority.
```cpp
namespace order8 {
    struct JobRec { uint64_t t0, t1; uint8_t* ly; int32_t type, prio; uint32_t core; };
    static JobRec rec[256]; static int recN; static volatile bool recOn;
    /* PerFrame (main thread): if (frames == 600) { recN = 0; recOn = true; } else if (recOn) { recOn = false; Dump(); } */
    static void Dump() {
        int n = recN < 256 ? recN : 256;
        uint64_t b = n ? rec[0].t0 : 0;
        for (int i = 0; i < n; i++) if (rec[i].t0 < b) b = rec[i].t0;
        Logging.Log("[mk8dx-8p] job: %d job registrati", recN);
        for (int i = 0; i < n; i++)
            Logging.Log("[mk8dx-8p] job[%d] type=%d slot=%d prio=%d core=%u t0=%lu t1=%lu", i, rec[i].type,
                        rec[i].ly ? *(int32_t*)(rec[i].ly + 0x84) : -1, rec[i].prio, rec[i].core,
                        (unsigned long)(rec[i].t0 - b), (unsigned long)(rec[i].t1 - b));
    }
}
HOOK_DEFINE_TRAMPOLINE(JobExecHook) {                  /* 0x680f2c(job) */
    static void Callback(uint8_t* job) {
        if (!order8::recOn) { Orig(job); return; }
        uint64_t t0 = svcGetSystemTick();
        Orig(job);
        int i = __atomic_fetch_add(&order8::recN, 1, __ATOMIC_RELAXED);
        if (i < 256) {
            order8::JobRec& r = order8::rec[i];
            r.t0 = t0; r.t1 = svcGetSystemTick(); r.ly = *(uint8_t**)(job + 0x20);
            r.type = *(int32_t*)(job + 0x18); r.prio = *(int32_t*)(job + 0x30); r.core = svcGetCurrentProcessorNumber();
        }
    }
};
// exl_main: if (*reinterpret_cast<uint32_t*>(base + 0x680f2c) == 0xa9bd57fc) JobExecHook::InstallAtOffset(0x680f2c);
```
- Expected: the order/core of the jobs does NOT coincide with the order of the E0 segments (confirms that only the id matters).
- Risk: low (read only; `svcGetCurrentProcessorNumber` is in `exlaunch/source/lib/nx/kernel/svc.h`).
  The window "between two PerFrame" covers about one drawing phase [HYPOTHESIS].

### E3 – Only if E1/E0 disprove the sorting by id
Then resume a)/b): log of `[[R+0x3fd0+0x248]+0x8]`, state flag of 0x6b5990 (`sp+0x8c = 0x1000000`,
probable depth/blend state of the copy) and a hook on 0x64cf48 to see the copy of views 4..7. Not proposed now.

## 4. To remove / adapt in main.cpp (when E1 is applied)
- `MK8DX_DRAW_IN_SUB0` → 0 (the branch that calls `Orig` for the extras after Sub0 uses the id of slot 14..17 and,
  with E1 active, would have to be remapped anyway; simpler to leave each extra its own job).
- Layer3DPrioHook and MK8DX_GROUPFIX: irrelevant for the GPU order; the first can be kept (same bucket as the Subs).
- The copy of bit 0x2 of +0xde4 from Sub0 stays useful (in capture the game hides the 3Ds: consistency).

## 5. Residual uncertainties
- Who calls 0x66771c (0x705c24/0x705f08) and at which point of the frame: deduced, not read in full.
- `D+0x80`/`D+0x100` (segment sequence/capacity) at runtime with 8 extra layers (E0).
- `[[R+0x3fd0+0x248]+0x8]` (FinalImage buffer per view) for views 4..7: possible sharing with entry 0.
- Effect of `display+0x9` (submission mode 0/1/2): the list order holds in all three branches
  [VERIFIED 0x6846b0-0x6847d0].
