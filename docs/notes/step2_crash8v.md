# Step 2E – Crash with R at 8 views and extra layers active (main 4.0.1)

Static analysis of the decompressed main (`img/main.bin`, offset = addresses; IPS = offset + 0x100).
Starting point: crash in the render thread ~1 s after "render scene Main views 4 -> 8" in a 4P race with the
"3D Sub4..7" layers enabled, PC = 4/5, backtrace
`0x6e223c|0x6e1524 <- 0x6e2808 <- 0x721450 <- 0x621b34 <- 0x6263c0 <- ... <- 0x602104`.

## 0. Short answer
- **Cause [VERIFIED statically, to be confirmed at runtime]**: memory corruption from an out-of-bounds view index
  **in the game's models, not in the R renderer**. Every gsys model has an `nn::g3d::ModelObj` with its own
  **ViewCount** (byte at `model+0xe0`), and its "per view" arrays are sized with that number.
  The game creates almost all models (kart, driver, objects, ...) with **ViewCount = 4 written in the code**
  (`orr w8,wzr,#4` at **0x880704, 0x8807d4, 0x810d9c**, `orr w10,wzr,#4` at **0x880b88**). When an R view with index 4..7
  is active, the model draw indexes `model+0x60[view]` (stride 0x58, only 4
  entries) out of the array, reads as a pointer the first qword of the following allocation (a pointer to a shape)
  and writes the 0x48 B draw entries over it -> shape vtables overwritten -> `blr [[shape]+0x18]`
  jumps to 4/5.
- **Fix**: create the models with ViewCount >= Views. Either 4 patches of 4 bytes (4 -> 8), or a hook on
  `0x69bb0c` (model init) that raises `arg+0x8` from 4 to Views. Everything else (R, draw lists, per-view queues)
  already scales with `R+0xf0` or has a harmless clamp.
- **Enable/link order (question 3)**: it is not the cause. A layer that is enabled but unlinked leaves the DrawMethod
  immediately (`0x68d20c cbz [layer+0x1020]`), and the crash requires the view 4..7 to be really active
  (`view+0x388` bit0), which happens only with the layer enabled *and* linked. This explains
  why it does not crash either in the 1P demos (layers linked but disabled) or in the version without R at 8 views.

