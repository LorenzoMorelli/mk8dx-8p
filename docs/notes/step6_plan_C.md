# Step 6 – Plan C: why the 4 extra 3D layers cover the 2D (main 4.0.1)

Static analysis of the disassembly (offset = decompressed main `../img/main.bin`). No change to the game.
Extracts: `step6_data/c_de4_writers.asm`, `c_de4_readers.asm`, `c_layer_fields.asm`, `c_jobs.asm`,
`c_draw_target.asm`, `c_pause_capture.asm`. Labels: [VERIFIED] = read in the code, [HYPOTHESIS],
[TO BE VERIFIED AT RUNTIME].

## 0. Short answer
- **No layer field explains the difference** [VERIFIED]. The game's 3D Subs and ours have the same
  ctor (0x68d0e4 → 0x68c458 → 0x66446c), the same vtable (0x12b4fb8), the same display (argument w4 = 0 of
  0x667a94 in all 14 sites of the RLM ctor and in ours), `+0x83 = 0`, `+0x1f0 = 0`, `+0x218 = 0`,
  `+0xde4 = 0x120` as base. Per frame the game touches on the Subs only **bit 0x4 of +0xde4** (0x3cd1f8), which ends up
  as flag 2 in the R view start (0x6b53b0 → 0x6f86e0): it affects the rendering *inside* the cell, not
  the order with respect to the 2D.
- **All layers (3D and 2D) draw into the same render buffer of the display** (`display+0x10`, passed as
  `info+0x10` by 0x683f94/0x683fac). The hypothesis "the Subs draw into a scene color buffer that the display composes
  with the 2D at the end of the frame" is **false** [VERIFIED]: R uses per-view intermediate buffers (`[R+0x3fd0+0x248]`, entries from
  0x3d68 B) but composes them into the display's render buffer at the FinalImage step (0x6af7f8 → 0x6b55a8) **inside the Draw job
  of the layer itself**. Begin/End of the display do not compose the scene.
- So the visual order depends only on **when the GPU commands of each layer's Draw job end up in the GPU
  stream**. Here lies the only structural difference between Sub and extra: the 3Ds (prio > 10) go into queue 0 (ls+0x1e8),
  executed **in parallel on 2 cores**, and **simultaneously** with 2D queue 1 executed on a third core
  (0x704100-0x704320: the three queues are posted one after the other, the wait 0x62222c/0x6223f0 is only at the end,
  0x704374). The jobs are picked one at a time (granularity ls+0x57c = 1, 0x6667a0; block grab 0x621a80) in
  decreasing priority order: first the 4 Draws of the Subs (602), then the 4 SubDraws (601), **then ours** (600/599).
  [strong HYPOTHESIS] Our jobs, last in queue 0, close their command segment after the 2D core
  has already emitted the 2D Main/Front/Overlay: that is why they are above all the 2D, in the race (minimap) as in pause
  and in the results. The exact mechanism for chaining the cores' command buffers cannot be read statically
  (`ctx+0xc0 = [[0x1308210]+0x48]`, 0x626558) → **to be confirmed with the job log (§6, L2)**.
- **Minimal proposal, independent of the GPU detail** (§5A): do not leave the extra layers their own jobs; draw them
  **inside the Draw job of 3D Sub0**, right after Sub0, with a trampoline hook on **0x683ecc**. This way they inherit
  core, command segment and position relative to the 2D of Sub0 (which is correct). They stay registered and enabled
  (needed for +0x82/active R view and for the GPUCalc job).

