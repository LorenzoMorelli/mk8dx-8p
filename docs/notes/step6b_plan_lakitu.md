# Step 6b — Lakitu and traffic light in cells 5-8 (plan H6b-L3)

Static analysis of main 4.0.1 (offset = decompressed file). Asm excerpts: `step6b_data/l_*.asm`, vtables: `l_vtables.txt`.
Completes `step6b_plan_hud.md` §2.3 (H6b-L1 0x10f198, H6b-L2 0x7e9b04, already in the code).

## 0. Verdict
**Feasible, medium-low risk.** The number of Lakitus is not a constant: it is the number of viewports of the Scene with a
local kart (`Scene+0x3c+i*0x18`, only **i = 0..3**, unrolled code), and the array `mgr+0x40` is allocated to size
(`count*8`, no free space). The whole rest of the manager's life cycle (init, reset, calc, messages) iterates
`count` generically. The safest point is a **trampoline on 0x7e9d40** (the function that creates the Lakitus): after `Orig`
the array is reallocated to `count + extra`, the missing Lakitus are created with the game's factory (vt+0xc0 of the manager) and the
two fields of the sub-object are initialised, exactly like the original code. Model init, resources, reset and
SetSlot are then executed **by the game itself**, because 0x7e9d40 is called as the first step of the manager's init
(0x1106f8), which immediately afterwards iterates all the Lakitus. No internal array of size 4 is overrun with slots 4..7 (the
model views are already 8 thanks to ModelCreateHook).

## 1. Where the Lakitus are born and why there are 4 [VERIFIED] — `l_create_7e9d40.asm`, `l_mgr_ctor.asm`, `l_vtables.txt`

Manager (0x88 B):
```
0x398e58  alloc 0x88 (0x5faae0), 0x398e70 base ctor 0x7e9970 (+0x38 = 0, +0x40 = 0), vtable [0x1306548]+0x10 = 0x11b99a8,
          0x398e98 +0x30 = owner+0x1a8, 0x398ed8 owner+0x248 = mgr        (getter: 0x7e741c() = [[..+0x28]]+0x248)
derived vtable 0x11b99a8: +0x20 0x1106f8 init | +0x28 0x110764 reset | +0x38 0x1107c4 | +0x40 0x11082c | +0x50 0x110890 msg
                           +0x70 0x1101dc CreateObjects | +0xc0 0x110298 Lakitu factory   (base 0x12c90b0: +0x70 0x7e9d40, +0xc0 = 0)
fields: +0x30 ptr (copied into every Lakitu), +0x38 s32 count, +0x40 ptr[count], +0x4c s32 fill index
```
Init sequence (0x1106f8 = vt+0x20, `l_mgr_loops.asm`):
```
vt+0x70 = 0x1101dc:  bl 0x7e9d40 (creates the Lakitus)  ; if count>=1 loads "JugemObj_FX/JugemObj_FX.bfres" (once, shared)
for i < count:       (lak+0xf0)->vt+0x60  = 0x7a911c -> sub vt+0x20 = 0x7e8538 (per-Lakitu init, §3)
vt+0x78 (ret)
reset 0x110764 (vt+0x28): for i < count (lak+0xf0)->vt+0x68 -> 0x7e861c -> Lakitu vt+0xc8, then SetSlot(vt+0xb8, +0x168)
```
**0x7e9d40 (CreateLakitus, only caller 0x1101f0)**:
```
0x7e9d58  if (settings+8 | 2) == 7 → exits (modes 5/7, no Lakitu)
0x7e9d6c  Scene = 0x8ace60(); u16 desc[4] on stack (sp+8, 8 bytes!), n = 0
          for vp 0..3 UNROLLED (Scene +0x3c/+0x54/+0x6c/+0x84 = slot, +0x40.. active, +0x44.. type, +0x4c.. kart):
            if (active|2)==3 && type==1 && kart != -1:  desc[n++] = kart | (active ? slot : 0xff) << 8
            (0x7e9e58/0x7e9eb4: `cmp w11,#4` + csel → index clamped to 0 beyond 4)
