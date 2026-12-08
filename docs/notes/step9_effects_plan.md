# Step 9 – Final plan: kart effects (E) + on-screen effects/Blooper (A) for P5-P8

Static analysis of main 4.0.1 (offset = decompressed main; IPS = offset + 0x100), 4 Dec 2026. No change to the code.
Base: step9_kart_effects.md (§1-§5, Eden measurements), step9_screen_visibility.md (A1-A4). Original words read from `main.bin`.
Decisions already made by the maintainer: E3a in the FAITHFUL version; the empty cell (5P/7P) shows the effects of the karts it frames, like the
fourth cell of the original 3P.

## 0. Summary
- **The kart view mask (0x1427b4) is written by 0x16d500**, the kart's per-view visibility function, unrolled over views
  0..3 (three branches, each with 4 blocks `orr/and w8,#1|2|4|8` on KartUnit+0x48). At race start 0x16cf70 zeroes +0x48 and calls
  0x16d500(1,1,0) → 0xf. **It is not a `(1<<n)-1` nor a constant: it is the fourth "4 unrolled views" limit** [VERIFIED 0x16cfbc, 0x16cfc0,
  0x16d570/0x16d5b0/0x16d5f0/0x16d624].
- The same mask is copied **every frame** into the view mask (`handle+0xf8`) of the kart's effect parts (0x16da1c → 0x173074 →
  0x125d48) and, through 0xe0c14/0xe0c7c, into the one of the driver's effect. With 0xf **all** the kart's effects (even the Bullet Bill
  fire, group 0 always on) are excluded from views 4..7: it is a fourth limit (L4) that adds to L1-L3 of
  step9_kart_effects.md [VERIFIED the chain; strong HYPOTHESIS that nn::vfx compares `+0xf8` with `1 << view`, same semantics as 0x10f190].
- New patch **M** (trampoline on 0x16d500) that repeats the three branches for views 4..4+Used()-1 (player cells and empty cell): it is the
  prerequisite of E3a and is already a fix on its own (Bullet Bill fire, group-0 parts, driver effect, object 0x1278c).
- Plan in 3 steps (+1 optional), 16 hooks (1 trampoline + 15 inline): step 1 = M; step 2 = E1, E2, E3a, E3b, E3c; step 3 = E3d (with
  A4 inside), A1 (5 sites), A2 (2 sites); optional step 4 = E4 (Lakitu).

## 1. Who writes the mask and who reads it
### 1.1 Objects [VERIFIED except where indicated]
- `unit` = kart object of the manager's list: `[[0x7e7434()+0x190+4*8]+0x238]+0x50+k*8` (0x108dc8..0x108dd8; same read as the
  fxm measurement). `0x1427b4(unit)` = `KU+0x45 ? KU+0x48 : 0` with `KU = [[unit+0x48]+8]`.
- `KU` (called KartUnit in the previous notes) = `x20` of 0x16d500: `KU+0x8` = Vehicle (+0xa8 kart, +0xac own view, +0x50/+0x60/+0x70
  models, +0x1cc state), `KU+0x10` = driver, `KU+0x44/+0x45/+0x46` flags, **`KU+0x48` view mask** [strong HYPOTHESIS that the KU of 0x1427b4 and
  that of 0x16d500 coincide: same fields +0x45/+0x48 read in 0x16cfd8/0x16da68 next to `KU+8`].
### 1.2 Writers of KU+0x48
| site | when | value |
|---|---|---|
| 0x16cfbc `str wzr,[x19,#0x48]` + 0x16cfc0 `bl 0x16d500` (a=1,b=1,c=0) | kart init/reset (0x16cf70), then `KU+0x45 = KU+0x46 = 1` (0x16cfd0) | 0xf |
| 0x16d500(KU, a, b, c) single write 0x16d808 `str w8,[x20,#0x48]` | from 0x16cd14 (calc): 0x16ce00 (a=1,b=1,c=0, once as long as `Vehicle+0x1cc & 0x400001 == 0`, latch KU+0x46) and 0x16ce4c (state 0x400001: a = `+0x1f0<1.0 \|\| +0xe9` or camera flag, b = `!(+0x1cc & 0x400000)`, c = camera type 2) | bits 0..3 |
Three branches of 0x16d500, for v = 0..3 unrolled, with `own = Vehicle+0xac`:
- a = 1: `0x173020(Veh, 1, v)`; `0xe0c14(pil, 1, (own==v && !c) || b, v)`; `m |= 1<<v`;
- a = 0, c = 1: `0x173020(Veh, 0, v)`; `0xe0c14(pil, 0, b, v)`; `m &= ~(1<<v)`;
- a = 0, c = 0: `s = own==v`; `0x173020(Veh, s, v)`; `0xe0c14(pil, s, s || b, v)`; bit v = s.
Then tail `b 0x121b18([Veh+0x50], a)` (battle coin mask from `1 << Vehicle+0xac`).
0x173020 → 0x121b0c/0x68fa38, 0x141330, 0x116d68 and 0xe0c14 → 0x68fa38 + `pil+0x1508 → +0xc |= 1<<v`: all with `lsl …, v` on u16
masks, **no clamp at 4** [VERIFIED 0x68fa58, 0x14135c, 0x116d80, 0xe0c4c] → they work for v = 4..7 on the 8-view models (ModelCreateHook).
### 1.3 Readers of the mask (effects of the extra bits)
| reader | what it does | effect of bits 4..7 |
|---|---|---|
| 0x16da1c (per frame, from 0x16ce58) → 0x173074(Veh, KU+0x45 ? KU+0x48 : 0) → 0x125d48(`[[Veh+0x50]+0x68]`, m) | `handle+0xf8 = m` (strh) for the parts agg+0x8/+0x18/+0x20/+0x28/+0x30 (user +0x18 → handle +0x120) | **the effect parts of all karts become drawable in views 4..7** (excluded today). It is intended. |
| 0x16cfe4 → 0x173074 | same at init | same |
| 0x16da9c → 0xe0c7c(pil, w20) | `driver effect +0xf8 = pil+0x1508+0xc` (filled by 0xe0c14) | driver effect visible in views 4..7 |
| 0x12850 in 0x1278c (object with +0x71 ∈ {1,5,6}, +0x5c = kart; resources "WaterSplash/SandSplash/LavaSplash/WallSplash" in ctor 0x121e8..) | model mask 0x68fb7c and `effect+0xf8`; for v 0..3 removes the bit if the per-view alpha (0x1427e0) is 0 | kart-bound splashes visible in cells 5-8 (not today), without per-view fade (the alpha array `+0x288`, count `+0x280`, has a clamp to entry 0) [HYPOTHESIS on the identity of the object] |
| 0x108e30 in 0x108a2c | per-view visibility test (E3a) | needed by E3a |
| kart and driver models (0x173020/0xe0c14 inside 0x16d500) | per-view visibility | cells 5-8: P5's kart hidden from the others in the "own view only" cases (Boo/state 0x400001), hidden everywhere in the c=1 branch. Partly fixes bug B (step9_screen §4.1). |
Search `ldrb …#0x45` followed by `ldr …#0x48` in the whole main: only 0x1427bc, 0x16cfd8, 0x16da80 (+0x91ada8, another class) [VERIFIED].
No sound or shadow found among the readers [HYPOTHESIS: other direct readers of KU+0x48 with another base cannot be excluded 100%].

