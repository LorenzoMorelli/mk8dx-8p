# Step 9 – Blooper for P5-P8: the object's path and the limits at 4 (static analysis, 4 Dec 2026)

Bug [VERIFIED in Eden, 5-player race]: the Blooper flies in front of the camera in the cells 1-4 of the players hit but never in cell 5; P5's
screen does not get stained. With step 3 (E3d/A1/A2) the on-screen ink infrastructure for cell 5 is ready (slot 4 found,
group 0x23 on in view R 4): the event is missing. Static analysis only on main 4.0.1 (offset = decompressed main, IPS = +0x100).
No code changes. Original words read from `main.bin`.

## 0. Short answer
- **Blooper class** [VERIFIED]: race-object of 0x4c8 B, factory 0x29bc4 (`mov w0,#0x4c8` at 0x29bd4 -> 0x5fa960 ->
  ctor 0x270a0, object type 0xa = "Gesso" in the list 0xed6a6a without "None"), vtable 0x11af7f0 (GOT 0x12fa5d0 + 0x10), resources
  `/Item/ItemGesso/ItemGesso.bfres` (0x285b4). All the code is in 0x26fb4..0x29c08.
- **The Blooper "in front of the camera" is one model per local player, with 4 fixed copies** [VERIFIED]: slot 0 = main model
  of the object (+0x98, matrix +0xa0, positioned by 0x27c40); slot 1..3 = three extra models +0x328/+0x330/+0x338 (animations
  +0x340/+0x348/+0x350, "Attack" ids +0x40c..+0x414, "foot" bone +0x418..+0x420, matrices +0x358/+0x388/+0x3b8, positions
  +0x3e8/+0x3f4/+0x400, positioned by 0x28d30) with view mask `1 << slot` (0x27fc0 `orr w1,wzr,#0x2`, #0x4, #0x8). For slots
  4..7 neither the model nor the space in the object exists.
- **The local slot of the hit kart is looked up with unrolled loops 0x86eb1c(0..3)** (the function that the mod already extends to 4..7, but
  the loops stop at 3) in 8 functions: 0x27418, 0x275ec, 0x277d4, 0x27b34, 0x27ebc, 0x282f0, 0x283a4, 0x28998 (loop `cmp x25,#3`).
- **Cause of the bug** [VERIFIED]: the only caller of 0x109828 (activation of ScreenInk on the kart's on-screen effects object,
  -> 0x14f7c8) is 0x283a4, which exits if the kart is not one of 0x86eb1c(0..3) (0x283fc `b.ne` to the exit). For P5 the game therefore does
  exactly what it does for a CPU: "inked" kart (0x142a3c -> Vehicle+0x1e8 = 1 -> bit 0x400 of +0x1cc for 0x1bd frames,
  with no slot limits), no Blooper in front of the camera, no on-screen ink.
- **CPUs and humans** [VERIFIED]: targets = all karts ahead of the thrower in the standings (0x27914, flag +0x48c[12], no local
  limit); at t = 0x9a every target that is not "clean" (+0x480[k] = 0) receives 0x142a3c (CPUs and humans: ink on the kart, erratic
  driving for the CPUs [HYPOTHESIS on the AI]); at t = 0x8c only the local humans 0..3 receive 0x283a4 (on-screen ink + sound); for the whole
  state 2 only slots 0..3 have the model in front of the camera.
- **Actor's view mask**: yes, per slot like the Lakitu: 0x68fb7c(model, 1 << slot) (0x27fc4.., 0x28b18 `lsl w1,w24,w8`,
  0x28a60 `lsl w1,w9,w8` for the main model with the thrower). With the mod's 8-view models (ModelCreateHook) `1 << 4..7`
  works without other patches [VERIFIED: no clamp in 0x68fb7c, step9_effects_plan §1.2].
- **P5's kart invisible**: the Blooper code only changes the masks of its own models (all 9 calls to 0x68fb7c of the
  class have +0x98 or +0x328..+0x338 as argument) and Vehicle+0x1cc bit 0x400 (ink), which 0x16d500 does not look at (it uses 0x400001)
  [VERIFIED]. The Blooper's limit at 4 does **not** explain the invisibility of the kart; the suspicion on 0x16d500/Vehicle+0xac remains (already
  partly covered by M). To be retried after M: if it reappears, follow step9_screen_visibility.md §4.3 [HYPOTHESIS].

