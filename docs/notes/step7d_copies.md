# Step 7d – who writes the "copies" of the karts in the final scene (static analysis, 5 Nov 2026)

Offset = decompressed main 4.0.1 (`../img/main.bin`, `../img/main.ann.asm`). [V] = read in the disassembly (or in the log
`step7d_data/eden_log_gp8_crash.txt`); [H] = hypothesis. Starts from `step7d_awards.md` and from the measured watchpoint
(write of entry8+0x21c 8 -> 10 at 0x86a244). No patch written, no file modified besides this one.

## 1. The function: 0x869fd4(raceMgr, replay) = "load the karts of the recording into the entries"

**Signature and caller [V].** 0x869fd4 (prologue `d101c3ff` at 0x869fd4, `ret` at 0x86a2b8). Only direct caller: 0x3df7a4,
inside 0x3df6b8 (virtual method: pointer at 0x1264f48 in the vtable of a scene/sequence class; the neighbouring methods are
0x3df4f0 and 0x3df600). 0x3df6b8 is a small state machine on `this+0x930`:
- state 0 (chosen at 0x3df680..0x3df6a0 when `[0x8aceb4()]+0x4e8` and `+0x4e9` are both != 0): `x20 = 0x3bc5ac([this+0x9b0])` =
  **recording** object (replay); `0x7e6fd4(holder, x20->vt+0x38())` copies the recorded settings into settingsB;
  `0x7e70b8(holder, x20->vt+0x48())`; then **`0x869fd4(rm = 0x8ace28(), x20)`**; then settingsB[+4] = 1, 0x86ef2c, state = 2;
- state 1: no recording (0x86ec8c, settingsB+0x1a0 = 0x10).
The watchpoint places it in the transition towards the final scene (SceneInit type 3 -> type 5) [V measured].