### 1.4 Extension in the original flow (patch M)
Trampoline on 0x16d500 (first word `a9bc5ff8` `stp x24,x23,[sp,#-0x40]!`): after `Orig`, if `view8::split`, repeats the three branches for
v = 4..4+proto::Used()-1 with the same calls (0x173020, 0xe0c14) and updates bits v of KU+0x48. **Own view**: `Vehicle+0xac` is -1
for P5-P8 (step9_screen §4); if -1 were used the c=0 branch would hide P5 even in its own cell (= vanishing kart). So M uses
`own = Vehicle+0xac >= 0 ? Vehicle+0xac : 4+j if kartOf[4+j] == Vehicle+0xa8`, without writing `+0xac` (writing it is B(a), 908 reads to be
surveyed: separate decision, §6). The empty cell is nobody's own view: in the a=1 branch it gets the bit, in the others it does not (like
view 3 of the 3P, where no Vehicle+0xac equals 3).
Why the trampoline and not the inline on 0x16d808: at the convergence w21 (b) and w22 (c) are already overwritten in the a=1 branch (0x16d604) [VERIFIED].

```cpp
/* M (step9_effects_plan.md §1.4): 0x16d500(KU, a, b, c) kart visibility for the unrolled views 0..3; here views 4..4+Used()-1 */
namespace fx8 {
    static int OwnView(uint8_t* veh) {
        int own = *(int32_t*)(veh + 0xac);
        if (own >= 0) return own;
        int k = *(int32_t*)(veh + 0xa8);
        for (int l = 4; l < view8::nLocal && l < 8; l++) if (view8::kartOf[l] == k) return l;
        return -1;
    }
    static int mLog;
}
HOOK_DEFINE_TRAMPOLINE(KartViewMask8Hook) {               /* 0x16d500 a9bc5ff8 */
    static void Callback(uint8_t* ku, uint32_t a, uint32_t b, uint32_t c) {
        Orig(ku, a, b, c);
        if (!view8::split || !ku) return;
        uint8_t* veh = *(uint8_t**)(ku + 0x8); uint8_t* pil = *(uint8_t**)(ku + 0x10);
        if (!veh || !pil) return;
        auto vis = mk8dx::Fn<void (*)(uint8_t*, bool, int)>(0x173020);
        auto pvis = mk8dx::Fn<void (*)(uint8_t*, bool, bool, int)>(0xe0c14);
        int own = fx8::OwnView(veh);
        uint32_t m = *(uint32_t*)(ku + 0x48);
        for (int v = 4; v < 4 + proto::Used(); v++) {
            bool s = own == v;
            if (a & 1)      { vis(veh, true, v);  pvis(pil, true, (s && !(c & 1)) || (b & 1), v); m |= 1u << v; }
            else if (c & 1) { vis(veh, false, v); pvis(pil, false, b & 1, v);                     m &= ~(1u << v); }
            else            { vis(veh, s, v);     pvis(pil, s, s || (b & 1), v);                  m = s ? (m | 1u << v) : (m & ~(1u << v)); }
        }
        *(uint32_t*)(ku + 0x48) = m;
        if (fx8::mLog < 16) { fx8::mLog++; Logging.Log("[mk8dx-8p] fx8 M: kart %d a=%u b=%u c=%u own view %d mask 0x%x",
                                                        *(int32_t*)(veh + 0xa8), a & 1, b & 1, c & 1, own, m); }
    }
};
```
Registers/ABI: w1..w3 as C arguments (the game tests them with `tbz …,#0` / `and #1`). Activation only with `view8::split`.
Risk: low-medium. (1) If 0x16cf70 ran before SceneInitRaceHook (split = 0) the mask would stay 0xf until the first state
change [HYPOTHESIS: the parts are born after SceneInitRaceHook (measured), the kart reset presumably too]: the `fx8 M` log shows it.
(2) Kart/driver models in cells 5-8 now follow the game's states (Boo, c=1 branch): to be watched in the test (§5).

