# Step 5b – character selection with 8 simultaneous cursors: step 1 (A1-M2) and updated catalog (static analysis)

Date: 3 Nov 2026. Base: `../img/main.bin` (offset = address), `../img/main.asm`. `src/` not modified, no build.
Data: `step5b_data (unpublished data)/` (`verify_114.txt`, `scan_900_927_4xxxxx.txt`, `scan_900_927_global.{txt,py}`, `clamp_windows.asm`,
`clamp_reuse.txt`, `passo1_table.inc`, `page_registrations.txt`).
Labels: [VERIFIED] = read in main.bin/main.asm (address given); [HYPOTHESIS] = to be confirmed in Eden.

## 0. Summary
- **114/114 words** of `a1_904_reloc.txt` (3 factories + 72 accesses + 39 clamps) match main.bin. The new words,
  disassembled, differ from the originals only in the expected immediate (0x904→0xa28, 0x908→0xa2c, 0x90c→0xa30, 0x914→0xa38,
  0x91c→0xa40, #4→#8, 0xa28→0xa68) [VERIFIED, `verify_114.txt`].
- **No access escaped in main**: 0 accesses to +0x904..+0x927 of the object outside the 72 (textual search on all the forms
  in the range 0x400000-0x4e0000, binary scan of the whole .text, computed bases, vtables, +0x3b8, getter 0x8bf0ec) [VERIFIED].
- **One access escaped in the mod**: `sel8::SlotState()` (main.cpp:1607) uses `page + 0x904`. It is used by the two-turn selection
  (CharselFrameHook, lines 1642/1648): with the relocation active it **must** go to +0xa28, otherwise turn 2 does not start and
  writes into the canary [VERIFIED].
- Tail +0xa28..+0xa67 free (maximum field used +0xa20, s32) and the 3 factories are the only allocations [VERIFIED].
- **Clamps: leave them at #4 in step 1.** 12 of the 39 clamps also protect another array of 4 (cursor selector +0x1b0, cfg+0x1fb4..,
  kart +0x460); moreover the loop 0x4b80e4 goes up to N locals (cfg+0x1fa4), not up to +0x8c0: with #8 in 5-8P it would write the
  slots 4..7 and change the behaviour. The clamps go in step 4 (+0x8c0 = N), together with the shared arrays.
- Step 1 = **75 words + 1 trampoline (0x4bc844) + fix of `sel8::SlotState`**.

## 1. Step 1 (A1-M2): checks

### 1.1 Words of the list [VERIFIED]
`verify_114.txt`: for each of the 114 entries, the word at main.bin[off] equals `orig`. The `orig` and `repl` words were
disassembled with llvm-objdump and compared after replacing the immediate. The 3 rows marked DIFF are only the comment
`// =2600` of `mov w0,#0xa28`, so they are correct. Encodings: `ldr/str w` imm12·4 (0xa40/4 = 0x290 < 0x1000), `add x` imm12 (0xa2c).