## 1. Object flow [VERIFIED except where noted]
| phase | function (vtable 0x11af7f0) | what it does | limit at 4 |
|---|---|---|---|
| creation | 0x29bc4 -> ctor 0x270a0 | zeroes +0x328..+0x417, bones -1, 4 sounds (+0x4a8 = 4, +0x4b0), +0x4b8/+0x4bc = -1 | size 0x4c8 |
| resources | 0x285b4 | 0x17034(this, bfres, name, &mod, &anim, 0, 0) for +0x98/+0xd0 and for the 3 extras; "Attack" id (0x695664), "foot" bone (0x68f8fc) | 3 fixed extra models |
| reset | 0x288dc | zeroes +0x470..+0x4a7 (fades, flags), matrices +0x358.. = identity | – |
| state 1 (launch) entry | 0x27b34 | `+0x4b8` = local slot of the thrower (0x86eb1c(0..3), `csinv` -> -1) | 0x27b98 |
| state 1 per frame | 0x27be0 | if +0x4b8 != -1: 0x27c40(this, thrower, slot) -> main model in front of the camera `layerSystem[slot+2]` (0x27c74), fade +0x470[clamp4(slot)] (0x27d08 `cmp w21,#4`) | layer, fade |
| per frame (calc) | 0x28998 | state 1: mask of the main one `1 << +0x4b8` (CPU/P5: `1 << -1` = never visible); state 2: main one `1` if slot 0 hit; loop slot 1..3 (0x28bac `cmp x25,#0x3`): mask, animation advance, matrix +0x358[i] -> model | loop to 3 |
| targets | 0x27914 (from 0x278c0) | +0x48c[k] = 1 for the karts ahead | none |
| state 2 entry | 0x27ebc | for slot 0..3 unrolled: +0x498+slot = target; sound if at least one; masks 2/4/8 of the extra models; reset model/animation of those hit | unrolled 0..3 |
| state 2 per frame | 0x28190 | for each target k: 0x282f0(this, k) (position in front of the camera of k's slot: slot 0 -> 0x27c40, slot 1..3 -> 0x28d30(this, slot-1, k, slot)); at t = 0x8c 0x283a4(this, k); at t = 0x9a 0x142a3c(kart k); at t = 0xaf masks 0 and end | 0x282f0, 0x283a4 |
| direct hit (state 3) | 0x2738c / 0x28540 / 0x28568 | kart touching the Blooper: +0x4bc = k, then 0x283a4(this, k) and 0x142a3c | 0x283a4 |
| on-screen ink | 0x283a4 | gate 0x86eb1c(0..3) == k; level 0/1/2 from the distance in the standings; 0x27418 (origin: "foot" bone of the slot's model, transformed with the slot's camera, 0x619620); 0x109828(sys+0x268, k, level, &origin); sound | gate, 0x27418 |
| per-kart cleanup | 0x277d4 (from 0x29a74, called by the kart 0x135ea8/0x177ee8) | +0x480[k] = 1 and hides k's slot model | unrolled 0..3 |
| gaze target | 0x275ec (from 0x299a8 <- 0x138b38) | position of the bone of k's slot model; otherwise a point above the kart (0x27708) | unrolled 0..3 |

0x28d30(this, i, k, slot): camera = `layerSystem[slot+2]+0x68` (0x28d64 `add x11,x8,w9,sxtw #3`, word 0x8b29cd0b like A2);
fade +0x470[clamp4(slot)] (0x28e00 `cmp w21,#0x4`, +/-0.15 per frame with 0x142528(kart)); matrix +0x358 + clamp3(i)*0x30
(0x28ec8 `cmp w20,#0x3`) and position +0x3e8 + clamp3(i)*0xc. With slot >= 4 without patch: Sub0 2D camera (index 6), fade and
matrix of P1/P2: overwriting of other players' data.

## 2. Fix (original flow with N = 8)
There is no space for slots 4..7 in the object and the fields are contiguous: the array cannot be lengthened in place. Proposal: **lengthen
the object** (one word in the factory) and put slots 4..7 in an extension at +0x4c8; where the game computes the address with a
clamped index, an inline right after the computation replaces the base (`base = &ext.field[j] - displacement`) so the original functions
(0x28d30, 0x27c40, 0x27418) run for slots 4..7; where the loop is unrolled/stopped at 3 (0x27ebc, 0x28998, 0x285b4, 0x277d4) an inline
at the end repeats the same body for 4..3+n with the same game functions. `n` = local players beyond 4 (empty cell excluded: it has
no kart).

```cpp
/* G (step9_blooper.md): Blooper, local slots 4..7 in the object's extension (size 0x4c8 -> 0x630) */
namespace gesso8 {
    struct Ext {                         /* this + 0x4c8, slot s = 4 + j */
        uint8_t* model[4];               /* like +0x328.. */
        uint8_t* anim[4];                /* like +0x340.. */
        int32_t  animId[4];              /* like +0x40c.. ("Attack") */
        int32_t  bone[4];                /* like +0x418.. ("foot"; read as two s16) */
        float    mtx[4][12];             /* like +0x358.. (3 rows x 4) */
        float    pos[4][3];              /* like +0x3e8.. */
        float    fade[4];                /* like +0x470[slot] */
        uint8_t  flag[4];                /* like +0x498+slot */
        uint32_t magic;                  /* 'G8X1' */
    };                                   /* 0x168 B */
    static_assert(sizeof(Ext) == 0x168);
    static bool on;                      /* all words verified and size patched */
    static Ext* Of(uint8_t* o) { Ext* e = (Ext*)(o + 0x4c8); return on && view8::split && e->magic == 0x31583847 ? e : nullptr; }
    static int SlotOf(int k) {           /* like A1: kart -> local slot 4..7, -1 otherwise */
        if (!view8::split || k < 0) return -1;
        for (int s = 4; s < view8::nLocal && s < 8; s++) if (hud8::extraVp[s - 4].active && view8::kartOf[s] == k) return s;
        return -1;
    }
    static int N() { int n = view8::nLocal - 4; if (spect::View() >= 0) n--; return n < 0 ? 0 : (n > 4 ? 4 : n); }  /* [H] empty cell */
}
```

### 2.1 Site table
| id | site | word | type | registers | function |
|---|---|---|---|---|---|
| G0 | 0x29bd4 `mov w0,#0x4c8` | 52809900 | word -> 5280c600 (`mov w0,#0x630`) | – | space for Ext (only caller of ctor 0x270a0: 0x29bf4) |
| G1 | 0x27334 `ldp x29,x30,[sp,#0x30]` (end of ctor) | a9437bfd | inline | X19 this | Ext zeroed, bone = -1 (like 0x2711c), magic |
| G2 | 0x28790 `ldp x29,x30,[sp,#0x50]` (end of 0x285b4) | a9457bfd | inline | X19 this, X20 bfres, X21 name, X22 "foot", X23 string vtable, X24 "Attack" | creates N() extra models like 0x286b0..0x2878c |
| G3 | 0x28994 `ret` (end of reset 0x288dc) | d65f03c0 | inline | X0 this | flag/fade to 0, mtx = +0x358 (identity just written), pos = 0 |
| G4 | 0x27b9c `ldr w8,[x19,#0x428]` | b9442a68 | inline | W20 thrower, W21 slot (-1) | `if W21 == -1: W21 = SlotOf(W20)` (written to +0x4b8 at 0x27bac) |
| G5 | 0x27c74 `add x11,x8,w9,sxtw #3` | 8b29cd0b | inline (= ScreenLayer8Hook) | W9 = slot+2 | camera of cell 5-8 in 0x27c40 |
| G6 | 0x27d14 `ldr s0,[x9,#0x470]` | bd447120 | inline | W21 slot, X19 this, writes X9 | `if slot >= 4: X9 = &ext.fade[slot-4] - 0x470` (0x27d18 `add x8,x9,#0x470` uses it too) |
| G7 | 0x27fbc `ldr x0,[x19,#0x328]` | f9419660 | inline | X19 this, W20 "someone 0..2 hit" | flag[j], masks `1<<s`, reset of those hit, sound if none of 0..3 has already played it |
| G8 | 0x28394 `ldp x29,x30,[sp,#0x20]` ("non-local" exit of 0x282f0) | a9427bfd | inline | X20 this, W19 kart | `s = SlotOf(k); if s >= 4: 0x28d30(this, s-1, k, s)` (same arguments as 0x28374..0x28390) |
| G9 | 0x28d64 `add x11,x8,w9,sxtw #3` | 8b29cd0b | inline (= ScreenLayer8Hook) | W9 = slot+2 | camera of the cell in 0x28d30 |
| G10 | 0x28e0c `ldr s0,[x9,#0x470]` | bd447120 | inline | W21 slot, X19 this, writes X9 | fade of the slot (like G6) |
| G11 | 0x28ed8 `ldr w10,[sp]` | b94003ea | inline | W21 slot, X19 this, writes X9 | `if slot >= 4: X9 = &ext.mtx[slot-4] - 0x358` (the following 12 `str …,[x9,#0x358..0x384]`) |
| G12 | 0x28f40 `str w10,[x8,#0x3e8]` | b903e90a | inline | W21 slot, X19 this, writes X8 | `if slot >= 4: X8 = &ext.pos[slot-4] - 0x3e8` |
| G13 | 0x28bb8 `ldp x29,x30,[sp,#0x50]` (after the loop `cmp x25,#3` of 0x28998) | a9457bfd | inline | X19 this | body 0x28a9c..0x28ba0 for slots 4..3+N() |
| G14 | 0x283f8 `cmp w0,w20` (fourth comparison of 0x283a4) | 6b14001f | inline | W20 kart, writes W0 | `if W0 != W20 && SlotOf(W20) >= 4: W0 = W20` -> 0x283fc `b.ne` does not jump: **on-screen ink** |
| G15 | 0x27484 `cmp w0,w21` (fourth comparison of 0x27418) | 6b15001f | inline | W21 kart, writes W0, W22 | `s = SlotOf(W21); if W0 != W21 && s >= 4: W0 = W21, W22 = s` |
| G16 | 0x274d0 `add x11,x8,w9,uxtw #3` | 8b294d0b | inline (callback of ScreenLayer8Hook) | W9 = slot+2 | camera of the cell in 0x27418 |
| G17 | 0x27514 `ldr x22,[x9,#0x328]` | f9419536 | inline | W22 slot, X20 this, writes X9, X23 | `if slot >= 4: X9 = &ext.model[j] - 0x328; X23 = &ext.bone[j] - 0x418` (0x27518/0x2753c read `[x23,#0x418]`/`#0x41a`) |
| G18 | 0x27814 `ldp x29,x30,[sp,#0x10]` (exit of 0x277d4) | a9417bfd | inline | X19 this, W20 kart | `s = SlotOf(k); if s >= 4: 0x68fb7c(ext.model[s-4], 0)` (like 0x27864..0x27878) |
| (G19 opt.) | 0x275ec (pilot's gaze) | – | – | – | P5-P8 look at a point above the kart instead of the Blooper: left as is |

Rule G3 (inlines run BEFORE the instruction; the stub saves NZCV): G14/G15 write W0 before the `cmp` that reads it [correct];
G4 writes W21 before `str w21,[x19,#0x4b8]` (0x27bac) [correct]; G6/G10/G11/G12/G17 replace the base register before the
first access that uses it, and the replaced registers are not read before (x9 at 0x27d10/0x28e08 and 0x28ed4 is already computed; x8 at 0x28f3c;
x9/x23 at 0x2750c/0x27510) [VERIFIED]; G5/G9/G16 like A2 (the following `cmp w10,w9` remains valid, capacity 32, slot 14..17);
G1/G2/G3/G8/G13/G18 on epilogue instructions, no live flags (G3 on `ret`: X0 = this not modified in 0x288dc [VERIFIED]).
In G8, G11/G12/G10/G9 activate only with slot >= 4 (W21), which the game never passes to 0x28d30 (only caller 0x28390, slot 1..3).

### 2.2 Pseudo-code
```cpp
HOOK_DEFINE_INLINE(GessoCtor8Hook) {                      /* G1 0x27334 */
    static void Callback(exl::hook::InlineCtx* c) {
        if (!gesso8::on) return;
        auto* e = (gesso8::Ext*)((uint8_t*)c->X[19] + 0x4c8); memset(e, 0, sizeof(*e));
        for (int j = 0; j < 4; j++) e->bone[j] = -1;
        e->magic = 0x31583847;                             /* log: first 16 "fx8 G1: Blooper %p" (number of objects) */
    }
};
HOOK_DEFINE_INLINE(GessoModels8Hook) {                    /* G2 0x28790, same calls as 0x286b0..0x2878c */
    static void Callback(exl::hook::InlineCtx* c) {
        uint8_t* o = (uint8_t*)c->X[19]; gesso8::Ext* e = gesso8::Of(o); if (!e) return;
        struct Sv { uintptr_t vt; const char* s; } foot{c->X[23], (const char*)c->X[22]}, atk{c->X[23], (const char*)c->X[24]};
        for (int j = 0; j < gesso8::N(); j++) {
            mk8dx::Fn<void (*)(uint8_t*, const char*, const char*, uint8_t**, uint8_t**, void*, int)>(0x17034)(
                o, (const char*)c->X[20], (const char*)c->X[21], &e->model[j], &e->anim[j], nullptr, 0);
            if (!e->model[j] || !e->anim[j]) continue;
            e->animId[j] = mk8dx::Fn<int32_t (*)(uint8_t*, Sv*)>(0x695664)(e->anim[j], &atk);
            e->bone[j]   = mk8dx::Fn<int32_t (*)(uint8_t*, Sv*)>(0x68f8fc)(e->model[j], &foot);
        }                                                  /* log: "fx8 G2: Calamaro %p modelli extra %d split %d" */
    }
};
HOOK_DEFINE_INLINE(GessoReset8Hook) {                     /* G3 0x28994 */
    static void Callback(exl::hook::InlineCtx* c) {
        uint8_t* o = (uint8_t*)c->X[0]; gesso8::Ext* e = gesso8::Of(o); if (!e) return;
        for (int j = 0; j < 4; j++) { memcpy(e->mtx[j], o + 0x358, 0x30); memset(e->pos[j], 0, 12); e->fade[j] = 0; e->flag[j] = 0; }
    }
};
namespace gesso8 {
    static void Restart(uint8_t* m, uint8_t* an, int32_t id) {   /* = 0x28058..0x280b0 */
        m[0x98] |= 1; *(uint64_t*)(m + 0x80) = 0x3f8000003f800000ull; *(float*)(m + 0x88) = 1.0f;
        mk8dx::Fn<void (*)(uint8_t*, int, int32_t, void*)>(0x6952e0)(an, 0, id, nullptr);
        uint8_t* ac = *(uint8_t**)(an + 0x40); *(float*)(ac + 0x10) = 1.0f;
        float* fc = *(float**)(ac + 0x20);
        fc[0] = (*(float (**)(void*, float, float, float))((uint8_t*)fc + 0x10))(*(void**)((uint8_t*)fc + 0x18), 0.0f, fc[1], fc[2]);
    }
}
HOOK_DEFINE_INLINE(GessoTargets8Hook) {                   /* G7 0x27fbc: after the 4 unrolled tests of 0x27ebc */
    static void Callback(exl::hook::InlineCtx* c) {
        uint8_t* o = (uint8_t*)c->X[19]; gesso8::Ext* e = gesso8::Of(o); if (!e) return;
        bool any = false;
        for (int j = 0; j < gesso8::N(); j++) {
            int k = view8::kartOf[4 + j];
            if (k >= 0 && k < 12 && o[0x48c + k]) { e->flag[j] = 1; any = true; }
        }
        bool played = (c->W[20] & 1) || o[0x49b];          /* 0x27f98 / 0x27f9c */
        if (any && !played) {                              /* = 0x27fa0..0x27fb8 */
            int n = *(int32_t*)(o + 0x4a8); uint8_t* s = *(uint8_t**)(o + 0x4b0);
            mk8dx::Fn<void (*)(uint8_t*, uint8_t*)>(0x19520)(o, n > 3 ? s + 0x48 : s);
        }
        for (int j = 0; j < gesso8::N(); j++) {
            if (!e->model[j]) continue;
            mk8dx::Fn<void (*)(uint8_t*, uint32_t)>(0x68fb7c)(e->model[j], 1u << (4 + j));   /* = 0x27fc0 `orr w1,wzr,#0x2` */
            if (e->flag[j] && e->anim[j]) gesso8::Restart(e->model[j], e->anim[j], e->animId[j]);
        }                                                  /* log: "fx8 G7: Calamaro %p bersagli 4..7 %d%d%d%d suono %d" */
    }
};
HOOK_DEFINE_INLINE(GessoPlace8Hook) {                     /* G8 0x28394 */
    static void Callback(exl::hook::InlineCtx* c) {
        uint8_t* o = (uint8_t*)c->X[20]; int k = (int32_t)c->W[19];
        int s = gesso8::SlotOf(k); if (s < 4 || !gesso8::Of(o)) return;
        mk8dx::Fn<void (*)(uint8_t*, int, int, int)>(0x28d30)(o, s - 1, k, s);
    }
};
template <int RB, int RS, size_t OFF, size_t DISP> struct GessoBase8 {   /* G6/G10 (fade), G11 (mtx), G12 (pos) */
    static void Fix(exl::hook::InlineCtx* c) {
        int s = (int32_t)c->W[21]; if (s < 4 || s > 7) return;
        gesso8::Ext* e = gesso8::Of((uint8_t*)c->X[19]); if (!e) return;
        c->X[RB] = (uintptr_t)e + OFF + (s - 4) * ((OFF == offsetof(gesso8::Ext, mtx)) ? 0x30 : (OFF == offsetof(gesso8::Ext, pos)) ? 0xc : 4) - DISP;
    }
};
/* G6 0x27d14, G10 0x28e0c: GessoBase8<9, 21, offsetof(Ext, fade), 0x470>; G11 0x28ed8: <9, 21, offsetof(Ext, mtx), 0x358>;
   G12 0x28f40: <8, 21, offsetof(Ext, pos), 0x3e8> */
