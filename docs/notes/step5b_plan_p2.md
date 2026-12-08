# Step 5b – step 2: CharaList pages for slots 4..7, link +0x660 and queues +0x928 at 8 (static plan)

Date: 3 Nov 2026. Base: `../img/main.bin` (offset = address), `../img/main.ann.asm`. `src/` not modified, no build.
Data: `step5b_data (unpublished data)/p2_verify.py` (generates and verifies all the words, disassembling orig/new with llvm-objdump),
`p2_table.txt` (output), `p2_sites.txt` (sites, LR, registrations). Runtime data from the coordinator: dump of `0x8bcc5c()`
on entering the selection, before and after an 8-player race.
Labels: [VERIFIED] = read in main.bin/main.ann.asm (address) or in the runtime dump; [HYPOTHESIS] = to be confirmed in Eden.

## 0. Summary
- **The "CharaWin" 0x28..0x2b are the `CharaList0..3` pages** (img/pages.txt), that is the per-player window with the list
  of the variants of the chosen character (colours of Yoshi/Shy Guy/Birdo/Inkling, Link variants, etc.). They open
  when a player confirms a character that has variants: vt92 0x4bbd18 puts the slot in state 5 (0x4bc028), computes the window type
  from the character (jump table 0x4bc0a4) and, if the type is not 0, writes `CharaList(slot)+0x2a0 = type`,
  `+0x2d1 = 0` (0x4bc624/0x4bc628) and follows the link `this+0x660+slot*0x28` (0x4bc640 → 0x8ba5fc) [VERIFIED].
- **Without the page a slot ≥ 4 cannot confirm**: after the confirmation (state ≥ 5) vt86 reads `CharaList(0x28+i)+0x120`
  (0x4ba874 → 0x4ba888 → **0x4ba8d8 `ldr w8,[x8,#0x120]` with x8 = NULL** if the cast fails). The same scheme (cast → NULL →
  deref without check) is in **17 of the 18 sites** [VERIFIED, `p2_sites.txt`]. The alternative (2), that is no pages and null-safe
  branches, requires 17 protections and removes the variant choice for players 5-8. **Decision: alternative (1)**, with 4 real
  CharaList pages.
- The sites that compute `0x28+i` are **18, not 17**: 0x4baea0 (vt87) reuses `w27 = 0x28+i` for a second call to 0x8bf0ec
  [VERIFIED]. The LRs are listed in §2.2.
- Ids: **0x01, 0x02, 0x5e, 0x64**. They are free in all cases (runtime dump before and after a race), no static registration
  and no open or get with a constant (scanner on 0x8bf0ec/0x8b21dc/0x8b258c/0x8b21cc/0x8b2314/0x8b3cb0) [VERIFIED].
  **0x87 is excluded**: the number of pages is 0x87 (0x8bcc78), so 0x87 falls on PageMgr entry 0 (0x8bd0c8/0x8bd0e8)
  [VERIFIED the code; strong HYPOTHESIS that 0x725f30 uses exactly this table].
- Relocation to the tail: object **0xa68 → 0xce8**. Layout: `+0xa68 link[8]` (8×0x28), `+0xba8 queue[8]` (8×0x28).
  **39 words** (5 link + 34 queue) + 3 factories (orig = word of step 1). All immediates are encodable:
  `add` imm12 ≤ 0xbb8, `ldr/str w` 0xbb8/4 = 0x2ee, `ldr x` 0xba8/8 = 0x175. No inline hook is needed for the accesses
  [VERIFIED, `p2_table.txt`].
- Hooks: trampoline 0x40476c (registration of the 4 pages), trampoline 0x8bf0ec (remapping by LR), inline 0x4b28d8 (slot
  +0x1e8 of the new pages), inline 0x4b7a98 (id of links 4..7), extension of `CharaSelBaseCtorHook` 0x4bc844 (construction of the
  links and queues in the tail).
- **Clamp (7): none in step 2, all in step 4.** With +0x8c0 = 4 and the clamps at 4 step 2 is inert in behaviour,
  both in 1-4P and in two-turn 5-8P: pages 4..7 exist but no site produces 0x2c..0x2f.

## 1. The CharaList pages (0x28..0x2b): what they are and what depends on the index

### 1.1 Structure [VERIFIED]
| what | where | notes |
|---|---|---|
| registration | 0x40476c (vtable of the menu scene, 0x1265f10), 0x404d50/0x404da0/0x404de8/0x404e30 | factory = GOT 0x1307b38 (0x40918c), owner = scene (x19), `0x8b3cb0(scene, &id, w20)` with **w20 = 0xa** (only write of w20 in the function: 0x404798) |
| factory | 0x40918c `mov w0,#0x310; bl 0x5fa960; bl 0x4b27c4` | does not depend on the id |
| ctor | 0x4b27c4: page base 0x8ba39c, vtable GOT 0x1309328 → 0x1278048, `+0x1e8 = 0`, two strings (+0x1f0, +0x248), return link +0x2a8 (0x8b18cc), +0x2a0 = 0, scanner +0x2e0 | does not depend on the id |
| onCreate (vt75) | 0x4b28a4: **`+0x1e8 = [+0xe8] − 0x28` (0x4b28c0..0x4b28d8)**, part layout 0x398 B (0x5902d0, empty name 0xed6b28 → +0x1d0), button `L_ChangeBtn_00` 0x190 B (+0x1e0), **`0x43ce4c(btn, slot)`**, +0x300 = 4, +0x118 = 7 | the index comes from the id |
| onEnter (vt77) | 0x4b29e0: +0x1d8 = source page (0x8ba570 + cast), **input mask +0x1a8 with only the slot bit, unrolled if 0..3** (0x4b2ab8-0x4b2b6c), focus +0x190 \|= 1<<slot | slot ≥ 4: no input bit |
| other vt | 82 0x4b5018, 83 0x4b5610, 85 0x4b2b70, 86 0x4b3014, 88 0x4b533c, 92 0x4b31fc, 93 0x4b3160 | use +0x1e8 in 73 points (0x4b2998..0x4b5628) |

