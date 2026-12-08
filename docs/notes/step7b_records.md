# Step 7 B – 3D previews at 8: state as of 4 Nov 2026 and plan "model lists 12 → 16 records"

Related documents: `step7b_plan.md` §7-7.4 (chronology), `step7b_menu8.md` (original flow with N = 8), `step7b_loader.md`
(loader and scheduler), `step7b_cache.md` (model lists, ring of 5, 12 records), `step7b_ghost.md` (ghosts).
Build with the previews: `MK8DX_P7_MENU3D8=1 scripts/build.sh` (default 0 = mod without previews, stable).

## 1. What works [VERIFIED in Eden]
- **Original flow with N = 8** (all-or-nothing patch in `src/program/main.cpp`, block `m3d8`):
  - default local players 8: `0x869180(rm, N)` at 0x4f9e60 / 0x4fa254 (`321e03e1` → `321d03e1`);
  - count limit of the menu mode 8: 0x86edd4 / 0x86f080 / 0x86f4ec (`321e03eb` → `321d03eb`);
  - heap of the menu scene (TaskHeap of the task entry, created at 0x603290) 0xd200000 → 0x10000000 (`HeapCreateHook`);
  - KartWork heap 0x1864000 → 0x30c8000 (`KartWorkSizeHook` 0x13da28).
  - The game creates 8 KartUnits by itself, the per-kart managers at 8, 8 resource slots prepared and loaded at startup, the scheduler at 8.
- Other necessary pieces (code limits, not patches on symptoms): `MenuKartCfgHook` 0x13e59c (configuration unrolled for 4),
  `MenuPresetHook` 0x147738 (8pl preset), 6 guards of the pedestal viewer, 4 extra views with camera from the descriptor,
  layer+0xde4 bit 0x4 copied from Sub0 (ghosts), view masks 4..7, E1 order in the menu, "Main" renderer with 8 views.
- **4P**: identical to the original, even under stress. **8P**: 8 small previews in the 8pl positions, one change at a time correct for
  all 8 (log `step7b_data/eden_log_flow8_rebuild.txt`: each unit from its own slot and buffer, 0 unmapped reads).
- Solved along the way (already in STATE): inline hook stub without NZCV (P8), null reads @0xc0 (Model3DSlot guard).

## 2. The open problem: simultaneous changes at 8 [VERIFIED with log]
- With 8 cursors moved together, after a while the search for a free record in the **Body** list fails:
  `cache: Body list sys+77f8 search = -1 ... records: 1/1 x10, 257/257 x2` (log `step7b_data/eden_log_cache_meas1.txt`).
  Right after, the rebuild of the KartUnit does not find the `m_Body` material (guard 0x68fffc), the loading thread may die
  and the previews freeze for everyone (even the following 4P).
- Cause: **every model list of the loader has 12 records**. In the original they are enough (4 slots × 2 buffers = 8 handles); with 8 players
  the handles are 16. The original 4-player menu withstands the same stress (control test with the default build).
- Second related limit: **ring of 5 entries** for Body/Wing in the menu (0x884f2c / 0x8852b8, `cmp #5` at 0x885250 / 0x8855dc), which
  evicts an entry in use when the different bodies are more than 5 (4 + 1 in the original → 8 + 1 with 8 players).
- The coins in the P6-P8 cells are probably the fallback model when a piece stays NULL: to be rechecked after the fix.

## 3. Structures [VERIFIED static, step7b_cache.md]
- sys = 0x8ace44(), object of 0x9a50 (new at 0x3de9f4). Seven "ModelSmartCacheList" lists, **12 records** each, 3-word key,
  refcount per handle, unrolled search (`cmp #0xc` + 12 checks):

  | list | offset in sys | records | heap per record (Stable) | init | search |
  |---|---|---|---|---|---|
  | Driver | 0x5060 | 12 × 0xc0 | 0x500000 | 0x3dac38 | 0x88e6f4 |
  | Emblem | 0x59f8 | | | | |
  | Tire | 0x62c0 | | 0x100000 | | |
  | (other) | 0x71f0 | | | | |
  | Body | 0x77f8 | 12 × 0xc8 | 0x533333 | 0x3db600 | 0x88f5b4 |
  | Wing | 0x8458 | 12 × 0xc8 | 0x1b3333 | 0x3db958 | 0x890374 |
  | Arm | 0x90b8 | 12 × 0xc0 | 0x119999 | 0x3dbcb0 | 0x890944 |

