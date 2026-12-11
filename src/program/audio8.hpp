// SPDX-License-Identifier: GPL-2.0-or-later
/* Step 13 (docs/notes/step13_audio_listeners.md): audio listeners for 5-8 players (issue #3).
 * Included by main.cpp (uses its hook macros, Logging, view8). Step 1a: layout only, the game still uses 4 listeners:
 * engine listener capacity 8, AE (listener manager) with 8 listeners (tail +0x500), sound-object per-listener arrays for
 * listeners 4..7 in an extension of the SO pool, kart manager M+0xf0 s32[4] -> M+0x3060 s32[8]. Step 1b: course sound
 * manager X and BGM manager B with [8] per-listener arrays (Part 2 of the plan), also inert while the count stays 4. */
#pragma once

namespace aud8 {
    struct C { uint32_t off, orig, repl; };
    /* AE: size 0x620 -> 0xb20, memset of the listener array 0x500 -> 0xa00, reset loop over listeners 1..7, M+0xf0 -> M+0x3060,
       pointer to a tail field stored in K */
    static const C kWords[] = {
        {0x77f84, 0x5280c400, 0x52816400},   /* mov w0,#0x620 -> #0xb20: AE size */
        {0x75d6c, 0x5280a002, 0x52814002},   /* mov w2,#0x500 -> #0xa00: memset of listeners 0..7 */
        {0x76734, 0xf10f029f, 0xf123029f},   /* cmp x20,#0x3c0 -> #0x8c0: reset loop 0x76624 over listeners 1..7 */
        {0xa4ee8, 0x321a13e0, 0x52810800},   /* orr w0,wzr,#0x7c0 -> mov w0,#0x840: SO pool +0x80 (extension) */
        {0xaa078, 0xb940f108, 0xb9706108},   /* ldr w8,[x8,#0xf0] -> [x8,#0x3060] */
        {0xaa2fc, 0xb900f269, 0xb9306269},   /* str w9,[x19,#0xf0] -> [x19,#0x3060] */
        {0xaa35c, 0xb900f128, 0xb9306128},   /* str w8,[x9,#0xf0] -> [x9,#0x3060] */
        {0xac118, 0x91172108, 0x912b2108},   /* add x8,x8,#0x5c8 -> #0xac8: K ctor stores &AE->tail curve params (AE+0x5c8) into
                                                K+0x58, read by 0xa6ed4 / 0xa6f60 and passed to 0x76b38 (default AE+0xaa0) */
    };
    /* AE tail fields +0x590..+0x61f moved by +0x500 (step 13 Appendix Part 1 A3; 151 sites in 23 functions) */
    static const C kTail[] = {
    {0x75d90, 0x790b2268, 0x79152268}, {0x75d94, 0x790b2668, 0x79152668}, {0x75d9c, 0xf902ce69, 0xf9054e69}, {0x75dbc, 0xb905c669, 0xb90ac669},
    {0x75dc8, 0xb905ee69, 0xb90aee69}, {0x75dd4, 0xf902d279, 0xf9055279}, {0x75de0, 0xf902d678, 0xf9055678}, {0x75de4, 0x91181269, 0x912c1269},
    {0x75de8, 0xf902da77, 0xf9055a77}, {0x75dec, 0xb905ba7b, 0xb90aba7b}, {0x75df0, 0xb905be7a, 0xb90abe7a}, {0x75df4, 0xb905c268, 0xb90ac268},
    {0x75dfc, 0xf902e679, 0xf9056679}, {0x75e08, 0xf902ea78, 0xf9056a78}, {0x75e0c, 0xf902ee77, 0xf9056e77}, {0x75e10, 0xb905e27b, 0xb90ae27b},
    {0x75e14, 0xb905e67a, 0xb90ae67a}, {0x75e18, 0xb905ea68, 0xb90aea68}, {0x75e1c, 0x9117d268, 0x912bd268}, {0x75e20, 0x3917c27f, 0x392bc27f},
    {0x75e24, 0xf9030a7f, 0xf9058a7f}, {0x75e28, 0x3918327f, 0x392c327f}, {0x75e30, 0x9117f269, 0x912bf269}, {0x75e40, 0xb9061a68, 0xb90b1a68},
    {0x75e5c, 0xf9030a76, 0xf9058a76}, {0x75e94, 0xf942d268, 0xf9455268}, {0x75eac, 0xb905ba7b, 0xb90aba7b}, {0x75eb0, 0xf942d668, 0xf9455668},
    {0x75eb4, 0xf902d279, 0xf9055279}, {0x75ecc, 0xb905be7a, 0xb90abe7a}, {0x75ed0, 0xf942da68, 0xf9455a68}, {0x75ed4, 0xf902d678, 0xf9055678},
    {0x75efc, 0xf902e268, 0xf9056268}, {0x75f10, 0xf942e66a, 0xf945666a}, {0x75f24, 0xf902da77, 0xf9055a77}, {0x75f28, 0xf902de68, 0xf9055e68},
    {0x75f2c, 0xf902e269, 0xf9056269}, {0x75f3c, 0xb905e27b, 0xb90ae27b}, {0x75f40, 0xf942ea6a, 0xf9456a6a}, {0x75f44, 0xf902e679, 0xf9056679},
    {0x75f54, 0xb905e67a, 0xb90ae67a}, {0x75f58, 0xf942ee6a, 0xf9456e6a}, {0x75f5c, 0xf902ea78, 0xf9056a78}, {0x75f6c, 0xf902f669, 0xf9057669},
    {0x75f7c, 0xf902ee77, 0xf9056e77}, {0x75f80, 0xf902f268, 0xf9057268}, {0x75f84, 0xf902f669, 0xf9057669}, {0x762c0, 0xf942d268, 0xf9455268},
    {0x762e4, 0xb905ba68, 0xb90aba68}, {0x762e8, 0xf942d669, 0xf9455669}, {0x762f4, 0xf902d268, 0xf9055268}, {0x76314, 0xb905be69, 0xb90abe69},
    {0x76318, 0xf942da6a, 0xf9455a6a}, {0x76324, 0xf902d669, 0xf9055669}, {0x7634c, 0xf902e26a, 0xf905626a}, {0x76360, 0xf942e66d, 0xf945666d},
    {0x76378, 0xf902da6a, 0xf9055a6a}, {0x7637c, 0xf902de6b, 0xf9055e6b}, {0x76384, 0xf902e26c, 0xf905626c}, {0x7639c, 0xb905e26d, 0xb90ae26d},
    {0x763a0, 0xf902e668, 0xf9056668}, {0x763a4, 0xf942ea68, 0xf9456a68}, {0x763bc, 0xb905e668, 0xb90ae668}, {0x763c0, 0xf942ee68, 0xf9456e68},
    {0x763c4, 0xf902ea69, 0xf9056a69}, {0x763d4, 0xf902f66c, 0xf905766c}, {0x763e4, 0x9117d268, 0x912bd268}, {0x763ec, 0xf902ee6a, 0xf9056e6a},
    {0x763f0, 0xf902f26b, 0xf905726b}, {0x763f4, 0xf902f66c, 0xf905766c}, {0x76408, 0x9117f268, 0x912bf268}, {0x7641c, 0xb9060668, 0xb90b0668},
    {0x76448, 0xf9430a60, 0xf9458a60}, {0x76464, 0xf9030a7f, 0xf9058a7f}, {0x76490, 0xf9430a60, 0xf9458a60}, {0x764ac, 0xf9030a7f, 0xf9058a7f},
    {0x768c8, 0x39582e68, 0x396c2e68}, {0x768d4, 0x39182a68, 0x392c2a68}, {0x768dc, 0xb9059268, 0xb90a9268}, {0x76ad8, 0xf9430a60, 0xf9458a60},
    {0x76adc, 0x39182a7f, 0x392c2a7f}, {0x76b10, 0xb9061a68, 0xb90b1a68}, {0x76b30, 0xf902cc08, 0xf9054c08}, {0x76b54, 0x91168008, 0x912a8008},
    {0x76b70, 0x39582409, 0x396c2409}, {0x76e34, 0x391822bf, 0x392c22bf}, {0x76e44, 0x395826b3, 0x396c26b3}, {0x76e58, 0x39182ea9, 0x392c2ea9},
    {0x76e5c, 0x391832aa, 0x392c32aa}, {0x76eac, 0x391826a8, 0x392c26a8}, {0x76f60, 0x395826a8, 0x396c26a8}, {0x76f88, 0xf942e6aa, 0xf94566aa},
    {0x76fa0, 0xbd05e2a0, 0xbd0ae2a0}, {0x76fa4, 0xf902e6a9, 0xf90566a9}, {0x76fcc, 0xf942eaaa, 0xf9456aaa}, {0x76fe4, 0xbd05e6a0, 0xbd0ae6a0},
    {0x76fe8, 0xf902eaa9, 0xf9056aa9}, {0x77010, 0xf942eea9, 0xf9456ea9}, {0x7702c, 0xbd05eea0, 0xbd0aeea0}, {0x77030, 0xbd05eaa1, 0xbd0aeaa1},
    {0x77034, 0xf902eea8, 0xf9056ea8}, {0x77038, 0xf942e6a8, 0xf94566a8}, {0x77050, 0xbd05e2a0, 0xbd0ae2a0}, {0x77054, 0xf942eaa8, 0xf9456aa8},
    {0x7706c, 0xbd05e6a0, 0xbd0ae6a0}, {0x77070, 0xf942eea8, 0xf9456ea8}, {0x77088, 0xbd05eaa0, 0xbd0aeaa0}, {0x77094, 0xbd05eea0, 0xbd0aeea0},
    {0x770c0, 0x395826a1, 0x396c26a1}, {0x770c8, 0x395826a8, 0x396c26a8}, {0x7711c, 0x911642a8, 0x912a42a8}, {0x77214, 0x391822a9, 0x392c22a9},
    {0x772b0, 0x39582ea8, 0x396c2ea8}, {0x772d0, 0x395826a8, 0x396c26a8}, {0x77404, 0x395826aa, 0x396c26aa}, {0x77434, 0x39582ea8, 0x396c2ea8},
    {0x774c4, 0xf942cea8, 0xf9454ea8}, {0x776c8, 0x39582ea8, 0x396c2ea8}, {0x776d0, 0x395826a8, 0x396c26a8}, {0x776f4, 0x79cb26a8, 0x79d526a8},
    {0x77714, 0x790b22a9, 0x791522a9}, {0x77720, 0x790b26a8, 0x791526a8}, {0x77768, 0x790b22a0, 0x791522a0}, {0x7776c, 0x790b26a8, 0x791526a8},
    {0x77914, 0xbd45f6a3, 0xbd4af6a3}, {0x7796c, 0xbd45faa3, 0xbd4afaa3}, {0x779ac, 0xbd45fea4, 0xbd4afea4}, {0x77a2c, 0xbd4602a3, 0xbd4b02a3},
    {0x77afc, 0xbd4606a2, 0xbd4b06a2}, {0x77b20, 0x3957c2a8, 0x396bc2a8}, {0x925e0, 0x39582109, 0x396c2109}, {0x925e8, 0x3958250a, 0x396c250a},
    {0x925f0, 0x39582d09, 0x396c2d09}, {0x92a68, 0x39582929, 0x396c2929}, {0x957bc, 0xf9430800, 0xf9458800}, {0x9d4fc, 0x3917c288, 0x392bc288},
    {0xa5e18, 0x39582d29, 0x396c2d29}, {0xa5f74, 0xf9430800, 0xf9458800}, {0xa6bf8, 0x39582908, 0x396c2908}, {0xa6c78, 0x39582909, 0x396c2909},
    {0xa704c, 0x39582909, 0x396c2909}, {0xba7d4, 0x39582d08, 0x396c2d08}, {0xbb30c, 0xf9430816, 0xf9458816}, {0xbb364, 0xbd461808, 0xbd4b1808},
    {0xbb378, 0x91168008, 0x912a8008}, {0xbb574, 0x39582c08, 0x396c2c08}, {0xbb590, 0x39582819, 0x396c2819}, {0xbb5b0, 0x39582008, 0x396c2008},
    {0xbb8a8, 0xbd46180b, 0xbd4b180b}, {0xbb990, 0x3957c008, 0x396bc008}, {0xbc264, 0xbd461808, 0xbd4b1808},
    };
    constexpr uint32_t kSoPool = 0x7c0;                  /* SO+0x150 buffer size in 4.0.1; the extension follows it */
    static bool ok;
    static unsigned long soInit;
    static void Install3(uintptr_t base);                /* step 3, defined at the end */
    static uint8_t* curB;                                /* last B built (log only) */
    static void LogListeners();                          /* step 3 frame-600 log, defined at the end */