### 1.2 Search for escaped accesses
| method | result |
|---|---|
| Text of main.asm, 0x400000-0x4e0000: every instruction with `#0x900..#0x927` (ldr/str/ldrh/ldrb/s, add, mov with comment) | 72 REL + others, all classified (`scan_900_927_4xxxxx.txt`): in the class, +0x900 (s32 cursor: 0x4b82c4, 0x4ba82c, 0x4ba904/90c, 0x4baab8/ad0/ae8, 0x4bbd60) is a distinct field; 0x4b6140/0x4b62a8/0x4b9928 `ldrh [x9,#0x908]` with x9 = `[[0x8aceb4()+0x158]+0x188]+i*2` (save, 0x4b6100); 0x4b2d00..0x4b30f8 `ldr s,[x9,#0x910]` = constants via adrp 0xed5000; 0x4a5e18..0x4a8050 `add #0x900` = sp/adrp bases; 0x4c72a4/0x4c72b0, 0x4ceda8, 0x4d2f78, 0x4d6650.. other classes or adrp [VERIFIED] |
| Binary scan of the whole .text (0..0xed4000): ldr/str w, x, s and add with offset 0x8fc..0x927 (`scan_900_927_global.py`) | ldp/stp (imm7, max 252/504) and ldur/stur (±256) **cannot** encode 0x904: an intermediate base would be needed. No intermediate base in the class (below) [VERIFIED] |
| Intermediate bases: `add xD, xN, #0x700..#0x92f` not from adrp in 0x4a0000-0x4cffff | class: +0x740 (48 L_Chara pointers, loops ≤ 0x2f: 0x4b56e8, 0x4b8904, 0x4b97f8, 0x4b9b30, 0x4b5f5c, 0x4b7ad8), +0x700 (fifth transition, 0x4b8a14, 0x4bc904), +0x8d0 (scanner 0x8b4010: 0x4b5790, 0x4bbd40 comparison only, 0x4bc914), +0x928 (0x4b4f1c). The scanner writes at most up to +0x8d0+0x2c = +0x8fc (0x8b4010: `stur xzr,[x0,#0x25]`, `str xzr,[x0,#0x20]`), so it does not touch +0x904. No `add …,#0x900` or `#0x8xx` followed by small offsets towards +0x904 [VERIFIED] |
| Unrolled inits 0x4b80a0-0x4b8294 | 0x4b80c8, 0x4b80ec (+0x4b80fc/0x4b8108 `str w11,[x13,x15]`), 0x4b81dc, 0x4b81f8/0x4b8230/0x4b8248/0x4b8274/0x4b8284: all in the list [VERIFIED] |
| Base ctor 0x4bc844..0x4bc998 | zeroes +0x904/+0x90c/+0x914/+0x91c (in the list); no memset/memcpy on the object; the parent ctor 0x8ba39c is the page base [VERIFIED] |
| Kart page (+0x3b8) | 23 `ldr x8,[x19,#0x3b8]` in 0x4c04c8..0x4c4518, all followed by the accesses of the list; 0x4bef84 is a `ldr [x8,#0x3b8]` from adrp (GOT). The other ~250 occurrences of `#0x3b8` are outside 0x4a-0x4e and without 0x9xx accesses in the block [VERIFIED] |
| Gifts page (0x8bf0ec(0x2d/0x2e) at 0x4b0fbc/0x4b10ac; `[x19+0x1f8]` at 0x4b0750/0x4b14c8/0x4b1d08) | only the accesses of the list (0x4b111c..0x4b11cc, 0x4b1d2c) [VERIFIED] |
| CharaWin pages 0x28..0x2b (0x4b1e00-0x4b5600) | no 0x900..0x927 access (they use +0x928: 0x4b4f1c, 0x4b53d4) [VERIFIED] |
| Getter 0x8bf0ec with constant id 0x2c..0x2e (297 calls in the .text) | 6 sites: 0x4b0fbc, 0x4b10ac (gifts), 0x4b6cd0 (class), 0x4c480c/0x4c4ae0/0x4c4db4 (kart ctor → +0x3b8). No other class takes the page [VERIFIED]; ids computed at runtime (generic links 0x8ba5fc) go only through framework code with offset < 0x300 [HYPOTHESIS strong] |
| vtable 0x1278c38 (93 slots) | the slots outside 0x4a-0x4e point to the framework (0x7240d8..0x725a18, 0x8baa34..0x8bacf8) and to stubs 0x409f74.., 0x48f14..: no 0x9xx access in those ranges [VERIFIED] |
| UI framework 0x8a0000-0x8c8000 | 0x8abc14..0x8abc24 `add x9,x19,#0x904` and similar: ctor of another class (fields up to +0x9a8), not called from 0x4bc844 [VERIFIED] |
| Mod code (main.cpp) | **`sel8::SlotState` +0x904 (line 1607)**: only site. No existing hook or patch falls on one of the 114 words (0x4b*/0x4c* addresses in main.cpp: no collision) [VERIFIED] |

Conclusion: **0 escaped accesses in main, 1 in the mod**. The runtime check with the canary or with a watchpoint remains (§2.3).

