# Step 7d – census for the raceMgr with 20 entries (option A) – static analysis, 5 Nov 2026

Offset = decompressed main 4.0.1 (`../img/main.bin`, `../img/main.ann.asm`). [V] = read in the disassembly; [H] = hypothesis
(typically: "in which scene it runs"). No file modified besides this one. Starts from `step7d_copies.md` (option A).

Premise used throughout the census: outside the final scene (between 0x869fd4 and the restore 0x86a2bc) entries 16..19 are
always type224 = 4 / type +0x44 = 2 like today's 12..15 (0x868a80 with the 20-loop) -> almost all the code that skips
or does not see them is harmless. What matters: (a) code that with ids 16..19 writes/reads 16-element arrays out of bounds; (b) code
that runs in the final scene, where entries 12..19 carry the registered karts 4..11 (in the original N=4 they were 4..15, all <= 15).

## 1. raceMgr layout [V]

- Allocation 0x8ac370: `mov w0,#0x238` + 0x5faae0 -> **0x238 B object** [V]; only ctor 0x8689b8 (called only from 0x8ac380).
- 0x5fb28c(arr, cap, buf) = `if (cap>=1 && buf) { arr+8 = buf; arr+0 = 0; arr+4 = cap }` [V].
  - 0x8689f8: arr = rm+0x50 {n +0x50, cap +0x54, ptr +0x58}, inline buffer **rm+0x60..+0xdf** (16 x 8);
  - 0x868a00 `str xzr,[x19,#0xe8]!` (x19 becomes rm+0xe8): arr = rm+0xe8 {+0xe8, +0xec, ptr +0xf0}, inline **rm+0xf8..+0x177**;
    then the ctor writes "+0x90/+0x114/..." are relative to rm+0xe8 (= rm+0x178, +0x1fc, +0x1fd, +0x200..+0x208,
    -1 on rm+0x17c..+0x19b, zeros up to +0x234). rm+0xe0 (8 B) zeroed separately.
- **No other use of the inline buffer** [V]: the only calls to 0x5fb28c in the area 0x860000..0x8b0000 are the two in the ctor
  (the others 0x87eef8/0x87ef58/0x87efb8/0x87f388/0x8abd64 are other objects); no `add x,rm,#0x60/#0xf8` in the
  raceMgr methods; in the 319 xrefs to 0x8ace28 the direct accesses to rm are only +0x50, +0x58, +0x178/+0x17c/+0x180/+0x184/+0x188,
  +0x1fc/+0x1fd, +0x200..+0x214, +0x20c (address, 0x862008), +0xe0 (one str and one stp) – never +0x54/+0x60..+0xdf/+0xec/+0xf0/+0xf8..+0x177.
  The reads `[x,#0x54]`/`[x,#0xec]` in the area (0x86e990, 0x86f6ac, 0x869b7c, 0x868434) are of settings/entry, not of rm.
  -> Replacing +0x58/+0xf0 with external buffers of 20 and cap +0x54/+0xec = 20 is safe; the inline one stays unused.
- 0x868b0c (init) [V]: owning list +0x40 (alloc 0x80, alignment 0x40) with cap +0x38 = 16, counter +0x4c; if the
  list is full the entry is not registered (csel on slot 0, no overflow, only a leak) -> must be extended as per the report.
  The push in +0x50 (0x868c48) and in +0xe8 (0x868cb4) checks `n < cap` -> with cap 20 from the ctor-hook all 20 get in.
  The entry id is saved in **entry+0x48** (0x8647b0, from 0x86478c(e, rm, idx)).

## 2. External functions of the report (point 1)