    /* extension of a sound object: f32 [4] x4 for listeners 4..7 of SO+0xcc (distance), +0xdc (previous), +0xec (distance^2),
       +0xfc (doppler), then 0x40 spare bytes (SO+0x9c vec3 of listeners 4..7, step 3) */
    static inline uint8_t* Ext(uint8_t* so) { uint8_t* p = *(uint8_t**)(so + 0x150); return p ? p + kSoPool : nullptr; }
    /* inline hook placed on the access right after `add xB, xS, xI, lsl #2`: index i = (xB - xS) / 4; for i in 4..7 the base
       is moved into the extension so that [xB, #0xcc + k*0x10] = ext[k][i-4]. With the game's clamps at #4 i is always < 4. */
    static inline void Redirect(exl::hook::InlineCtx* c, int b, int s) {
        intptr_t i = ((intptr_t)c->X[b] - (intptr_t)c->X[s]) >> 2;
        if (i < 4 || i > 7) return;
        uint8_t* e = Ext((uint8_t*)c->X[s]);
        if (!e) { c->X[b] = c->X[s]; return; }           /* no extension: listener 0 like the game's clamp */
        c->X[b] = (uintptr_t)(e + (i - 4) * 4 - 0xcc);
    }
}

HOOK_DEFINE_INLINE(AudCapHook) {                         /* 0x87fb8 bl 0x73fa80(engine, cfg): x1 = engine config, +0x20 = listeners */
    static void Callback(exl::hook::InlineCtx* c) {
        uint8_t* cfg = (uint8_t*)c->X[1];
        Logging.Log("[mk8dx-8p] aud8: engine listener capacity %d -> 8", *(int32_t*)(cfg + 0x20));
        *(int32_t*)(cfg + 0x20) = 8;
    }
};
HOOK_DEFINE_TRAMPOLINE(AudListenerCtorHook) {            /* 0x75fe4 (AE+0x90): builds listeners 0..3, also builds 4..7 */
    static void Callback(uint8_t* p) {
        Orig(p);
        Orig(p + 0x500);
        Logging.Log("[mk8dx-8p] aud8: AE=%p listeners 0..7 built (size 0xb20)", p - 0x90);
    }
};
HOOK_DEFINE_INLINE(AudSoInitHook) {                      /* 0xa4f40 str x0,[x19,#0x150]: x0 = pool buffer of the SO x19 */
    static void Callback(exl::hook::InlineCtx* c) {
        if (!c->X[0]) return;
        float* e = (float*)((uint8_t*)c->X[0] + aud8::kSoPool);
        for (int i = 0; i < 4; i++) { e[i] = 10000.0f; e[4 + i] = 10000.0f; e[8 + i] = 1e8f; e[12 + i] = 0.0f; }   /* as 0xa4f6c..0xa4fa4 */
        memset(e + 16, 0, 0x40);
        if (aud8::soInit++ == 0) Logging.Log("[mk8dx-8p] aud8: first SO %p extension %p", (void*)c->X[19], e);
    }
};
HOOK_DEFINE_INLINE(AudMFillHook) {                       /* 0xaa2cc after stp x8,x8,[x19,#0xf0] (M+0xf0 = -1): same for M+0x3060 [8] */
    static void Callback(exl::hook::InlineCtx* c) { memset((uint8_t*)c->X[19] + 0x3060, 0xff, 8 * sizeof(int32_t)); }
};
#define AUD_SO_REDIRECT(name, b, s) \
    HOOK_DEFINE_INLINE(name) { static void Callback(exl::hook::InlineCtx* c) { aud8::Redirect(c, b, s); } };
AUD_SO_REDIRECT(AudSoA5ed8, 13, 19)
AUD_SO_REDIRECT(AudSoA6970, 8, 19)
AUD_SO_REDIRECT(AudSoA6b0c, 8, 19)
AUD_SO_REDIRECT(AudSoA6bb8, 8, 19)
AUD_SO_REDIRECT(AudSoA6cb0, 21, 19)
AUD_SO_REDIRECT(AudSoA6d08, 21, 19)
AUD_SO_REDIRECT(AudSoA6d68, 21, 19)
AUD_SO_REDIRECT(AudSoA6e1c, 8, 20)
AUD_SO_REDIRECT(AudSoA6e64, 8, 20)
AUD_SO_REDIRECT(AudSoA6ec8, 8, 20)
AUD_SO_REDIRECT(AudSoB6e48, 15, 19)
AUD_SO_REDIRECT(AudSoBa040, 15, 19)
#undef AUD_SO_REDIRECT

/* ---- Step 1b (Part 2 of the plan): course sound manager X and BGM manager B, layout only (still 4 listeners) ----
 * X (G+0x878, ctor 0x8db94): every per-listener [4] array moves to an [8] array behind the old object (size 0x590 -> 0xb48):
 *   0x590 u8[8] (was 0x4b0)   0x598 u8[8] (0x4b4)       0x5a8 [8] x 0x20 listener pools (0xe8)   0x6a8 u64[8] kart (0x460)
 *   0x6e8 s32[8] (0x68)       0x708 f32[8] (0xb8)       0x728 s32[8] zone (0x1e8)  0x748 s32[8] previous zone (0x1f8)
 *   0x768 f32[8] (0x208)      0x788 s32[8] (0x4a0)      0x7ac [8] x 0x14 zone/filter state (0x304)
 *   0x850 u8[20][4] zone items 4..7 (zone+0x14)   0x8a0 u8[10][4] region items 4..7 (region+0xc)
 *   0x8c8 [10] x 0x40 emitters: +0 / +0x10 / +0x20 f32[4] (E+0x17c / 0x18c / 0x19c of listeners 4..7), +0x30 u8[4] (E+0x210)
 * The old [4] fields stay allocated and become dead storage (unrolled game code still writes some of them).
 * B (G+0x880, ctor 0x7eaa4): B+0x1cc [4] x 0xc per-listener BGM zone -> B+0x1084 [8] x 0xc (size 0x1080 -> 0x10e8). */