## 1. The crash chain [VERIFIED]
*(excerpt of the game's disassembly removed)*
- Who writes `ldrh [q]`: **0x721524**(DLM, R, view) – takes the entry `DLM+0x128 + n*0x3b8` (n = DLM+0x148++,
  clamp on DLM+0x120) and does `strh view+0x8, [entry]` (0x721580), `strh 1<<idx, [entry+2]` (0x72158c),
  `entry+0x18+k*8 = view+0x18 + k*0x370 + 0x30` and `entry+0xe8+k*8` (26 queues of the view, 0x6a1a3c),
  `entry+0x3a0/+0x3a8 = view+0x18 / +0x90`. Called from 0x6abcac (R's per-view calc, 0x6ab60c) only for the
  active views.
- **The "0x48 B entries" list and the objects with vtbl[0x18]**: the 0x48 entries are the *draw entries* per
  (view, shape) of the model (allocated in 0x6db72c); the called object is the **shape** (`[model+0x20][i]`,
  subclass of gsys ShapeObj; vtbl[0x18] = draw priority/type). They are not command buffers or materials.

## 2. The model's per-view arrays and their ViewCount [VERIFIED]
- Model init **0x69bb0c(model, arg, heap)** (only caller of `nn::g3d::ModelObj::Initialize` 0xa71b74,
  called at 0x69bc3c with the ModelObj at `model+0xc8`):
  - builder at sp+0x40: `+0x1c = arg+0x8` (0x69bbd8) = **ViewCount**; `+0x10/+0x14/+0x18 = model+0x15a`
    (= arg+0xc or, if -1, `[[res]+0x60]+0x3e0`, which is 2 or 3: it is the *buffering count*, not the views).
  - 0xa71bcc `ldr w26,[builder,#0x1c]` -> 0xa71c18 `strb w26,[ModelObj,#0x18]` => **model+0xe0 = ViewCount**.
  - getter: model vtable `[0x130cd90]+0x10` = 0x12b53f0, slot 0x1f8 = **0x6a02d4 `ldrb w0,[x0,#0xe0]`**.
- 0x6db638/0x6db72c (from 0x69c108): `model+0x60 = new {0x58 B}[VC]` (0x6db774-0x6db7b4); for each view
  `[model+0x60 + v*0x58] = new {0x48 B}[numShapes]` (0x6db888-0x6db8ec); `model+0x68`, `model+0x58`
  (0xc × shapes × VC, 0x6db984) – all in a single linear block (0x68e45c/0x68e4d4): element VC
  of the 0x58 array coincides with the start of the first 0x48 array (+0 = shape pointer). Hence the corruption.
- The same ViewCount also sizes the per-view data inside g3d (ShapeObj/LOD/visibility per view).

### Sources of ViewCount (all the paths that reach 0x69bb0c)
| site | value | use |
|---|---|---|
| 0x6aa80c-0x6aa84c container R+0x5660 (`arg+4 = [arg R]`) | R's numViews | R's internal models |
| 0x6aaae8 model R+0x5668 (`arg+8 = numViews`) | numViews | same |
| 0x6b375c (0x6b322c, `[x22]` = numViews) | numViews | R subsystem |
| 0x72384c -> 0x68e80c (`arg+4 = 8`) | 8 | (already 8) |
| **0x880704** in 0x8806c4 (7 callers: 0x17184, 0x1b3784, 0x3f80a8, 0x429a30, 0x50234c, 0x5025c0, 0x7f8aa8) | **4** | game model containers |
| **0x8807d4** in 0x8807a8 (53 callers: 0xd5274, 0x10c3e8, 0x113f2c, 0x114950, 0x11c7ac, ...) | **4** | game model containers (kart, driver, objects) |
| **0x810d9c** -> 0x818908 -> 0x69bb0c (`arg+8 = 4`) | **4** | single model |
| **0x880b88** -> 0x6f47e8 -> 0x6f3e94 -> 0x6f4140 (`arg+4 = 4`) | **4** | model pool in `[R]+0x3fa8` |
Container: `0x68e508` (default arg {0x40, 1, 1,1,1,1}), `0x68e54c` -> `0x68e708` saves `arg+4` in
`container+0x9a`; every model of the container receives `arg+8 = container+0x9a` (0x68eb68).

## 3. What instead already scales (question 1, other candidates) [VERIFIED except where indicated]
- **DLM** (R+0x54b8): `DLM+0x120/+0x128` (0x3b8 entries) allocated by 0x721ea0 with count = `[arg]` = numViews
  (0x6aa038 `ldr w6,[x21]`, x21 = arg of 0x6a8fec, `[arg]` = numViews). Clamp in 0x721524. OK.
- **Per-view queues**: 26 queues × 0x370 per view (view+0x10/+0x18, 0x6a1a3c), inside the view itself. OK.
- Local item array in 0x6e2430: 32 slots, <= numViews are needed. OK. View masks u16
  (`entry+2`, 0x72158c) and u32 (0x6aba4c): OK up to 16/32.
- `[R+0x4218]` {+0x8 count, +0x10 entries 0x3d68}: used with `view+0x8` and **clamp** (0x6b3b88-0x6b3b98,
  0x3c48d4); iterated up to `R+0xf0` (0x3c48ac). [HYPOTHESIS] count = numViews; if it were 4 the views 4..7 would use
  entry 0 (view data shared with view 0: artefacts, not a crash).
- Groups `R+0x4228/+0x4230` (0x410 B): clamp (0x6aba10 `cmp; csel`) -> entry 0. Harmless for the crash.
- R subsystems created with numViews (0x6d3a28, 0x6d1e40, 0x6c9650, 0x6b322c, 0x6b5b54, R+0x5d40): OK.

## 4. What the module must do (question 2)
### Option A (simplest, global): 4 patches of 4 bytes
| main offset | IPS | original | 8 views | 6 views |
|---|---|---|---|---|
| 0x880704 | 0x880804 | `e8 03 1e 32` orr w8,wzr,#4 | `e8 03 1d 32` | `e8 07 1f 32` |
| 0x8807d4 | 0x8808d4 | `e8 03 1e 32` | `e8 03 1d 32` | `e8 07 1f 32` |
| 0x810d9c | 0x810e9c | `e8 03 1e 32` | `e8 03 1d 32` | `e8 07 1f 32` |
| 0x880b88 | 0x880c88 | `ea 03 1e 32` orr w10,wzr,#4 | `ea 03 1d 32` | `ea 07 1f 32` |
In exlaunch: `exl::patch::CodePatcher(off).WriteInst(...)` (or a direct 32-bit write) in `exl_main`.
Applies to all scenes: more memory for every model, also in the menus.

### Option B (recommended in the prototype): hook on 0x69bb0c
```
HOOK_DEFINE_TRAMPOLINE(ModelInitHook) {   // bool 0x69bb0c(Model* m, Arg* arg, Heap* heap)
  static bool Callback(uint8_t* m, int32_t* arg, void* heap) {
    int32_t old = arg[2];                         // arg+0x8 = ViewCount
    if (old == 4 && proto::Want8) arg[2] = proto::Views;
    bool r = Orig(m, arg, heap);
    arg[2] = old;                                 // arg is a local of the caller
    if (old == 4 && proto::Want8) Logging.Log("ViewCount %p 4->%d ok=%d e0=%d", m, proto::Views, r, m[0xe0]);
    return r;
  }
};
ModelInitHook::InstallAtOffset(0x69bb0c);
```
- Covers all 4 sources (the containers pass `container+0x9a` via `arg+8`, 0x68eb6c). `Want8` must be true
  **before the race models are loaded** (models are created at scene load,
  before the first frame): in the prototype `true` always is enough, then restrict to "race with 5-8 players".
- Runtime check: after loading every drawn model must have `model+0xe0 >= R+0xf0`. Safety check
  (debug): breakpoint/hook on 0x6dd3c8 with `ldrh [entry] < ldrb [model+0xe0]`.
- Risk [HYPOTHESIS]: memory. Per model: VC × (0x58 + shapes×0x48 + shapes×0xc) CPU plus g3d's per-view data
  (ShapeObj, possible per-view uniform blocks of the view-dependent shapes, GPU memory). If a model
  heap runs out, 0x69bb0c returns false or aborts: log `r`. With 6 views (Views=6) the cost is lower.
- There is no need to touch R+0x4228 / 0x3cd5c8 / view+0x388 to avoid the crash (clamp). To avoid artefacts
  (shadows/postfx shared with view 0) 0x3cd5c8 (groups +0x409) can later be extended to views 4..7.

## 5. Enable / link order (question 3) [VERIFIED + assessment]
- Layer enabled with `+0x1020 = NULL`: the DrawMethod exits at 0x68d20c, no access to R: safe (confirmed
  by the tests "layers enabled, no R at 8 views": 60 FPS, no crash).
- Destruction of R: the view dtor (0x6bc928/0x6bc978) does `0x68d4f4(view+0x390, NULL)` on the linked layers,
  extras included, as for the 4 original Subs: no difference in order from the vanilla game.
- View 4..7 becomes active (bit0 of view+0x388, from 0x6bcd30 which reads the layer flags) only with the layer
  linked *and* enabled; only then does 0x721524 create DLM entries with index 4..7 and the out-of-bounds access triggers.
  The 1P demos (layers linked but disabled: 18 races without a crash) and the "~1 s later" crash (corruption that
  accumulates until a shape vtable is used) are consistent with the cause in §0, not with an order
  problem. The missing link log is almost certainly just not flushed.

## 6. Actions in order
1. Hook 0x69bb0c (Option B) with log of `m`, ok, `m[0xe0]`; or Option A for a quick test.
2. Repeat the 4P race with R at 8 views and extra layers active: expected no crash; log FPS and memory.
3. If a crash remains: break on 0x6dd3c8/0x6e1f94 with `ldrh [[item+0x20]]` vs `ldrb [model+0xe0]` to find
   models created from an uncovered path; then check other per-view systems of the game (ptcl
   effects, 0x108a2c/0x3d230 at 4 views, Lakitu 0x7e9b04).
4. Runtime log of `[R+0x4218]+0x8` and `R+0x4228` (counts of the two arrays with clamp) to know whether views
   4..7 share view 0's data.
