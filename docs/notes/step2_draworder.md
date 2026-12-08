# Step 2E – Layer draw order (layerSystem / agl-gsys Renderer, main 4.0.1)

Static analysis (offset = decompressed main). No changes to the game.

## 0. Short answer
- **The order does NOT depend on the slot nor on the registration order** [VERIFIED]. Every frame the layerSystem
  collects a job per layer, labels it with the **priority `layer+0x88`** and sorts the jobs by
  **decreasing priority** (the highest priority is drawn first). The slot (`layer+0x84`) only serves as an index into the
  tables `ls+0x48` / `ls+0x58..0x78` (and as key of the GPU counter, 0x680f8c).
- Priority:
  - **Layer3D** (vtable 0x12b4fb8): recomputed **every frame** by the virtual `vtbl[0x90]` = **0x68d474**
    right before reading `+0x88` (0x6844f0) → `5` or `[R+0x55b0] + 100`.
  - **Game's Layer2D** (vtable 0x1263700, ctor 0x3c8734): `vtbl[0x90]` = 0x3c94b0 = `ret`; the priority stays
    that of the base ctor 0x68c458: **10** (`mov w8,#0xa; str w8,[x19,#0x88]` at 0x68c61c) [VERIFIED: no other
    writer of `+0x88` in the layer/manager code 0x3c0000-0x3cffff, 0x660000-0x68dfff].
  - So 3D (≥100) → 2D (10, SubDraw 9) → 3D layer with priority 5. **Our layers end up after the HUD
    because `0x68d474` returns 5 for them** [strong HYPOTHESIS: it is the only possible value < 10]. Exact branch
    to be confirmed at runtime (§3).
- **Recommended action**: trampoline hook on **0x68d474** that, after Orig, for our 4 layers copies into
  `+0x88` the priority of 3D Sub0 (or Sub0−2 to be sure to come after the Subs and before the 2Ds). Changing slot,
  registering earlier or writing `+0x88` just once is **not needed** (it is rewritten every frame).