HOOK_DEFINE_INLINE(GessoFrame8Hook) {                     /* G13 0x28bb8 = body 0x28a9c..0x28ba0 for slots 4.. */
    static void Callback(exl::hook::InlineCtx* c) {
        uint8_t* o = (uint8_t*)c->X[19]; gesso8::Ext* e = gesso8::Of(o); if (!e) return;
        auto mask = mk8dx::Fn<void (*)(uint8_t*, uint32_t)>(0x68fb7c);
        for (int j = 0; j < gesso8::N(); j++) {
            uint8_t* m = e->model[j]; if (!e->flag[j] || !m) continue;
            int k = view8::kartOf[4 + j];
            uint8_t* ko = mk8dx::Fn<uint8_t* (*)(uint8_t*, int)>(0x1120c)(o, k);
            if (ko && (mk8dx::Fn<uint32_t (*)(uint8_t*)>(0x142378)(ko) & 1)) mask(m, 0);
            else if (k >= 0 && k < 12 && o[0x480 + k]) mask(*(uint8_t**)(o + 0x98), 0);   /* like 0x28b04: the game hides the main one */
            else mask(m, 1u << (4 + j));
            float* fc = *(float**)(*(uint8_t**)(e->anim[j] + 0x40) + 0x20);
            fc[0] = (*(float (**)(void*, float, float, float))((uint8_t*)fc + 0x10))(*(void**)((uint8_t*)fc + 0x18), fc[0] + 1.0f, fc[1], fc[2]);
            e->mtx[j][3] = e->pos[j][0]; e->mtx[j][7] = e->pos[j][1]; e->mtx[j][11] = e->pos[j][2];
            m[0x98] |= 1; memcpy(m + 0x50, e->mtx[j], 0x30);
            mk8dx::Fn<void (*)(uint8_t*, int)>(0x691538)(m, 3); mk8dx::Fn<void (*)(uint8_t*)>(0x691dd0)(m);
        }
    }
};
HOOK_DEFINE_INLINE(GessoInk8Hook) {                       /* G14 0x283f8 `cmp w0,w20` */
    static void Callback(exl::hook::InlineCtx* c) {
        int k = (int32_t)c->W[20];
        if ((int32_t)c->W[0] != k && gesso8::SlotOf(k) >= 4) c->W[0] = k;   /* log: first 8 "fx8 G14: inchiostro kart %d slot %d" */
    }
};
HOOK_DEFINE_INLINE(GessoInkSlot8Hook) {                   /* G15 0x27484 `cmp w0,w21` */
    static void Callback(exl::hook::InlineCtx* c) {
        int k = (int32_t)c->W[21], s = gesso8::SlotOf(k);
        if ((int32_t)c->W[0] != k && s >= 4 && gesso8::Of((uint8_t*)c->X[20])) { c->W[0] = k; c->W[22] = s; }
    }
};
HOOK_DEFINE_INLINE(GessoInkModel8Hook) {                  /* G17 0x27514 `ldr x22,[x9,#0x328]` */
    static void Callback(exl::hook::InlineCtx* c) {
        int s = (int32_t)c->W[22]; if (s < 4 || s > 7) return;
        gesso8::Ext* e = gesso8::Of((uint8_t*)c->X[20]); if (!e || !e->model[s - 4]) return;   /* [H] without model: see risk 4 */
        c->X[9] = (uintptr_t)&e->model[s - 4] - 0x328; c->X[23] = (uintptr_t)&e->bone[s - 4] - 0x418;
    }
};
HOOK_DEFINE_INLINE(GessoClear8Hook) {                     /* G18 0x27814 */
    static void Callback(exl::hook::InlineCtx* c) {
        uint8_t* o = (uint8_t*)c->X[19]; int s = gesso8::SlotOf((int32_t)c->W[20]); gesso8::Ext* e = gesso8::Of(o);
        if (e && s >= 4 && e->model[s - 4]) mk8dx::Fn<void (*)(uint8_t*, uint32_t)>(0x68fb7c)(e->model[s - 4], 0);
    }
};
/* G4 0x27b9c: if ((int32_t)c->W[21] == -1) { int s = gesso8::SlotOf((int32_t)c->W[20]); if (s >= 4) c->W[21] = s; }
   G5 0x27c74, G9 0x28d64: ScreenLayer8Hook::InstallAtOffset; G16 0x274d0: same callback, word 8b294d0b */