0x7e9ee8  arr = 0x5fad70(n*8, heap=0 (current), align 0x40); +0x38 = n; +0x40 = arr; arr[0..n-1] = 0
0x7e9f88  +0x4c = 0; for i < n: lak = vt+0xc0(mgr, &desc[i])        ← factory 0x110298
          (lak+0xf0)+0x28 = mgr ; (lak+0xf0)+0x30 = mgr+0x30 ; arr[+0x4c++] = lak   (no NULL check: lak+0xf0 if NULL → 0)
```
So **count = number of vps 0..3 with a local kart** (max 4 by construction: 4 unrolled entries, desc[4]), not a constant
nor the number of players. With the mod the Scene is rewritten as "coherent 4P" (SceneInitRaceHook) → count 4, consistent with the log
(count = 4, 0x7e9a68 NULL for the karts of views 4..7). Capacity of `+0x40`: **exactly count** (count*8 bytes, current
heap); no destructor frees `+0x40` or the Lakitus (0x7ea01c/0x1106d4 only call 0x7a9100 and free the manager
→ everything lives in the race heap) [VERIFIED dtor; "race heap destroyed as a whole" HYPOTHESIS].

Factory 0x110298(mgr, desc*) (`l_factory.asm`): `0x5fa960(0x3d0)` (new on the current heap), ctor 0x7e80ec(obj, desc):
`+0x169 = desc[0]` (kart, 0x7e817c), `+0x168 = desc[1]` (slot, 0x7e8174); then vtable [0x12fc000] (= 0x11b9768),
sub-vtable +0xf0 / +0x1a0, field initialisation. The Lakitu's kart comes only from here.

## 2. Slot/kart assignment after creation [VERIFIED]
- 0x7e9b04 (from 0x86cb5c): reset vt+0xb0 on all, then for vp 0..3 (`cmp x25,#4` at 0x7e9c0c) SetSlot(vp.slot) on the Lakitu
  with `+0x169 == vp.kart`. Already extended by H6b-L2 (LakituAssignHook) to views 4..7.
- 0x7e9c44 (from 0x3d7784): same thing without the reset, only vp 0..3 → does not touch the extras (no correction needed).
- 0x7e9a68 FindLakituByKart (index `sxtb`, fine up to 127) — also used by 0x144c10/0x144eb0/0x145104 (per-kart objects
  that store their Lakitu in +0x58; NULL for the CPUs): with the extras karts 4..7 find their own Lakitu
  (4P behaviour for all 8) [VERIFIED site, effect HYPOTHESIS: respawn/flags for karts 5-8].