## 2. Unified patch plan
Conventions: `j = 0..proto::Used()-1`, R view `v = 4+j` (= layer `proto::layer[j]`, index 4+j confirmed by the log "proto: links"),
2D layer `hud8::layer2d[j]`, viewport of the "extended" Scene `hud8::extraVp[j]` = `{idx 5+j, slot, active, type, locSlot, kart}` (written by
SceneInitRaceHook; for the empty cell `kart = 0`, like vp3 in the 3P). Empty cell: `v == spect::View()`. `rlm = [0x3c46d4()+0x420]`.
Each hook: check of the original word before installation, group disabled and log if different. All inert without `view8::split`.
Rule G3: inline hooks run BEFORE the hooked instruction; the stub saves NZCV.

| id | site | word | type | registers | function |
|---|---|---|---|---|---|
| M | 0x16d500 | a9bc5ff8 | trampoline | arguments | 8-bit kart view mask (§1.4) |
| E1 | 0x1264a8 `ldp x29,x30,[sp,#0x10]` | a9417bfd | inline | reads X19 user, X20 part; writes `user+0x224` | view index 4..7 of the owner |
| E2 | 0x104b08 `str w8,[x0,#0x3c]` | b9003c08 | inline | reads X0 emitter, X22 user; writes W8 | 8-bit "own view only/all but own" mask |
| E3a | 0x108fb4 `bl 0x3c46d4` | 940aedc8 | inline | reads X19 = dir (sys+0x268) | kart visibility for views 4..7 (module array) |
| E3b | 0x109170 `ldr w8,[x19,#0x1a8]` | b941aa68 | inline | X19 dir, X20 rlm | empties the lists of views 4..7 + groups 0, 5, 0x16+v; 2D: 0x1e, 0x34+v (contains A4 a) |
| E3c | 0x1092ac `ldrb w8,[x25,#0x16c]` | 3945b328 | inline | X20 rlm, X22 k; writes W26 | group 0xa+k in views 4..7 where k is visible |
| E3d | 0x109610 `ldp x29,x30,[sp,#0x60]` | a9467bfd | inline | X20 rlm | group 0x1f+k (on-screen effects) in the cell of kart k (= A4 b) |
| A1 | 0x14ecc4 / 0x14f000 / 0x14f094 / 0x14f534 / 0x14fcdc (`cmn wN,#1`) | 310006bf / 3100079f / 310006df / 310006ff / 310006ff | inline x5 | slot in W21 / W28 / W22 / W23 / W23; object in X19 (X21 at 0x14fcdc) | local slot 4..7 for the on-screen effects object |
| A2 | 0x14f0b4 / 0x14fcfc `add x11,x8,w9,sxtw #3` | 8b29cd0b | inline x2 | W9 = slot+2 | 3D Sub4..7 layer (slot 14..17) for slot 4..7 |
| E4 (opt.) | 0x10f184 `strb w9,[x10,#0xfa]` | 3903e949 | inline | W21 = slot, writes W9 (group) and W8 (mask, written at 0x10f190) | Lakitu 5-8 effects only in their own cell |
| A3 | 0x14ecfc | 2a1503e1 | none | – | left to the game's clamp (entry 0, only paths 0x25/0x78 and only with settings+8 = 4/7) |
Temporary fxm hooks on 0x126308 and 0x1093e4 to be removed: no overlap (E1 is inside 0x126308 but at a different site; E3d is an
inline on 0x109610, not a trampoline on 0x1093e4 as A4 proposed).