namespace aud8 {
    static const C kX1b[] = {                            /* X: 84 indexed accesses re-based (step 13 Appendix Part 2 A1) */
    {0x94424, 0xb9406908, 0xb946e908}, {0x92680, 0xbd00b941, 0xbd070941}, {0x928e0, 0xbd40b901, 0xbd470901}, {0x9355c, 0xbd40b901, 0xbd470901},
    {0x93af8, 0xbd40b901, 0xbd470901}, {0x93d98, 0xbd40b901, 0xbd470901}, {0x94b54, 0xbd40ba60, 0xbd470a60}, {0x94b60, 0xb940ba68, 0xb9470a68},
    {0x93498, 0xf9407929, 0xf942d929}, {0x94178, 0xf9407929, 0xf942d929}, {0x93024, 0xb941e908, 0xb9472908}, {0x93038, 0xb901e948, 0xb9072948},
    {0x93650, 0xb941e929, 0xb9472929}, {0x93bec, 0xb941e92a, 0xb947292a}, {0x93040, 0xb941f92a, 0xb947492a}, {0x930d0, 0xbd420920, 0xbd476920},
    {0x93c24, 0xb9020928, 0xb9076928}, {0x928b8, 0x394c5129, 0x395ef129}, {0x92960, 0x394c552b, 0x395ef52b}, {0x92964, 0x910c212a, 0x911ec12a},
    {0x92974, 0x910c3137, 0x911ed137}, {0x92978, 0x910c4138, 0x911ee138}, {0x929a8, 0xbd430d42, 0xbd47b542}, {0x929b0, 0x910c3157, 0x911ed157},
    {0x929c8, 0xbd431142, 0xbd47b942}, {0x929d0, 0x910c4158, 0x911ee158}, {0x92f14, 0xb9430728, 0xb947af28}, {0x92f8c, 0x390c5917, 0x391ef917},
    {0x92fc8, 0x910c132b, 0x911eb32b}, {0x92fd4, 0x390c595f, 0x391ef95f}, {0x93018, 0x394c5908, 0x395ef908}, {0x93030, 0xb9430508, 0xb947ad08},
    {0x93184, 0x390c5136, 0x391ef136}, {0x93188, 0x390c5536, 0x391ef536}, {0x9318c, 0xf901853f, 0xf903d93f}, {0x93190, 0xb9031138, 0xb907b938},
    {0x93208, 0xb9030509, 0xb907ad09}, {0x93574, 0x390c5117, 0x391ef117}, {0x93584, 0x390c5517, 0x391ef517}, {0x93590, 0xbd430901, 0xbd47b101},
    {0x9359c, 0x910c2108, 0x911ec108}, {0x935ac, 0xbd430d01, 0xbd47b501}, {0x935b8, 0x910c3108, 0x911ed108}, {0x935c8, 0xbd431101, 0xbd47b901},
    {0x935d4, 0x910c4108, 0x911ee108}, {0x93664, 0x390c5917, 0x391ef917}, {0x93670, 0xb943052a, 0xb947ad2a}, {0x9367c, 0x910c1129, 0x911eb129},
    {0x93b10, 0x390c5118, 0x391ef118}, {0x93b20, 0x390c5518, 0x391ef518}, {0x93b2c, 0xbd430901, 0xbd47b101}, {0x93b38, 0x910c2108, 0x911ec108},
    {0x93b48, 0xbd430d01, 0xbd47b501}, {0x93b54, 0x910c3108, 0x911ed108}, {0x93b64, 0xbd431101, 0xbd47b901}, {0x93b70, 0x910c4108, 0x911ee108},
    {0x93c00, 0x390c5918, 0x391ef918}, {0x93c0c, 0xb943054b, 0xb947ad4b}, {0x93c18, 0x910c114a, 0x911eb14a}, {0x926f8, 0xf9023168, 0xf9035568},
    {0x92718, 0xf9423268, 0xf9435668}, {0x92738, 0xf9423268, 0xf9435668}, {0x927e8, 0xf942318c, 0xf943558c}, {0x92820, 0xf9423129, 0xf9435529},
    {0x92ab4, 0xf9423108, 0xf9435508}, {0x92f08, 0xf9423348, 0xf9435748}, {0x92f2c, 0x9111835a, 0x911aa35a}, {0x93e94, 0xf9423109, 0xf9435509},
    {0x93ea0, 0x91118119, 0x911aa119}, {0x9400c, 0xf9423108, 0xf9435508}, {0x943f4, 0xf9423108, 0xf9435508}, {0x92f70, 0xb944a12a, 0xb947892a},
    {0x92f94, 0x91128129, 0x911e2129}, {0x9369c, 0x3952c108, 0x39564108}, {0x93abc, 0x3952c108, 0x39564108}, {0x93d00, 0x3912c2e8, 0x391642e8},
    {0x93d44, 0x3952c109, 0x39564109}, {0x93d4c, 0x9112c114, 0x91164114}, {0x94018, 0x3952c289, 0x39564289}, {0x94128, 0x3952c100, 0x39564100},
    {0x93e98, 0x9112d2f7, 0x911662f7}, {0x94034, 0x9112d294, 0x91166294}, {0x940b4, 0x3952d109, 0x39566109}, {0x940bc, 0x9112d114, 0x91166114},
    };
    static const C kXPool[] = {                          /* X listener pool loops: index start/end so that the 8 pools are at 0x5a8 (A2) */
    {0x8e290, 0xaa1f03f5, 0xd28004d5}, {0x8e330, 0xf10012bf, 0xf100babf}, {0x8e898, 0xaa1f03f6, 0xd2809816}, {0x8e9c8, 0xf10202df, 0xf11702df},
    {0x95250, 0xaa1f03f9, 0xd2809819}, {0x952d0, 0xf101833f, 0xf116833f},
    };
    static const C kB1b[] = {                            /* B: 13 accesses +0x1cc -> +0x1084 (A3) */
    {0x83cc0, 0xf900e909, 0xf9084509}, {0x83d34, 0xb941d108, 0xb9508908}, {0x83d60, 0xb941d108, 0xb9508908}, {0x83da0, 0xb901cd28, 0xb9108528},
    {0x83e94, 0xb941d108, 0xb9508908}, {0x83f34, 0xb901cdcb, 0xb91085cb}, {0x83f38, 0xb941d1cd, 0xb95089cd}, {0x83f44, 0xb901d5cd, 0xb9108dcd},
    {0x83f5c, 0xb901d1d1, 0xb91089d1}, {0x841ac, 0xb901cd09, 0xb9108509}, {0x8442c, 0xb941d12a, 0xb950892a}, {0x846a0, 0xb941cd08, 0xb9508508},
    {0x84714, 0xb901cd1f, 0xb910851f},
    };
    static const C kW1b[] = {
        {0x9c320, 0x5280b200, 0x52816900},   /* mov w0,#0x590 -> #0xb48: X size */
        {0x8f104, 0xb900239f, 0xf900139f},   /* str wzr,[x28,#0x20] -> str xzr: point source item flags u8[4] -> u8[8] (+0x24 unused) */
        {0x93364, 0xb900211f, 0xf900111f},   /* str wzr,[x8,#0x20] -> str xzr: same flags, per-frame clear */
        {0x8f178, 0x2a1b03e8, 0x14000062},   /* mov w8,w27 -> b 0x8f300: skip the unrolled add to the 4 old pools (AudXPoolAddHook) */
        {0x9c370, 0x52821000, 0x52821d00},   /* mov w0,#0x1080 -> #0x10e8: B size */
        {0x83f60, 0x9107426e, 0x9140066e},   /* add x14,x19,#0x1d0 -> add x14,x19,#1,lsl #12: loop 0x83efc over the B entries */
        {0x83f6c, 0xb94001c1, 0xb94089c1},   /* ldr w1,[x14] -> [x14,#0x88]: = B+0x1088 + i*0xc (state) */
        {0x84440, 0x91074129, 0x91400529},   /* add x9,x9,#0x1d0 -> add x9,x9,#1,lsl #12 */
        {0x84444, 0xb940012a, 0xb940892a},   /* ldr w10,[x9] -> [x9,#0x88] */
        {0x84450, 0xb940012a, 0xb940892a},   /* ldr w10,[x9] -> [x9,#0x88] */
        {0x8445c, 0xb9400129, 0xb9408929},   /* ldr w9,[x9] -> [x9,#0x88] (x9 dead afterwards) */
        /* 0x84058 cmp x10,#4 (loop 0x83efc combining the entries) stays #4 in step 1: with #8 the 4P combine would also include the
           default zone's flag byte when all 4 listeners are in other zones; to analyse before step 3 (activation) */
    };
    constexpr uint32_t kXSize = 0xb48, kXNew = 0x590;
    constexpr uint32_t kXKart = 0x6a8, kXIdle = 0x6e8, kXPan = 0x708, kXZone = 0x728, kXPrev = 0x748, kXFade = 0x768, kXArea = 0x788,
                       kXState = 0x7ac, kXPools = 0x5a8, kXExtZone = 0x850, kXExtRegion = 0x8a0, kXExtE = 0x8c8;
    constexpr uint32_t kBArr = 0x1084;
    static uint8_t* curX;                                /* the live X (set by its ctor, cleared by its dtor): emitter hooks only have E */
    static int xFrames;                                  /* frames of the live X (one log line per race) */
    static bool ok1b;

    template<typename T> static inline T& F(uint8_t* p, uint32_t off) { return *reinterpret_cast<T*>(p + off); }
    /* extension of emitter E of X: E must be one of the 10 items of X's emitter pool (buffer X+0xb0, stride 0x220) */
    static inline uint8_t* ExtE(uint8_t* x, uint8_t* e) {
        if (!x || !e) return nullptr;
        uint8_t* buf = F<uint8_t*>(x, 0xb0);
        if (!buf || e < buf) return nullptr;
        uintptr_t d = (uintptr_t)(e - buf);
        if (d % 0x220 || d / 0x220 >= 10) return nullptr;
        return x + kXExtE + (d / 0x220) * 0x40;
    }
    /* flags 4..7 of a zone item (pool buffer X+0x180, 20 x 0x18) or region item (buffer X+0x1c0, 10 x 0x10) */
    static inline uint8_t* ExtItem(uint8_t* x, uint8_t* it, uint32_t bufOff, uint32_t stride, uint32_t n, uint32_t extOff) {
        if (!x || !it) return nullptr;
        uint8_t* buf = F<uint8_t*>(x, bufOff);
        if (!buf || it < buf) return nullptr;
        uintptr_t d = (uintptr_t)(it - buf);
        if (d % stride || d / stride >= n) return nullptr;
        return x + extOff + (d / stride) * 4;
    }
    /* per-listener zone/filter state of X (0x14 bytes): {s32 0, 0, 0, f32 1.0, u8 0, 0, 0} as 0x8fd1c..0x8fd2c / ctor 0x8df10.. */
    static inline void ResetState(uint8_t* x, int i) {
        uint8_t* s = x + kXState + i * 0x14;
        memset(s, 0, 0x14);
        F<float>(s, 0xc) = 1.0f;
    }
}

