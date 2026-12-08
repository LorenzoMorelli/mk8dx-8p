# Step 7e – The 10-slot table of 0x8bf11c (NULL for players 7-8)

Static analysis of the 4.0.1 main (`img/main.ann.asm`, offset = address). [V] = verified in the disassembly,
[H] = hypothesis. No changes made to the mod code.

## 0. Summary
- The table `[[0x1306e70]]+0x28` is NOT a per-player table: it is a **fixed enum of 7 2D layer "handles"**
  (0xa0 B objects) registered **only once** at 0x3ff90c..0x3ffad0, without loops and without depending on the number of
  players: idx 0 = 2D Back, 1..4 = 2D Sub0..3 (view of player idx-1), **5 = 2D Main**, **6 = 2D Front**, 7..9 empty. [V]
- With index = player+1: player 4 -> 2D Main, player 5 -> 2D Front (wrong but not null), players 6 and 7
  -> slots 7 and 8 = NULL -> 0x8bfafc(NULL) reads [0x10]. [V]
- There is no "limit N" to raise: the flow with N=8 is not in the main. The object is exactly 0xd8 B large
  (10 slots + inverse map int[0x20]) and indices 5/6 are already taken: in-place extension is impossible. [V]
- Proposed patch: 4 extra handles built with the game's functions (0x5fa960 + ctor 0x8bfa18 + 0x8bfa78(h, slot 18..21))
  and a REPLACE hook on 0x8bf11c that, **only** for the two per-player callers (return 0x551a0c and 0x526830) and
  player 4..7, returns the extra handle; everything else goes to the original.

## 1. What the table is

### 1.1 Container and table object [V]
- Singleton `S = [[0x1306e70]]` (GOT 0x1306e70). Fields created in 0x8b11ec..0x8b1214 and filled by 0x3ff5d0:
  `S+0x8` registry of 12 objects (0x8b3e3c, id 1..12), `S+0x28` **10-slot table**, `S+0x58` UI pad ptr[5] (0x8bf158).
- Table allocation: `0x8b11f4 mov w0,#0xd8 ; bl 0x5fa960 ; bl 0x8bfc20 ; str x22,[x20,#0x28]`.
- Ctor 0x8bfc20: vtable, `memset(+0x8, 0, 0x50)` = **10 pointers**, `memset(+0x58, 0xff, 0x80)` = **int[0x20] = -1**.
  0x8 + 0x50 + 0x80 = 0xd8 = allocated size: no free space.