### 1.3 Free tail and allocations [VERIFIED]
- Maximum offset used by the class: `+0xa20` (s32: 0x4b5bd0, 0x4b7988, 0x4bbb84), so end of the last field +0xa24 and object
  from 0xa28. No instruction in 0x4a0000-0x4d0000 with page base uses offset ≥ 0xa28: the occurrences 0xa60..0xa98 are at 0x4ac750
  and 0x4d3028..0x4d5c80 (other classes). Gifts and kart pages reach `[+0x3b8]+0x904..+0x91c`.
- `mov w0,#0xa28` appears 3 times (0x4091c4/0x4091f0/0x40921c); the fourth, 0x9299dc `mov w27,#0xa28`, is a constant of an
  unrelated loop. 0x4bc80c/0x4bcad8/0x4bcc4c are called only by the 3 factories (0x4091d0/0x4091fc/0x409228); 0x4bc844
  only by the 3 ctors (0x4bc81c/0x4bcae8/0x4bcc5c). No `b` jump or pointer in data towards the ctors. The factories are
  referenced only by the tables 0xe856e0/0xe856f8/0xe85710 and by the GOT 0x1307b40..b50.
- Factory = `mov w0,#size; bl 0x5fa960; bl ctor`: the size is not used elsewhere.

### 1.4 Clamps `cmp #4`: indices shared with other arrays of 4 [VERIFIED, `clamp_reuse.txt`, `clamp_windows.asm`]
In the clamp block, 12 of the 39 clamps use the limited index also on another array of 4:

| clamp | after +0x904 the same index indexes | with #8 and index 4..7 |
|---|---|---|
| 0x4b1d20 (gifts) | cursor selector `[page+0x1b0]+i*0x20+0x30` (0x4b1d3c), 4 slots in an object of 0xb8 | read at +0xb0..+0x110: outside the object for i ≥ 5 |
| 0x4b8330 (class) | cfg+0x1fb4 / +0x1fd4 / +0x1fe4 / +0x1ff4 `[cfg + i*4]` (0x4b83c8, 0x4b8474, 0x4b84dc, 0x4b8540) | reads the next array of the config |
| 0x4b9b78 | cfg+0x1fb4 (0x4b9bfc) | as above |
| 0x4ba404 / 0x4ba5a4 | cursor selector `[this+0x1b0]+i*0x20+0x30` (0x4ba45c / 0x4ba5fc, then `0x8af3f4`) | garbage cursor index |
| 0x4c154c (kart) | kart **write** `+0x460+i*8` (0x4c1574) | writes +0x480..+0x498, and +0x498 is the advance flag |
| 0x4c18d0 | kart cursor selector `[kart+0x1b0]+i*0x20+0x30` (0x4c1928) | as above |
| 0x4c2a10 / 0x4c2a9c / 0x4c2ff8 / 0x4c3d74 / 0x4c3ed0 | kart +0x460 (read) | outside the array |

The other 27 clamps use the index only for +0x904. The CharaWin sites (`add w8,wI,#0x28`) use the **non**-limited index
(e.g. 0x4ba87c `w22`, 0x4ba490 `w20`), so they do not depend on these clamps.

**Loop 0x4b80e4/0x4b80f4** [VERIFIED 0x4b80a0]: the limit is `cfg+0x1fa4` (N locals), not +0x8c0. Today, with N = 5..8 (two
turns), the indices 4..7 go to 0 (`str 3` on slot 0, already 3) and the bits 4..7 of +0x1a8 are lit anyway (lsl not limited).
With #8 the slots 4..7 of the new table would take state 3: the behaviour in 5-8P would change.

**Recommendation: in step 1 no clamp, only 75 words.** Reasons:
1. With +0x8c0 = 4 and clamp at 4 the relocation is independent of the index: same 4 entries, only moved. The behaviour is
   identical to vanilla in 1-4P **and** in 5-8P (two turns). The step becomes a pure test of the relocation.
2. Bringing the clamps to #8 is useless as long as +0x8c0 ≤ 4. Moreover 12 sites would become out-of-bounds reads or writes as soon as an
   index ≥ 4 arrives (loop 0x4b80e4 with N > 4).