## 3. Per-Lakitu initialisation (all automatic if created inside 0x7e9d40) [VERIFIED] — `l_init.asm`
```
sub vt+0x20 = 0x7e8538: object 0x170 (0x5fa960) 0x7ea124(obj, kart=+0x169), lak+0x160 = obj, obj+0x16c = +0x17c,
                        0x7ea6ec(obj); then Lakitu vt+0xc0 = 0x10c27c
0x10c27c: resource "JugemObj/JugemObj.bfres" (0x8805f4), model 0x8807a8 → lak+0x8 (views: fixed 4 at 0x8807d4, EXTENDED to
          MK8DX_VIEWS by ModelCreateHook 0x69bb0c, always active), shapes JugemObjRod/Flag/Line/Lap/Reverse/Signal
          (+0x1f0..+0x218, indices +0x220..+0x234: the TRAFFIC LIGHT is the shape "JugemObjSignal" of the same model),
          animations 0x857e34(lak,4,4) (4 animation slots, not views [HYPOTHESIS]), +0x1d0 = kart obj (clamp kart < 12),
          +0x1d8 0x7ec97c, +0x1e0 0x7ec228, vt+0x10("JugemObj"), vt+0x80
0x10cf80: +0x1e8 = raceSys[4]+0x250 → +0x750 (shared object pool), emitters +0x2e8/+0x330 (0x8c8780)
sub vt+0x28 = 0x7e861c (reset): state, Lakitu vt+0xc8 (0x10c834), SetSlot(+0x168)
```
No external per-Lakitu registration beyond the manager's array: calc/draw go through the manager's generic loops
(0x1107c4 → 0x7a914c, 0x11082c → 0x7a9158, 0x110890 messages) and through the model (lak+8) [VERIFIED for the manager's loops;
the model's registration in the scene happens in 0x8807a8/0x10c27c as for the 4 originals].

## 4. Sites that use the slot (+0x168) with slots 4..7 [VERIFIED] — `l_view_sites.asm`
| site | use | with slots 4..7 |
|---|---|---|
| 0x10f120 SetSlot: 0x68fb7c(model, 1<<slot) | u16 view mask per sub-model (+0xc) | OK (bits 4..7 in u16) |
| 0x10f168-0x10f190 effects `[lak+0xb0]+0x120`: +0xfa = slot<=3 ? 0x16+slot : 0, +0xf8 = slot<=3 ? 1<<slot : 0xffff | effects group/mask | game fallback: the Lakitu's effects visible in **all** views (also 1-4) — harmless, see §6 |
| 0x10f198 gate `slot>=4 → hide` | | already patched (H6b-L1) |
| 0x10d20c/0x10f5c8/0x10f920 0x690c6c(model,on,slot) → 0x6dc7d8 → 0x6dc1dc | index `views*i + slot` on array `+0x58` (0xc B) | OK if slot < model views (= MK8DX_VIEWS 6/8): **maximum slot must be < MK8DX_VIEWS** |
| 0x10d0a0 vt+0xd0 per frame | Scene+0xb0[slot<4 ? slot : 0] → vp → director stack | clamp: the extras follow P1's view (hidden when P1's head is node type 2) |
| 0x10fdcc 0x2684a4(pool+0x1e8, pos, slot) → pool object +0x248 = slot; 0x2673bc visibility **unrolled 0..4** | object thrown by the Lakitu | slot 4 visible only in view 4; slot 5..7 invisible everywhere; **no overrun** |
| 0x7e928c +0x16e = 300+slot | exit frame id | harmless |
| 0x7e8608/0x7e86a0 | re-apply SetSlot | OK |
Reads of +0x169 (kart): 0x10c790 (clamp <12), 0x10cfec (+0x68[kart] on the 12-kart list), 0x7e83ac (0x86e8e4, bound
+0x50), 0x7e89cc/0x7e8aa0/0x10fa20/0x10fe18 (raceSys clamp), 0x7e8a5c/0x7e8d4c (csel hi) → all limited to the 12 karts.

## 5. Hook plan