Uses of `+0x1e8` (slot) inside the page [VERIFIED]:
- `0x43ce4c(btn, slot)` (0x4b29a4) sets the button colour frame = slot+1 (0x43ce84..0x43ce90) and the player bits
  +0x88 only for 0..3. With slot 4..7 the frame is 5..8, while the P5..P8 colours are frames 7..10 (step 7). It is **cosmetic**
  [HYPOTHESIS on the visual result].
- UI pad `0x8bf158(slot)`, per-player config `cfg+0x1fb4..+0x2074[clamp4(slot)]` (0x4b394c..0x4b3ffc): steps 3 and 6.
- Parent page: `0x4b4f08(parent, slot, value)` (queue, 0x4b4018), `0x4b43b4(parent, slot, …)` (13 calls), 0x4b53c8 (queue).
- Only use of `[+0xe8]` besides onCreate: 0x4b23f8 → `0x8b258c(&id)` (the page uses its own id: with a new id it is correct).

**Two slots on a single page**: the state (+0x2a0 type, +0x2d0/+0x2d1, +0x120 page state), the input mask, the parent +0x1d8
and the strings are per page. Two players sharing a CharaList would overwrite type and variants, and the second
opening (`0x8ba5fc` on an already open page) would not open a second window [VERIFIED the per-page state; HYPOTHESIS
on the effect of the double opening]. So one page per slot is needed.

### 1.2 When it opens and what happens for slots ≥ 4 [VERIFIED]
- vt92 0x4bbd18 (event on the icon; slot = ev+0x2c from the selector, so today < 4): state 5 (0x4bc028); window type from
  0x4bc0a4 (character 4..0x34); type 0 = no window (0x4bc594 `cbz`); otherwise 0x4bc59c → CharaList(slot), +0x2a0 = type,
  +0x2d1 = 0, link +0x660+slot*0x28 → `0x8ba5fc`. The link writes the source into link+8 and calls `link->vt[2]` (0x8ba5fc..0x8ba610).
- vt86 0x4ba77c, for each i < +0x8c0 with state ≥ 5: reads `CharaList(i)+0x120` (0x4ba8d8). If it is ≤ 2 or ≥ 8 (window closed)
  it counts w26. **With i ≥ 4 and no page the read happens at NULL+0x120**, even for a character without variants: the read
  depends only on the state ≥ 5, not on the type.
- vt81 0x4bab18 / vt87 0x4badb0: close or wait for the closing of the open CharaLists (0x4babb4, 0x4bae24, 0x4baea0, 0x4bb1f4).
- vt94 0x4b7218 (i < N, cfg+0x1fa4): 0x4b73a0 → `0x3fd5a4(cfg, CharaList(i)+0x1d0, i)`. Today `CharselProfileHook` forces N = 4 and
  `ProfileToCharaWinHook` skips i ≥ 4.

### 1.3 Alternative (2), without pages: why not [VERIFIED]
In 17 of the 18 sites, after the cast (`csel xR, xP, xzr, ne`), the code dereferences the result without a check (table in
`p2_sites.txt`: `+0x120`, `+0x1d0`, `+0x250`, `str +0x2a0`). To avoid the pages it would be necessary to: force type 0 for slots ≥ 4,
**plus** 17 protections (inline hooks or trampolines on the functions vt86/vt81/vt87/vt92/vt93/vt77/0x4b43b4), with invented return
values (+0x120 "closed"). It is more code than alternative (1), more fragile, and players 5-8 would lose the colour choice.
**With the 8-player Multi page (+0x8c0 = 8 in step 4) alternative (1) is needed.**

## 2. Alternative (1): 4 CharaList pages on free ids + remapping by LR