3. The clamps are to be applied in step 4 (+0x8c0 = N), **after** the 8-slot cursor selector (step 3, which covers 0x4b1d20,
   0x4ba404, 0x4ba5a4, 0x4c18d0) and together with the solutions for kart +0x460 (step 5: 0x4c154c, 0x4c2a10.., 0x4c3ed0) and for the
   config (step 6: 0x4b8330, 0x4b9b78). Table ready in `passo1_table.inc` (`kClamp904`, column S = shared).
Optional variant (step 1b): applying only the 27 "pure" clamps is harmless in 1-4P, but in 5-8P it lights the slots 4..7 through
0x4b80f4. Not advisable.

## 2. Step 1 – exact patches

### 2.1 Table (75 words, verified) – from `step5b_data/passo1_table.inc`
```cpp
namespace sel8 {
    struct P { uint32_t off, orig, repl; };
    static uint32_t slotOff = 0x904;                         /* 0xa28 if A1-M2 active: used by SlotState */
    static const P kReloc904[] = {
        {0x4091c4, 0x52814500, 0x52814d00}, {0x4091f0, 0x52814500, 0x52814d00}, {0x40921c, 0x52814500, 0x52814d00}, /* 0xa28->0xa68 */
        /* gifts (page 0x2d/0x2e) */
        {0x4b111c, 0xb9490509, 0xb94a2909}, {0x4b112c, 0xb9490509, 0xb94a2909}, {0x4b1134, 0xb9490509, 0xb94a2909},
        {0x4b1148, 0xb9490509, 0xb94a2909}, {0x4b1158, 0xb9490d09, 0xb94a3109}, {0x4b1160, 0xb9490d09, 0xb94a3109},
        {0x4b1174, 0xb9490d09, 0xb94a3109}, {0x4b1184, 0xb9491509, 0xb94a3909}, {0x4b118c, 0xb9491509, 0xb94a3909},
        {0x4b11a0, 0xb9491509, 0xb94a3909}, {0x4b11b0, 0xb9491d09, 0xb94a4109}, {0x4b11b8, 0xb9491d09, 0xb94a4109},
        {0x4b11cc, 0xb9491d08, 0xb94a4108}, {0x4b1d2c, 0xb9490508, 0xb94a2908},
        /* selection class */
        {0x4b564c, 0xb9090509, 0xb90a2909}, {0x4b80c8, 0xb909066a, 0xb90a2a6a}, {0x4b80ec, 0x9124126d, 0x9128a26d},
        {0x4b81dc, 0xb909058b, 0xb90a298b}, {0x4b81f8, 0xb909055f, 0xb90a295f}, {0x4b8230, 0xb909059f, 0xb90a299f},
        {0x4b8248, 0xb909057f, 0xb90a297f}, {0x4b8274, 0xb909059f, 0xb90a299f}, {0x4b8284, 0xb909055f, 0xb90a295f},
        {0x4b833c, 0xb9490508, 0xb94a2908}, {0x4b87e0, 0xb9490529, 0xb94a2929}, {0x4b9028, 0xb9490508, 0xb94a2908},
        {0x4b94e8, 0xb9490509, 0xb94a2909}, {0x4b94f8, 0x91241117, 0x9128a117}, {0x4b953c, 0xb9490668, 0xb94a2a68},
        {0x4b9b84, 0xb9490508, 0xb94a2908}, {0x4ba410, 0xb9490788, 0xb94a2b88}, {0x4ba428, 0x9124139a, 0x9128a39a},
        {0x4ba4ec, 0xb9490b88, 0xb94a2f88}, {0x4ba518, 0x91242389, 0x9128b389}, {0x4ba55c, 0xb9090b9f, 0xb90a2f9f},
        {0x4ba5b0, 0xb9490788, 0xb94a2b88}, {0x4ba5c8, 0x9124139a, 0x9128a39a}, {0x4ba68c, 0xb9490b88, 0xb94a2f88},
        {0x4ba6a4, 0x91242389, 0x9128b389}, {0x4ba6e8, 0xb9090b9f, 0xb90a2f9f}, {0x4ba86c, 0x91241114, 0x9128a114},
        {0x4ba870, 0xb9490508, 0xb94a2908}, {0x4bb114, 0xb9490508, 0xb94a2908}, {0x4bb47c, 0xb9490508, 0xb94a2908},
        {0x4bc028, 0xb9090515, 0xb90a2915}, {0x4bc958, 0xb909067f, 0xb90a2a7f}, {0x4bc95c, 0xb9090e7f, 0xb90a327f},
        {0x4bc960, 0xb909167f, 0xb90a3a7f}, {0x4bc964, 0xb9091e7f, 0xb90a427f},
        /* kart page: [kart+0x3b8] = selection page */
        {0x4c04d8, 0xb9490508, 0xb94a2908}, {0x4c0664, 0xb9490508, 0xb94a2908}, {0x4c0ddc, 0xb9490508, 0xb94a2908},
        {0x4c0e78, 0xb9490508, 0xb94a2908}, {0x4c0f1c, 0xb9490508, 0xb94a2908}, {0x4c0ff0, 0xb9490508, 0xb94a2908},
        {0x4c1564, 0xb949054a, 0xb94a294a}, {0x4c18dc, 0xb9490508, 0xb94a2908}, {0x4c19f8, 0xb9490529, 0xb94a2929},
        {0x4c1ab0, 0xb9490529, 0xb94a2929}, {0x4c1b98, 0xb9490508, 0xb94a2908}, {0x4c27cc, 0xb9490508, 0xb94a2908},
        {0x4c2870, 0xb9490508, 0xb94a2908}, {0x4c2a1c, 0xb949058c, 0xb94a298c}, {0x4c2aa8, 0xb949058c, 0xb94a298c},
        {0x4c3004, 0xb949058c, 0xb94a298c}, {0x4c3138, 0xb9490508, 0xb94a2908}, {0x4c31ac, 0xb9490508, 0xb94a2908},
        {0x4c3210, 0xb9490508, 0xb94a2908}, {0x4c3518, 0xb9490508, 0xb94a2908}, {0x4c3d80, 0xb949058c, 0xb94a298c},
        {0x4c3edc, 0xb949058c, 0xb94a298c}, {0x4c4528, 0xb9490508, 0xb94a2908},
    };                                                        /* 3 + 14 + 35 + 23 = 75 */
    static constexpr uint32_t kCanary = 0xA1A1A1A1;
    static bool m2;                                           /* A1-M2 active */
}
```
Total: 3 factories + 14 gifts + 35 class + 23 kart = **75 words** [VERIFIED main.bin]. The 39 clamps (`kClamp904` in
`passo1_table.inc`) are **not** part of step 1.