### H6b-L3 TRAMPOLINE 0x7e9d40 (first instruction `0xd10103ff` `sub sp,sp,#0x40`) [VERIFIED site/word]
After `Orig`: if split, for each local 4..split-1 without a Lakitu it creates a Lakitu with desc = {kart, slot 4+j}. The factory
calls happen in the same context (current heap) as the 4 originals; then 0x1106f8 does init+reset on all.
```cpp
/* 6b H6b-L3 (step6b_plan_lakitu.md): the Lakitus are created in 0x7e9d40 (vt+0x70 of the manager, called from 0x1101f0) only
   for the Scene's vp 0..3, array mgr+0x40 of exactly count elements. The array is reallocated and the Lakitus of locals 4..7 are appended. */
namespace lak8 { static int created, lastCount; }
HOOK_DEFINE_TRAMPOLINE(LakituCreateHook) {                 /* 0x7e9d40(mgr), 0xd10103ff */
    static void Callback(uint8_t* mgr) {
        Orig(mgr);
        lak8::created = 0;
        int n0 = *(int32_t*)(mgr + 0x38);
        uint8_t** old = *(uint8_t***)(mgr + 0x40);
        Logging.Log("[mk8dx-8p] L3: CreateLakitus count=%d split=%d", n0, view8::split);
        if (!view8::split || n0 < 1 || n0 > 4 || !old) return;          /* split==0 here = too early: see timing note */
        uint16_t desc[4]; int ne = 0;
        for (int j = 0; j < view8::split - 4 && j < 4; j++) {
            const view8::Vp& v = hud8::extraVp[j];                       /* {idx, slot=4+j, active, type, loc, kart} */
            if ((v.active | 2) != 3 || v.type != 1 || v.kart < 0 || v.kart >= 12) continue;   /* = condition of 0x7e9d74.. */
            if (4 + j >= proto::Views) continue;                         /* 0x6dc1dc: slot < model views */
            if (mk8dx::Fn<uint8_t* (*)(uint8_t*, int)>(0x7e9a68)(mgr, v.kart)) continue;      /* already present */
            desc[ne++] = (uint16_t)((v.kart & 0xff) | ((4 + j) << 8));    /* byte0 → +0x169 kart, byte1 → +0x168 slot */
        }
        if (!ne) return;
        uint8_t** arr = (uint8_t**)mk8dx::Fn<void* (*)(size_t, void*, int)>(0x5fad70)((size_t)(n0 + ne) * 8, nullptr, 0x40);
        if (!arr) { Logging.Log("[mk8dx-8p] L3: array alloc failed"); return; }
        for (int i = 0; i < n0; i++) arr[i] = old[i];
        for (int i = n0; i < n0 + ne; i++) arr[i] = nullptr;
        auto create = reinterpret_cast<uint8_t* (*)(uint8_t*, uint16_t*)>((*(uintptr_t**)mgr)[0xc0 / 8]);   /* 0x110298 */
        int n = n0;
        for (int k = 0; k < ne; k++) {
            uint8_t* lak = create(mgr, &desc[k]);
            if (!lak) continue;                                           /* (the game does not check it: 0x5fa960 does not fail) */
            *(uint8_t**)(lak + 0xf0 + 0x28) = mgr;                         /* 0x7e9fbc */
            *(uint64_t*)(lak + 0xf0 + 0x30) = *(uint64_t*)(mgr + 0x30);    /* 0x7e9fc0 */
            arr[n++] = lak;
        }
        *(uint8_t***)(mgr + 0x40) = arr;                                  /* the old array stays in the heap (like the game, never freed) */
        *(int32_t*)(mgr + 0x38) = n;
        *(int32_t*)(mgr + 0x4c) = n;
        lak8::created = n - n0; lak8::lastCount = n;
        Logging.Log("[mk8dx-8p] L3: Lakitu %d -> %d (extra %d)", n0, n, n - n0);
    }
};
/* install, in the same block as H6b-L1/L2:
   if (*(uint32_t*)(base + 0x7e9d40) == 0xd10103ff && *(uint32_t*)(base + 0x1101f0) == 0x941b66d4
       && *(uint32_t*)(base + 0x110298) == 0xf81d0ff5) LakituCreateHook::InstallAtOffset(0x7e9d40); */
```
Original words read from the asm: 0x7e9d40 `d10103ff`, 0x1101f0 `941b66d4` (`bl 0x7e9d40`), 0x110298 `f81d0ff5`,
0x7e9ef8 `f9002260` (`str x0,[x19,#0x40]`), 0x7e9fbc `f9001513`, 0x7e9fc0 `f9401a69`.