HOOK_DEFINE_INLINE(AudXCtorHook) {                      /* 0x8dfac ldp x29,x30 (X ctor 0x8db94 epilogue): x19 = X */
    static void Callback(exl::hook::InlineCtx* c) {
        using namespace aud8;
        uint8_t* x = (uint8_t*)c->X[19];
        memset(x + kXNew, 0, kXSize - kXNew);
        for (int i = 0; i < 8; i++) {                    /* ctor values of the old arrays (0x8def0, 0x8df00, 0x8df10..0x8df20) */
            F<int32_t>(x, kXIdle + i * 4) = 10000;
            F<int32_t>(x, kXArea + i * 4) = -1;
            ResetState(x, i);
        }
        curX = x; xFrames = 0;
        Logging.Log("[mk8dx-8p] aud8: X=%p (0xb48)", x);
    }
};
HOOK_DEFINE_INLINE(AudXDtorHook) {                      /* 0x8dfe8 mov x19,x0 (X dtor 0x8dfc8): x0 = X */
    static void Callback(exl::hook::InlineCtx* c) { if (aud8::curX == (uint8_t*)c->X[0]) aud8::curX = nullptr; }
};
HOOK_DEFINE_TRAMPOLINE(AudXZoneResetHook) {             /* 0x8e3dc(X) (from B 0x83bf4): zone/prev/fade [4] = 0, X+0x4a0 [4] = -1 */
    static void Callback(uint8_t* x) {
        using namespace aud8;
        Orig(x);
        for (int i = 0; i < 8; i++) {
            F<int32_t>(x, kXZone + i * 4) = 0; F<int32_t>(x, kXPrev + i * 4) = 0; F<int32_t>(x, kXFade + i * 4) = 0;
            F<int32_t>(x, kXArea + i * 4) = -1;
        }
    }
};
HOOK_DEFINE_TRAMPOLINE(AudXZoneHoldHook) {              /* 0x8e404(X) (from B 0x83a94 / 0x83c0c): X+0x218 = 1, prev [4] = 0 */
    static void Callback(uint8_t* x) {
        Orig(x);
        for (int i = 0; i < 8; i++) aud8::F<int32_t>(x, aud8::kXPrev + i * 4) = 0;
    }
};
HOOK_DEFINE_INLINE(AudXLoadHook) {                      /* 0x8ee08 ldr w9,[x19,#0x494] (course load 0x8ebd0, after the unrolled block
                                                           0x8ed64..0x8ee04 that clears zone/prev [4] and copies listener+0xf4 of
                                                           listeners 0..3 into X+0xb8 [4]): x19 = X. Same for 8 listeners. */
    static void Callback(exl::hook::InlineCtx* c) {
        using namespace aud8;
        uint8_t* x = (uint8_t*)c->X[19];
        uint8_t* ae = F<uint8_t*>(x, 0x450);
        bool off = F<uint8_t>(x, 0x4ba) || F<uint8_t>(x, 0x4bb);
        for (int i = 0; i < 8; i++) {
            F<int32_t>(x, kXZone + i * 4) = 0; F<int32_t>(x, kXPrev + i * 4) = 0;
            F<float>(x, kXPan + i * 4) = (off || !ae) ? 0.0f : F<float>(ae, 0x184 + i * 0x140);
        }
        int n[8], m[8];
        for (int l = 0; l < 8; l++) { n[l] = F<int32_t>(x, kXPools + l * 0x20); m[l] = F<int32_t>(x, kXPools + l * 0x20 + 4); }
        Logging.Log("[mk8dx-8p] aud8: X=%p course loaded, listener pools %d %d %d %d %d %d %d %d (cap %d %d %d %d %d %d %d %d)", x,
                    n[0], n[1], n[2], n[3], n[4], n[5], n[6], n[7], m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7]);
        (void)n; (void)m;
    }
};
HOOK_DEFINE_INLINE(AudXPoolAddHook) {                   /* 0x8f174 cmp w8,w9 (0x8efa0, per point source item x28): the original
                                                           0x8f170..0x8f2fc adds one listener item to each of the 4 pools (unrolled) and
                                                           stores the common index at item+0x1c (0x8f304). Same for the 8 pools at
                                                           X+0x5a8; 0x8f178 is patched to `b 0x8f300`, which stores w8. */
    static void Callback(exl::hook::InlineCtx* c) {
        using namespace aud8;
        uint8_t* x = (uint8_t*)c->X[19];
        uintptr_t arg = *(uintptr_t*)(c->X[29] - 0x60);   /* [sp] of 0x8efa0 (add x29,sp,#0x60): 0x7ffe60 result */
        uint32_t id = c->W[22];
        int32_t fail = (int32_t)c->W[27];                /* -1 */
        int32_t r = fail;
        int l = 0;
        for (; l < 8; l++) {
            uint8_t* p = x + kXPools + l * 0x20;         /* {s32 cnt, s32 cap, item** arr, item* free, buffer} */
            if (F<int32_t>(p, 0) >= F<int32_t>(p, 4)) break;
            uint8_t* it = F<uint8_t*>(p, 0x10);
            if (it) F<uint8_t*>(p, 0x10) = *(uint8_t**)it;
            /* the game calls 0x976e8 also with a null item (memset of address 0: crash); skipped here, the null push stays */
            if (it) mk8dx::Fn<void (*)(uint8_t*, uintptr_t, uint32_t)>(0x976e8)(it, arg, id);
            int32_t n = F<int32_t>(p, 0);
            if (n < F<int32_t>(p, 4)) { F<uint8_t**>(p, 8)[n] = it; F<int32_t>(p, 0) = n + 1; }
            if (!it) break;
        }
        if (l == 8) r = F<int32_t>(x, kXPools) - 1;
        c->X[8] = (uint32_t)r;                           /* w8 (upper half zero like the game's w writes) */
    }
};
HOOK_DEFINE_TRAMPOLINE(AudXFrameHook) {                 /* 0x8fcf8(X) (per frame, 0x923a8): idle counters / zone state / kart check [4] */
    static void Callback(uint8_t* x) {
        using namespace aud8;
        Orig(x);
        for (int i = 0; i < 8; i++) {
            F<int32_t>(x, kXIdle + i * 4)++;
            ResetState(x, i);
            uint8_t* k = F<uint8_t*>(x, kXKart + i * 8);
            if (!k) continue;
            uint8_t* o = F<uint8_t*>(k, 0x258);          /* as 0x8fd34..0x8fd48: (K+0x258)->vt+0x80(), bit 0 -> counter 0 */
            using VFn = uint32_t (*)(uint8_t*);
            if ((*reinterpret_cast<VFn**>(o))[0x80 / 8](o) & 1) F<int32_t>(x, kXIdle + i * 4) = 0;
        }
        if (x == curX && ++xFrames == 600) {
            /* the only writer of the kart array (0x926f8) is re-based: the old X+0x460 [4] must stay null (ctor value) */
            int n = F<int32_t>(x, 0x498);
            bool same = true;
            for (int i = 0; i < 4; i++) if (F<uint8_t*>(x, 0x460 + i * 8)) same = false;
            Logging.Log("[mk8dx-8p] aud8: X=%p listeners %d kart[0..7] %p %p %p %p %p %p %p %p old[0..3] %p %p %p %p (%s)", x, n,
                        F<void*>(x, kXKart), F<void*>(x, kXKart + 8), F<void*>(x, kXKart + 16), F<void*>(x, kXKart + 24),
                        F<void*>(x, kXKart + 32), F<void*>(x, kXKart + 40), F<void*>(x, kXKart + 48), F<void*>(x, kXKart + 56),
                        F<void*>(x, 0x460), F<void*>(x, 0x468), F<void*>(x, 0x470), F<void*>(x, 0x478),
                        same ? "old kart fields null: ok" : "OLD KART FIELDS WRITTEN: missed writer");
            (void)n; (void)same;
        }
        if (x == curX && (xFrames == 600 || xFrames % 3600 == 0)) LogListeners();   /* 600 = intro, then every minute of the race */
    }
};