### 2.2 Hooks and changes to the mod
1. **Trampoline on the base ctor 0x4bc844** (first instruction `a9be4ff4` `stp x20,x19,[sp,#-0x20]!`, relocatable; epilogue 0x4bc998 `ret`)
   [VERIFIED]:
```cpp
HOOK_DEFINE_TRAMPOLINE(CharaSelBaseCtorHook) {               /* 0x4bc844 selection base ctor (Single/WiFi/Multi), object 0xa68 */
    static void Callback(uint8_t* self) {
        Orig(self);                                          /* zeroes +0xa28/+0xa30/+0xa38/+0xa40 (0x4bc958..964 patched) */
        for (int i = 0; i < 16; i++) *(uint32_t*)(self + 0xa28 + 4 * i) = 0;          /* 8 entries {state, value} */
        for (int i = 0; i < 0x20; i += 4) *(uint32_t*)(self + 0x904 + i) = sel8::kCanary;
        static int n; if (n++ < 6) Logging.Log("[mk8dx-8p] M2: selection ctor %p, tail +0xa28 zeroed, canary +0x904", self);
    }
};
```
2. **All-or-nothing installation** (in exl_main, before the menu builds the pages; the pages are born on entering the menu,
   0x4048b4 → 0x726468 → 0x7240d8):