### 2.1 Free ids [VERIFIED]
- Runtime dump (coordinator) on entering the selection. Before every race, entries without factory or owner: 0 1 2 12 1d 43
  5b 5e 64 65..6d 71 73 78..83 87. After an 8-player race: 0 1 2 5e 64 71 73 78..83 87. The race entries stay populated (also
  0x12/0x1d/0x43/0x5b, written by the mod's `RacePagesSetupHook`).
- Registrations with a non-constant id in main (119 calls to 0x8bcc5c, 8 without `mov w8,#id`): 0x4040c4 (w20 = 0x0a), 0x404164
  (w21 = 0x0c, 0x403efc), 0x406d28 (0x65+i, i ≤ 3, 0x406ce4), 0x406d88 (0x6a+i); 0x8bcec8 reads only the pointer. So
  **0x01, 0x02, 0x5e, 0x64 are never written** by the retail.
- No get/open/link/registration with these constants: the scanner on 0x8bf0ec (297 calls), 0x8b21dc (53), 0x8b258c (25),
  0x8b21cc (21), 0x8b2314 (39), 0x8b3cb0 (117) resolves all constant ids, and none is 0x01/0x02/0x5e/0x64/0x87. The unresolved ones
  are computed ids (`0x28+i`, `[page+0xe8]`). No framework comparison on the page id with small values (only
  #0x88, #0x7, #0x7f, #0x48).
- 0x71/0x73/0x78..0x83 are free in the menu but are race ids with static registration (e.g. 0x406df0 `mov w8,#0x71`): discarded.
- **0x87 excluded**: `0x8bcc78` (vt+0x20 of the table, vtable 0x12d4550, ctor 0x8bcb78) returns 0x87. 0x725f30 uses it as the
  number of pages (PageMgr+0x28, array +0x30), and `0x8bd0c8`/`0x8bd0e8` with id ≥ number read and write entry **0**.
- `0x8b3cb0` updates the min/max of the owner's ids (+0x20/+0x24, 0x8b3ce8..0x8b3d1c). The management and destruction loops
  0x8b3a30/0x8b3b6c walk [min,max] and touch only the pages with `page+0xf0 == owner`. With 0x01 and 0x64 the interval
  of the menu scene widens, and the new pages are managed and destroyed with the scene, like the others.

Choice: `cw8::kIds = { 0x01, 0x02, 0x5e, 0x64 }` → slot 4, 5, 6, 7.

### 2.2 The 18 sites and their LRs (address of the bl + 4) [VERIFIED]
| site `0x28+i` | bl 0x8bf0ec | **LR** | function / limit of i |
|---|---|---|---|
| 0x4b4a30 | 0x4b4a3c | **0x4b4a40** | 0x4b43b4 (slot from the CharaList or from the class) |
| 0x4b7028 | 0x4b7034 | **0x4b7038** | 0x4b6970, i < 4 fixed |
| 0x4b710c | 0x4b7118 | **0x4b711c** | 0x4b6970, i < 4 fixed |
| 0x4b7170 | 0x4b717c | **0x4b7180** | 0x4b6970, i < 4 fixed |
| 0x4b7394 | 0x4b73a0 | **0x4b73a4** | vt94, i < N (today N := 4) |
| 0x4b77c8 | 0x4b77d4 | **0x4b77d8** | vt77, i ≤ 1 |
| 0x4b7d6c | 0x4b7d78 | **0x4b7d7c** | vt77, i < +0x8c0 |
| 0x4b9efc | 0x4b9f08 | **0x4b9f0c** | vt93 |
| 0x4ba490 | 0x4ba49c | **0x4ba4a0** | vt93, i < +0x8c0 |
| 0x4ba630 | 0x4ba63c | **0x4ba640** | vt93, i < +0x8c0 |
| 0x4ba87c | 0x4ba888 | **0x4ba88c** | vt86, i < +0x8c0 |
| 0x4baba8 | 0x4babb4 | **0x4babb8** | vt81, i < +0x8c0 |
| 0x4bae18 | 0x4bae24 | **0x4bae28** | vt87, i < +0x8c0 |
| (w27 reused) | 0x4baea0 | **0x4baea4** | vt87, same i |
| 0x4bb1e8 | 0x4bb1f4 | **0x4bb1f8** | vt87 stage 2 |
| 0x4bb964 | 0x4bb970 | **0x4bb974** | i ≤ 1 |
| 0x4bc32c | 0x4bc338 | **0x4bc33c** | vt92, event slot |
| 0x4bc59c | 0x4bc5a8 | **0x4bc5ac** | vt92, event slot |

The other calls in the range 0x4b1298-0x4bc844 use constants 0x26 or 0x28..0x2b. The constants 0x2c..0x2e appear only at
0x4b0fbc/0x4b10ac (gifts) and 0x4c480c/0x4c4ae0/0x4c4db4 (kart): none among the LRs. In the remapping by LR, therefore, no
false positive is possible.

### 2.3 Remapping: trampoline on 0x8bf0ec (first word `f81e0ff3`, `str x19,[sp,#-0x20]!`)
```cpp
namespace cw8 {                                       /* step5b step 2: CharaList (0x28..0x2b) for slots 4..7 */
    static constexpr int kIds[4] = { 0x01, 0x02, 0x5e, 0x64 };       /* free before and after a race (dump 0x8bcc5c) */
    static constexpr uintptr_t kLR[18] = {                           /* bl 0x8bf0ec + 4 in the sites id = 0x28+i */
        0x4b4a40, 0x4b7038, 0x4b711c, 0x4b7180, 0x4b73a4, 0x4b77d8, 0x4b7d7c, 0x4b9f0c, 0x4ba4a0,
        0x4ba640, 0x4ba88c, 0x4babb8, 0x4bae28, 0x4baea4, 0x4bb1f8, 0x4bb974, 0x4bc33c, 0x4bc5ac };
    static bool ready;                                               /* 4 pages registered in the current menu scene */
    static bool active;                                              /* step 2 installed (link/queues relocated) */
    static int SlotOfId(int id) { for (int j = 0; j < 4; j++) if (kIds[j] == id) return 4 + j; return -1; }
    static int hits;                                                 /* remappings done (0 in step 2) */
}
HOOK_DEFINE_TRAMPOLINE(PageGetRemapHook) {                           /* 0x8bf0ec(int* id) -> page */
    static uint8_t* Callback(int32_t* pid) {
        int v = *pid;
        if (v >= 0x2c && v <= 0x2f && cw8::ready) {
            uintptr_t lr = (uintptr_t)__builtin_return_address(0) - mk8dx::Base();
            for (uintptr_t x : cw8::kLR) if (x == lr) {
                int32_t nid = cw8::kIds[v - 0x2c];                   /* *pid is not touched: some sites reuse it */
                uint8_t* p = Orig(&nid);
                if (p && *(int32_t*)(p + 0xe8) == nid) {
                    if (cw8::hits++ < 16) Logging.Log("[mk8dx-8p] cw8: 0x%x -> 0x%x (%p) from main+%lx", v, nid, p, lr);
                    return p;
                }
                break;                                               /* page absent: original behaviour */
            }
        }
        return Orig(pid);
    }
};
```
0x8bf0ec is called often: the fast path is a single range comparison. `__builtin_return_address(0)` in the
trampolines is already used in the mod (PageOpenHook 0x8b21dc, GetPadHook) [VERIFIED main.cpp:468/1495].

### 2.4 Registration: trampoline on 0x40476c (first word `f81d0ff5`)
The menu scene registers (and so creates, `0x8b3cb0` → `0x726330` → `vt[0x48]`) all its pages in 0x40476c, called by the
vtable 0x1265f10 at every construction of the menu, even after a race (0x4048b4 → 0x726468 → 0x7240d8 is inside this chain). We
register right after `Orig`, with the same factory, the same owner and the same layer:
```cpp
HOOK_DEFINE_TRAMPOLINE(MenuPagesSetupHook) {                         /* 0x40476c(menu scene): registers the menu pages */
    static void Callback(uint8_t* self) {
        Orig(self);
        cw8::ready = false;
        if (!cw8::active) return;
        uint8_t* tab = mk8dx::Fn<uint8_t* (*)()>(0x8bcc5c)();
        uintptr_t fac = *(uintptr_t*)(mk8dx::Base() + 0x1307b38);   /* GOT -> 0x40918c (CharaList) */
        if (fac != mk8dx::Base() + 0x40918c || *(uintptr_t*)(tab + 0x8 + 0x28 * 8) != fac || *(uint8_t**)(tab + 0x448 + 0x28 * 8) != self) {
            Logging.Log("[mk8dx-8p] cw8: 0x40476c is not the CharaList scene, no extra pages"); return; }
        for (int j = 0; j < 4; j++) {                                /* all or nothing: free entries or already ours */
            uintptr_t f = *(uintptr_t*)(tab + 0x8 + cw8::kIds[j] * 8);
            if (f && f != fac) { Logging.Log("[mk8dx-8p] cw8: id 0x%x taken (factory %lx)", cw8::kIds[j], f - mk8dx::Base()); return; }
        }
        for (int j = 0; j < 4; j++) {
            int32_t id = cw8::kIds[j];
            *(uintptr_t*)(tab + 0x8 + id * 8) = fac;
            *(uint8_t**)(tab + 0x448 + id * 8) = self;
            mk8dx::Fn<void (*)(uint8_t*, int32_t*, int)>(0x8b3cb0)(self, &id, 0xa);   /* w20 = 0xa like 0x404d8c */
        }
        cw8::ready = true;
        Logging.Log("[mk8dx-8p] cw8: CharaList slots 4..7 registered (id 01 02 5e 64)");
    }
};
```
After a race the entry stays with the CharaList factory and the old owner (the destroyed menu scene), like the race entries
of the retail. It is harmless: nobody creates for ids outside the registration, and at every new menu the entry is rewritten [strong HYPOTHESIS].

### 2.5 Index +0x1e8 of the new pages: inline hook on 0x4b28d8 (`b901ea68` `str w8,[x19,#0x1e8]`)
0x4b28d4 computes `w8 = id − 0x28`, which is negative for the new ids. The hook corrects w8 before the write, and therefore also
`0x43ce4c(btn, slot)` (0x4b2998) receives the right slot. No jump targets 0x4b28d8 [VERIFIED].
```cpp
HOOK_DEFINE_INLINE(CharaListSlotHook) {                              /* 0x4b28d8 onCreate CharaList: x19 = page, w8 = id-0x28 */
    static void Callback(exl::hook::InlineCtx* ctx) {
        int s = cw8::SlotOfId(*(int32_t*)((uint8_t*)ctx->X[19] + 0xe8));
        if (s >= 0) { ctx->W[8] = s; Logging.Log("[mk8dx-8p] cw8: CharaList %p id 0x%x -> slot %d", (void*)ctx->X[19], *(int32_t*)((uint8_t*)ctx->X[19] + 0xe8), s); }
    }
};
```

## 3. Relocation of the links +0x660 and queues +0x928

### 3.1 Current structure [VERIFIED, ctor 0x4bc844]
- **Link** (0x28 B): `0x8b18cc(link)` (+0 base vtable, +8/+0xc = −1, +0x10 = −1, +0x18 = 0, +0x1c = 0, +0x20 = −1, +0x24 = 0), then
  vtable = `[GOT 0x1307ec8] + 0x10` (0x12d3b78). Slots 0..3 at +0x660/+0x688/+0x6b0/+0x6d8, fifth independent link at +0x700
  (0x4b8a14, **not touched**). `0x8b21cc(link, &id, p)`: link+0xc = id, link+0x20 = p. Destructor: only 0x8ba458 (page base),
  no action on the links.
- **Queues** (0x28 B): +0 pointer to the data (= entry+0x14), +8 capacity 2, +0xc head, +0x10 count, +0x14..+0x23 data (2 × u64).
  Element: u64 (push of −1 or of the variant value, `str x,[ptr, idx, sxtw #3]`). Use: variant change requests from the
  CharaList (0x4b4018 → 0x4b4f08) and from the event (0x4bc4ec), consumed per slot in 0x4b9190 (reload of the 3D model, 0x13d424)
  [HYPOTHESIS on the meaning, VERIFIED the flow].

### 3.2 New layout (object 0xa68 → **0xce8**)
| field | old | new |
|---|---|---|
| slot state (step 1) | +0x904 [4×8] | +0xa28 [8×8] (done) |
| link per slot | +0x660 [4×0x28] | **+0xa68 [8×0x28]** (up to +0xba7) |
| queue per slot | +0x928 [4×0x28] | **+0xba8 [8×0x28]** (up to +0xce7); data of entry i at +0xbbc+i*0x28 |
| size | 0xa68 | **0xce8**: `mov w0,#0xce8` = `52819d00` at the 3 factories |

The old areas stay constructed by the original ctor (empty queues, links with id −1) and become sentinels (§5).

### 3.3 All the accesses (original word verified on main.bin → new word)
Search: every `ldr/str/add` with immediate 0x660..0x727 and 0x928..0x9c7 in 0x4b0000-0x4c6000 (plus `mov` constants in those
ranges: none), with classification of the base. Excluded: 0x4b2834 and 0x4b74e8..0x4b7538 (GOT via adrp), 0x4b2c84/0x4b2fd4
(`+0x698` of the scene, cast with typeinfo 0x12fae80), 0x4b1708/0x4b1928 (adrp, float constants), 0x4be698 (adrp, string), 0x4c0c84
(`strb +0x938` on page 0x4a), 0x4c0d10 (page 0x48), 0x4bd788.. (adrp) [VERIFIED]. The CharaList reaches the parent only
through +0x1d8: 34 calls from (parent, slot) towards 0x4694fc, 0x4b1504, 0x4b3428, 0x4b43b4, 0x4b4f08, 0x4b52d0, 0x4be370, 0x8ba52c,
0x422108. Of these, only 0x4b4f08 and the direct read 0x4b53c0 touch +0x928 [VERIFIED]. The `madd x, i, #0x28, base` forms
do not change, because the stride stays 0x28: only the immediate of the field changes.

```cpp
namespace cw8 {
    /* step5b step 2: link +0x660->+0xa68, queues +0x928->+0xba8, object 0xa68->0xce8 (p2_verify.py on main.bin) */
    static const sel8::P kReloc[] = {
        {0x4b7a38, 0x91198260, 0x9129a260},   /* link init vt77    add x0, x19, #0x660 -> #0xa68 */
        {0x4b7a50, 0x911a2260, 0x912a4260},   /* link init vt77    add x0, x19, #0x688 -> #0xa90 */
        {0x4b7a68, 0x911ac260, 0x912ae260},   /* link init vt77    add x0, x19, #0x6b0 -> #0xab8 */
        {0x4b7a80, 0x911b6260, 0x912b8260},   /* link init vt77    add x0, x19, #0x6d8 -> #0xae0 */
        {0x4bc640, 0x91198101, 0x9129a101},   /* link use vt92     add x1, x8, #0x660  -> #0xa68 */
        {0x4b4f1c, 0x9124a12a, 0x912ea12a},   /* CharaList 0x4b4f08  add x10, x9, #0x928 -> #0xba8 */
        {0x4b4f20, 0x9124e12b, 0x912ee12b},   /*                     add x11, x9, #0x938 -> #0xbb8 */
        {0x4b4f24, 0xb9493929, 0xb94bb929},   /*                     ldr w9, [x9, #0x938] */
        {0x4b4f40, 0xb949318c, 0xb94bb18c},   /*                     ldr w12, [x12, #0x930] */
        {0x4b4f5c, 0xb9493508, 0xb94bb508},   /*                     ldr w8, [x8, #0x934] */
        {0x4b4f90, 0xb949318c, 0xb94bb18c},   /*                     ldr w12, [x12, #0x930] */
        {0x4b4fac, 0xb9493508, 0xb94bb508},   /*                     ldr w8, [x8, #0x934] */
        {0x4b4fdc, 0xb94931ad, 0xb94bb1ad},   /*                     ldr w13, [x13, #0x930] */
        {0x4b4ff8, 0xb9493508, 0xb94bb508},   /*                     ldr w8, [x8, #0x934] */
        {0x4b53d4, 0xb9493908, 0xb94bb908},   /* CharaList vt88      ldr w8, [x8, #0x938] (x8 = [+0x1d8] + slot*0x28) */
        {0x4b8fa8, 0xb9493a68, 0xb94bba68},   /* queue[0] 0x4b8e44   ldr w8, [x19, #0x938] (fixed slot 0, +0x8c8 = 0x34/0x1d) */
        {0x4b8fb4, 0xb9493269, 0xb94bb269},   /*                     ldr w9, [x19, #0x930] */
        {0x4b8fc0, 0xb949366b, 0xb94bb66b},   /*                     ldr w11, [x19, #0x934] */
        {0x4b8fc8, 0xb9093a6a, 0xb90bba6a},   /*                     str w10, [x19, #0x938] */
        {0x4b8fcc, 0xf944966a, 0xf945d66a},   /*                     ldr x10, [x19, #0x928] */
        {0x4b91f0, 0xb9493909, 0xb94bb909},   /* 0x4b9190 (consumption)  ldr w9, [x8, #0x938] */
        {0x4b9200, 0x9124e116, 0x912ee116},   /*                     add x22, x8, #0x938 (then [x22] at 0x4b9234/0x4b93f0/0x4b9418) */
        {0x4b9238, 0xf944953c, 0xf945d53c},   /*                     ldr x28, [x9, #0x928] */
        {0x4b9244, 0xb9493509, 0xb94bb509},   /*                     ldr w9, [x8, #0x934] */
        {0x4b9248, 0xb9493108, 0xb94bb108},   /*                     ldr w8, [x8, #0x930] */
        {0x4b9400, 0xb949352a, 0xb94bb52a},   /*                     ldr w10, [x9, #0x934] */
        {0x4b9404, 0xb949312c, 0xb94bb12c},   /*                     ldr w12, [x9, #0x930] */
        {0x4b9414, 0xb909352a, 0xb90bb52a},   /*                     str w10, [x9, #0x934] */
        {0x4ba1bc, 0xb9493948, 0xb94bb948},   /* vt93 0x4b99c8       ldr w8, [x10, #0x938] */
        {0x4ba1dc, 0xb9493129, 0xb94bb129},   /*                     ldr w9, [x9, #0x930] */
        {0x4ba1e8, 0x9124e14a, 0x912ee14a},   /*                     add x10, x10, #0x938 */
        {0x4ba1fc, 0xf944954b, 0xf945d54b},   /*                     ldr x11, [x10, #0x928] */
        {0x4ba200, 0xb949354a, 0xb94bb54a},   /*                     ldr w10, [x10, #0x934] */
        {0x4bb298, 0xb949396b, 0xb94bb96b},   /* vt87 0x4badb0       ldr w11, [x11, #0x938] */
        {0x4bc500, 0xb9493969, 0xb94bb969},   /* vt92 0x4bbd18       ldr w9, [x11, #0x938] */
        {0x4bc514, 0xb949314a, 0xb94bb14a},   /*                     ldr w10, [x10, #0x930] */
        {0x4bc520, 0x9124e16b, 0x912ee16b},   /*                     add x11, x11, #0x938 */
        {0x4bc534, 0xf944950b, 0xf945d50b},   /*                     ldr x11, [x8, #0x928] */
        {0x4bc538, 0xb9493508, 0xb94bb508},   /*                     ldr w8, [x8, #0x934] */
    };                                                       /* 5 link + 34 queue = 39 */
    static const sel8::P kFactory[] = {                      /* orig = word of step 1 (mov w0,#0xa68), vanilla 0x52814500 */
        {0x4091c4, 0x52814d00, 0x52819d00}, {0x4091f0, 0x52814d00, 0x52819d00}, {0x40921c, 0x52814d00, 0x52819d00},  /* #0xce8 */
    };
}
```
The ctor 0x4bc924..0x4bc988 **is not patched**: it keeps building the old queues, which become sentinels, and the trampoline builds
the new ones. None of the 42 words coincides with existing hooks or patches in main.cpp, except the 3 factories,
chained to step 1 [VERIFIED].

### 3.4 Ctor: extension of `CharaSelBaseCtorHook` (0x4bc844, already installed by step 1)
```cpp
        /* step 2 (after the step 1 code): link [8] at +0xa68 and queue [8] at +0xba8 */
        if (cw8::active) {
            uintptr_t vt = *(uintptr_t*)(mk8dx::Base() + 0x1307ec8) + 0x10;           /* like 0x4bc8d4..0x4bc8e4 */
            for (int i = 0; i < 8; i++) {
                uint8_t* l = self + 0xa68 + i * 0x28;
                mk8dx::Fn<void (*)(uint8_t*)>(0x8b18cc)(l);                              /* uses only x0 */
                *(uintptr_t*)l = vt;
            }
            for (int i = 0; i < 8; i++) {
                uint8_t* q = self + 0xba8 + i * 0x28;
                memset(q, 0, 0x28);
                *(uint8_t**)q = q + 0x14;                                               /* like 0x4bc924/0x4bc930 */
                *(int32_t*)(q + 0x8) = 2;                                               /* capacity (0x4bc93c) */
            }
        }
```

### 3.5 Link ids: inline hook on 0x4b7a98 (`f940be68` `ldr x8,[x19,#0x178]`, right after the fourth 0x8b21cc)
The 4 patched `add`s initialise links 0..3 in the new position, with ids 0x28..0x2b and −1 (w27, 0x4b7a18). Slots 4..7 are
initialised at the same point of the flow. No jump targets 0x4b7a98 [VERIFIED]. The link receives the new id directly:
`link->vt[2]` opens the page from the framework, outside the LRs of §2.2.
```cpp
HOOK_DEFINE_INLINE(CharselLinksHook) {                               /* 0x4b7a98 in vt77 0x4b74a4, x19 = selection page */
    static void Callback(exl::hook::InlineCtx* ctx) {
        uint8_t* page = (uint8_t*)ctx->X[19];
        for (int j = 0; j < 4; j++) {
            int32_t id = cw8::kIds[j];
            mk8dx::Fn<void (*)(uint8_t*, int32_t*, int)>(0x8b21cc)(page + 0xa68 + (4 + j) * 0x28, &id, -1);
        }
    }
};
```

### 3.6 Installation (in exl_main, after step 1, all or nothing)
```cpp
    if (sel8::m2) {   /* step5b step 2: requires step 1 (factories already at 0xa68) */
        bool ok = *reinterpret_cast<uint32_t*>(base + 0x8bf0ec) == 0xf81e0ff3 && *reinterpret_cast<uint32_t*>(base + 0x40476c) == 0xf81d0ff5
               && *reinterpret_cast<uint32_t*>(base + 0x4b28d8) == 0xb901ea68 && *reinterpret_cast<uint32_t*>(base + 0x4b7a98) == 0xf940be68;
        for (const sel8::P& p : cw8::kReloc)   if (*reinterpret_cast<uint32_t*>(base + p.off) != p.orig) { ok = false; Logging.Log("[mk8dx-8p] cw8: unexpected word at %x", p.off); }
        for (const sel8::P& p : cw8::kFactory) if (*reinterpret_cast<uint32_t*>(base + p.off) != p.orig) { ok = false; Logging.Log("[mk8dx-8p] cw8: unexpected factory at %x", p.off); }
        if (ok) {
            cw8::active = true;                                      /* before the hooks: the ctor builds the queue */
            CharselLinksHook::InstallAtOffset(0x4b7a98);
            CharaListSlotHook::InstallAtOffset(0x4b28d8);
            PageGetRemapHook::InstallAtOffset(0x8bf0ec);
            MenuPagesSetupHook::InstallAtOffset(0x40476c);
            exl::patch::RandomAccessPatcher rp;                      /* same sequence as step 1 */
            for (const sel8::P& p : cw8::kReloc)   rp.Write<uint32_t>(p.off, p.repl);
            for (const sel8::P& p : cw8::kFactory) rp.Write<uint32_t>(p.off, p.repl);
            Logging.Log("[mk8dx-8p] cw8: links/queues relocated (%d words), object 0xce8", (int)(sizeof(cw8::kReloc) / sizeof(sel8::P)));
        } else Logging.Log("[mk8dx-8p] cw8: step 2 NOT activated");
    }
```
Order: everything must be before the construction of the menu (exl_main, like step 1). `CharselEnterHook` (0x4b74a4) and the inline hook
0x4b7a98 in the same function are compatible: the trampoline is on the first instruction, the inline in the middle of the function.

## 4. Clamps of the relocated arrays (to be applied in step 4)
| clamp | word | new | index used for | type |
|---|---|---|---|---|
| 0x4b4f0c | 7100103f `cmp w1,#4` | 7100203f | queue (CharaList 0x4b4f08, slot = +0x1e8) | pure |
| 0x4b53c8 | 7100113f `cmp w9,#4` | 7100213f | queue (CharaList vt88) | pure |
| 0x4b91e4 | f100129f `cmp x20,#4` | f100229f | queue (x27 only in the 4 madd of 0x4b9190) | pure |
| 0x4bb28c | f100113f `cmp x9,#4` | f100213f | queue (vt87) | pure |
| 0x4bc4f0 | 7100111f `cmp w8,#4` | 7100211f | queue (vt92) | pure |
| 0x4bc630 | 7100111f `cmp w8,#4` | 7100211f | link (vt92) | pure |
| 0x4b9b78 | f100129f `cmp x20,#4` | f100229f | x21: +0x904 (already in `kClamp904`), cfg+0x1fb4/+0x1fc4 (0x4b9bfc, 0x4b9ca4, 0x4b9db8, 0x4b9eb4), queue 0x4ba1b8 | **shared** (step 4 + 6) |

All the words are verified (`p2_table.txt`). **Recommendation: none in step 2.** With +0x8c0 = 4 no index exceeds 3:
the selector gives slot < 4, the loops go up to +0x8c0, and the CharaLists 4..7, which would pass 4..7 to 0x4b4f08/0x4b53c8, never
open. The 6 pure ones would be harmless even now, but they serve no purpose and widen the difference to test. They go in step 4,
together with +0x8c0 = N and the 39 `kClamp904` (0x4b9b78 is already among them). With #8 at 0x4b9b78 slot 4..7 would write cfg+0x1fb4[4..7] =
cfg+0x1fc4[0..3]: to be solved with the cfg shadow of step 6, or with a separate clamp for the config.

In step 4, besides the clamps, the CharaLists 4..7 also need:
- onEnter input mask 0x4b2ab8-0x4b2b6c, only bits 0..3: trampoline 0x4b29e0 that after `Orig` sets the slot's
  bit (beware of bit 4 = touch, step 5 C2);
- `ProfileToCharaWinHook`/`CharselProfileHook`: remove the limit of 4 when pads 4..7 are real;
- 0x4b6970: 8 sites with constant 0x28..0x2b (validation/zeroing for 4 fixed slots);
- button colour 0x43ce4c (frame slot+1, bits 0..3);
- per-slot config in the CharaList (step 6).

## 5. Checks in Eden
1. Startup: `cw8: links/queues relocated (39 words), object 0xce8`, no `unexpected word` line. Entering the menu: 3 lines
   `M2: selection ctor`, then `cw8: CharaList slots 4..7 registered` and 4 lines `cw8: CharaList … -> slot 4..7` (onCreate). If the
   onCreate lines arrive later, the creation is deferred: fine, as long as they arrive before entering the selection [HYPOTHESIS].
2. Sentinels, in the existing `CharselFrameHook`, every 120 frames and at the first difference: the old queues must have
   `*(int32_t*)(page+0x938+i*0x28) == 0`, the old links `*(int32_t*)(page+0x660+i*0x28+0xc) == -1` (never initialised). The new links
   (after vt77) have +0xc = 0x28,0x29,0x2a,0x2b,0x01,0x02,0x5e,0x64. `cw8::hits == 0` for the whole of step 2.
3. Pages: `0x8bf0ec(&id)` for 0x01/0x02/0x5e/0x64 ≠ NULL, `+0xe8 == id`, `+0x1e8 == 4..7`, `+0xf0 ==` menu scene. `0x8bf0ec(&0)`
   (DebugMenuSeq) must also be checked: it must stay as before: an id outside the number of pages would overwrite it.
4. **1P, 2P, 4P**: choose characters **with variants** (Yoshi, Shy Guy, Birdo, Inkling, Link) for each player, change
   colour several times (queue: 3D preview updated), cancel, reopen, confirm. Then kart, race, return to the menu and again
   (pages rebuilt: lines of point 1 again, no `id occupato`). Expected: identical to vanilla.
5. **Two-turn 5-8P**: as above in both turns (slots 0..3 reused in turn 2 open CharaList0..3). Expected: identical
   to step 1.
6. Remapping test (GDB, optional): P1 confirms a character (state ≥ 5). Breakpoint at 0x4ba884 (`str w8,[sp,#0x18]`,
   vt86), `set $w8 = 0x2c`, then `stepi` up to 0x4ba88c: x0 must be the page with id 0x01 (`x/wx $x0+0xe8` = 1) and the log must
   show `cw8: 0x2c -> 0x1`. It is harmless: it reads only +0x120 of the closed page. Use `set breakpoint always-inserted on` and
   remove the trap with `stepi` (stub bug).
7. Watchpoint (if a sentinel fires): `watch *(int*)(page+0x938)` / `+0x960` / `+0x988` / `+0x9b0` (counts of the old queues).

## 6. Risks
| risk | prob. | mitigation |
|---|---|---|
| access to +0x928/+0x660 not found (base computed elsewhere) | low: search on all the immediates 0x660..0x727/0x928..0x9c7 of the area, `mov` constants, 34 CharaList→parent calls checked | sentinels (§5.2) and watchpoint |
| 0x40476c called also by another scene (pointer also at 0xd54c88) | low | check that the factory and owner of 0x28 are those of `self` |
| creation of the pages deferred or tied to the registration order | medium | onCreate log; alternatively, register with an inline hook after 0x404e70 (registration of 0x2b) |
| memory: 4 more CharaLists (layout, button, 0x310 B each) and +0x280 B × 3 selection pages | low | log of the allocator 0x5fa960 ≠ NULL (onCreate would fail) |
| 0x87 or id ≥ number of pages | avoided | ids chosen < 0x87 |
| wrong LR → wrong page in 1-4P | none: the LRs are only `0x28+i` sites, and with +0x8c0 = 4 they do not produce 0x2c..0x2f | `cw8::hits` = 0 in step 2 |
| stale entry (CharaList factory, destroyed owner) after leaving the menu | low (nobody creates for ids outside the registration; the loops 0x8b3a30/0x8b3b6c check `+0xf0 == owner`) | rewritten at every menu |
| CharaList 4..7 opened in step 4 without input mask / cfg | – (outside step 2) | §4 list |