### 2.1 E1 – owner view index [VERIFIED site and registers: 0x126314 `mov x19,x1`, 0x126318 `mov x20,x0`]
The game writes `user+0x224 = i` for local slot i = 0..3 if `viewport(Scene+0xb0[i]).kart == part.kart+0xa8` and `+0x224 < 0`.
```cpp
HOOK_DEFINE_INLINE(FxOwnerView8Hook) {                    /* 0x1264a8 a9417bfd: end of 0x126308(part, user) */
    static void Callback(exl::hook::InlineCtx* ctx) {
        if (!view8::split) return;
        uint8_t* user = (uint8_t*)ctx->X[19]; uint8_t* part = (uint8_t*)ctx->X[20];
        if (!user || !part || *(int32_t*)(user + 0x224) >= 0) return;
        uint8_t* kart = *(uint8_t**)(part + 0x8); if (!kart) return;
        int k = *(int32_t*)(kart + 0xa8);
        for (int v = 4; v < view8::nLocal && v < 8; v++)
            if (hud8::extraVp[v - 4].active && view8::kartOf[v] == k) { *(int32_t*)(user + 0x224) = v; break; }
        /* log: first 8 writes "fx8 E1: user %p kart %d -> view %d" */
    }
};
```
Empty cell: never (no own kart; in the 3P the kart 0 of view 3 is already taken by P1's slot). Readers of `user+0x224` in the effects
code [VERIFIED, search on 0x100000-0x170000 and 0x8c0000-0x8d0000]: 0x104ad0/0x104aec (E2), 0x125b34, 0x13079c, 0x133240/0x1332bc/
0x133338 (all `0x16 + idx` → groups 0x1a..0x1d, turned on by E3b). Other `+0x224` in the main belong to other classes (Lakitu 0x10f53c, etc.).
Risk: low.

### 2.2 E2 – emitter mask [VERIFIED 0x104ab8..0x104b08; tab_A 0xf23820 = {0,1,2,4,8}, tab_B 0xf23840 = {-1,14,13,11,7}]
```cpp
HOOK_DEFINE_INLINE(FxEmitterMask8Hook) {                  /* 0x104b08 b9003c08 `str w8,[x0,#0x3c]` in 0x104a40 */
    static void Callback(exl::hook::InlineCtx* ctx) {
        if (!view8::split) return;
        uint8_t* em = (uint8_t*)ctx->X[0]; uint8_t* user = (uint8_t*)ctx->X[22];
        uint8_t* res = *(uint8_t**)(em + 0x1e0); uint32_t* fl = res ? *(uint32_t**)(res + 0x318) : nullptr;
        if (!fl) return;                                   /* we do not get here without fl (0x104ac0) */
        int idx = *(int32_t*)(user + 0x224);
        if (*fl & 1)      ctx->W[8] = (idx < 0 || idx > 7) ? 0u : 1u << idx;                       /* own view only */
        else if (*fl & 2) ctx->W[8] = (idx < 0 || idx > 7) ? ~0u : (~(1u << idx) & 0xffu);       /* all but own view */
    }
};
```
For idx -1 the values are the game's; for idx 0..3 the "all but" gains bits 4..7 (the "for the others" emitters of P1-P4 appear
in cells 5-8); for idx 4..7 the 8-entry table that the game would have with N = 8. Risk: low (only at set creation).

### 2.3 E3a – kart visibility for views 4..7, faithful version
Game loop 0x108b60..0x108fa0 for slot x27 (summary, [VERIFIED] address by address):
1. viewport = Scene+0x3c[Scene+0xb0[x27]] (clamp `cmp #5`); exits the loop if slot -1 or `(vp+0x40 | 2) != 3`; own kart x24 = vp+0x4c,
   exits if -1.
2. layer = `ls->[0x48][x27+2]` (0x108b94; `ls` = `*[GOT 0x12fa5e0]`), type check vt+0x10 with the static type `[GOT 0x12fbf38]`.
3. eye: `0x619698(cam, &eye, &zero)` with cam = `layer+0x68` (or the default camera `[GOT 0x12fa5e8]`), zero = null vec3 (0x108c10/14):
   the function transforms the local point (0,0,0) → camera position in the world.
4. `dist[12] = 0` (0x108c28..30); if `vt+0x50` of the projection `layer+0x70` returns non-zero the view is skipped (0x108c48).
5. frustum buffer `sp+0x78`, 0x234 bytes (the next variable is `x29-0xc0 = sp+0x2b0`), initialized as follows (offsets from the buffer):
   - `+0x1a4 + i*0x10`, i = 0..5: vec3 copied from `*[GOT 0x12fa178]` (= {1.0, 0.0, 0.0}, 0xf57358), and `+0x1b0 + i*0x10` = 0 (u32);
   - `+0x200` = 0; `+0x204,+0x208,+0x20c` = FLT_MAX; `+0x210,+0x214,+0x218` = -FLT_MAX; `+0x21c,+0x220,+0x224` = FLT_MAX;
     `+0x228,+0x22c,+0x230` = -FLT_MAX (0x108d0c..0x108d4c; FLT_MAX = 0x7f7fffff, -FLT_MAX = 0xff7fffff).
   - `+0x00..+0x1a3`: not initialized by the game, written by `0x67702c(buf, [layer+0x68]+8, [layer+0x70])` (copies the view's 3x4 matrix to
     +0x00, then 0xc9e54(buf+0x30…) and 0x677d48(buf, projection)).
6. for k < `dir+0x1a8`: `unit` (§1.1); if `0x1426a0(unit)+0x40 == 0` → flag 0 (not counted); if `!(0x1427b4(unit) & (1<<x27))` → 0;
   if k == own → `dist[k] = 0`, flag 1, not counted; otherwise `pos = unit->vt[1](unit)` (0x108e70), `0x109630(buf, pos, 10.0)`
   (sphere in the frustum), `dist[k] = |eye-pos|` (always stored if in the frustum), flag 1 and count++ only if `dist < *(float*)0xed5a2c`
   (= 1000.0).
7. while count > limit: among the k with flag and `dist[k] > 0` removes the farthest (0x108f34..0x108f9c); limit = `sp+0x6c`
   (0x108a88..0x108ae0): `mode = Scene+0xcc`, `f = u16 [0x86f7d4()+0x24]`; `(f&8 && mode==1) → 2`; otherwise `mode==1 → 1`,
   `(mode==0 && f&8) → 1`, `mode==2 → 1`, rest `→ 3`. The mod forces `Scene+0xcc = 2` with split → **limit 1** (like the 4P).

Camera for the extra views: `proto::layer[j]+0x68` = `proto::cam[j]` (0x60 B, view matrix at +8, updated with 0x619a08) and
`+0x70` = `proto::proj[j]` (0xc0 B, copied from `m+0x238`), created with the Layer3D ctor 0x68d0e4 (main.cpp `proto::Create`): same
structures as views 0..3 [VERIFIED in main.cpp]. They are rewritten every frame by `proto::PerFrame` (RlmFrameHook): DescCam/RelCam for the
cells of P5-P8, SpectCam for the empty cell [HYPOTHESIS: order RlmFrame / 0x108a2c in the same frame not measured; at most one frame of delay,
like the game's cameras]. Viewport: `hud8::extraVp[j]` (active, kart) in place of `Scene+0x3c[...]`: for the empty cell kart = 0, so
as in the 3P kart 0 counts as "own" (always visible if it has the view bit) plus the nearest kart in the frustum.

```cpp
namespace fx8 {
    static uint8_t vis[4][12];                              /* like dir+0x148 for views 4..7 */
    static uint8_t* Unit(int k) {
        uint8_t* g = mk8dx::Fn<uint8_t* (*)()>(0x7e7434)(); uint8_t* s = g ? *(uint8_t**)(g + 0x190 + 4 * 8) : nullptr;
        uint8_t* t = s ? *(uint8_t**)(s + 0x238) : nullptr;
        return t && k >= 0 && k < 12 ? *(uint8_t**)(t + 0x50 + k * 8) : nullptr;
    }
    static int Limit() {                                    /* 0x108a88..0x108ae0 */
        uint8_t* sc = mk8dx::Fn<uint8_t* (*)()>(0x8ace60)(); int mode = *(int32_t*)(sc + 0xcc);
        bool f8 = *(uint16_t*)(mk8dx::Fn<uint8_t* (*)()>(0x86f7d4)() + 0x24) & 8;
        if (f8 && mode == 1) return 2;
        if (mode == 1 || (mode == 0 && f8) || mode == 2) return 1;
        return 3;
    }
    static void InitFrustum(uint8_t* b) {                   /* 0x108c6c..0x108d4c */
        const float* x = *(const float**)(mk8dx::Base() + 0x12fa178);
        for (int i = 0; i < 6; i++) { memcpy(b + 0x1a4 + i * 0x10, x, 12); *(uint32_t*)(b + 0x1b0 + i * 0x10) = 0; }
        uint32_t* a = (uint32_t*)(b + 0x200); a[0] = 0;
        for (int i = 0; i < 3; i++) { a[1 + i] = 0x7f7fffff; a[4 + i] = 0xff7fffff; a[7 + i] = 0x7f7fffff; a[10 + i] = 0xff7fffff; }
    }
}
HOOK_DEFINE_INLINE(FxKartVis8Hook) {                      /* 0x108fb4 940aedc8: first instruction after the x27 < 4 loop of 0x108a2c */
    static void Callback(exl::hook::InlineCtx* ctx) {
        memset(fx8::vis, 0, sizeof(fx8::vis));
        if (!view8::split) return;
        uint8_t* dir = (uint8_t*)ctx->X[19];               /* x19 = [sp+0x70] = dir at every exit from the loop (0x108b48/0x108e38/0x108e64) */
        int nk = *(int32_t*)(dir + 0x1a8), lim = fx8::Limit();
        for (int j = 0; j < proto::Used(); j++) {
            const auto& vp = hud8::extraVp[j];
            if ((vp.active | 2) != 3 || vp.kart < 0) continue;          /* like 0x108b74 / 0x108b84 */
            uint8_t* ly = proto::layer[j]; if (!ly) continue;
            uint8_t* cam = *(uint8_t**)(ly + 0x68); uint8_t* pj = *(uint8_t**)(ly + 0x70);
            float eye[3], zero[3] = {0, 0, 0}, dist[12] = {};
            mk8dx::Fn<void (*)(void*, float*, const float*)>(0x619698)(cam ? cam : *(uint8_t**)(mk8dx::Base() + 0x12fa5e8), eye, zero);
            if (!cam || !pj) continue;
            if ((*(uint32_t (**)(void*))(*(uintptr_t*)pj + 0x50))(pj)) continue;    /* 0x108c38..0x108c48 */
            alignas(16) uint8_t fr[0x240];
            fx8::InitFrustum(fr);
            mk8dx::Fn<void (*)(void*, void*, void*)>(0x67702c)(fr, cam + 8, pj);
            int v = 4 + j, cnt = 0; uint8_t* row = fx8::vis[j];
            float far = *(float*)(mk8dx::Base() + 0xed5a2c);
            for (int k = 0; k < nk && k < 12; k++) {
                uint8_t* u = fx8::Unit(k); row[k] = 0;
                if (!u || !*(uint8_t*)(mk8dx::Fn<uint8_t* (*)(uint8_t*)>(0x1426a0)(u) + 0x40)) continue;
                if (!(mk8dx::Fn<uint32_t (*)(uint8_t*)>(0x1427b4)(u) & (1u << v))) continue;
                if (k == vp.kart) { dist[k] = 0; row[k] = 1; continue; }
                const float* p = (*(const float* (**)(uint8_t*))(*(uintptr_t*)u + 0x8))(u);
                if (!mk8dx::Fn<bool (*)(void*, const float*, float)>(0x109630)(fr, p, 10.0f)) continue;
                float dx = eye[0] - p[0], dy = eye[1] - p[1], dz = eye[2] - p[2];
                dist[k] = __builtin_sqrtf(dx * dx + dy * dy + dz * dz);
                if (dist[k] < far) { row[k] = 1; cnt++; }
            }
            while (cnt > lim) {                            /* 0x108f34..0x108f9c */
                int w = -1; float best = 0;
                for (int k = 0; k < nk && k < 12; k++) if (row[k] && dist[k] > best) { best = dist[k]; w = k; }
                if (w < 0) break;
                row[w] = 0; cnt--;
            }
        }
        /* log every 600 frames: "fx8 E3a: view %d own kart %d visible %s" */
    }
};
```
The vt+0x10 type check of the layer is omitted: the layers are the mod's (Layer3D, ctor 0x68d0e4) and in the game the "wrong type" branch
would lead to reading `[0+0x68]` [VERIFIED 0x108bf4/0x108c00]. Risk: medium (0x240 B stack in the callback; float calls to the game's
functions); without M no kart has bit 4..7 and E3a returns all 0 (that is why M is in step 1).

### 2.4 E3b – fixed groups for views 4..7 (= A4 a) [VERIFIED sequence 0x108fd4..0x10916c]
```cpp
HOOK_DEFINE_INLINE(FxViewGroups8Hook) {                   /* 0x109170 b941aa68: right after the last 0x3ce580(rlm, 0x37, 3) */
    static void Callback(exl::hook::InlineCtx* ctx) {
        if (!view8::split) return;
        uint8_t* rlm = (uint8_t*)ctx->X[20]; if (!rlm) return;
        auto clr = mk8dx::Fn<void (*)(uint8_t*, int)>(0x3ce558); auto add = mk8dx::Fn<void (*)(uint8_t*, int, int)>(0x3ce528);
        auto clr2 = mk8dx::Fn<void (*)(uint8_t*)>(0x3c8b1c);     auto add2 = mk8dx::Fn<void (*)(uint8_t*, int)>(0x3c8b34);
        for (int j = 0; j < proto::Used(); j++) {
            int v = 4 + j; uint8_t* l2 = hud8::layer2d[j];
            clr(rlm, v); add(rlm, 0, v); add(rlm, 5, v);
            if (l2) { clr2(l2); add2(l2, 0x1e); }
            add(rlm, 0x16 + v, v);                         /* 0x1a..0x1d: "own view only" group (0x13069c, 0x125b34, 0x133240) */
            if (l2) add2(l2, 0x34 + v);                    /* 0x38..0x3b */
        }
    }
};
```
The empty cell receives 0, 5, 0x1e and the per-view groups like view 3 of the 3P (the game adds them anyway for v = 0..3). The emptying is
mandatory (0x6ef3b0 queues without limit, 32 entries). 0x3ce528 has no clamp for v < R+0xf0 = 8 [VERIFIED step9_kart_effects §1.4]; for the 2D the
mod's layers are used because 0x3ce580/0x3ce668 have a clamp `slot >= 4 → 0`. Groups 0x1a..0x1d / 0x38..0x3b free [strong HYPOTHESIS:
none of the 50 sites `strb …,[x?,#0xfa]` uses them as a constant (the only unresolved variable write: 0x485df4, menu code); never seen
in the lists of views 0..3 (measurement §5 of step9_kart_effects)]. Risk: low.

### 2.5 E3c – group of kart k in the views where it is visible [VERIFIED 0x109240..0x1092ec]
```cpp
HOOK_DEFINE_INLINE(FxKartGroup8Hook) {                    /* 0x1092ac 3945b328: before the view 3 test in the per-kart loop */
    static void Callback(exl::hook::InlineCtx* ctx) {
        if (!view8::split) return;
        uint8_t* rlm = (uint8_t*)ctx->X[20]; int k = (int)ctx->X[22];
        if (!rlm || k < 0 || k >= 12) return;
        for (int j = 0; j < proto::Used(); j++)
            if (fx8::vis[j][k]) { mk8dx::Fn<void (*)(uint8_t*, int, int)>(0x3ce528)(rlm, 0xa + k, 4 + j); ctx->W[26] = 1; }
    }
};
```
With `W26 = 1` the game itself takes the "visible in some view" branch (0x1092e8 `tbz w26` does not jump; 0x1092ec `b.lt` with the flags of
`cmp w9,#1`): removes bit 0x40 and calls 0x125ffc/0x126058(…,0). W26 is not read before. Risk: low.

### 2.6 E3d – kart on-screen effects in its cell (= A4 b) [VERIFIED 0x109434..0x109514, 0x10954c..0x10960c]
The game, for slot i, uses the director stack `clamp4(vp.idx)` (0x109480 `cmp w27,#4; csel …,xzr,lo`). The extra cells have
`vp.idx = 5+j`: **the game's own clamp brings them onto stack 0**, so the faithful condition is "stack 0 with a type 1 node on top"
(normal race; type 2 = intro, already used by `proto::IntroActive()`), plus `!0x142378(unit)`.
```cpp
HOOK_DEFINE_INLINE(FxScreenGroup8Hook) {                  /* 0x109610 a9467bfd: exit of 0x1093e4 */
    static void Callback(exl::hook::InlineCtx* ctx) {
        if (!view8::split) return;
        uint8_t* rlm = (uint8_t*)ctx->X[20]; if (!rlm) return;
        uint8_t* c = mk8dx::Fn<uint8_t* (*)()>(0xc7a48)(); uint8_t* d = c ? *(uint8_t**)(c + 0x1f8) : nullptr;
        if (!d || *(int32_t*)(d + 0x80) < 1) return;                      /* stack clamp4(5+j) = 0 */
        uint8_t* head = *(uint8_t**)(d + 0x78); if (!head || *(int32_t*)(head - 0x10 + 0xc) != 1) return;
        for (int j = 0; j < proto::Used(); j++) {
            int v = 4 + j; const auto& vp = hud8::extraVp[j];
            if ((vp.active | 2) != 3 || vp.kart < 0 || v == spect::View()) continue;   /* empty cell: see §6, decision D2 */
            uint8_t* u = fx8::Unit(vp.kart);
            if (!u || (mk8dx::Fn<uint32_t (*)(uint8_t*)>(0x142378)(u) & 1)) continue;
            mk8dx::Fn<void (*)(uint8_t*, int, int)>(0x3ce528)(rlm, 0x1f + vp.kart, v);
            if (hud8::layer2d[j]) mk8dx::Fn<void (*)(uint8_t*, int)>(0x3c8b34)(hud8::layer2d[j], 0x1f + vp.kart);
        }
    }
};
```
The lists of views 4..7 have already been emptied by E3b in the same frame (0x108a2c runs before 0x1093e4: 0x1084ac/0x1084b4 and
0x10816c/0x108174) [VERIFIED]. Side effect: when P1 crosses the finish line and stack 0 changes type, P5-P8 lose the on-screen
effects even if still racing [HYPOTHESIS on the node type after finishing]. Risk: medium-low.

### 2.7 A1 – local slot of the on-screen effects object (5 sites) [VERIFIED; correction: at 0x14fcdc the object is X21, not X19 (0x14fcbc)]
```cpp
template <int RS, int RO> struct ScreenSlot8 {             /* RS = slot register, RO = object register (+0x3a4 = kart) */
    static void Fix(exl::hook::InlineCtx* ctx) {
        if (!view8::split || (int32_t)ctx->W[RS] != -1) return;
        int k = *(int32_t*)((uint8_t*)ctx->X[RO] + 0x3a4);
        for (int v = 4; v < view8::nLocal && v < 8; v++)
            if (hud8::extraVp[v - 4].active && view8::kartOf[v] == k) { ctx->W[RS] = v; return; }
    }
};
/* 0x14ecc4 <21,19>, 0x14f000 <28,19>, 0x14f094 <22,19>, 0x14f534 <23,19>, 0x14fcdc <23,21>: one HOOK_DEFINE_INLINE per site */
```
Before a `cmn`: no live flags. Uses of the slot afterwards: 0x108968 (A3, entry 0), trigger +0x250 (no index), `layerSystem[slot+2]`
(A2), ScreenSnow creation (no index). Risk: low.

### 2.8 A2 – 3D layer of the cell [VERIFIED 0x14f0a8..0x14f0c0, 0x14fcf0..0x14fd08]
```cpp
HOOK_DEFINE_INLINE(ScreenLayer8Hook) {                    /* 0x14f0b4 and 0x14fcfc 8b29cd0b `add x11,x8,w9,sxtw #3` */
    static void Callback(exl::hook::InlineCtx* ctx) {
        int s = (int32_t)ctx->W[9];                        /* slot + 2 */
        if (view8::split && s >= 6 && s < 6 + proto::Extra) ctx->W[9] = proto::FirstSlot + (s - 6);   /* 3D Sub4..7 = 14..17 */
    }
};
```
The following `cmp w10,w9` (count of registered layers, `ls+0x40`) stays valid if the count is > 17 [strong HYPOTHESIS: the mod registers
slots 14..21]. Empty cell: no object has the empty cell's slot (A1 does not assign it). Risk: low.

### 2.9 E4 (optional) – Lakitu 5-8 effects [VERIFIED 0x10f140..0x10f190]
The game: slot `w21 = w20 & 0xff`; if slot > 3 → group 0 and mask 0xffff (Lakitu 5-8 with effects in all cells), otherwise group
0x16+slot and mask `1 << slot` (table 0x0008000400020001).
```cpp
HOOK_DEFINE_INLINE(LakituFx8Hook) {                       /* 0x10f184 3903e949 `strb w9,[x10,#0xfa]` */
    static void Callback(exl::hook::InlineCtx* ctx) {
        int s = (int)(ctx->W[21] & 0xff);
        if (view8::split && s >= 4 && s < 4 + proto::Used()) { ctx->W[9] = 0x16 + s; ctx->W[8] = 1u << s; }
    }
};
```
Only after E3b (groups 0x1a..0x1d). Risk: low.

## 3. Interaction with the empty cell (5P/7P)
| patch | empty cell (v = spect::View()) |
|---|---|
| M | receives the bit in the a=1 branch (karts visible to all), not in the "hidden"/"own view only" branches (like view 3 of the 3P) |
| E1, E2, A1, A2, E4 | no effect (no own kart) |
| E3a | viewport = `extraVp[nLocal-4]` (active, kart 0): kart 0 "own" + the nearest kart in the frustum of the spectator camera (limit 1), like vp3 of the 3P (kart 0) |
| E3b | groups 0, 5, 0x16+v; 2D 0x1e, 0x34+v (the game puts them for v = 0..3 unconditionally) |
| E3c | groups 0xa+k of the karts visible for E3a: **it is the maintainer's decision (2)** |
| E3d | excluded for now (D2, §6) |

## 4. Main risks
1. **+0xf8 as view mask** of the effects (basis of M) and comparison `em+0x3c` (E2): semantics [strong HYPOTHESIS] (0x10f190 writes
   `1 << slot`, 0x6f1ba8 puts `1 << view` in the draw context). Step 1 verifies it on screen (Bullet Bill fire in cell 5).
2. **Init order** of M (0x16cf70 after SceneInitRaceHook) [strong HYPOTHESIS]: log `fx8 M` with mask 0x3f/0xff at the first calls.
3. **Kart models in cells 5-8** after M: in the "own view only" and c=1 branches P5's kart becomes invisible to the others as for P1-P4.
   If `own` were wrong (kartOf not yet written) P5 would vanish in its own cell: it is bug B, so the M log prints `own`.
4. **E3a**: stack (0x240 B) and calls with floats; cost ≤ 4 views × 12 karts (negligible). One-frame delay of the extra camera [HYPOTHESIS].
5. **Groups 0x1a..0x1d / 0x38..0x3b** used elsewhere [strong HYPOTHESIS that they are free]: unrelated effects would be seen in cells 5-8.
6. **E3d** depends on stack 0 (P1): after P1 finishes the on-screen effects of P5-P8 may turn off [HYPOTHESIS].

## 5. Implementation order and tests
Each step is a separate commit, with an `MK8DX_LOG=1` build for Eden. The 8 players have the same keys: they accelerate, drift and use
items together (handy for drift and items).

### Step 1 – M (8-bit view mask)
Expected log (besides the standard startup lines): `fx8: M installed (0x16d500)`; in the race `fx8 M: kart 4 a=1 b=1 c=0 own view 4
mask 0x3f` (5P/6P) or `0xff` (7P/8P), and `own view -1` for the CPU karts; no "unexpected word" lines. With 1-4 players no `fx8 M` line.
Test on screen:
1. VS race with 5 players, "Bullet Bill only" items if the Custom items menu allows it [HYPOTHESIS on the option], otherwise
   normal items.
2. At the start hold accelerate with everyone; as soon as the Bullet Bill arrives use it (all together).
3. Screenshot (Ctrl+P) while the Bullet Bills are active.
4. Look at cell 5: is the fire behind P5's Bullet Bill and a nearby kart's visible? (before the patch: no). Look at cells 1-4:
   unchanged.
5. Write "fatto" and attach the screenshot.

### Step 2 – E1, E2, E3a, E3b, E3c (kart effects in cells 5-8)
Expected log: `fx8: E1/E2/E3a/E3b/E3c installed`; in the race `fx8 E1: user … kart 4 -> view 4` (first 8); every 10 s `fx8 E3a: view 4 own kart
4 visible {…}` with the own kart always at 1 and at most 1 other kart; list diagnostics (to be kept in place of fxm, 6
samples): `R view 4 … groups: 0 5 1a a+k(4) [a+k] 1f+k?` (1f+k only from step 3); R view 5 of the empty cell in 5P: `0 5 1b` + groups
0xa+k of the framed karts.
Test on screen:
1. VS race with 5 players, 150cc, a track with wide curves (e.g. Mario Circuit).
2. After the start hold accelerate and do a long drift in a curve with everyone (blue/orange sparks).
3. Screenshot during the drift.
4. Cell 5: sparks and drift smoke of P5? Sparks of a nearby kart ahead? Cell 6 (empty): sparks of the framed kart?
5. On a straight with a kart ahead by a few meters: slipstream lines in cell 5.
6. Cells 1-4: sparks of P5 when P5 is close and framed (they were missing before: the "own view" variants).
7. Repeat 1-3 with 4 players (regression): everything as before.
8. Write "fatto" with the screenshots.

### Step 3 – E3d, A1, A2 (Blooper and on-screen effects)
Expected log: `fx8: E3d/A1(5)/A2(2) installed`; at the first splat `fx8 A1: screen object kart 4 -> slot 4` (first 4) and, in the list
diagnostics, `0x1f+kart of P5` in R view 4 and in 2D layer Sub4 only while P5 is splattered.
Test on screen:
1. VS race with 5 players, "Blooper only" items if available [HYPOTHESIS], otherwise normal items and wait for a Blooper.
2. Hold accelerate; when the item arrives use it with everyone: the players ahead of the user get splattered.
3. Screenshot while there are splats on screen.
4. Cell 5: ink splats of P5 (only if P5 was hit)? P5's splats must NOT appear in other cells; the empty cell
   (6) stays without splats.
5. Repeat with 6 players (cells 5 and 6) and write "fatto".

### Step 4 (optional) – E4 (Lakitu)
Log: `fx8: E4 installed`. Test: 5-player race, P5 falls off the track; P5's Lakitu effect is seen only in cell 5, not in 1-4.

## 6. Decisions for the maintainer
- **D1 – Vehicle+0xac for P5-P8** (B(a) of step9_screen §4.3): M uses an own view computed locally and does not write `+0xac`.
  Writing it would be more "original flow" but requires surveying the readers (908 reads of `+0xac`). Proposal: leave it for after
  step 1, if bug B remains.
- **D2 – On-screen effects in the empty cell**: following the code literally (vp4.kart = 0, stack clamp 0) the empty cell would show
  the ink of kart 0. In the original 3P the analogous case (vp3, stack 3, kart 0) was not measured [HYPOTHESIS]. Proposal: excluded (as in
  the sketch); measurable in 3P with GDB by reading the row `dir+0x178+3*0xc` while kart 0 is splattered.
- **D3 – A3** (0x108968 with slot ≥ 4 → entry 0 = P1, only paths 0x25/0x78 and only with settings+8 = 4/7): no patch proposed.
- **D4 – E4** (Lakitu): include it or not.
- **D5 – "Custom items" test option**: if the menu does not offer it, the tests of steps 1 and 3 require more attempts.