- Accessors: 0x8bfcc0 = `S+0x28`; 0x8bf11c(&w) = `tab[8 + (w<10 ? w : 0)*8]` (cmp #0xa at 0x8bf140, word `7100291f`).
- Registration 0x8bfc6c(tab, &idx, h): `h+0x8 = idx` (0x8bfa6c), `tab[idx<10]` = h (str at 0x8bfcac).
  **Only caller** of 0x8bfc6c: 0x3ff5d0 (7 calls). No other writer of `tab+8+i*8`.

### 1.2 The handle (0xa0 object, ctor 0x8bfa18) [V]
- `+0x0` vtable, `+0x8` idx (-1 from the ctor), `+0x10` **pointer to the layer** (0 from the ctor), `+0x18` sub-object (0x61a7a0),
  `+0x98` flag (bit0, bit1; 0 from the ctor), `+0x9c` int (-1 from the ctor).
- 0x8bfa78(h, n): `h+0x10 = ls->ptr[n]` with `ls = [[0x12fa5e0]]` (layerSystem), clamp `n < [ls+0x40]` otherwise ptr[0];
  then `tab+0x58 + n*4 = h+8` for n < 0x20 (inverse map layer slot -> idx).
- 0x8bfafc(h) = `[h+0x10] + 0x28`; 0x8bfb08 = `[[h+0x10]+0x70]` (camera/projection of the layer); 0x8bfb14 = `[[h+0x10]+0x68]`.
- 0x8bfb20(h, b0, b1, &v): `+0x98` bit0 = b0, bit1 = b1, `+0x9c` = v.
- [H] layer+0x28 = `sead::Viewport` of the layer (vtable +0x28, normalised rect +0x30..+0x3c, orientation +0x40, cf.
  step2_renderlayers.md): 0x8bfafc returns the viewport of the 2D layer.

### 1.3 Contents (0x3ff5d0, registers w24..w28 fixed at 0x3ff618/0x3ff664/0x3ff6ac/0x3ff6f4) [V]
| site | table idx | layerSystem slot (0x8bfa78) | layer (step2) | 0x8bfb20 (b0, b1, +0x9c) |
|---|---|---|---|---|
| 0x3ff90c / 0x3ff918 | 0 | 1  | 2D Back  | 0, 0, 5 |
| 0x3ff954 / 0x3ff960 | 1 (w26) | 6  | 2D Sub0 | 0, 0, -1 |
| 0x3ff9a0 / 0x3ff9ac | 2 (w25) | 7  | 2D Sub1 | 0, 0, -1 |
| 0x3ff9e8 / 0x3ff9f4 | 3 (w24) | 8  | 2D Sub2 | 0, 0, -1 |
| 0x3ffa30 / 0x3ffa3c | 4 (w28) | 9  | 2D Sub3 | 0, 0, -1 |
| 0x3ffa78 / 0x3ffa84 | 5 (w27) | 10 | 2D Main | **1**, 0, -1 |
| 0x3ffac4 / 0x3ffad0 | 6 | 12 | 2D Front | 0, 0, -1 |
| – | 7, 8, 9 | – | never registered | – |
So index = "player+1" holds only for 1..4; slot 0 is the 2D Back.

### 1.4 Readers [V]
- 0x8b4560 (reader at 0x8b4570) and 0x8b48b0 (0x8b48c0): loops `w23 < 10` over the slots, skip NULL (`cbz` 0x8b45e8/0x8b4938)
  and slots without flag (bit0 / bit1 at +0x98); they use the UI pad 0x8bf158(i) with per-slot data at pad+0xa0+i*0xc
  (clamp #0xa). [H] touch/pointer projection in the enabled 2D layers.
- 0x8be8e0..0x8be9c8: loop `x27 < 10`, skips NULL (`cbz x24` 0x8be954), considers only `+0x9c == -1` and bit0.
- 0x422efc(count, flag) (callers: 0x3ffbb8, 0x4b82a0, 0x4bbcd8, 0x4c17c4, 0x4c3c94, 0x4d4008, 0x4dc1b0, 0x4dcaf8,
  0x53e488, **all with w1 = 0**, count = 1, 2 or config+0x1fa4): turns on the touch of UI pads 0..3 with
  `cset` on count (unrolled to 4), then 0x8bf11c(5) -> 2D Main bit0 = !(flag && count>1) = 1, and 0x8bf11c(1..4) ->
  bit0 = flag && count>i. With flag always 0 the Subs stay off; the Main stays on.
- Viewport readers (0x8bf11c + 0x8bfafc): 0x551914, 0x526764 (per player), 0x547a40 and 0x54d0b4 (fixed idx 1).

## 2. Why slots 7..9 are NULL with 8 locals
- [V] There is no N-dependent limit: the table is filled with 7 calls to constants in 0x3ff5d0 (singleton init, only
  once). No loop, no count of controllers/players (settings+0x180/+0x184,
  raceMgr+0x178, config+0x1fa4 are not read there).
- [V] The "limit" is structural: the enum has 4 Subs (idx 1..4) followed by Main (5) and Front (6). With w = player+1:
  - player 4 -> idx 5 = handle **2D Main** (full-screen viewport: wrong but valid);
  - player 5 -> idx 6 = **2D Front** (wrong but valid);
  - players 6, 7 -> idx 7, 8 = **NULL** -> 0x8bfafc: `ldr x8,[x0,#0x10]` at 0x8bfafc (word `f9400808`) reads 0x10.
  Consistent with the GDB measurement ([o+0x100]=7 -> w=8 -> NULL, return x0 0x28 = 0+0x28).
- [V] The instruction that produces the out-of-enum index is in the caller, not in the table:
  `0x551a00: 11000528  add w8, w9, #0x1` (w9 = [o+0x100] **not clamped**; the same w9 is clamped <4 only for
  the RLM index at 0x5519d4/0x5519d8). Twin: `0x526824: 11000528  add w8, w9, #0x1` (w9 = [x19+0xdc]).
- [H] The Switch 2 build must have a different enum (e.g. Sub0..7 + Main + Front = 11 slots > 10) or a larger
  table: there is no trace of it in this main.

## 3. Patch

### 3.1 "Same flow with N=8" extension: not possible in place [V]
1. There is no loop or count to bring to 8 (registration with constants).
2. Free slots: only 7, 8, 9 (3 out of 4 needed); the object is a full 0xd8 B (the inverse map int[0x20] immediately follows
   the 10 pointers).
3. Even relocating the table (e.g. 14 slots) the player+1 indices of 4 and 5 stay 5 and 6 = Main/Front, and 0x422efc
   uses the constant 5 for the Main: renumbering the enum or changing the two `add w8,w9,#1` would still be needed. Moreover
   the `cmp #0xa` clamps are also in 0x8b45d8/0x8b4614/0x8b4928/0x8b4964/0x8be914/0x8bfca0 and the per-slot data of the
   UI pad (pad+0xa0+i*0xc, 10 entries) cannot be extended.

### 3.2 Proposed alternative (minimal, uses the original functions to build the handles)
A. **4 extra handles** for 2D Sub4..7 (layerSystem slots 18..21, already registered by the mod, main.cpp "2D Sub4".."2D Sub7"),
   created with the game's code in the same way as 0x3ff8e8..0x3ff918, but without 0x8bfc6c (no slot in the table):
   ```
   h = 0x5fa960(0xa0);  0x8bfa18(h);  0x8bfa78(h, 18 + k);   // k = 0..3
   ```
   - [V] 0x8bfa78 writes `tab+0x58+(18+k)*4 = h+8 = -1` (ctor): the inverse map stays at its default value (memset 0xff).
   - [V] Prerequisite: `[ls+0x40] > 21`, otherwise 0x8bfa78 takes ptr[0] (clamp at 0x8bfaa8/0x8bfaac).
   - Timing: after the registration of the 2D layers Sub4..7 (hook of the mod's RLM ctor 0x3ca44c), or lazily on the
     first request (the layers are permanent).
   - Flags at 0 / +0x9c = -1: the touch loops (0x8b4560, 0x8b48b0, 0x8be8e0) do not see them anyway (they are not in the table).
B. **REPLACE (or TRAMPOLINE) on 0x8bf11c** (first instruction `f81e0ff3 str x19,[sp,#-0x20]!`):
   ```
   void* Get(int* w) {
       uintptr_t ra = (uintptr_t)__builtin_return_address(0) - Base();
       if (active8 && (ra == 0x551a0c || ra == 0x526830) && *w >= 5 && *w <= 8)
           return hExtra[*w - 5];            // players 4..7 -> 2D Sub4..7
       return Orig(w);
   }
   ```
   - [V] The discrimination via return address is necessary: 0x422f9c calls 0x8bf11c with the constant 5 (2D Main)
     and must not be diverted. The other callers (0x422fc0/fe0/3000/3024 = 1..4, 0x547a9c and 0x54d114 = 1) never
     reach 5..8.
   - [H] With the hook's `b` jump at the entry the LR is still the caller's: it must be verified that the exlaunch macro
     used does not go through an intermediate `blr` (in that case read the saved LR or use an inline hook).
   - Variant without LR: inline hook on 0x551a00 and 0x526824 (`add` instruction, relocatable) that, for player >= 4, puts in
     a static the handle to return and a REPLACE on 0x8bfafc (3 instructions) that uses it if the argument is NULL; more
     fragile (it does not fix players 4 and 5, which get non-null Main/Front). Not recommended.
C. No main word to change with IPS: the patch is entirely in the module (hook + 4 allocations).
   If instead one wanted a single "emergency" IPS patch against the crash (it does not follow the flow): at 0x551a00
   `11000528 add w8,w9,#1` -> `52800028 mov w8,#1` (all players take the viewport of Sub0) and the same at 0x526824.
   It removes the NULL but gives wrong data to players 2-8: diagnostics only.

### 3.3 Side effects [V except where indicated]
- 0x551914 for player >= 4 has two other clamped reads (not a crash, data of player 0):
  `0x551950 cmp w9,#0x4` on [o] -> `[[0xc7a48()+0x1f8]+0x60][0]` (x20), and `0x5519d4 cmp w9,#0x4` on [o+0x100] ->
  RLM slot 0 (`mgr+0x9bc`), hence camera `[layer3D+0x70]` of player 0 (x21). The three values (x20, x21, viewport)
  are written only in the children `[o+0x58][0..[o+0x50])` at +0xd8/+0xe0/+0xe8: with [o+0x50] = 0 (measured) they have no
  consumers. If in the future [o+0x50] > 0, the camera of the 3D layer Sub4..7 (slots 14..17) will also be needed for x21.
- 0x526764 (virtual method, pointers at 0xda7ef0 and 0x1285fa0, thunk 0x527750 with this-0x30): same pattern with
  [x19+0xdc]: clamp <4 for the 3D camera (0x5267f8) and `add w8,w9,#1` at 0x526824 -> for players 6-7 the same NULL at
  0x526830 -> 0x8bfafc, for 4-5 Main/Front. It writes x20/x21/viewport at [x19+0x128..0x138] and +0xe2 = 1.
  [H] it is a per-player HUD part (RaceView pages): it will become a problem as soon as the mod instantiates those parts for
  players 4..7. Patch B already covers it.
- 0x547a40 and 0x54d0b4: fixed index 1 (player 0): no problem.
- 0x422efc: constant indices 1..5, count unrolled to 4: with count = 8 it turns on the touch of pads 0..3 and (with flag 0)
  leaves the Subs off as for 4: no NULL. It must not be touched.
- Memory: the 10-slot table must not be enlarged (the extra handles live outside the table); 4 x 0xa0 B from the
  game's heap (0x5fa960, same allocator as 0x3ff8f0).

## 4. Callers (complete for direct bl/b)
- 0x551914: 0x5345ac, 0x5345bc, 0x5345cc, 0x5345dc, 0x5345ec (race+0x358[0..4]) + mod (EachExtraObj, 0x5345e0).
- 0x8bf11c: 0x422f9c(5), 0x422fc0(1), 0x422fe0(2), 0x423000(3), 0x423024(4), 0x52682c(p+1), 0x547a9c(1),
  0x551a08(p+1), 0x54d114(1).
- 0x8bfcc0: 0x8b45a0, 0x8b48f0, 0x8be8e0, 0x8bf12c, 0x8bfabc.
- 0x8bfc6c: only 0x3ff90c..0x3ffac4 (7). 0x8bfa78: only 0x3ff918..0x3ffad0 (7). 0x8bfc20: only 0x8b1200.
- [H] Readers of the inverse map `tab+0x58`: not found with the patterns searched.