HOOK_DEFINE_INLINE(AudXPrevHook) {                      /* 0x92790 b 0x92848 (0x925c8, after 0x92770..0x9278c copied zone [4] into
                                                           prev [4]): x19 = X. Same copy for 8. */
    static void Callback(exl::hook::InlineFloatCtx* c) {
        uint8_t* x = (uint8_t*)c->X[19];
        for (int i = 0; i < 8; i++) aud8::F<int32_t>(x, aud8::kXPrev + i * 4) = aud8::F<int32_t>(x, aud8::kXZone + i * 4);
    }
};
HOOK_DEFINE_INLINE(AudXAeMaskHook) {                    /* 0x92c48 ldrsw x9,[x0,#0x1a8] (0x92c20, after 0x92c2c..0x92c44 cleared the
                                                           region bitmask listener+0x12c of listeners 0..3): x0 = X. Listeners 4..7
                                                           (AE+0x1bc + i*0x140, AE of step 1a: 8 listeners). */
    static void Callback(exl::hook::InlineFloatCtx* c) {
        uint8_t* ae = aud8::F<uint8_t*>((uint8_t*)c->X[0], 0x450);
        if (!ae) return;
        for (int i = 4; i < 8; i++) aud8::F<uint32_t>(ae, 0x1bc + i * 0x140) = 0;
    }
};
HOOK_DEFINE_INLINE(AudXEmitClearHook) {                 /* 0x9252c mov x0,x19 (0x92388, after the per-frame clear 0x923d8..0x92528 of
                                                           E+0x17c..0x1ab / +0x210 / +0x214 of every emitter in X+0xa0 [X+0x98]; also
                                                           reached when the list is empty): x19 = X. Clears the extension of each. */
    static void Callback(exl::hook::InlineCtx* c) {
        uint8_t* x = (uint8_t*)c->X[19];
        int n = aud8::F<int32_t>(x, 0x98);
        uint8_t** arr = aud8::F<uint8_t**>(x, 0xa0);
        if (!arr) return;
        for (int k = 0; k < n && k < 10; k++) if (uint8_t* e = aud8::ExtE(x, arr[k])) memset(e, 0, 0x40);
    }
};
HOOK_DEFINE_INLINE(AudXEmitSetHook) {                   /* 0x94348 str s10,[x8,#0x17c] (0x94288(E, i, ...)): x19 = E, w20 = listener i,
                                                           x8 = E + i*4 (stores at +0x17c/+0x18c/+0x19c), x9 = E + i (strb at +0x210).
                                                           i in 4..7: both bases moved into E's extension. */
    static void Callback(exl::hook::InlineFloatCtx* c) {
        int i = (int32_t)c->W[20];
        if (i < 4 || i > 7) return;
        uint8_t* e = aud8::ExtE(aud8::curX, (uint8_t*)c->X[19]);
        if (!e) return;
        c->X[8] = (uintptr_t)(e + (i - 4) * 4 - 0x17c);
        c->X[9] = (uintptr_t)(e + 0x30 + (i - 4) - 0x210);
    }
};
namespace aud8 {
    /* 0x94378(X, E) listener loop: x20 = E, x22 = listener i, w9 = ldrb [E+0x210+i] (0x94414 / 0x94430): for i in 4..7 the flag
       comes from E's extension (the ldrb read a byte inside E, harmless) */
    static inline void EmitFlag(exl::hook::InlineCtx* c) {
        intptr_t i = (intptr_t)c->X[22];
        if (i < 4 || i > 7) return;
        if (uint8_t* e = ExtE(curX, (uint8_t*)c->X[20])) c->X[9] = e[0x30 + i - 4];
    }
    static inline void ClearExtE(uint8_t* e) { if (uint8_t* p = ExtE(curX, e)) memset(p, 0, 0x40); }
}
HOOK_DEFINE_INLINE(AudXEmitFlagAHook) {                 /* 0x94418 cbnz w9 (after ldrb w9,[x23,x22] at 0x94414) */
    static void Callback(exl::hook::InlineFloatCtx* c) { aud8::EmitFlag(c); }
};
HOOK_DEFINE_INLINE(AudXEmitFlagBHook) {                 /* 0x94434 cbz w9 (after ldrb w9,[x23,x22] at 0x94430) */
    static void Callback(exl::hook::InlineFloatCtx* c) { aud8::EmitFlag(c); }
};
HOOK_DEFINE_INLINE(AudXEmitGetHook) {                   /* 0x94448 ldur s0,[x9,#-0x94] (0x94378): x9 = E+0x210 + i*4, loads at -0x94 /
                                                           -0x84 / -0x74 = E+0x17c / 0x18c / 0x19c + i*4 (0x94448..0x9445c). i in 4..7:
                                                           x9 moved so that the same offsets read E's extension. */
    static void Callback(exl::hook::InlineFloatCtx* c) {
        intptr_t i = (intptr_t)c->X[22];
        if (i < 4 || i > 7) return;
        if (uint8_t* e = aud8::ExtE(aud8::curX, (uint8_t*)c->X[20])) c->X[9] = (uintptr_t)(e + (i - 4) * 4 + 0x94);
    }
};
HOOK_DEFINE_INLINE(AudXEmitStopHook) {                  /* 0x946ec b.lt (0x94378, after the clear 0x946c8..0x946e8 of E's
                                                           per-listener data): x20 = E */
    static void Callback(exl::hook::InlineFloatCtx* c) { aud8::ClearExtE((uint8_t*)c->X[20]); }
};
HOOK_DEFINE_INLINE(AudXEmitInitHook) {                  /* 0x95ca8 bl 0x7400c (E init 0x95a80, after the clear 0x95c88..0x95ca4; v0 is
                                                           an argument of the bl: float context): x19 = E */
    static void Callback(exl::hook::InlineFloatCtx* c) { aud8::ClearExtE((uint8_t*)c->X[19]); }
};
HOOK_DEFINE_INLINE(AudXZoneSetHook) {                   /* 0x93ab4 strb w24,[x8,#0x14] (0x936ec): x19 = X, x20 = listener i,
                                                           x8 = zone item + i. i in 4..7: the flag goes to the zone's extension. */
    static void Callback(exl::hook::InlineFloatCtx* c) {
        intptr_t i = (intptr_t)c->X[20];
        if (i < 4 || i > 7) return;
        uint8_t* z = (uint8_t*)(c->X[8] - c->X[20]);
        if (uint8_t* e = aud8::ExtItem((uint8_t*)c->X[19], z, 0x180, 0x18, 20, aud8::kXExtZone)) c->X[8] = (uintptr_t)(e + (i - 4) - 0x14);
    }
};
HOOK_DEFINE_INLINE(AudXZoneClearHook) {                 /* 0x939f8 str wzr,[x8,#0x14] (0x936ec): x19 = X, x8 = zone item: flags 0..3 = 0 */
    static void Callback(exl::hook::InlineFloatCtx* c) {
        if (uint8_t* e = aud8::ExtItem((uint8_t*)c->X[19], (uint8_t*)c->X[8], 0x180, 0x18, 20, aud8::kXExtZone)) memset(e, 0, 4);
    }
};
HOOK_DEFINE_INLINE(AudXRegionSetHook) {                 /* 0x92e2c strb w11,[x13,#0xc] (0x92c20): x0 = X, x16 = region item, x12 = listener
                                                           i, x13 = region + i. i in 4..7: the flag goes to the region's extension. */
    static void Callback(exl::hook::InlineFloatCtx* c) {
        intptr_t i = (intptr_t)c->X[12];
        if (i < 4 || i > 7) return;
        if (uint8_t* e = aud8::ExtItem((uint8_t*)c->X[0], (uint8_t*)c->X[16], 0x1c0, 0x10, 10, aud8::kXExtRegion))
            c->X[13] = (uintptr_t)(e + (i - 4) - 0xc);
    }
};
HOOK_DEFINE_INLINE(AudXRegionClearHook) {               /* 0x92c7c str wzr,[x12,#0xc] (0x92c20): x0 = X, x12 = region item: flags 0..3 = 0 */
    static void Callback(exl::hook::InlineFloatCtx* c) {
        if (uint8_t* e = aud8::ExtItem((uint8_t*)c->X[0], (uint8_t*)c->X[12], 0x1c0, 0x10, 10, aud8::kXExtRegion)) memset(e, 0, 4);
    }
};
HOOK_DEFINE_INLINE(AudBCtorHook) {                      /* 0x7eb10 bl 0x875fc (B ctor 0x7eaa4, after 0x7eadc..0x7eb0c set B+0x1cc [4] x 0xc
                                                           to -1): x28 = B. Same for B+0x1084 [8] x 0xc. */
    static void Callback(exl::hook::InlineCtx* c) {
        uint8_t* b = (uint8_t*)c->X[28];
        memset(b + aud8::kBArr, 0xff, 8 * 0xc);
        aud8::curB = b;
        Logging.Log("[mk8dx-8p] aud8: B=%p (0x10e8)", b);
    }
};
HOOK_DEFINE_INLINE(AudBResetHook) {                     /* 0x7fbe8 ldr x8,[x8,#0xd98] (B reset 0x7fb98, after 0x7fbb4..0x7fbe4 set the
                                                           4 entries to {-1, B+0x230, -1}): x19 = B, w9 = [B+0x230]. Same for 8. */
    static void Callback(exl::hook::InlineCtx* c) {
        uint8_t* b = (uint8_t*)c->X[19];
        for (int i = 0; i < 8; i++) {
            uint8_t* e = b + aud8::kBArr + i * 0xc;
            aud8::F<int32_t>(e, 0) = -1; aud8::F<int32_t>(e, 4) = (int32_t)c->W[9]; aud8::F<int32_t>(e, 8) = -1;
        }
    }
};