| function | what it iterates / indexes [V] | 16-element array per entry? | with 20 entries |
|---|---|---|---|
| 0x44d018 | param w1 <= 0x10 = enum (not an entry); 0x86e8e4(w1) = kart k (<= 11) -> rm+0x1cc[k] -> entry with check `n > id` | no | **OK** (the #0x10 is not an id) |
| 0x489bf4 | `and #~3/#~7; cmp #0x10` on path id (+0xeac, +0x30), calls 0x86a958 | no | **irrelevant** (does not touch entries) |
| 0x4a0ac0 (vt 0x1273c30) | loop **entries 0..15** (0x4a0e84), check n, skips type 2 / fields -1 / type224 4 / +0x50; loads character/kart resources (0x41ffd8, 0x415740 on e+0x210..0x21c), 0x852d1c(id) clamps to 12 | no (0x852d1c clamp `<0xc`) | **to be extended** 0x4a0e84 [H: needed if it runs in the final scene – then 16..19 are registered karts to be loaded] |
| 0x4b43b4 | one entry (`w21` with check n) and kart object `[x20+0x728]+0x1f0[w19]` with check +0x1e8; the `cmp w8,#0x10` (0x4b4bd8) is on the character type | no | **OK** |
| 0x4f9ccc (start, from 0x400b94) | saves type224 of entries **0..15 unrolled** into the global 0x13426c0+0x2c..+0x68 (16 ints; from +0x6c another static begins: 0x4fed4c), 0x869180(rm,4->8 mod,1,0), loop 0..15 0x864c5c(e,0,0); unrolled restore in 0x4f9eb8 (0x4fa014..) | **yes**: global [16] | **do NOT extend the save** (unrolled, no room); 16..19 stay 4: irrelevant [V structure, H use]. Loop 0x4f9ea4 extendable (harmless) |
| 0x4fbd7c (from 0x499fd8) | loop 0..15 0x41ff50/0x42022c (type224 -> 4 except the first human and the type 3) then +0x228 = 2 on 0..15 **unrolled** (0x4fc004..0x4fc0cc); same for 0x4fb290 and 0x4fba48 (+0x228 unrolled) and 0x4fbb28 (0x86c010(e+0x58) unrolled 16 with check n) | no (but unrolled) | **irrelevant**: 16..19 stay type224 4 [H]. 0x4fbf00 extendable (harmless) |
| 0x501c78 (from 0x52e210) | loop 0..15: if type224 != 0 -> 0x42022c(id,&4) (hides) | no | **irrelevant** (16..19 already 4); 0x501cd4 extendable |
| 0x53f9ac (results UI) | loop entries 0..15 (0x53feb8 `b.lt`) with check n; skips type 2 / -1 / type224 4 / +0x50 / +0x22c < 0; rows indexed with the rank (<= 11, `cmp #0xb`) and kart +0x22c clamp 12; 0x5205cc -> 0x420da0(id) with check n | no | **to be extended** 0x53feb8 [H: needed only if it runs in the final scene] |
| 0x55211c | iterates the **locals** rm+0x17c[x28] (`cmp x28,#4` csel); the `cmp w8,#0x10` (0x552438) is on the character (+0x21c) | no | **irrelevant** for the entries (limit of 4 locals: separate issue) |
| 0x8845f4 | loop 0..15 with check n; loads the parts (vt+0x98, e+0x210) for id < 12 or for id >= 12 **only if human** (+0x44 == 0) | no | **OK** (16..19 never human); harmless extendable |
| 0x8da04c | switch on `nn::oe::PopNotificationMessage()-0xf <= 0x10`; writes only rm+0x200/+0x204/+0x208 | no | **irrelevant** |
| 0x86b19c (from 0x501b18 <- 0x501a70 <- 0x4e2454/0x4e93e0, after 0x854854) | network session ([0x12f9fb8]+0x28+0xf0, stations +0x38/+0x40 and +0xf8/+0x100, 0x853d80 = network player -> entry id). **Three 16-element arrays on the stack**: `sp+0x8` byte[16] (written `strb [sp+8, id]` at 0x86b384/0x86b3d4 **without limit**), `sp+0x18` int[16] (list 0..15, swaps at 0x86b858), `sp+0x58` int[16] (-1, indexed with +0x22 of the station). Loops 0x86b41c/0x86b864/0x86b8bc index these arrays; 16 unrolled calls 0x865298 (0x86b43c..0x86b61c, check n). Then 0x86b8dc..0x86b94c iterates **n** entries (fills +0x17c / slot map, already patch B1e) and 0x86b980 loops 16 over entries. | **yes** (stack) | **do NOT extend 0x86b41c/0x86b864/0x86b8bc** (read/write outside the stack arrays: sp+0x18.., sp+0x98..0xa7 = saved registers). Ids 16..19 do not arrive [H: on the network the ids are <= 11]. No hook needed: network-only path [H]. 0x86b980 is extendable |
| 0x3df5d4 (0x3df4f0, same class as 0x3df6b8) | loop 0..15 with check n, only type224 == 3 (network) | no | **OK**, harmless extendable |

## 3. Other places (point 2)

**External readers of rm+0x50 [V]:** all 138 reads in the callers of 0x8ace28 are bound checks (`cmp n,id; b.ls`
-> NULL, or `cbz n`/`cmp n,#k; b.lo` for constant indices). No external code uses n as a loop limit -> no
external loop automatically goes to 20. The external loops over entries are all with constant 16 (list above) or per kart 0..11.
Inside the raceMgr n is used by: 0x868a9c (default), 0x86b8dc (0x86b19c), and the inline checks of EntryById.

**"id <= 15" guards (cmp #0xf; b.hi/b.ls) in front of rm+0x58[id] – not in the report [V]:**

| offset | function | use | with 20 |
|---|---|---|---|
| 0x86ebcc | 0x86ebbc(id) -> e+0x22c (kart index), otherwise -1 | called from 0x42022c, 0x420358..0x420ee8, 0x5373cc, 0x546324/0x54633c, 0x5472a8/0x5472c0 and **0x882468** (0x8823f8: for slot 0..11 -> slot map -> entry -> kart index) | **to be extended**: in the final scene slots 0..7 point to entries 12..19 (report 7d: new slots 0..7); 16..19 would give -1 where the original (12..15) gave the index [V code, H that 0x8821c0 runs there] |
| 0x86eae8 | 0x86eac4(k): kart k -> rm+0x1cc[k] -> entry -> GamePlayer +0x200 -> +0x768 | called from 0x3a2a1c..0x3a4bf0 (podium/award ceremony system of report 7d) and 0x7c92c0 | extend for consistency: for the registered karts (CPU, +0x200 null [H]) the result is -1 anyway |
| 0x4e4a20 | 0x4e4a04: object -> 0x853d80 -> entry name (+0x1a0) with check n | 0x3ea1e0/0x3eef9c/0x3f0114/0x3f14c0 | extend (consistency: names of karts 16..19) |
| 0x50f258 | kart (clamp 12) -> rm+0x1cc -> entry with check n -> message | – | extend (consistency) |
| 0x4278fc | 0x4278d8: object -> 0x853d80 -> rm+0x58[id]+0x44 (without check n) | – | extend (consistency; n = 20 always) |

**"id <= 11" guards [V]:** 0x4e440c / 0x4e4548 (0x853d80 -> `cmp #0xb`, item events in race), 0x4e6cd4 / 0x4e6d8c
(e+0x48 <= 11 -> kart object [x19+0x728]+0x1f0): in race the ids are <= 11; in the final scene they skip ids >= 12 even
in the original -> **DO NOT TOUCH**.

**16-element arrays indexed with the id [V]:** found only the global 0x13426ec[16] (0x4f9ccc/0x4f9eb8, unrolled) and the three
stack arrays of 0x86b19c. None in the loops to be extended (verified: in the bodies of the loops of point 4 the only accesses indexed
with the loop variable are rm+0x58[i] / rm+0xf0[i]). Clamps `cmp #0x10; csel lo` in the binary (54 sites): none
fed by an entry id among those followed (0x3e1b28.. = table of names 0..15 of a scene, 0x8c96xx 0x58 B records,
etc.) [H: not all traced]. Per-kart tables (settingsB 12 records, rm+0x1cc[12], slot map +0x19c[12], 0x86a7f4 bitmap
12, KartDirector, registration of 12 streams) use kart/slot index <= 11, unchanged (0x869bd8..0x869bec clamps k to 12).

**Functions replaced by the mod:** 0x868f00 (CompactLocalsHook) contains the 16-loop 0x868fd0 (not in the report) – no need to
patch it, but in the mod `for (j < 16)` -> `j < *(u32*)(rm+0x50)`; 0x86a594 (AssignGamePlayerHook) same (j < n);
0x86af68 (SlotSetHook) accepts any id.

## 4. Verification of the report words (point 3) [V]

All the original words of the report match the binary. Encoding: `cmp` imm12 at bit 10 -> #0x10 = 0x4000, #0x14 =
0x5000 (+0x1000), #0xf -> #0x13 = +0x1000 (0x3c00 -> 0x4c00). Mov: `mov w0,#0xa0` = 0x52801400, `mov w8,#0x14` = 0x52800288
(MOVZ, imm16<<5) – correct.

Errors/corrections:
1. **0x86b41c, 0x86b864, 0x86b8bc must be removed from the loops "for consistency"**: they index 16-element arrays on the stack (sp+0x8 byte,
   sp+0x18 int, sp+0x58 int) -> with 20 they read/write out of bounds (0x86b858 swaps inside sp+0x18 with index up to 19 ->
   overwrites sp+0x58; 0x86b880 reads sp+0x98..0xa4). 0x86b980 and 0x86b9f8 (0x86b9b0) instead are safe.
2. 0x869448 (`cmp w22,#0x10; b.ge`) is not a loop but the entry guard of the loop 0x8694cc: it must be extended **together with**
   0x8694cc (it already is in the list).
3. 0x868adc: the `cmp` is separated from the `b.ne` by a `str` (0x868ae0) – no problem, the patch is correct.
4. Missing from the report: the 5 `#0xf` guards of point 3 (above all 0x86ebcc), and the loop 0x868fd0 (inside 0x868f00, already
   replaced by the mod).
5. 0x869754 is inside 0x869180, hooked with a trampoline: the word patch applies to the original called by Orig [V mod: 4724].

## FINAL PATCHES

| offset | original word | new / hook | reason | |
|---|---|---|---|---|
| ctor 0x8689b8 (RaceMgrCtorHook, after Orig) | – | `rm+0x54=20, rm+0x58=bufE[20]; rm+0xec=20, rm+0xf0=bufB[20]` (n = 0 after the ctor) | capacity 20 outside the object (0x238 B, inline unused) | [V] |
| 0x868b30 | 321903e0 `orr w0,#0x80` | 52801400 `mov w0,#0xa0` | owning list of 20 pointers | [V] |
| 0x868b44 | 321c03e8 `orr w8,#0x10` | 52800288 `mov w8,#0x14` | cap +0x38 = 20 | [V] |
| 0x868cdc | 7100429f | 7100529f | creates 20 entries + 20 backups | [V] |
| 0x868adc | f100429f | f100529f | default: 16..19 type224 4 | [V] |
| 0x86a28c | f100431f | f100531f | 0x869fd4 registration on 20 | [V] |
| 0x86a418 | f100429f | f100529f | 0x86a2bc restore 20 | [V] |
| 0x869cd8 | f100431f | f100531f | 0x869a14 counts 12 valid | [V] |
| 0x86a834 | f100411f | f100511f | 0x86a7f4 slots occupied by 16..19 | [V] |
| 0x86ebcc | 71003e7f `cmp w19,#0xf` | 71004e7f `#0x13` | 0x86ebbc id->kart for ids 16..19 (0x8823f8 per slot) | [V word, H scene] |
| 0x86eae8 | 71003e7f | 71004e7f | 0x86eac4 kart->entry->GamePlayer (podium) | [V word, H effect] |
| 0x4e4a20 | 71003e7f | 71004e7f | entry name 16..19 | [V word, H effect] |
| 0x50f258 | 71003d1f | 71004d1f | kart->entry 16..19 | [V word, H effect] |
| 0x4278fc | 71003c1f | 71004c1f | object->entry 16..19 | [V word, H effect] |
| 0x86af50 | f100413f | f100513f | consistency (n-th per type) | [V] |
| 0x869174 | f100411f | f100511f | consistency (kart map +0x1cc) | [V] |
| 0x86902c | f100429f | f100529f | consistency (0x868fec) | [V] |
| 0x869448 + 0x8694cc | 710042df / 710042df | 710052df / 710052df | menu fill (guard + loop, together) | [V] |
| 0x86953c | f10042df | f10052df | menu fill, slot | [V] |
| 0x8695fc | f100429f | f100529f | restore inside 0x869180 (rm+0x1fc) | [V] |
| 0x869754 | f100411f | f100511f | 0x869180 (trampoline) | [V] |
| 0x869894 | f10042df | f10052df | 0x869760 | [V] |
| 0x86996c | f100429f | f100529f | 0x869760 | [V] |
| 0x869fb8 | f100429f | f100529f | 0x869dec mode 4 (fixed #3/#0xb stay) | [V] |
| 0x86a7d8 | f100429f | f100529f | 0x86a784 GamePlayer release | [V] |
| 0x86b980 | f10042bf | f10052bf | 0x86b19c, loop over entries only | [V] |
| 0x86b9f8 | f10042bf | f10052bf | 0x86b9b0 | [V] |
| 0x4a0e84 | f100429f | f100529f | resource loading per entry (vt 0x1273c30) | [V word, H scene] |
| 0x53feb8 | f100429f | f100529f | results UI per entry | [V word, H scene] |
| 0x3df5d4 | f10042bf | f10052bf | consistency (type224 3) | [V] |
| 0x884b3c | f100429f | f100529f | consistency (harmless: >=12 only humans) | [V] |
| 0x4f9ea4 / 0x4fbf00 / 0x501cd4 | f100427f / 710042bf / f100427f | f100527f / 710052bf / f100527f | consistency, harmless (16..19 already 4) – optional | [V] |
| mod CompactLocalsHook / AssignGamePlayerHook | `j < 16` | `j < *(u32*)(rm+0x50)` | ids 16..19 | [V] |

## DO NOT TOUCH

| offset | reason |
|---|---|
| 0x86b41c, 0x86b864, 0x86b8bc (0x86b19c) | they index 16-element arrays on the stack: with 20 out-of-bounds accesses [V]; network-only path [H] |
| 0x86b43c..0x86b61c (0x86b19c) | 16 unrolled calls 0x865298, not extendable; network-only, no hook needed [H] |
| 0x86b384 / 0x86b3d4 (0x86b19c) | `strb [sp+8, id]` without limit: safe only because on the network id <= 11 [H]; do not introduce ids >= 16 in that path |
| 0x4f9ccc / 0x4f9eb8 (0x4f9d04.., 0x4fa014..) | save/restore of type224 in global [16] (0x13426ec, +0x6c already belongs to another static): 16..19 stay 4 [V/H] |
| 0x4fb290, 0x4fba48, 0x4fbd7c (0x4fc004..), 0x4fbb28, 0x82cb74 | unrolled writes on 16 entries (+0x228, +0x224=4, 0x86c010): 16..19 stay as they are (4) [H] |
| 0x869a34..0x869af4 (0x869a14) | 16 unrolled `+0x22c = -1`: the extended loop (0x869cd8) rewrites +0x22c of all 20 [V] |
| 0x868fd0 | inside 0x868f00, replaced by CompactLocalsHook [V] |
| 0x86ac30 (0x86acdc), 0x55211c | iterate the locals (+0x17c), not the entries [V] |
| 0x4e440c, 0x4e4548, 0x4e6cd4, 0x4e6d8c | guards id <= 11 on kart objects (12): correct also with 20 [V] |
| 0x869ecc `#3`, 0x869eec `#0xb` (0x869dec) | limits of humans/karts of mode 4, not of entries [V] |
| 0x86e8e4/0x86e91c `cmp #0xb`, 0x852d1c `cmp #0xc`, 0x86a7f4 bitmap 12 | kart/slot indices (12) [V] |
| 0x44d018, 0x489bf4, 0x4b43b4, 0x8da04c | #0x10 is not an entry id / no entry loop [V] |
| 0x5fb28c, inline buffers rm+0x60/+0xf8 | no other user: leave them unused [V] |