## 1. Semantics of layer+0xde4 and +0x78..+0x83
### 1.1 +0xde4 (u16) [VERIFIED except where indicated]
| bit | who writes | who reads | meaning |
|---|---|---|---|
| 0x2 | 0x703738 (system, capture mode +0x560==1): cleared and then set for the layers with **slot index < slot of the capture layer** of their display (0x70391c-0x703930); for non-Layer3D also by vtbl[0x80]/+0x548 bit6 (0x703970-0x7039a8) | `vtbl[0x80]` = 0x3c949c (Layer2D and Layer3D) → **0x665ffc isVisible** | **hidden**: the layer does not enter the display list (0x667148), hence no job |
| 0x4 | **0x3cd194 (RLM per frame) only on the 4 3D Subs**: `= mgr+0x9d6+i*0x20` (0x3cd1e0-0x3cd1f8); mgr+0x9d6 = viewport type 1 (0x3cbf58) | 0x6b5398 (R, view start): `(de4>>1)&2` → flag 2 of 0x6f86e0 | rendering option of the R view [HYPOTHESIS: full vs reduced post-effect]; does not affect the order |
| 0x8 | 0x7036ac/0x7036c8 (capture start on layers sys+0x468/+0x470) | 0x68cb58/0x68cb70 Layer::draw base | **capture**: copies the render target into texture `+0xc10` (0x64ae4c, 0x64b868) |
| 0x10 | 0x703674/0x703690 (capture end) | 0x68cac4 | **releases** `+0xc10`; if `+0xc10 && !0x10` the captured texture is redrawn every frame (0x68cab4-0x68cb54) |
| 0x8/0x10 | cleared at the end of draw (0x68ced0-0x68cedc) | | |
| 0x20 | base ctor (0x120, 0x68c530) | 0x68d478 (prio=5), 0x68d1ec (skips rndr_3D), 0x68cd88 (draws texture `+0x218`), 0x6bcdb8, 0x6ab5c8 | **"pause texture"**: with `+0x218 != 0` the layer does not render the 3D but draws the texture +0x218 (string 0xefe35f). Always 1: only +0x218 matters |
| 0x40 | – | 0x68c938 Layer::calc → flag at 0x68da18 | format of the own buffer (+0x430) if `+0x1f0` [HYPOTHESIS: with depth] |
| 0x80 | 0x7038f0-0x703904: `= sys+0x550 & 0x400` | – (not found) | [HYPOTHESIS] pause state for the layers with 0x100 |
| 0x100 | base ctor (0x120) | 0x7038d8 | the layer takes part in the block/capture of 0x703738 |

Note: the game **never** sets `+0x218` on the 3D Subs in the RLM sites found: the pause texture goes on the **2D Overlay
(slot 13)**, captured at the draw of the **2D Front (slot 12)** (0x3cc774-0x3cc82c, 0x68e094: `layer+0x428 = capture`;
copy in Layer::draw base 0x68cd58-0x68cd80). So pause = 2D Overlay drawing the captured image full screen
+ menu. The extras visible *above* this image (pause/"Next race" screenshots)
show that their commands arrive after the 2D Overlay job.

### 1.2 Bytes +0x78..+0x83 [VERIFIED]
| field | init (0x66446c) | writers | meaning |
|---|---|---|---|
| +0x78 u16 | 0x483 | 0x667b8c (`|=0x40` registered), 0x66523c (`|=0x20` display changed), 0x6651d4 (bit0, 0x6651a8) / 0x665178 (bit1, 0x665144), 0x6652c4 (bit 0x10) | isVisible requires `(+0x78&3)==3` and `!(+0x78&0x10)` |
| +0x7a u16 | 0xc2 | 0x68c76c (`&=~2`), Layer3D 0x68d414 (`|=2`) | same for Sub and extra |
| +0x80 s8 | 0 | **0x665240** `setDisplay` (only caller 0x667ba0 with w4) | display index |
| +0x81 | 0xff | – (init only) | forced display (0xff = use +0x80) |
| +0x82 | 0 | 0x666fe4 (cleared every frame), 0x667180 (`|= 1<<d` if in the list of display d) | mask of the frame's displays; R uses it to activate the view (0x6bcdac, 0x6ab5bc) |
| +0x83 | 0 | 0 for the 2Ds in the RLM ctor (0x3cac08 and 6 others) | clear flags (bit0 color, bit2 depth) with +0x8c color, +0x9c depth: 0x666050 (only if not linked to R), 0x6b5388 (R) |

### 1.3 Comparison Sub0 / extra layers (expected state)
| field | 3D Sub0 (game) | extra (module) | effect |
|---|---|---|---|
| ctor, vtable, size | 0x68d0e4, 0x12b4fb8, 0x1090 | same | – |
| 0x667a94: slot / display / heap | 2 / 0 / LayerHeap | 14..17 / 0 / nullptr | the slot matters only in 0x703738 (capture) and in the display list order |
| +0x68/+0x70 | mgr+0x1d8 / mgr+0x238+i*0xc0 | own camera/projection | – |
| +0xde4 | 0x120 + bit 0x4 per frame | 0x120 (or copy of Sub0 with `MK8DX_COPY_DE4`) | internal rendering only |
| +0x83, +0x1f0, +0x218, +0x81 | 0, 0, 0, 0xff | same | – |
| +0x1020 / +0x1088 | R / 0..3 | R / 4..7 | R view index |
| priority +0x88 | 602 (or 5) | 600 (Layer3DPrioHook) | same bucket 0 |
| position in queue 0 | jobs 0..7 | **jobs 8..15 (last)** | **only execution difference** |