```cpp
    {   /* step 5b step 1: A1-M2 relocation +0x904 -> +0xa28 (75 words + ctor), all or nothing */
        bool ok = *reinterpret_cast<uint32_t*>(base + 0x4bc844) == 0xa9be4ff4;
        for (const sel8::P& p : sel8::kReloc904)
            if (*reinterpret_cast<uint32_t*>(base + p.off) != p.orig) { ok = false; Logging.Log("[mk8dx-8p] M2: unexpected word at %x", p.off); }
        if (ok) {
            CharaSelBaseCtorHook::InstallAtOffset(0x4bc844);  /* first the hook, then the patches */
            exl::patch::RandomAccessPatcher rp;               /* no input::Patch: 75 log lines */
            for (const sel8::P& p : sel8::kReloc904) rp.Write<uint32_t>(p.off, p.repl);
            rp.Flush();
            sel8::slotOff = 0xa28; sel8::m2 = true;
            Logging.Log("[mk8dx-8p] M2: +0x904 relocated to +0xa28 (%d words), object 0xa68", (int)(sizeof(sel8::kReloc904) / sizeof(sel8::P)));
        } else Logging.Log("[mk8dx-8p] M2: +0x904 relocation NOT activated");
    }
```
   If `RandomAccessPatcher` has no `Flush()` for multiple writes, use the same sequence as `input::Patch` (a verification `Read`
   has already been done above) [HYPOTHESIS about the API: copy from input::Patch lines 1068-1075].
3. **`sel8::SlotState`** (main.cpp:1607): `page + 0x904` → `page + sel8::slotOff`. It is the **only escaped access**. Without this
   fix, with N > 4 turn 2 reads the canary (0xA1A1A1A1 ≠ 7, so `confirmed` never reaches 4) and the selection hangs
   at turn 1.
4. **Canary check** in the existing `CharselFrameHook` (0x4ba77c, per frame), at the top and before any return:
```cpp
        if (sel8::m2) {
            static bool bad;
            for (int i = 0; i < 0x20 && !bad; i += 4) {
                uint32_t v = *(uint32_t*)(page + 0x904 + i);
                if (v != sel8::kCanary) { bad = true; Logging.Log("[mk8dx-8p] M2: CANARY +0x%x = %08x (accesso sfuggito!) page=%p", 0x904 + i, v, page); }
            }
        }
```
   CharselFrameHook is installed only with S5.4 (`race8::mapOk`). Otherwise the GDB watchpoint is used (§2.3).

### 2.3 Verification in Eden
1. Log at startup: `M2: +0x904 relocated to +0xa28 (75 words)`. No `M2: unexpected word` line.
2. Entering the menu: 3 lines `M2: selection ctor` (Single/WiFi/Multi pages built on entering the menu).
3. **1P, 2P, 4P**: character selection, cancel (B) and re-choose, confirm, kart page (confirm and cancel, 0x4c2b40), gifts or
   unlocks if present, race, return to the menu and new selection. Expected: behaviour identical to vanilla, no `CANARY` line.
4. **5-8P (two turns)**: turn 1, then turn 2, then kart and race as before. Check that `SlotState` is correct: the line
   `A2: round 2: players 5-…` must appear.
5. Watchpoint (if needed, or if S5.4 is absent): with the game stopped at the menu, `monitor get info` → BASE; address of page 0x2e
   from the log `M2: selection ctor`; `watch *(int*)(page+0x904)` and `watch *(int*)(page+0x91c)` (watchpoints work, CLAUDE.md).
   No write expected after the ctor.
6. Optional: dump of `page+0xa28..+0xa67` in the CharselFrameHook log every 120 frames (states 3/5/6/7 in slots 0..3,
   0 in slots 4..7).

### 2.4 Risks
| risk | probability | mitigation |
|---|---|---|
| access to +0x904 computed at runtime not found statically (e.g. pointer to +0x904 kept by another class) | low (no `add #0x904` outside the list; the internal pointers `x23/x26/x20` live only in the patched blocks) | canary + watchpoint |
| allocator 0x5fa960 with fixed-size blocks or per-type pool | low (it receives only w0 = size) | 3 log lines of the ctor, no crash on entering the menu |
| future or existing hooks that rewrite one of the 75 words | none today (no collision) | the all-or-nothing check detects them |
| mod code that reads +0x904 added in the future | – | always use `sel8::SlotState` / `slotOff` |
| +0x904..+0x923 now canary: an escaped reader would see 0xA1A1A1A1 (unknown state) instead of 0 | intended | makes the error visible (log) instead of hiding it |