```
Installation: a single group; G0 written and `gesso8::on = true` only if ALL 19 words match; otherwise no G hook and log
"fx8: unexpected words, Blooper 5-8 (G) NOT activated". With 1-4 players: Ext allocated (+0x168 B per object) but all hooks inert
(`view8::split == 0`, `SlotOf = -1`, `N() = 0`).

## 3. Risks
1. **When the models are created (G2)** [HYPOTHESIS]: if 0x285b4 runs before SceneInitRaceHook (`split`/`nLocal` not yet
   known) N() = 0 and no extra models: on-screen ink yes (G14), Blooper in front of the camera no. The G2 log tells. In that case
   always create 4 models (cost in 1-4P too) or create them on first entry into the race: to be decided.
2. **Memory** [HYPOTHESIS]: number of Blooper objects (race pool, log G1) x N() extra bfres models on the same game heap;
   G0 adds 0x168 B per object (heap 0x5fa960, the same one the mod uses for the viewport objects).
3. **Signatures of the functions called by the hooks**: 0x17034, 0x695664, 0x68f8fc, 0x6952e0, frame controller (vt +0x10 with s0..s2),
   0x691538(model, 3), 0x691dd0 reconstructed from the call sites [VERIFIED the registers at the sites 0x286b0..0x2878c, 0x28058..0x280b0,
   0x28b20..0x28ba0]; type of the controller's first argument (x0 = `[fc+0x18]`) [VERIFIED 0x28b38].
4. **G17 without model** (G2 failed): the game would continue with slot 4..7 and the index clamped to 2 (P4's model): G17 exits without
   changing X9, so the origin of P5's ink would come from the bone of P4's model [H, harmless]. Alternative: in G15 assign the
   slot only if `e->model[s-4]` exists (then 0x27418 returns (0,0,0), GOT 0x12fa148 -> 0xf5734c [VERIFIED]).
5. **Curious behaviour copied** (0x28b04): for an already "clean" slot the game hides the main model (slot 0), not the one
   of the slot. G13 replicates it for fidelity.
6. **E3d**: the ink of cell 5 depends on director stack 0 (P1) of type 1 (step9_effects_plan §2.6): after P1's arrival
   P5 might not see it [HYPOTHESIS].
7. Pilot's gaze (G19) not extended: minimal difference.

## 4. Implementation order and tests
Step A (minimal, ink only): G14. Step B: G0-G3, G7-G13, G15-G18 (Blooper in front of the camera and origin of the ink).
Step C: G4-G6 (Blooper in front of the thrower's camera P5-P8). One commit per step, build `MK8DX_LOG=1`.

Expected logs: at startup `fx8: Blooper 5-8 (G) installed` and no "unexpected words" line; in the race `fx8 G1: Blooper %p` (number of
objects), `fx8 G2: ... modelli extra 1` (5P) / `2` (6P) / `3` (7P, empty cell excluded) / `4` (8P); at launch `fx8 G7: ... bersagli 4..7
1000 suono 0|1`; `fx8 G14: inchiostro kart <P5's kart> slot 4`; `fx8 A1: oggetto schermo ... -> slot 4` and, in the diagnostics of the
lists, group 0x1f+P5's kart in view R 4.