## 2. Queues, jobs and execution [VERIFIED except where indicated]
```
0x667358 (from 0x7040f0): for each display d in the mask
   0x6844b8: per layer of the display list (+0xcc0, slot order): vtbl[0x90] (prio), Draw job (prio p),
             SubDraw job (p-1); then Begin(+0xcd0[0], type 2) and End(+0xcd0[1], type 3) with prio minP-1
   bucket: p > ls+0x50c (10) -> 0;  ls+0x510 (0) < p <= 10 -> 1;  p <= 0 -> 2;  GPUCalc (0x6845a0) -> 3
   heapsort 0x5fb66c with cmp 0x6810b0 = b.prio - a.prio  => DECREASING priority (not stable)
   push into ls+0x1e8 / +0x2b0 / +0x378 / +0x440 (sead FixedSizeJQ, push 0x62176c)
0x703bdc (same caller, 0x704100-0x704374), if sys+0x548 bit 22 and executor sys+0x5a0:
   core mask of queue 0 = all cores except c = sys+0x514  (c=0 -> {1,2}, 1 -> {0,2}, 2 -> {0,1})
   0x62211c(executor, queue0, mask)   -> post to the workers (0x62616c), does NOT wait
   queues 1 and 2: mask = 1<<c (a single core)          -> post, does NOT wait
   wait for all workers: 0x62222c / 0x6223f0 (0x704374)
   worker: 0x6219a4 takes contiguous blocks of `granularity` jobs (ls+0x57c = 1, 0x6667a0, 0x667238) and runs them in
           order with vtbl[0] = 0x680f2c
0x680f2c: ctx 0x626558 (ctx+0xc0 = [[0x1308210]+0x48]); type 0 Draw 0x683ecc(display, ctx, layer, slot*258+0xffff),
          1 SubDraw 0x684148 (does something only if display+0xcb0 has 0x840), 2 Begin 0x6839b0 (delegate display+0xff8,
          0x683a48), 3 End 0x684170 (delegate display+0x1000), 4 GPUCalc 0x6841d4
```
- Queue 3 (GPUCalc, ls+0x440) is not executed in 0x703bdc; the consumer was not identified [TO BE VERIFIED].
- In the race: 3D Sub and extra (≥ 599) in queue 0, 2D (10/9) and Begin/End (≥ 4) in queue 1. A Layer3D with prio 5
  (branch `g[0x408]==1` or pause texture) ends up in queue 1 after the 2D in priority order.
- **Why a Layer3D with prio 600 and bucket 0 can end up above a Layer2D with prio 10**: the priority orders the jobs
  only *within* a queue, and queues 0 and 1 run **simultaneously on different cores** with no barrier between them.
  The final order of the GPU commands between the two queues depends on how the commands recorded by the cores are
  chained/submitted (not visible statically: a single global command object `[0x1308210]+0x48`, display
  with own command buffers at display+0xd08+n*0x160, 0x684764). [strong HYPOTHESIS] the jobs at the tail of queue 0 (ours,
  8..15) are emitted after the 2D. Consistent hint: before the Layer3DPrioHook the extras (prio 5, queue 1,
  ordered after the 2D) were above the 2D, and they stayed so with prio 600 (bottom of queue 0).
- Contrary hint to clarify: the `layers:` dumps of 6b/6d show 3D Sub0/Sub1 with prio 5 (queue 1, after the 2D)
  while screenshot 6d shows their HUD above. Either the dump value is not that of the drawn frame (the
  `g[0x408]==1` branch of 0x68d4c0 can change between frames), or the queue order does not decide alone. Log L2 (§6) will
  clarify.