namespace aud8 {
    /* step 1b: all or nothing, only after step 1a (H-AE writes listeners 4..7 of the 8-listener AE) */
    static void Install1b(uintptr_t base) {
        static const struct { uint32_t off, word; } kSite[] = {
            /* hook sites */
            {0x8dfac, 0xa9457bfd}, {0x8dfe8, 0xaa0003f3}, {0x8e3dc, 0x12800008}, {0x8e404, 0x320003e8}, {0x8ee08, 0xb9449669},
            {0x8f174, 0x6b09011f}, {0x8fcf8, 0xa9be4ff4}, {0x92790, 0x1400002e}, {0x92c48, 0xb981a809}, {0x9252c, 0xaa1303e0},
            {0x94348, 0xbd017d0a}, {0x94418, 0x35000109}, {0x94434, 0x34000469}, {0x94448, 0xbc56c120}, {0x946ec, 0x54001b4b},
            {0x95ca8, 0x97ff78d9}, {0x93ab4, 0x39005118}, {0x939f8, 0xb900151f}, {0x92e2c, 0x390031ab}, {0x92c7c, 0xb9000d9f},
            {0x7eb10, 0x940022bb}, {0x7fbe8, 0xf946cd08},
            /* the instructions that set the registers the hooks use */
            {0x8f170, 0x295d2668}, {0x8f300, 0x32003ff5}, {0x8f304, 0xb9001f88}, {0x94340, 0x8b34ca68}, {0x94344, 0x8b34c269},
            {0x94414, 0x38766ae9}, {0x94430, 0x38766ae9}, {0x94444, 0x8b160ae9}, {0x93ab0, 0x8b140108}, {0x92e28, 0x8b0c020d},
            {0x92c78, 0xf940010c}, {0x939f4, 0xf94002a8}, {0x95aa0, 0xaa0003f3}, {0x7eac4, 0xaa0003fc}, {0x7fba8, 0xaa0003f3},
            {0x7fbac, 0xb9423269},
        };
        bool good = true;
        auto at = [&](uint32_t off) { return *reinterpret_cast<uint32_t*>(base + off); };
        for (const C& c : kX1b)   if (at(c.off) != c.orig) { good = false; Logging.Log("[mk8dx-8p] aud8: 1b unexpected X word at %x", c.off); }
        for (const C& c : kXPool) if (at(c.off) != c.orig) { good = false; Logging.Log("[mk8dx-8p] aud8: 1b unexpected pool word at %x", c.off); }
        for (const C& c : kB1b)   if (at(c.off) != c.orig) { good = false; Logging.Log("[mk8dx-8p] aud8: 1b unexpected B word at %x", c.off); }
        for (const C& c : kW1b)   if (at(c.off) != c.orig) { good = false; Logging.Log("[mk8dx-8p] aud8: 1b unexpected word at %x", c.off); }
        for (auto& s : kSite)     if (at(s.off) != s.word) { good = false; Logging.Log("[mk8dx-8p] aud8: 1b unexpected site word at %x", s.off); }
        if (!good) { Logging.Log("[mk8dx-8p] aud8: step 1b NOT installed"); return; }
        exl::patch::RandomAccessPatcher rp;
        for (const C& c : kX1b)   rp.Write<uint32_t>(c.off, c.repl);
        for (const C& c : kXPool) rp.Write<uint32_t>(c.off, c.repl);
        for (const C& c : kB1b)   rp.Write<uint32_t>(c.off, c.repl);
        for (const C& c : kW1b)   rp.Write<uint32_t>(c.off, c.repl);
        rp.Flush();
        AudXCtorHook::InstallAtOffset(0x8dfac);      AudXDtorHook::InstallAtOffset(0x8dfe8);
        AudXZoneResetHook::InstallAtOffset(0x8e3dc); AudXZoneHoldHook::InstallAtOffset(0x8e404);
        AudXLoadHook::InstallAtOffset(0x8ee08);      AudXPoolAddHook::InstallAtOffset(0x8f174);
        AudXFrameHook::InstallAtOffset(0x8fcf8);     AudXPrevHook::InstallAtOffset(0x92790);
        AudXAeMaskHook::InstallAtOffset(0x92c48);    AudXEmitClearHook::InstallAtOffset(0x9252c);
        AudXEmitSetHook::InstallAtOffset(0x94348);   AudXEmitFlagAHook::InstallAtOffset(0x94418);
        AudXEmitFlagBHook::InstallAtOffset(0x94434); AudXEmitGetHook::InstallAtOffset(0x94448);
        AudXEmitStopHook::InstallAtOffset(0x946ec);  AudXEmitInitHook::InstallAtOffset(0x95ca8);
        AudXZoneSetHook::InstallAtOffset(0x93ab4);   AudXZoneClearHook::InstallAtOffset(0x939f8);
        AudXRegionSetHook::InstallAtOffset(0x92e2c); AudXRegionClearHook::InstallAtOffset(0x92c7c);
        AudBCtorHook::InstallAtOffset(0x7eb10);      AudBResetHook::InstallAtOffset(0x7fbe8);
        ok1b = true;
        Logging.Log("[mk8dx-8p] aud8: step 1b installed (%d words, 22 hooks)",
                    (int)((sizeof(kX1b) + sizeof(kXPool) + sizeof(kB1b) + sizeof(kW1b)) / sizeof(C)));
    }
}

namespace aud8 {
    /* all or nothing: every word is checked before anything is written; needs the 0x3080-byte kart manager (kart8) */
    static void Install(uintptr_t base, bool kartMgr8) {
        static const struct { uint32_t off, word; } kSite[] = {
            {0x87fb8, 0x941adeb2}, {0x75fe4, 0xfc1b0fe8}, {0xa4f40, 0xf900aa60}, {0xaa2cc, 0xeb1602ff},
            {0xa5ed8, 0xbd40eda1}, {0xa6970, 0xb900ed15}, {0xa6b0c, 0xbd00ed00}, {0xa6bb8, 0xbd00ed00}, {0xa6cb0, 0xbd40eea1},
            {0xa6d08, 0xbd40eea1}, {0xa6d68, 0xaa1503f6}, {0xa6e1c, 0xbd40ed00}, {0xa6e64, 0xbd40cd00}, {0xa6ec8, 0xbd40fd00},
            {0xb6e48, 0xbd40ede1}, {0xba040, 0xbd40ede1},
            /* the add before each redirect site (index and SO registers of the hook) */
            {0xa5ed4, 0x8b0c0a6d}, {0xa696c, 0x8b080a68}, {0xa6b08, 0x8b1a0a68}, {0xa6bb4, 0x8b180a68}, {0xa6cac, 0x8b080a75},
            {0xa6d04, 0x8b080a75}, {0xa6d64, 0x8b080a75}, {0xa6e18, 0x8b080a88}, {0xa6e60, 0x8b080a88}, {0xa6ec4, 0x8b080a88},
            {0xb6e44, 0x8b0e0a6f}, {0xba03c, 0x8b0e0a6f},
        };
        if (!kartMgr8) { Logging.Log("[mk8dx-8p] aud8: kart manager not extended: audio listeners stay at 4"); return; }
        bool good = true;
        auto at = [&](uint32_t off) { return *reinterpret_cast<uint32_t*>(base + off); };
        for (const C& c : kWords) if (at(c.off) != c.orig) { good = false; Logging.Log("[mk8dx-8p] aud8: unexpected word at %x", c.off); }
        for (const C& c : kTail)  if (at(c.off) != c.orig) { good = false; Logging.Log("[mk8dx-8p] aud8: unexpected tail word at %x", c.off); }
        for (auto& s : kSite)     if (at(s.off) != s.word) { good = false; Logging.Log("[mk8dx-8p] aud8: unexpected site word at %x", s.off); }
        if (!good) { Logging.Log("[mk8dx-8p] aud8: NOT installed, audio listeners stay at 4"); return; }
        exl::patch::RandomAccessPatcher rp;
        for (const C& c : kWords) rp.Write<uint32_t>(c.off, c.repl);
        for (const C& c : kTail)  rp.Write<uint32_t>(c.off, c.repl);
        rp.Flush();
        AudCapHook::InstallAtOffset(0x87fb8); AudListenerCtorHook::InstallAtOffset(0x75fe4);
        AudSoInitHook::InstallAtOffset(0xa4f40); AudMFillHook::InstallAtOffset(0xaa2cc);
        AudSoA5ed8::InstallAtOffset(0xa5ed8); AudSoA6970::InstallAtOffset(0xa6970); AudSoA6b0c::InstallAtOffset(0xa6b0c);
        AudSoA6bb8::InstallAtOffset(0xa6bb8); AudSoA6cb0::InstallAtOffset(0xa6cb0); AudSoA6d08::InstallAtOffset(0xa6d08);
        AudSoA6d68::InstallAtOffset(0xa6d68); AudSoA6e1c::InstallAtOffset(0xa6e1c); AudSoA6e64::InstallAtOffset(0xa6e64);
        AudSoA6ec8::InstallAtOffset(0xa6ec8); AudSoB6e48::InstallAtOffset(0xb6e48); AudSoBa040::InstallAtOffset(0xba040);
        ok = true;
        Logging.Log("[mk8dx-8p] aud8: step 1a installed (%d words, %d tail words, 16 hooks)", (int)(sizeof(kWords) / sizeof(C)),
                    (int)(sizeof(kTail) / sizeof(C)));
        Install1b(base);
        Install3(base);
    }
}

/* ---- Step 3 (docs/notes/step13_audio_listeners.md "Final plan" B): activation of 8 listeners ----
 * Listener count N = number of locals (5..8) at the game's own count call (0x88570), index clamps #4 -> #8 on the [8] layouts of
 * step 1, listener 4..7 follows the cell of local i (Scene viewport i -> hud8::extraVp[i-4], camera and fovy of the cell), pan and
 * volume of 5..8 players (maintainer tables: the 4P rules of the game extended). Everything is inert while the count stays <= 4. */