## 3. Updated catalog (resumes step5_blocker.md, taking step 7 into account)

Done in step 7 (pause), reusable here [VERIFIED in main.cpp]: `BtnScanHook` 0x8b4038 (button scanner extended to pads 5..7,
valid for **every** page with a scanner, including +0x8d0 of the selection); `CursorPollHook` 0x8b0084 (today **only** for Race_Pause 0x6f
with pauser ≥ 4: reads one more pad on a shared slot, without extending the selector); mask +0x58 of the controls (only L_SwitchBtn);
graphic cursor: ColorChange frames 7..10 = colours P5..P8 via `0x442ca0(obj, frame)`; page `cm_Page_Cursor` `0x8bf228()+0x1d0` ptr[4]
with 8 parts in the 4.0.1 layout (04..07 hidden at 0x49a9cc); `PlayerColorIdxHook` 0x86a720 (player colour in race, not in the menu).

| step | component | status | what remains |
|---|---|---|---|
| 1 | selection class +0x904 (A1-M2) | **ready** (§2): 75 words + trampoline 0x4bc844 + `slotOff` | test in Eden; clamps in step 4 |
| 2 | CharaWin pages for slots 4..7 + H-A2-4 | to do | 4 pages of 0x310 B (factory 0x40918c, ctor 0x4b27c4, +0x1e8 = index) on free ids (§4), remapping of the 17 sites `0x28+i` (trampoline 0x8bf0ec with return address), links +0x660 ×4 and +0x928 tails ×4 relocated to the tail (beyond +0xa68: 8×0x28 + 8×0x28, redo the factories), clamps +0x928 (0x4b91e4, 0x4bb28c, 0x4bc4f0, 0x4b53c8, 0x4b4f0c) and 0x4bc630 (+0x660) |
| 3 | cursor selector (0xb8 B, 4 slots at +0x28+s*0x20) + PageMgr +0xc68 ptr[4] + graphic cursors 04..07 | partial: step 7 reads one more pad (0x8b0084) but does **not** extend the slots; scanner already extended | relocate the selector object (8 slots, +0xa8/+0xac/+0xb0 moved), rewrite 0x8b0084 (pads 0..7 instead of 0..3 + hook) and 0x8b01f8-0x8b0224, 19 clamps in 0x8ae1e4..0x8b16b4; PageMgr: REPLACE 0x8bd5f8/0x8bd6d8 (focus per pad at 8); graphic cursors: create 04..07 instead of hiding them (0x49a9cc) and frame colour 7..10 at creation (0x49a9c4); the 4 shared clamps of §1.4 (0x4b1d20, 0x4ba404, 0x4ba5a4, 0x4c18d0) become safe here |
| 4 | +0x8c0 = N | to do | trampoline on 0x4bcc84 (before `Orig`), ≤ w20 of CharaParts; now the **39 clamps** #4→#8 (`kClamp904`); touch already at bit 8 (C2 done: 0x4b82a4..); check the masks +0x1a8 bit 4..7 and the removal of the two-turn logic (CharselFrameHook) when N ≤ +0x8c0 |
| 5 | kart page | to do | +0x39c = N (0x4c4c70), +0x460 [4] relocated (8 entries; shared clamps 0x4c154c, 0x4c2a10, 0x4c2a9c, 0x4c2ff8, 0x4c3d74, 0x4c3ed0), unrolled zeroing 0x4c157c, `cmp w11,#4` 0x4c16d4, selectors L_KartSlot_04..07, 0x49ae1c panels [4] |
| 6 | per-player config (13 int[4] cfg+0x1fb4..+0x2074) | to do (today the two turns write slots 0..3 twice and the entry of local 4+i via 0x4203e0) | persistent shadow array in the module for i = 4..7 + hooks on readers and writers (~50 clamps; shared 0x4b8330, 0x4b9b78); save/load as for the assists (cfg+0x2310.. without clamps: beware) |
| 7 | 8pl layout + page 0xe (3D previews) | layout loadable (A1-M1, `MK8DX_LYT8=8`), static panels | page 0xe +0x1d0 ptr[4] (0x49ae1c) → 8 3D panels, cameras; semantics unknown |
| 8 | palette at 8 | partial: colours P5..P8 known (ColorChange frames 7..10, `cm_L_BtnCursor`) | L_Name colours (0x4bed2c `and w20,#7` only 2/4), nameplates N_Player_04..07, cursors 04..07 (step 3) |
| – | bit 4 of +0x1a8 (touch) | **done** (C2: GetPad(4)→GetPad(8) at 0x4b82a4/0x4bbcdc/0x4c17c8/0x4c3c98) | – |