Test (step B):
1. Start Eden with the diagnostic build; VS race with 5 players, 150cc, normal items (or "Blooper only" if the menu offers it).
2. Hold accelerate with everyone; when an item arrives use it with everyone together.
3. When a Blooper is thrown by a kart ahead of P5: screenshot (Ctrl+P) while the Blooper flies in front of the cameras.
4. Cell 5: is the Blooper seen in front of the camera and then the stains? P5's stains must not appear in cells 1-4.
5. Throw the Blooper with P5 (step C): in cell 5 is the Blooper seen leaving in front of the camera?
6. Repeat with 6 players (cells 5 and 6) and with 4 players (regression: everything as before).
7. Note whether P5's kart disappears in any cell and at which moment; write "fatto" with the screenshots.

## 5. Summary of the sites with a limit at 4
| site | word | meaning | patch |
|---|---|---|---|
| 0x29bd4 | 52809900 | object size 0x4c8 | G0 |
| 0x283f8/0x283fc | 6b14001f | on-screen ink gate, slot 0..3 | G14 |
| 0x27484 / 0x274d0 / 0x27504 | 6b15001f / 8b294d0b / – | 0x27418: slot, camera, model clamp `cmp w8,#3` | G15 / G16 / G17 (0x27514) |
| 0x27b98 | – | local thrower 0..3 (`csinv`) | G4 (0x27b9c) |
| 0x27c74 / 0x27d08 | 8b29cd0b / – | 0x27c40: camera, fade `cmp w21,#4` | G5 / G6 (0x27d14) |
| 0x27ebc..0x27fdc | – | local targets 0..3 and masks 2/4/8 | G7 (0x27fbc) |
| 0x282f0 | – | position in front of the camera, slot 0..3 | G8 (0x28394) |
| 0x28d64 / 0x28e00 / 0x28ec8 | 8b29cd0b / – / – | 0x28d30: camera, fade `cmp w21,#4`, matrix/position `cmp w20,#3` | G9 / G10 (0x28e0c) / G11 (0x28ed8), G12 (0x28f40) |
| 0x28bac | – | per-frame loop of the extra models `cmp x25,#3` | G13 (0x28bb8) |
| 0x286b0..0x2878c | – | creation of the 3 extra models | G2 (0x28790) |
| 0x277d4 | – | per-kart cleanup, slot 0..3 | G18 (0x27814) |
| 0x275ec | – | pilot's gaze, slot 0..3 | G19 (not proposed) |