namespace aud8 {
    static const C kClampWords3[] = {                    /* `cmp #4` before `csel …,xzr,lo` (AE 9, SO 15, M 2, X 21, B 11): new word = orig + 0x1000 (#8) */
        {0x76798, 0x7100129f, 0}, {0x76998, 0xf10012bf, 0}, {0x76bd8, 0x7100103f, 0}, {0x76f20, 0xf100111f, 0}, {0x77ab8, 0x710012ff, 0},
        {0x77be4, 0x710012bf, 0}, {0xbb74c, 0xf10012df, 0}, {0xbbb94, 0x7100127f, 0}, {0xbc14c, 0x710012bf, 0},
        {0xa5ecc, 0xf100115f, 0}, {0xa6964, 0xf10012df, 0}, {0xa6984, 0xf10012df, 0}, {0xa6aac, 0xf10012df, 0}, {0xa6b58, 0xf10012bf, 0},
        {0xa6ca4, 0xf100129f, 0}, {0xa6cfc, 0xf100129f, 0}, {0xa6d5c, 0xf100129f, 0}, {0xa6e0c, 0x7100127f, 0}, {0xa6e54, 0x7100127f, 0},
        {0xa6eb8, 0x7100127f, 0}, {0xa7080, 0xf100129f, 0}, {0xb6e3c, 0xf100119f, 0}, {0xb9fe4, 0xf100119f, 0}, {0xba034, 0xf100119f, 0},
        {0xaa06c, 0x7100103f, 0}, {0xaa350, 0x7100101f, 0},
        {0x92660, 0xf100113f, 0}, {0x92670, 0xf100113f, 0}, {0x926e0, 0xf100113f, 0}, {0x927dc, 0xf100113f, 0}, {0x92814, 0x7100111f, 0},
        {0x928ac, 0xf100129f, 0}, {0x92954, 0xf100129f, 0}, {0x92aa8, 0xf100129f, 0}, {0x92c94, 0xf100119f, 0}, {0x92ebc, 0x7100113f, 0},
        {0x92efc, 0xf100129f, 0}, {0x9300c, 0xf100129f, 0}, {0x93178, 0xf100129f, 0}, {0x93214, 0xf100129f, 0}, {0x9368c, 0xf10012df, 0},
        {0x93c30, 0xf100129f, 0}, {0x93cec, 0x7100129f, 0}, {0x93d38, 0x7100129f, 0}, {0x94168, 0x7100129f, 0}, {0x943e8, 0xf10012df, 0},
        {0x94ab4, 0x710012bf, 0},
        {0x83cac, 0x7100105f, 0}, {0x83d24, 0x7100105f, 0}, {0x83d50, 0x7100105f, 0}, {0x83d8c, 0x7100105f, 0}, {0x83e84, 0x7100127f, 0},
        {0x83f1c, 0x7100111f, 0}, {0x8417c, 0x7100111f, 0}, {0x84198, 0x7100111f, 0}, {0x8441c, 0xf10012bf, 0}, {0x84690, 0x7100105f, 0},
        {0x84704, 0x7100111f, 0},
    };
    static const C kMadd3[] = {                          /* A1: 0x76dfc AE index Rn x25 (clamped) -> x24 (unclamped): word - 0x20 */
        {0x77188, 0x9b14572a, 0}, {0x77244, 0x9b14573a, 0}, {0x77260, 0x9b145728, 0}, {0x772c4, 0x9b145728, 0}, {0x772d8, 0x9b145728, 0},
        {0x77314, 0x9b145728, 0}, {0x77340, 0x9b145728, 0}, {0x77370, 0x9b085728, 0}, {0x77390, 0x9b145728, 0}, {0x773c4, 0x9b145728, 0},
        {0x773e4, 0x9b145728, 0}, {0x773fc, 0x9b145729, 0}, {0x77418, 0x9b14573c, 0}, {0x7743c, 0x9b145737, 0}, {0x77530, 0x9b145728, 0},
        {0x77580, 0x9b145728, 0}, {0x775b8, 0x9b145728, 0}, {0x775ec, 0x9b175734, 0}, {0x77648, 0x9b175734, 0}, {0x77698, 0x9b175736, 0},
        {0x7779c, 0x9b145728, 0},
    };
    static const C kBound3[] = {
        {0x7590c, 0x71000e9f, 0x71001e9f},   /* cmp w20,#3 -> #7: 0x758ec resets / unlinks listeners 4..7 too (R1) */
        {0x77d6c, 0x71000c3f, 0x71001c3f},   /* cmp w1,#3 -> #7: listener+0x130 update for 4..7 (R4) */
        {0x84284, 0x71000d1f, 0x71001d1f},   /* cmp w8,#3 -> #7: B 0x8423c for 1..8 listener karts */
        {0x84058, 0xf100115f, 0xf100215f},   /* cmp x10,#4 -> #8: BGM zone combine over 8 entries */
    };
    static bool ok3;
    static int countLog, panLog[9][8], pan2dLog, kartLog[8], poseLog[8], vecLog;

    /* pan / volume of 5..8 players. cols = 3 (5-6) or 4 (7-8), cell i: column i % cols, row i / cols */
    static inline int Cols(int n) { return n <= 6 ? 3 : 4; }
    static float OwnPan(int n, int i) {                  /* +0xec: column-major order spread over -0.75..0.75 (4P rule of the game) */
        int c = Cols(n), k = 0;
        for (int j = 0; j < n; j++) {
            int cj = j % c, rj = j / c, ci = i % c, ri = i / c;
            if (cj < ci || (cj == ci && rj < ri)) k++;
        }
        return -0.75f + 1.5f * k / (n - 1);
    }
    static float Offset(int n, int i) { int c = Cols(n); return -0.75f + 1.5f * (i % c) / (c - 1); }   /* +0xf4: centre of the column */
    static float Offset2(int n, int i) { return i / Cols(n) ? Offset(n, i) / 3.0f : Offset(n, i); }    /* +0xe4: bottom row / 3 (4P table) */
    static float Volume(int n) { return 0.75f - 0.05f * (n - 5); }                                   /* +0xf0: 0.75 / 0.70 / 0.65 / 0.60 */