## 4. Step 2 – preliminary: free ids for 4 CharaWin pages

Table `0x8bcc5c()`: +0x8+id*8 factory, +0x448+id*8 owner, 0x88 entries; each registration is limited with
`cmp w9,#0x88; csel → 0` (e.g. 0x404d68) [VERIFIED].
Registrations with constant id (`bl 0x8bcc5c; mov w8,#id`, `page_registrations.txt`) [VERIFIED]: boot/menu 0x4026..0x405e
(id 0x03..0x63 with exceptions), race 0x4060..0x4079 (0x6e..0x86 with exceptions). **Never registered with a constant**: 0x00, 0x01,
0x02, 0x0a, 0x0c, 0x12, 0x1d, 0x43, 0x5b, 0x5e, 0x64..0x6d, 0x73, 0x75, 0x79, 0x7e, 0x87. The Eden log (step 6, `H2: page ids
without factory`, taken in race) shows however that 0x0a/0x0c have a factory (registration with non-constant id) and that 0x65..0x68
(RaceView0..3) are registered by a loop [VERIFIED log, step6_data].

Names (img/pages.txt, id = line-2) and availability **in the menu**:
| id | name | status |
|---|---|---|
| 0x00 | DebugMenuSeq / Invalid | avoid (0 = null id in the clamps `csel → 0`) |
| 0x01, 0x02 | DebugMessage, DebugViewer | free, debug [VERIFIED static + log] |
| 0x5e | WiFi_CompeCreateConfirm | free in retail [VERIFIED]; requires that no WiFi flow opens it [HYPOTHESIS: page removed] |
| 0x12, 0x1d, 0x43, 0x5b | DebugLocalRoom, Lyt_GhostScrollList, WiFi_Rule, WiFi_CompeCreateDescription | free in retail, but the **mod uses them in race** (`hud8::kIds`/`kIdsAlarm`, RacePagesSetupHook 0x406870 writes factory and owner) |
| 0x64, 0x69..0x6d, 0x73, 0x75, 0x79, 0x7e, 0x87 | TrialTitle, Race, RaceViewFront0..3, Race_Watch, Race_Title, TrialThankyou, Theater_Result, Viewer | race or trial pages: not registered in the menu with a constant, but some are in race (0x69 Race, 0x75 Race_Title = `rid` of RacePagesSetupHook) |

So the only ids **certainly** free in both scenes are **3** (0x01, 0x02, 0x5e): not enough for 4 pages.
Options [HYPOTHESIS, to be decided in step 2]:
- (a) reuse 0x12/0x1d/0x43/0x5b also in the menu. It is possible only if the table is repopulated at every scene, or if the mod
  rewrites factory and owner at every entry into the menu and restores them on exit (today RacePagesSetupHook does not clean up: in a
  menu following a race the RaceView factory and the owner = freed race scene would remain). To be verified with a dump of the
  table on entering the menu, after a race (extend the log `H2: page ids without factory` to CharselEnterHook).
- (b) 0x01, 0x02, 0x5e + one among 0x64 (TrialTitle) / 0x79 (TrialThankyou) / 0x87 (Viewer): trial/debug pages never registered by
  retail. It must be verified at runtime that they stay without a factory in the menu.
- (c) avoid the table: the CharaWin pages 4..7 as mod objects, reached only by the trampoline on 0x8bf0ec (remapping by
  return address of the 17 sites). An id is still needed for the links (+0x660, 0x8ba5fc) and the PageMgr, so it probably does not
  avoid (a)/(b).
Preliminary recommendation: (b) with 0x01, 0x02, 0x5e, 0x87, after a verification dump of the table in the menu (before and after a race).