## 1. The draw loop [VERIFIED]
*(excerpt of the game's disassembly removed)*
Job per layer (0x6844b8, display: `+0xcb8` count, `+0xcc0` ptr[] layer, filled by 0x683808):
```
for layer in display.layers:
    layer->vtbl[0x90]()              (0x6844f0)  -> recomputes +0x88 (Layer3D: 0x68d474; Layer2D: ret)
    p = layer+0x88
    0x680eec(layer+0xb8, display, p,   list)     job "Layer(Draw)"    (entry ls+0x58[slot], type 0)
    0x680eec(layer+0xc0, display, p-1, list)     job "Layer(SubDraw)" (entry ls+0x68[slot], type 1)
    minP = min(p)
display job (+0xcd0, and +0xcd0+0x38 if +0xcc8>1) with priority minP-1   ("Layer(Begin)/(End)")
```
`0x680eec(job, display, prio, list)`: `job+0x28 = display, job+0x30 = prio`, push into list.
The job entries are created in 0x667a94 → 0x680e30(ls+0x58/0x68/0x78 + slot*0x38, type 0/1/4, layer, heap)
and saved in `layer+0xb8/+0xc0/+0xc8`. Types (strings 0xefcc0e..): 0 Draw, 1 SubDraw, 2 Begin, 3 End, 4 GPUCalc.
Execution: 0x680f2c (type switch) → Draw: 0x683ecc(renderer, ctx, layer, slot*258+0xffff) (the 4th argument is
an id for marker/counter, not an order).

## 2. Layer3D priority: 0x68d474 [VERIFIED]
```
if ((layer[0xde4] & 0x20) && layer+0x218 != 0)            -> +0x88 = 5
R = layer+0x1020; if (!R)                                   -> +0x88 = 5
idx = (s8)layer[0x1088]                                     (view index assigned by 0x68d4f4/0x6ab220)
g = (R+0x4228 count > idx) ? R+0x4230 + idx*0x410 : R+0x4230   (out of range → group 0)
if (g[0x408] == 1)                                          -> +0x88 = 5
else                                                        -> +0x88 = [R+0x55b0] + 100
```
- `R+0x55b0` = count of a PtrArray of the member R+0x54b8 (ctor 0x72093c zeroes +0xf8, 0x720e30 increments it)
  → ≥ 0, equal for all the layers of the same R: Sub0..3 and ours would have the **same** priority if no
  "5" branch fires.
- `g[0x408] == 1` is the same test used by the per-view R calc (0x6aba18 → argument of 0x6bcd30) and by
  0x87e538 ("view i enabled" = `g[0x408] != 1`). If `R+0x4228` is ≥ 8 (groups for the new views) and groups
  4..7 have `+0x408 == 1` (not configured: 0x3cd5c8 touches only groups 0..3, and only `+0x409`), our layers
  get **5** → drawn after all the 2Ds (prio 10/9). [strong HYPOTHESIS; alternatives: branch `+0xde4/+0x218`].
- Possible side effect of the same flag: 0x6bcd30 receives `w1 = (g[0x408] != 1)` for views 4..7
  (to be verified whether it affects shadows/culling).

## 3. Runtime verification (1 log line)
In the hook of §4, once every N frames for the 4 extra layers and for Sub0 (`mgr->[0x128][0]`):
`+0x88` before/after, `(s8)+0x1088`, `[R+0x4228]`, `g[0x408]`, `layer[0xde4]&0x20`, `layer+0x218`.
For a complete picture: `+0x84/+0x88` of all the layers `ls->[0x48][0..17]` (2Ds expected 10).

## 4. Recommended solution
Trampoline hook on 0x68d474 (it is the virtual `vtbl[0x90]` of all the Layer3Ds; the trampoline patches the code,
so it also applies to the virtual call at 0x6844f0):
```cpp
HOOK_DEFINE_TRAMPOLINE(Layer3DPrioHook) {
    static void Callback(uint8_t* ly) {
        Orig(ly);
        if (!proto::mgr) return;
        for (int j = 0; j < proto::Extra; j++) {
            if (ly != proto::layer[j]) continue;
            uint8_t* sub0 = (*reinterpret_cast<uint8_t***>(proto::mgr + 0x128))[0];   /* 3D Sub0 (slot 2) */
            if (!sub0) return;
            Orig(sub0);                                   /* idempotent: writes only sub0+0x88 */
            int p = *reinterpret_cast<int32_t*>(sub0 + 0x88);
            *reinterpret_cast<int32_t*>(ly + 0x88) = p > 12 ? p - 2 : p;   /* after the Subs, before the 2Ds (10) */
            return;
        }
    }
};
// in main: Layer3DPrioHook::InstallAtOffset(0x68d474);
```
- `p-2`: the Draw of our layers (p−2) and their SubDraw (p−3) come after the Draw/SubDraw of the Subs (p, p−1) and
  stay well above the 2Ds (10/9) and the display's Begin/End. With equal `p` it is fine too (the cells do not
  overlap; the order between equal priorities is merely arbitrary).
- If Sub0 itself were to be 5 (R disconnected, outside a race), the extra layers are off anyway (PerFrame).
- Alternative without touching the game's layers: give our layers a **copy of the vtable** (0x12b4fb8, 0xb0+
  bytes; copy from `*(void**)ly` at least up to `+0x98`) with `[0x90]` → a function of ours that calls 0x68d474 and
  then corrects `+0x88`. More code, same effect.

### What does NOT work / is not needed
- **Different slots** (e.g. 14..17 → intermediate slots): the slot does not enter the sorting; moreover 0..13 are all
  occupied (3D Back 0, 2D Back 1, 3D Sub 2..5, 2D Sub 6..9, 2D Main 10, 3D Extra 11, Front 12, Overlay 13).
- **Registering earlier**: the registration order matters only at equal priority, and the heapsort is not stable.
- **Writing `+0x88` once** after 0x667a94: rewritten every frame by `vtbl[0x90]` (0x6844f0).
- **Changing the thresholds ls+0x50c/0x510**: they move whole groups of jobs into other queues (buckets), global effects.
- Fixing the cause (group `R+0x4230[4..7]+0x408`) is possible but must first be confirmed (§3) and might
  also affect 0x6bcd30/0x87e538; the priority hook is independent of the cause.