- The "Stable" record heaps are created at startup (0x3da428) in the BackgroundLoad heap (0x13b00000, sys+0x4ed0).
- Handle in the loading buffer L (ctor 0x890ddc, sys+i*0x20+0x160/+0x168): Body at L+0x3e0 (vt 0x12d2a20: +0x28 lookup 0x88f44c,
  +0x30 release 0x88f898). 0x892338(L, desc) → 0x895a44: releases then searches. Search 0x88f5b4: loaded record with equal key,
  otherwise the first with +0x3c = 0, otherwise a modulo-12 round from cursor +0xc58 over the records with refcount ≤ 0; if none → -1.
- 0x3dd478(record, key): reuses without rebuilding if refcount ≠ 0 or key equal and loaded.
- Menu ring: 5 entries of 0x98 B at list+0x960 (heap 0x533333 Body / 0x1b3333 Wing, parent [sys+0x320] = CourseResource
  0xe404000 created in 0x3d5794: after the 10 entries ~2.8 MiB free); the loop at 0x885284 (`cmp #0x960`) writes into the 12 records
  rec+0x98..+0xb8 = entries 0..4, rec+0xc0 = &cursor (list+0xc5c). The Wing list follows the Body (+0xc60): no in-place extension.
  Part 0 Body/Wing 0x89d668 / 0x89dae4 (eviction (c+1) mod 5, refcount blindly decremented 0x89da20, 0x89b290 freeAll+memset).

## 4. Plan for the next session: lists 12 → 16 records (and ring 5 → 9)
Same method as the previous steps: first a complete static analysis with words verified by script, exact plan to the user, then
implementation and stress test; no patches on symptoms, the game's limits are extended.
1. **Reconstruct every list and all the points that use the 12 records**: search (0x88e6f4, 0x88f5b4, 0x890374, 0x890944 and those of
   Emblem/Tire/0x71f0), assignment, release (vt+0x30), refcount, cursor +0xc58, the ring loop 0x885284, destruction,
   readers by index (handle +0x98), and the fields after the array (what lies between one record and the next list).
2. **Relocate the records** to a larger area (16 records per list): the lists are contiguous in the sys object, so no in-place
   extension; define where (mod memory or game heap) and how to update all the accesses (`cmp #0xc` immediates,
   unrolled searches, bases `add xN, xM, #off`).
3. **Create the heaps of records 12..15** with the same scheme as startup (0x3da428, BackgroundLoad sys+0x4ed0), measuring first the
   available memory (`MaxAlloc`) in BackgroundLoad and in the parents.
4. **Menu ring 5 → 9** (Body and Wing) together with the lists: extra entries with the same constructor (vt from GOT 0x1310528, heap with
   0x605128 and 0x8ad040, parent [sys+0x320]) and memory (+27.6 MiB: CourseResource or another parent to be measured).
Acceptance: stress with 8 cursors with no -1 searches, no m_Body guards, sys+0x5050 never stalled, previews always correct;
4P unchanged; no coin.

## 5. Outcome (4 Nov 2026, afternoon)
Plan executed: step7b_records_plan.md (S0 measurements, S1-S3 lists at 16, S4 ring at 9; §7-9 outcomes in Eden). Acceptance reached:
stress at 8 with 0 -1 searches (Arm excluded, acquire failure present in the original too), 0 m_Body guards, sys+0x5050 never stalled
(max 42 frames), correct previews for all 8, no coin (different cause: step7b_coin.md), 4P up to the karts
(step7b_4p_plan.md). Commits 4e3e46b, 1373c2b, 7f8d5cb, 98e6f90, 125c637.