## 3. Render target: "scene + composition" versus "directly into the framebuffer"
- **Layer3D** (draw = vtbl[0x40] 0x68c9ac + render step 0x683c5c → DrawMethod 0x68d1d8):
  `info = 0x667d10(ctx, display+0x8, display+0x10, layer)` (0x683f88-0x683fac), viewport `layer+0x48`
  (0x61e104, 0x683fc0). CalcView: render buffer = `layer+0x1f0 ? layer+0x450 : info+0x10` (0x68d248-0x68d270).
  With `+0x1f0 = 0` (Sub and extra) it is the **display buffer**. R renders the view into the intermediate buffers
  `[R+0x3fd0+0x248][view]` (0x6f86e0 allocates the temporary color buffers, 0x64a59c) and at step 9 FinalImage
  (0x68d2c4 → 0x6af7f8 → 0x6b55a8) copies them back onto the target (0x6b5974-0x6b59d8) in the layer's viewport.
  The CalcGPU step (1) is excluded from the Draw (`vtbl[0x70]` = 0x68d700) and runs in the GPUCalc job.
- **Layer2D** (vtable 0x1263700): same 0x683ecc, same `info+0x10`, draw base 0x68c9ac (+0x218 pause
  texture, +0x428 capture), then the Lyt drawing (vtbl[0xa8]).
- `+0x1f0 != 0` (own buffer at +0x430/+0x450) is used only by a special RLM mode on 3D Sub0 (0x3ce054-0x3ce078,
  with link 0x68c988 to layer +0x200/+0x208), not by the normal race.
- **Conclusion [VERIFIED]**: no "scene then 2D" composition in the display: every layer writes into the display's
  buffer during its own job; visual order = order of the jobs' GPU commands. Bit 1 of +0xde4 = hidden
  (no job); bit 5 = replaces the 3D with texture +0x218 (used by the game for the 2D Overlay in pause).
- [TO BE VERIFIED AT RUNTIME] `[[R+0x3fd0+0x248]+0x8]` (number of entries per view): every access does `csel` on entry 0 if
  the view is out of range (0x6b5368, 0x6b55ec, 0x6f8728). If it were 4, views 4..7 would share the intermediate buffers
  of view 0 (risk of races with Sub0 on another core; but it does not explain the 2D coverage).

## 4. What remains and what is excluded
| hypothesis | status |
|---|---|
| different fields (+0x80..+0x83, +0x1f0, +0x218, +0x81, vtable, display) | **excluded** [VERIFIED] |
| different priority/bucket | excluded: same bucket 0 (log `prio 3D Sub4: orig=602 sub0=602 -> 600`) |
| scene + 2D composition in the display End | **excluded** [VERIFIED] |
| bit 0x4 of +0xde4 | does not concern the order; copying it is correct (§5B) |
| execution: extras last in queue 0, which runs in parallel with the 2D | **open, the most likely** → §5A, L2 |
| pause capture (0x703738) based on the slot index | explains why in capture mode the extras (slots 14..17 > capture slot) are never hidden; secondary |

## 5. Proposal
### 5A. Draw the extras inside the Draw job of 3D Sub0 (recommended)
Trampoline hook on **0x683ecc** `void draw(uint8_t* display, void* ctx, uint8_t* layer, int id)`:
skips the extras' own jobs and draws them right after Sub0, in the same job (same ctx, core and command
segment, hence same position relative to the 2D of Sub0). The nested call goes to `Orig`, so it does not re-enter
the callback.
```cpp
/* Step 6C: the extras follow the Draw job of 3D Sub0 (report/step6_plan_C.md §5A) */
HOOK_DEFINE_TRAMPOLINE(LayerDrawJobHook) {
    static void Callback(uint8_t* disp, void* ctx, uint8_t* ly, int id) {
        if (proto::active)
            for (int j = 0; j < proto::Extra; j++)
                if (ly == proto::layer[j]) return;                 /* extra's own job: skipped */
        Orig(disp, ctx, ly, id);
        if (!proto::active || !proto::mgr || !proto::R) return;
        uint8_t* sub0 = (*reinterpret_cast<uint8_t***>(proto::mgr + 0x128))[0];
        if (ly != sub0) return;
        for (int j = 0; j < proto::Used(); j++) {
            uint8_t* ex = proto::layer[j];
            if (*(uint8_t**)(ex + 0x1020) != proto::R) continue;   /* not linked */
            if (!(ex[0x82] & 1)) continue;                         /* not in the list of display 0 in this frame */
            Orig(disp, ctx, ex, *(int32_t*)(ex + 0x84) * 258 + 0xffff);
        }
    }
};
// main: LayerDrawJobHook::InstallAtOffset(0x683ecc);
```
- The extras stay registered and enabled: this way `+0x82` is set by 0x666fc8 (R activates view 4..7,
  0x6bcdac) and their GPUCalc job (CalcGPU step) keeps running. The SubDraw job (0x684148) does nothing without
  display+0xcb0 & 0x840.