**Body [V].** x19 = rm, x20 = recording, `x21 = x20->vt+0x38()` = recorded settings (same format as settingsB:
12 records of 0x1c B at +0x30, count at +0x180; cf. the writer 0x86f474). Loop `x24 = 0..15` (0x86a28c `cmp x24,#0x10`),
counter `w22` = karts of the recording already placed, `x27 = 0x1c`:
1. backup of entry x24 in `rm+0xf0[x24]` (+0x44, +0x210..+0x228, and 0x8682c4 on +0xd0) (0x86a064..0x86a108);
2. if `entry+0x44 == 0` (type 0 = local human with GamePlayer) -> **hidden**: `+0x224 = 4` (0x86a1b0, w25 = 4) and
   `0x865238(e, 1)` (0x86a1e8): +0x50 = 1 (0x86524c), +0x230 = -1 (0x865280), slot map cleared (0x86af68 -> the mod's SlotSetHook);
3. otherwise (type 1 CPU or 2 empty): if `w22 >= x21+0x180` -> 0x864fcc(e, 2) (stays empty) and nothing else; if not
   (if type 2 -> 0x864fcc(e, 1) = becomes CPU), `x28 = w22 < 12 ? w22 : 0`, `x26 = x21 + x28*0x1c + 0x3c`;
   0x86565c(e, vt+0x40(w22), mii?, 0) (Mii branch if character != 0x1d/0x34 and bit 5); then copy of the record:
   `+0x210/+0x214/+0x218 <- rec+0x30/0x34/0x38`, **`+0x21c <- rec+0x3c` (0x86a244, measured)**, `+0x220 <- rec+0x40` (h),
   `+0x224 <- rec+0x44`, `+0x228 <- rec+0x48`; `0x865238(e, 0)` (0x86a280) -> slot; `w22++`.
4. end: `rm+0x1fc = 1` (0x86a298) = "entries replaced, to be restored".

**Formula [V].**
- source: record `i = w22` of the recording, address `x21 + 0x30 + i*0x1c` (x21 = vt+0x38 of the recording,
  x27 = 0x1c, x28 = i with clamp 12); i = 0 .. min(rec+0x180, number of non-human entries) - 1;
- destination: **the i-th entry with `+0x44 != 0`, in index order**. With the humans in 0..N-1: **dest = N + i**.
  Both "16 - N + i" and "12 + i" are refuted: they coincide with N + i only for N = 4 (16-4 = 4) and N = 12.
- Order of the records = kart index of the recorded race (0x869a14 numbers the valid entries in order: humans 0..7, CPUs 8..11);
  observed: characters copied 10, 0, 12, 3, 18, 20, 15, 33 = P1..P8 = records 0..7 [V log + measurement].
- Origin of the data: **the recording of the race** (neither the locals list nor the standings): `[this+0x9b0]` -> 0x3bc5ac ->
  vt+0x38. That it is the last race of the GP is [H strong] (7d report: 12 streams per kart).

**Slot +0x230 = 8,9,10,11,0,1,2,3 [V].** In 0x865238(e, 0): if +0x230 != -1 it keeps it, otherwise `0x86a7f4(rm, id)` = first free
slot among 0..11 (12-byte bitmap, 0x86a808..0x86a8a0). Entries 8..11 (CPUs in the race) keep 8..11; entries 12..15 (empty)
take 0..3, freed shortly before because the humans 0..7 are hidden earlier in the same loop.

**After [V].** 0x8ac6a4 (init of the next scene): if `scene+0x8c9` -> `0x86a2bc(rm)` restores from the backup (loop 16,
0x86a418); then 0x869dec (only settingsB+8 == 4), `scene+0x8c9 = rm+0x1fc`, tail call **0x869a14** = settingsB from the valid ones:
`+0x22c` = kart index, `rm+0x1cc[k]` = entry, record k via 0x86f474, **+0x180 = number of valid entries**.
Log: `after 0x869a14 settingsB+8=0 +0x180=8` and `KartDirInit ... settings+8=0 +0x180=8 -> n=8` (scene 3 -> 5) [V].
KartDirector: `O+0xc0 = [0x86f7bc()+0x180]` (0x13d7ac..0x13d7bc, settings A) [V]; A = B at the scene change [H, the log gives them equal].

## 2. The original limit

[V] raceMgr (ctor 0x8689b8, object 0x238 B): array of entries `+0x50 {n, cap}`/`+0x58 ptr` with **inline buffer of 16** at +0x60
(0x5fb28c(rm+0x50, 16, rm+0x60) at 0x8689f8) and backup array `+0xe8/+0xf0` with inline buffer of 16 at +0xf8; owning
list +0x38/+0x40 of 16 (alloc 0x80 B at 0x868b30, cap 0x10 at 0x868b44); 0x868b0c creates 16 entries (0x868cdc).
Default 0x868a80: entry 0 type224 0, 1..11 = 1, **12..15 = 4 (unused)**.

**16 = 4 max locals + 12 karts.** In the race at most 12 entries are needed; the 4 spare ones exist for the recording: the N
humans are hidden (they cannot drive a recorded kart: they have GamePlayer/controller) and the 12 recorded karts go
into the 16 - N non-human entries. Condition: `16 - N >= 12` <=> **N <= 4**. Confirmed by 0x869dec (mode 4): fixed humans 0..3
(`cmp x20,#3` at 0x869ecc) and at most 12 karts (`cmp w21,#0xb` at 0x869eec) [V].

With N = 8: non-human entries = 8 (8..15), records 0..7 (the 8 humans) -> entries 8..15, **records 8..11 (the 4 CPUs) have no
entry** and the CPUs 8..11 of the race are overwritten (not "copies at the tail": it is the same in-order filling). 0x869a14 counts
8 valid entries -> settingsB+0x180 = 8 -> KartDirector n = 8 -> d[8..11] = NULL; the recording has 12 streams (groups
k = 0..11 created fixed at 0x878b..0x878d50) -> group 8 delivers the events to d[8] = NULL -> jump to 4 (crash).
Kart of the scene k = record k (entry N+k): with 12 entries the stream k <-> d[k] correspondence is exact, as in the original.

There is no "single constant": the capacity is the inline array (changing the cap to 20 would overwrite +0xe8..). The number
that matters is `16 - N`.

## 3. Options

### (A) Structural, original flow with N = 8: raceMgr with 20 entries (recommended)
Entries needed: **8 humans + 12 recorded karts = 20** (extension of "4 + 12 = 16"). In the race 12 entries stay in use
(0..7 humans, 8..11 CPU, 12..19 type224 = 4). In the final scene: humans 0..7 hidden, records 0..11 -> entries 8..19, slots
8..11 kept + 0..7 new (12 slots, the limit 12 of 0x86a7f4 is enough), 0x869a14 -> 12 valid, **settingsB+0x180 = 12,
KartDirector n = 12** (as in the race: capacity already proven), `rm+0x1cc[12]`, slot map +0x19c[12] unchanged.

Patches (all [V] as original word; the new word is computed):

| offset | function | original | new | purpose |
|---|---|---|---|---|
| hook ctor 0x8689b8 (already RaceMgrCtorHook) | ctor | – | after Orig: `rm+0x54 = 20, rm+0x58 = bufE[20]; rm+0xec = 20, rm+0xf0 = bufB[20]` (n is 0 after 0x5fb28c [V]) | capacity 20 outside the object |
| 0x868b30 | 0x868b0c init | `321903e0` orr w0,#0x80 | `52801400` mov w0,#0xa0 | list +0x40: 20 pointers |
| 0x868b44 | 0x868b0c | `321c03e8` orr w8,#0x10 | `52800288` mov w8,#0x14 | cap +0x38 = 20 |
| 0x868cdc | 0x868b0c | `7100429f` cmp w20,#0x10 | `7100529f` | creates 20 entries (+ 20 backups of 0x120 B) |
| 0x868adc | 0x868a80 default | `f100429f` | `f100529f` | 16..19 -> type224 4 |
| 0x86a28c | **0x869fd4** | `f100431f` cmp x24,#0x10 | `f100531f` | recording over 20 |
| 0x86a418 | 0x86a2bc restore | `f100429f` | `f100529f` | restore of 20 |
| 0x869cd8 | 0x869a14 settingsB | `f100431f` | `f100531f` | counts 12 valid |
| 0x86a834 | 0x86a7f4 free slot | `f100411f` | `f100511f` | slots occupied by 16..19 seen |
| 0x86af50 | 0x86aee4 (n-th by type) | `f100413f` | `f100513f` | consistency |
| 0x869174 | 0x869040 (kart map, +0x1cc) | `f100411f` | `f100511f` | consistency |

Other loops at 16 over the entries in the raceMgr (outside the path of the final scene [H], to be extended for consistency, same
transformation `#0x10 -> #0x14`, imm<<10: +0x1000 to the word): 0x86902c `f100429f` (0x868fec, only +0x4c<=3), 0x869448
`710042df`, 0x8694cc `710042df`, 0x86953c `f10042df`, 0x8695fc `f100429f`, 0x869754 `f100411f` (0x869180 menu filling,
hooked in trampoline), 0x869894 `f10042df`, 0x86996c `f100429f` (0x869760), 0x869fb8 `f100429f` (0x869dec, mode 4: it also has
fixed #3/#0xb), 0x86a7d8 `f100429f` (0x86a784 GamePlayer release), 0x86b41c/0x86b864/0x86b8bc/0x86b980 `f10042bf`,
0x86b9f8 `f10042bf`, 0x3df5d4 `f10042bf` (0x3df4f0, same class as 0x3df6b8, only type224 == 3).
Cannot be extended with a constant: **0x86b19c** (called from 0x501b18) has 16 unrolled calls to 0x865298 (0x86b43c..0x86b61c,
`cmp w8,#0xe/#0xf/#0x10` on the count) -> if needed, hook after with 0x865298 on entries 16..19 [H: not in the replay flow];
0x869a14 has 16 unrolled `+0x22c = -1` (0x869a34..0x869af4) but the loop rewrites them all [V]. Excluded: 0x86ac30 (step 4 on
+0x17c = locals, not entries), 0x86a594 (replaced by the mod). Functions outside the raceMgr with 0x8ace28 and `cmp #0x10`
to be checked [list V, relevance H]: 0x44d018, 0x489bf4, 0x4a0ac0, 0x4b43b4, 0x4f9ccc, 0x4fbd7c, 0x501c78, 0x53f9ac,
0x55211c, 0x8845f4, 0x8da04c.
Mod: `CompactLocalsHook` (j < 16) and `AssignGamePlayerHook` (j < 16) -> use `*(u32*)(rm+0x50)`; `EntryById` already uses +0x50.
Side effects [H]: +4 entries (4 x 0x2b0 + 4 x 0x120 B of heap), ids 16..19 never seen before by the code (SlotSetHook accepts them:
map per slot); in race/menu they stay type 2/type224 4 like 12..15 today.
**Award ceremony [H]:** identical to the original case: all 12 recorded karts (8 humans with the right characters + 4 CPUs),
podium with the first 3 of the standings whoever they are.

### (B) Cautious: trampoline on 0x87cb60
0x87cb60 [V]: `ldr x8,[x0,#8]; ldr w8,[x8,#8]; cmp w8,#2; cset w0,eq; ret` (first word `f9400408`), 12 calls.
Callback: `k = *(int32_t*)g; if (kartDir && k >= *(int32_t*)(kartDir+0xc0)) return false; return Orig(g);` with `kartDir`
saved in KartDirInitHook (0x13d778, already present). No change to structures.
**Award ceremony [H]:** only the 8 humans (records 0..7 -> entries 8..15, right characters); the 4 CPUs disappear. If a CPU is
in the top 3, the podium has a spot without a kart or another access to d[k] = NULL (pose 0x879998.., camera, readers of
sys+0x238 in 0x3a2b88..0x3a46c8): concrete risk (with 4 strong CPUs it is frequent).

### (C) Minimal alternative: reuse the entries of locals 5-8 as guests of the recording
Trampoline on 0x869fd4: before Orig, for the entries of humans 4..7 `0x864fcc(e, &1)` (they become CPUs, GamePlayer
released); after Orig, in the backup `rm+0xf0[id]+0 = 0` so that 0x86a2bc brings them back to type 0 (0x864fcc -> 0x86a594/B3 reassigns
the GamePlayer). Result: non-human = 4..15 = 12, records 0..11 -> entries 4..15, n = 12, slots 4..7 kept + 0..3 new.
No array extension. Cons [H]: it touches the state of the locals (GamePlayer/npad reassignment on restore, binding
0x8652f8 not redone), and it is a deviation from the flow; award ceremony as (A).

## Recommendation
(A): it is exactly the game's flow with the design constant "max locals + 12" brought to 8 + 12; the essential words are
8 (ctor + 0x868b30/b44/cdc/adc + 0x86a28c/0x86a418/0x869cd8/0x86a834) plus the consistency loops. (B) only as a safety
net (it can stay installed even with (A): with n = 12 it never triggers).
Live checks: after 0x869fd4 entries 8..19 with characters of records 0..11 and +0x230 = 8..11,0..7; after 0x869a14
settingsB+0x180 = 12; KartDirInit n = 12 in scene 3/5; on return to the menu entries 16..19 type 2 and humans 0..7 restored.