Timing note [strong HYPOTHESIS]: kartOf/extraVp are written in SceneInitRaceHook (0x7e76b8); 0x7e9d40 reads the already
rewritten Scene (count 4 from the log), so it runs afterwards. The log `L3: CreateLakitus count=.. split=..` confirms it: if
`split=0` appears with 8 players, compute extraVp there with the same formula as SceneInitRaceHook (GetSettingsA 0x86f7bc,
GetLocalPlayerCount 0x86f154, 0x86f64c, 0x86e8e4) instead of skipping.

Discarded alternative: create the Lakitus later in LakituAssignHook (0x7e9b04, race start) calling sub vt+0x60
(0x7e8538) and vt+0x68 (0x7e861c) by hand — both ignore x1 [VERIFIED] — but allocations/model loading would happen
with a different current heap and with the race already started [HYPOTHESIS of risk]: use it only if the log shows split=0.

### H6b-L1 / H6b-L2 (already in the code) — still needed
- L1 0x10f198 (`0x7100111f`): without it, SetSlot(4..7) hides the Lakitu.
- L2 0x7e9b04 (`0xa9ba6ffc`): 0x7e9b04 resets (vt+0xb0) all and assigns only vp 0..3; L2 re-applies SetSlot(4+j). With L3 the
  extra Lakitus are already born with slot 4+j (desc), and the reset 0x110764 already calls SetSlot(+0x168): L2 stays as a reinforcement
  after every 0x7e9b04 [VERIFIED].

### (opt.) H6b-L4 effects only in their own view [HYPOTHESIS]
The game's fallback (group 0, mask 0xffff) shows the extra Lakitu's effects also in views 1-4 (only if the
Lakitu is in frame: it is close to kart 5-8). If it is annoying: INLINE on 0x10f190 (`strh w8,[x9,#0xf8]`, 0x7901f128)
with `if (split && W21 in 4..7) W8 = 1 << W21` — to be tried only after seeing whether the effects system draws views 4..7
with a per-bit mask (0x16+slot = per-view groups 0..3 which probably do not exist for 4..7).

## 6. Risks
1. **Race heap memory** [HYPOTHESIS]: +4 × (0x3d0 + 0x170 + JugemObj model at 8 views + emitters). 0x5fa960 does not
   check for failure (ctor on NULL → crash in 0x7e80ec). Mitigation: try first in Eden with 8P on the heaviest
   track; the L3 log prints before the creation.
2. **Effects** in all views for the extras (§4, harmless) [VERIFIED mechanism].
3. **Per-frame visibility** (0x10d0a0) tied to P1's view (clamp): the extras are hidden/shown together with P1's
   camera when the director's head is node type 2 [VERIFIED mechanism, effect HYPOTHESIS].
4. **Pool object** (0x10fdcc → 0x2673bc unrolled 0..4): for slots 5..7 invisible, slot 4 correct; no overrun
   [VERIFIED]. Possible fix: hook on 0x2673bc that for +0x248 in 5..7 calls 0x7fa9b4(obj+0x1b0, +0x1b8, v, v==slot)
   also for v = 5..7 (the per-view capacity of 0x7fa9b4 is to be verified first).
5. **Lakitu audio/voice** (countdown) multiplied by 8 [HYPOTHESIS]: no read of +0x168 found in the audio code;
   the sound goes by kart/listener.
6. **MK8DX_VIEWS = 6**: with split 6 the slots are 4..5 < 6, OK; the sketch skips slot >= proto::Views.
7. 1-4 players: everything inert (`view8::split == 0`).

## 7. Verification in Eden
Expected logs: `L3: CreateLakitus count=4 split=8` → `L3: Lakitu 4 -> 8 (extra 4)`; then `L: Lakitu of kart K = 0x... (count 8)`
(H6b-L2) for views 4..7. Live: `mgr = 0x7e741c()`; `[mgr+0x38] == 8`; for the 4 new ones `+0x168 = 4..7`, `+0x169 = kartOf[4..7]`,
`[lak+8]` model with `+0xe0 = 8` views. Visual: Lakitu with traffic light in cells 5-8 during the intro/start.