    /* AE of the running audio system, with the null checks the game's callers do not need (0x7586c is also called by menus) */
    static uint8_t* LiveAE() {
        if (!mk8dx::Fn<uint8_t* (*)()>(0x7e73d8)()) return nullptr;
        uint8_t* sys = mk8dx::Fn<uint8_t* (*)()>(0x875fc)();
        if (!sys || !*(uint8_t**)(sys + 0x2d8)) return nullptr;
        return mk8dx::Fn<uint8_t* (*)(uint8_t*)>(0x88580)(sys);
    }
}
HOOK_DEFINE_INLINE(AudCount8Hook) {                     /* H1 0x88570 bl 0x768f0(AE, count): the game's rule raceMgr+0x178 == 3 ? 3 : 4 */
    static void Callback(exl::hook::InlineCtx* c) {
        uint8_t* rm = race8::RaceMgr();
        int r = rm ? *(int32_t*)(rm + 0x178) : -1, w = (int)c->W[1];
        if (w == 4 && view8::split && rlm::sceneType == 3 && r >= 5 && r <= 8 && r == view8::nLocal) c->W[1] = r;
        if (aud8::countLog < 32) { aud8::countLog++; Logging.Log("[mk8dx-8p] aud8: listener count %d -> %d (split %d nLocal %d race+0x178 %d scene %d)", w,
                                                             (int)c->W[1], view8::split, view8::nLocal, r, rlm::sceneType); }
    }
};
HOOK_DEFINE_INLINE(AudVp8Hook) {                        /* H2 0x772c0 cbz w8 (0x76dfc): x24 = listener i, x27 = clamp5(i) index into the Scene
                                                           viewports at [x29-0xd0] (sp+0x30, read at 0x77190 / 0x772f8): cell i -> extraVp[i-4] */
    static void Callback(exl::hook::InlineFloatCtx* c) {
        int64_t i = (int64_t)c->X[24];
        if (!view8::split || i < 4 || i >= 8) return;
        c->X[27] = (uint64_t)(i - 4);
        *(uintptr_t*)(c->X[29] - 0xd0) = (uintptr_t)hud8::extraVp - 0x38;
    }
};
HOOK_DEFINE_INLINE(AudFovy8Hook) {                      /* H3 0x772a4 ldr x8,[x0] (0x76dfc): x0 = projection [dir+0x68][clamp4 i], vt+0x30 = fovy */
    static void Callback(exl::hook::InlineFloatCtx* c) {
        int64_t i = (int64_t)c->X[24];
        if (!view8::split || !proto::active || i < 4 || i >= 8) return;
        uint8_t* p = proto::proj[i - 4];
        if (p && c->X[0] && *(void**)p == *(void**)c->X[0]) c->X[0] = (uintptr_t)p;
    }
};
HOOK_DEFINE_TRAMPOLINE(AudPose8Hook) {                  /* H4 0xc97e8(dir, i, mtx, pos, at, f) (only caller 0x77598): listener pose from the
                                                           director camera i (clamp4); i >= 4: the cell's camera (proto::cam, view matrix at +8,
                                                           eye +0x38, at +0x44), same outputs as the game: at = eye, pos = eye + (at-eye)*f,
                                                           mtx rows = view rows with translation -(R·pos) */
    static void Callback(uint8_t* dir, int32_t i, float* mtx, float* pos, float* at, float f) {
        if (!(aud8::ok3 && view8::split && proto::active && i >= 4 && i < view8::nLocal && i < 8)) { Orig(dir, i, mtx, pos, at, f); return; }
        uint8_t* cam = proto::cam[i - 4];
        uint8_t** cams = dir ? *(uint8_t***)(dir + 0x60) : nullptr;
        uint8_t* ref = cams ? cams[0] : nullptr;
        if (!cam || (ref && *(void**)ref != *(void**)cam)) { Orig(dir, i, mtx, pos, at, f); return; }
        const float* E = (const float*)(cam + 0x38); const float* A = (const float*)(cam + 0x44); const float* R = (const float*)(cam + 8);
        float p[3] = { E[0] + (A[0] - E[0]) * f, E[1] + (A[1] - E[1]) * f, E[2] + (A[2] - E[2]) * f };
        if (at) { at[0] = E[0]; at[1] = E[1]; at[2] = E[2]; }
        if (pos) { pos[0] = p[0]; pos[1] = p[1]; pos[2] = p[2]; }
        if (mtx) for (int k = 0; k < 3; k++) {
            const float* r = R + 4 * k;
            mtx[4 * k] = r[0]; mtx[4 * k + 1] = r[1]; mtx[4 * k + 2] = r[2];
            mtx[4 * k + 3] = -(r[0] * p[0] + r[1] * p[1] + r[2] * p[2]);
        }
        if (aud8::poseLog[i] < 3) { aud8::poseLog[i]++; Logging.Log("[mk8dx-8p] aud8: L%d pose from cell cam %p eye %.0f,%.0f,%.0f f %.2f", i, cam, E[0], E[1], E[2], f); }
    }
};
namespace aud8 {
    static int KartListener(uint8_t* ae, int r, int kart) {    /* R6: fallback over the cells 5..8 of the locals (j < nLocal - 4) */
        if (r >= 0 || !view8::split) return r;
        for (int j = 0; j < view8::nLocal - 4 && j < 4; j++)
            if ((hud8::extraVp[j].active | 2) == 3 && hud8::extraVp[j].kart == kart) {
                if (kartLog[4 + j] < 1) { kartLog[4 + j]++; Logging.Log("[mk8dx-8p] aud8: kart %d -> listener %d (extraVp %d)", kart, 4 + j, j); }
                return 4 + j;
            }
        (void)ae; return -1;
    }
}
HOOK_DEFINE_TRAMPOLINE(AudKartL8Hook) {                 /* H5 0x76bf0(ae, kart) -> listener index over Scene vp 0..3 (only caller 0xaa328,
                                                           which rejects r >= AE+0x6c) */
    static int32_t Callback(uint8_t* ae, int32_t kart) { return aud8::KartListener(ae, Orig(ae, kart), kart); }
};
HOOK_DEFINE_TRAMPOLINE(AudKartFade8Hook) {              /* H6 0x76cd4(ae, kart, v) (only caller 0xa09f0): the same unrolled lookup as 0x76bf0, then
                                                           listener+0x13b = 1 and the listener+0x60 filter fade (0x76dc0..0x76de8) */
    static void Callback(uint8_t* ae, int32_t kart, int32_t v) {
        int l = view8::split ? mk8dx::Fn<int32_t (*)(uint8_t*, int32_t)>(0x76bf0)(ae, kart) : -1;   /* 0x76bf0 = Orig + H5 fallback */
        if (l >= 4 && l < *(int32_t*)(ae + 0x6c)) {
            ae[0x1cb + l * 0x140] = 1;
            mk8dx::Fn<void (*)(uint8_t*, int32_t, float)>(0x7400c)(ae + 0xf0 + l * 0x140, v, 0.0f);
            return;
        }
        Orig(ae, kart, v);
    }
};
HOOK_DEFINE_TRAMPOLINE(AudPanVol8Hook) {                /* H7 0x758ec(listener, i, n): pan / volume fields for n listeners */
    static void Callback(uint8_t* L, int32_t i, int32_t n) {
        Orig(L, i, n);
        if (n < 5 || n > 8 || i < 0 || i >= n) return;
        float off = aud8::Offset(n, i);
        *(float*)(L + 0xec) = aud8::OwnPan(n, i);
        *(float*)(L + 0xf0) = aud8::Volume(n);
        *(float*)(L + 0xf4) = off;
        *(float*)(L + 0xf8) = 0.5f;                       /* width: the game's value in every mode */
        *(float*)(L + 0xe4) = aud8::Offset2(n, i);        /* voices with an owner sound object (0xbb878) */
        *(float*)(L + 0xe8) = 0.5f;
        if (!aud8::panLog[n][i]) { aud8::panLog[n][i] = 1; Logging.Log("[mk8dx-8p] aud8: L%d n=%d pan %.3f vol %.2f off %.3f off2 %.3f width %.2f", i, n,
                                                                      *(float*)(L + 0xec), *(float*)(L + 0xf0), off, *(float*)(L + 0xe4), 0.5f); }
    }
};
HOOK_DEFINE_TRAMPOLINE(AudPan2D8Hook) {                 /* H8 0x7586c(i, n) -> own pan of 2D player sounds; the game returns 0 for n >= 5 */
    static float Callback(int32_t i, int32_t n) {
        float r = 0; bool mine = false;
        if (n >= 5 && n <= 8 && i >= 0 && i < n) {
            uint8_t* ae = aud8::LiveAE();
            if (ae && *(int32_t*)(ae + 0x6c) == n) { r = aud8::OwnPan(n, i); mine = true; }
        }
        if (!mine) r = Orig(i, n);
        if (view8::split && aud8::pan2dLog < 8) {
            aud8::pan2dLog++;
            Logging.Log("[mk8dx-8p] aud8: 2D pan i=%d n=%d -> %.3f%s", i, n, r, mine ? "" : " (game)");
        }
        return r;
    }
};
HOOK_DEFINE_INLINE(AudSoVec8Hook) {                     /* H9 0xa7090 ldp s3,s4,[x9,#0x90] (0xa7008): x20 = listener i, x8 = SO + i*0xc
                                                           (stores at +0x9c..+0xa4): entries 4..7 into the SO extension spare 0x40..0x6f */
    static void Callback(exl::hook::InlineFloatCtx* c) {
        int64_t i = (int64_t)c->X[20];
        if (i < 4 || i > 7) return;
        uint8_t* e = aud8::Ext((uint8_t*)c->X[19]);
        c->X[8] = e ? (uintptr_t)(e + 0x40 + (i - 4) * 0xc - 0x9c) : c->X[19];
        if (aud8::vecLog < 1) { aud8::vecLog++; Logging.Log("[mk8dx-8p] aud8: SO %p vec3 L%d -> ext", (void*)c->X[19], (int)i); }
    }
};
namespace aud8 {
    static void Install3(uintptr_t base) {
        static const struct { uint32_t off, word; } kSite[] = {
            {0x88570, 0x97ffb8e0}, {0x772c0, 0x34000088}, {0x772a4, 0xf9400008}, {0xc97e8, 0x93407c2b}, {0x76bf0, 0xf81e0ff3},
            {0x76cd4, 0xf81d0ff5}, {0x758ec, 0x6dbc23e9}, {0x7586c, 0x1e2703e0}, {0xa7090, 0x2d521123},
            /* neighbours: the registers the hooks rely on */
            {0x8856c, 0x321e03e1}, {0x76e28, 0x910403fd}, {0x770ec, 0xf9001bf3}, {0x772b8, 0xf100171f}, {0x772bc, 0x9a9f331b},
            {0x772a0, 0xf8797900}, {0xc97ec, 0x7100103f}, {0x77598, 0x94014894}, {0xa7088, 0x9b152509}, {0xa708c, 0x9b164d08},
            {0x75870, 0x71000c1f},
        };
        if (!ok || !ok1b) { Logging.Log("[mk8dx-8p] aud8: step 3 NOT installed (step 1 missing)"); return; }
        static_assert(sizeof(kClampWords3) / sizeof(C) == 58 && sizeof(kMadd3) / sizeof(C) == 21, "step 3 word lists");
        auto at = [&](uint32_t off) { return *reinterpret_cast<uint32_t*>(base + off); };
        uint32_t bad = 0;
        for (const C& c : kClampWords3) if (!bad && at(c.off) != c.orig) bad = c.off;
        for (const C& c : kMadd3)       if (!bad && at(c.off) != c.orig) bad = c.off;
        for (const C& c : kBound3)      if (!bad && at(c.off) != c.orig) bad = c.off;
        for (auto& s : kSite)           if (!bad && at(s.off) != s.word) bad = s.off;
        if (bad) { Logging.Log("[mk8dx-8p] aud8: step 3 NOT installed (unexpected word at %x)", bad); return; }
        exl::patch::RandomAccessPatcher rp;
        for (const C& c : kClampWords3) rp.Write<uint32_t>(c.off, c.orig + 0x1000);
        for (const C& c : kMadd3)       rp.Write<uint32_t>(c.off, c.orig - 0x20);
        for (const C& c : kBound3)      rp.Write<uint32_t>(c.off, c.repl);
        rp.Flush();
        AudCount8Hook::InstallAtOffset(0x88570); AudVp8Hook::InstallAtOffset(0x772c0); AudFovy8Hook::InstallAtOffset(0x772a4);
        AudPose8Hook::InstallAtOffset(0xc97e8); AudKartL8Hook::InstallAtOffset(0x76bf0); AudKartFade8Hook::InstallAtOffset(0x76cd4);
        AudPanVol8Hook::InstallAtOffset(0x758ec); AudPan2D8Hook::InstallAtOffset(0x7586c); AudSoVec8Hook::InstallAtOffset(0xa7090);
        ok3 = true;
        Logging.Log("[mk8dx-8p] aud8: step 3 installed (%d words, 9 hooks)",
                    (int)((sizeof(kClampWords3) + sizeof(kMadd3) + sizeof(kBound3)) / sizeof(C)));
    }
}
namespace aud8 {
    /* frame 600 of each X: listener count and the link of every listener (AE+0x90 + i*0x140: +0x50 K, kart at AE+0x170 + i*0x140) */
    static void LogListeners() {
        uint8_t* ae = LiveAE();
        if (!ae) return;
        int n = *(int32_t*)(ae + 0x6c);
        Logging.Log("[mk8dx-8p] aud8: AE=%p listeners %d (split %d nLocal %d) B+0x230 %d B+0x210 %d", ae, n, view8::split, view8::nLocal,
                    curB ? *(int32_t*)(curB + 0x230) : -9, curB ? *(int32_t*)(curB + 0x210) : -9);
        for (int i = 0; i < n && i < 8; i++) {
            uint8_t* k = *(uint8_t**)(ae + 0xe0 + i * 0x140);
            Logging.Log("[mk8dx-8p] aud8: L%d kart %d K %p K+0x1628 %d K+0x1641 %d K+0x162c %d kartOf %d pan %.3f vol %.2f", i,
                        *(int32_t*)(ae + 0x170 + i * 0x140), k, k ? *(int32_t*)(k + 0x1628) : -9, k ? k[0x1641] : -9,
                        k ? *(int32_t*)(k + 0x162c) : -9, view8::kartOf[i], *(float*)(ae + 0x90 + i * 0x140 + 0xec),
                        *(float*)(ae + 0x90 + i * 0x140 + 0xf0));
        }
    }
}