- In pause/results the extras are drawn before the capture of the 2D Front (they are in the Sub0 job) and are therefore
  covered by the 2D Overlay image like the Subs: behavior identical to the game without any other code. If Sub0 is
  hidden (bit 0x2), its job does not exist and the extras are not drawn: consistent.
- Cost: the Sub0 job gets longer (the extras are no longer parallel to each other). Variant if parallelism were
  needed: extra j in the job of Sub j (`ly == sub[j]`), only after verifying `[[R+0x3fd0+0x248]+8] >= 8`.

### 5B. Cleanup of +0xde4 (together with 5A)
The `MK8DX_COPY_DE4` experiment copies the whole word: it also brings onto the extras 0x8/0x10 (texture capture
+0xc10, meant only for layers sys+0x468/+0x470) and 0x2. Copy only bit 0x4 (like 0x3cd194):
```cpp
uint16_t s = *(uint16_t*)(s0 + 0xde4), e = *(uint16_t*)(layer[j] + 0xde4);
*(uint16_t*)(layer[j] + 0xde4) = (e & ~0x4) | (s & 0x4);     /* option: also (s & 0x2) to hide together with Sub0 */
```

### 5C. Confirmation experiments (one build each, without 5A)
1. **Swap**: Layer3DPrioHook with `p + 2` (extras at the head of queue 0). If the extras go below the 2D (and maybe
   some Sub above) the cause is the position in queue 0.
2. **Granularity**: set `ls+0x57c` (byte, 1 by default) to 16 for a test frame: a single worker takes the
   whole queue 0 in order. If the coverage changes, it confirms that it depends on the distribution among the cores. Global
   effect, diagnostic only.
(There is no need to move the extras to queue 1: there they would be ordered after the 2D, as before the Layer3DPrioHook.)

## 6. What to log
- **L1 fields** (every ~600 frames, already partly in the `draw:` log): for Sub0 and extra0: `+0x78` u16, `+0x7a`,
  `+0x80..+0x83`, `+0x88`, `+0xde4`, `+0x1f0`, `+0x200`, `+0x208`, `+0x218`, `+0x428`, `+0xc10`, `+0x1088`,
  `+0x1089`, and `+0xb8/+0xc0/+0xc8` compared with `ls+0x58/0x68/0x78 + slot*0x38`; plus `ls+0x50/+0x60/+0x70`
  (if ≤ 14 the extras' jobs fall back on entry 0: csel at 0x667c28) and `[[R+0x3fd0+0x248]+0x8]`.
- **L2 job order** (decisive): hook on 0x680f2c that, for a single frame (e.g. frame 600 after activation and the
  first pause frame), saves into a static buffer with an atomic index: sequence, core
  (`svcGetCurrentProcessorNumber`), tick, type `[job+0x18]`, slot `[[job+0x20]+0x84]` (or -1 if display), prio
  `[job+0x30]`, queue of origin (deduced from prio/thresholds); prints in the next frame from the main thread.
  Expected with the §2 cause: extra Draws on a core different from the 2D one and finished (tick) after the Draws of 2D
  Main/Front/Overlay.
- **L3 system**: hook on 0x7034f8 (x0 = sys): `+0x514` (core of queues 1/2), `+0x548` (bit 15/22: multicore
  executor active), `+0x560` (capture mode), slots of `[+0x478]`. If bit 22 is 0 the queues do not go through 0x62211c
  and the §2 hypothesis must be reviewed.
- **L4 display 0** (`[ls+0x38][0]`): `+0xcb0`, `+0xcb8` and slot order in the list `+0xcc0`.

## 7. Not determined statically
- How the GPU commands recorded by the workers of queue 0 and queue 1 are ordered in the submission (agl/sead
  DrawContext, 0x626558/0xa85b2c): from L2 + outcome of 5A/5C1.
- Consumer of the GPUCalc queue (ls+0x440) and runtime value of sys+0x514/+0x548.
- Why the dump shows Sub0/Sub1 at prio 5 without visible effects (branch `g[0x408]==1` varying between frames?).
