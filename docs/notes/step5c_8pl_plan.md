# Step 5c – 8-player selection without the "second at 4": 8pl layout from the first image (static plan)

Date: 4 Nov 2026. Static analysis only (`../img/main.bin`, `../img/main.ann.asm`, RomFS already extracted in `../romfs-tmp/menu4`) and
existing logs. `src/` not modified, Eden/GDB not started.
Verification: `step5c_data (unpublished data)/lyt8_verify.py` → `lyt8_verify.txt`: **183 OK, 0 FAIL** (words, vtable/GOT pointers, strings, panes
and animations of the RomFS, first words of the touched hooks).
Labels: [V] = verified (script or disassembled, address cited); [H] = hypothesis to be confirmed with the measurements of §6;
[D] = reported by the user.

## 0. Summary
- Problem [D]: when entering the character selection at 8, the kart selection, and when coming back with B, for about one second the
  4-player graphics are visible (Multi page, 4 panels, 3D previews in the 4P positions). Then the screen switches to 8pl.
- **Main cause [V]**: the switch to 8 of the 3D previews (`m3d8::On8`) depends on a stamp (`Stamp`). The stamp is set by
  `p5::Hide3D`, called by `CharselFrameHook`/`KartFrameHook` (vt84 = `vt+0x2a0`). The framework calls vt84 **only in state 4**
  of the page (handler 0x8bb7d8).
  - State 3 ("In") lasts until timers and entry animations finish and until **all visible 3D units have finished
    loading** (0x4b8e44 → 0x14ab30; kart 0x4c243c → 0x14b348). With 8 KartUnits this takes longer.
  - For the whole of state 3 the renderer stays in the game's Multi configuration: 4 views 640×320, models 4..7 off.
  - In the kart page the stamp of `KartEnterHook` lasts 3 frames. Then the previews go off again until state 4, so the sequence is
    8 → 4 → 8.
  - When coming back with B there are 10/15 more wait frames (0x4b8ebc).
- **2D [V/H]**: the 8pl names page is opened and the Multi N_Players are hidden in the same call of the onEnter, before any
  frame [V]. The "Multi with 4 panels" should therefore not be visible for a whole second. More likely these are the
  4 3D cells in the 4P position. Measurement M2 settles it [H].
- **8pl from the construction of 0x16: not feasible [V]**:
  - the pages are built when entering the menu (0x40476c), when N is not yet known;
  - the framework does not destroy pages one at a time;
  - `MK8DX_LYT8=8` would put the 8pl in 1-4P too.

  The equivalent in the game's flow already exists: the 8pl CharaParts built on id 0x12 together with the other pages.
- **8pl as the selection page: feasible [V]**. The 8pl layout contains all the panes, parts and animations that the Multi code
  looks up by name (only exception L_CameraPlay, null-safe lookup). It is enough to bind selection 0x2e to 0x12, as the
  kart already does (set B of step 5).
- **Recommended option (B + 3D bound to the page state)**:
  - 1 new trampoline, `PageEnterHook` 0x8bb3e8;
  - 1 new function, `sel8b::BuildB`, in the existing hook CharaPartsCreateHook;
  - 7 existing functions modified;
  - 0 additional patched words.

  With 5-8 players the game opens 0x12 directly: no overlaid page, no hiding of the Multi, Change and
  closures done by the original code. With 1-4 players set A remains, i.e. vanilla.

## 1. Opening sequence (question 1)

### 1.1 Construction (entering the menu) [V unless noted]
| step | where | what |
|---|---|---|
| registration | 0x40476c (`MenuPagesSetupHook`) | 0x16 CharaParts (factory 0x409070), 0x2e Multi selection (0x409210 → ctor 0x4bcc4c), 0x31 kart, 0x28..0x2b CharaList, 0x19 BG; after Orig the mod registers 0x12 (8pl CharaParts) and CharaLists 4..7 (01/02/5e/64) |
| page init | 0x8b3cb0 → 0x726468 → 0x7240d8 (report step5b_plan_p2) | layout name from vt13: CharaParts 0x4be854 (`mn_Page_Lyt_CharaParts_Multi`, table 0x12797f0; for 0x12 the mod returns `_8pl`), selection 0x8baa34 `cm_Page_Dummy` (no own layout) |
| cursor | vt72 0x4bcfe8 → `0x8bafb8(page, 50)` → +0x1b0 (kart: 0x4c4ed0, item = 4·+0x39c) | before onCreate |
| onCreate CharaParts | 0x4be8d0 | part `mn_CharaKartSlct_Multi` (same pane name in the 8pl, file `mn_CharaKartSlct_8pl` [V RomFS]); L_Name ×w20 (0x12: 8 from 0x4beb04) |
| onCreate selection | 0x4bcc84: +0x728 = 0x8bf0ec(0x16), +0x730 = 0x19, then 0x4b5688 | 48 L_Chara (0x450 B) and B_MP bound to `[[+0x728]+0x1d0]+0x30` (0x4b56ac), +0x740[48], +0x738, receiver +0x8d0 (0x8bb2b8), animation group `[+0x178][0]` = {part 0x16, part 0x19} (0x4b58c4/0x4b58d8), +0x9d8 |
| onCreate kart | 0x4c4c84: +0x3a8 = 0x16 (0x4c4c98) | the mod builds set B on 0x12 (`p5::BuildB`, inside the onCreate of 0x12) |

### 1.2 Page state machine (+0x120; per-frame handler in +0x148, GOT 0x13109e0..0x1310a00) [V]
| state | entry | per frame |
|---|---|---|
| 3 In | **0x8bb3e8**: zeroes +0x124.., state 3, `0x8afc54(cursor)` (0x8bb454), enter of the controls (0x8bb470..), transition +0x160, **vt75 onEnter** (0x8bb4d8), vt+0x2b8, `0x8afdd0` activates the cursor slots, pad focus 0..3 (0x8bb51c..), In animations of the +0x178 groups (0x8bb59c) | 0x8bb5f4: waits for timer +0x12c ≥ +0x180, end of the In animations (+0x18 = 0), transition finished, parent (+0xf8) in state ≥ 4; then `+0x128 = 1` and **vt83** every frame |
| 4 active | 0x8bb6d8 (called from vt83): vt76 | 0x8bb7d8 → **vt84** (`CharselFrameHook` 0x4ba77c / `KartFrameHook` 0x4c2820) |
| 5 / 6 / 7 | 0x8bb7ec / 0x8bbb40 (vt79) / 0x8bbc64 (Out, vt80 0x4bb508) | 0x8bb814 / 0x8bbbb4 (vt85) / 0x8bbd5c |
| closing | 0x8bd26c: removed from mgr+0xb50/+0xb58 (list of open pages), then 0x8bb368 → vt82 (`CharselExitHook` 0x4bb6a0) | – |

`0x8b21dc(&id, flag)` opens synchronously (0x8bd18c, 0x8bbef4, 0x8bb3e0 → state 3 and onEnter of the opened page) [V].

### 1.3 vt83 of the selection (0x4b8e44): why state 3 lasts "a second" [V]
- Substate +0x124 = 0, normal entry: for the Multi it goes straight on. Return from the kart (previous page 0x2f..0x31): wait for
  +0x130 ≥ 10 or 15 frames (0x4b8ebc/0x4b8ec0).
- Substate 1: `0x14ab30()` (0x4b8ea8/0x4b8e88) must return true. It scans all `dir+0xc0` units (8 with MENU3D8) and waits for
  every visible menu-kart object (+0xd4) to have loading state +0x191 ∈ {3,5}. Then 0x8bbec4.
- Substate 10: `0x8bd408(mgr, 0x26)`, then **0x8bb6d8 → state 4** (0x4b9174).
- Kart 0x4c243c: substates 1/2 with 0x14b258 / **0x14b348** (waiting for the models), then 0x8bb6d8 (0x4c2478).

So the duration of state 3 is: entry animations + loading of the visible 3D models. With 8-player previews the characters of P5-P8 are
loaded too [V code, duration H].

### 1.4 Where the mod switches to 8 today, and when
| element | where | when relative to the first frame |
|---|---|---|
| +0x8c0 = 8, +0xce8 = names page, `cur8::SetWide` (8-slot cursor, frames 04..07) | `CharselEnterHook` before Orig | onEnter = same frame as entry, before drawing [V] |
| opening of 0x12 (8pl) + N_Player_00..03 of 0x16 hidden (`p4::OpenNames`) | `CharselEnterHook` after Orig | same frame [V]; Orig has just opened 0x16 (0x4b7d3c) and 0x19 (0x4b7d24) |
| 8pl camera preset (`MenuPresetHook` 0x147738) | configuration of the menu-kart objects | with N > 4 always; in state 3 the 8pl presets end up in the 640×320 Multi views [V code; appearance H] |
| **3D views at 8** (640×160 cells, extra layer, view bit, pedestals 4..7) | `m3d8::MenuFrame` (RLM 0x3cc218) if `On8()` = `N8 && p4::one && frames - stamp ≤ 3` | **only after the first vt84**, i.e. on entering state 4 (end of state 3 of §1.3) [V] |
| `Hide3D` with MENU3D8=0 (hides the 4 Multi models) | vt84 | this too only in state 4: before that the 4 models are visible in the 4P positions [V] |
| bit 1<<(4+j) in the items of CharaLists 4..7 (p5fix D) | vt84 | state 4 (concerns input only) |
| kart: set B, SetWide, Change on 0x12, stamp | `KartEnterHook` | onEnter; the stamp expires after 3 frames → **8 → 4 → 8** until the first `KartFrameHook` (state 4) [V] |
| return with B | onEnter of the selection (0x12 stays open) | 3D as on entry, plus 10/15 frames (§1.3) [V] |

The log `eden_log_flow8_parts.txt` (line 6028-6034) confirms the order [V]:
1. `p4: 8pl names page ... opened`;
2. `SceneInit type=2`: previews scene, with the RLM in mode 3 and the Multi rectangles 8..11;
3. first per-frame log of the selection (`M2: +0x8c0=8`);
4. only afterwards, `m3d8: 8-player 3D previews ON`.

The lines have no timestamp, so the number of frames has to be measured (M2).

**Cause of the second at 4**:
- 3D [V]: the 8-player previews are bound to the per-frame of state 4, while the game keeps the page in state 3 until the models are
  loaded.
- 2D [H]: the 8pl names page and the wide cursors are fine from the entry frame [V code]. The "4 panels" seen by the user are very
  probably the 4 Multi 3D cells with the pedestals. It remains to be ruled out with M2 that 0x16 shows the N_Players.

## 2. 8pl as the layout of the main page (question 2)

### 2.1 What the Multi code looks up by name and what is in the 8pl [V RomFS + main]
| who | name | Multi | 8pl |
|---|---|---|---|
| CharaParts onCreate 0x4be8d0 | part `mn_CharaKartSlct_Multi` (0xeeb5b4) | → `mn_CharaKartSlct_Multi` | → `mn_CharaKartSlct_8pl` (same pane name) |
| " | L_Name_0i (0xeeb5d6), i < w20 | 0..3 → `mn_L_SlctName_01` | 0..7 → `mn_L_SlctName_02` |
| " | L_CameraPlay_0i (0xeeb5e0) | 0..3 | **absent** (0x8ad8e8 + 0x8ade74 `cbz`: no effect) |
| " | L_Entry_0i (0xeeb5cb) | absent | absent (as in vanilla) |
| CharaParts onEnter 0x4bf018 | N_ConSuppo_00 (0xeeb5f0) | yes | yes |
| bind L_Name 0x4bd9a4 | T_Name_00, P_MachineIcon_00, L_Parameter_00..04, L_SwitchBtns_00; groups G_Color/G_InOutWin/G_MachineIconChange/G_PlusBtn/G_Pos_PlusBtn/G_Win | SlctName_01 | SlctName_02 ⊇ SlctName_01, same groups |
| selection 0x4b5688 | L_Chara_00..47 (0xeeb42d), B_MP_00 (0xeeb438) | yes | yes (identical grid, step5b_plan_p4 §1.1) |
| 0x4694fc (variants window) | N_Player_0i (0xee987e), N_Window_0i (0xee8fed) | 0..3 | 0..7 (the mod already chooses 0x12 with +0x8c0 > 4, 0x469760) |
| kart 0x4bfdd0 | L_KartSlot_0i (0xeeb649), L_KartPartsOKWin_0i (0xeeb677), L_Body/L_Tire/L_Glider_00 | 0..3, KartPartsSlct_00 | 0..7, KartPartsSlctS_00 (same panes) |
| exit 0x4bb538..0x4bb550 / kart 0x4c3360 | animation G_Change_00 (group 0 of the part) | L_KartSlot_00..03, N_Chara, N_ConSuppo | L_KartSlot_00..07, N_Chara, N_ConSuppo |

Every pane of the Multi except L_CameraPlay also exists in the 8pl [V script]. There is nothing that could give the crash of ips_B. That crash
came from the renamed string 0xeeb5b4: pane not found → null T_Name_00 → 0x4bdf30 (step5_plan_A1 §2). Here the string is not
touched: the name of the Page_Lyt is given by slot 13.

### 2.2 Why not "8pl already at the construction of 0x16" [V]
- **Timing**: 0x16 and 0x2e are born in 0x40476c when entering the menu. The number of players is chosen later, in the same scene.
- **Rebuilding**: the framework does not destroy pages one at a time (step5b_plan_p4 §1.2: they are born in 0x8b3cb0 and die with the
  scene). Moreover +0x740/+0x738/+0x1b0 of the selection and +0x3a8 of the kart point to controls of the built part.
- **`MK8DX_LYT8=8`**: 0x16 is always 8pl. In 1-4P there would be 0.67 panels at 4×2, 4 empty panels and no L_CameraPlay, so
  1-4P would not remain identical.

The starting point "LYT8=8" already exists in a compatible form. 0x12 is a CharaParts built in the same phase with the 8pl layout and
w20 = 8 (`CharaPartsLayoutNameHook`, `NamesCreateIdHook`, `CharaPartsSlotCountHook`). All that is missing is for the selection to use it **as its own
CharaParts** instead of as an overlay.

### 2.3 Binding the selection to 0x12 (set B, like the kart) [V mechanism, H details marked]
Today the grid stays on 0x16 because the 48 L_Chara, B_MP and the cursor are bound to part 0x16 in onCreate. This is why 0x12
is opened on top, with N_Chara and N_ConSuppo hidden.

The solution is to build a second binding:
1. when 0x12 is created, call the same 0x4b5688 on the selection with +0x728 = 0x12 and a new cursor;
2. save the two sets of fields;
3. on entry with N > 4 swap them.

It is the scheme of `p5::BuildB`/`p5::Use` of the kart, already verified in Eden (STATE step 5, 4P/8P/4P/3P of 4 Nov).

Fields to save and swap (set A = vanilla):

| field | why | proof |
|---|---|---|
| +0x728 | part used by onEnter (opening 0x4b7d3c), exit (closing 0x4bb718), Change (0x4bb538) and 4 accesses to +0x1d0 | [V] |
| +0x740[48] (0x180 B), +0x738 | L_Chara and B_MP of the set | 0x4b577c, 0x4b5814 [V] |
| +0x1b0 | cursor with the 48+2 items bound to the right part | 0x8bafe4 [V]; items registered by 0x8bc0c4 → 0x8ae384 in the current cursor [H, like the kart] |
| `[+0x178][0]` {u32 n, ptr} (0x18 B) | animation group with part 0x16 or 0x12 | 0x4b5860..0x4b58d8: **0x5fae48 frees the existing array** → zero it before building B [V] |
| +0x9d8 | 0x4b58ec overwrites it with a new 0x20 alloc | [V]; keep the A one |
| +0x198 (n receivers) | 0x4b57a0 adds +0x8d0 again | [V]; restore the count (like BuildB) |
| +0xce8 | = +0x728 of the set (the 19 L_Name reads remain valid) | [V p4] |

The page's control lists (+0x38, 0x8bc23c) also receive the B controls. So enter/exit (0x8ae3fc/0x8ae3a8) also run
on the part of the closed page. With the kart the same has happened since step 5 with no visible effects [H].

Effects on the flow:
- with set B the selection opens 0x12 by itself (0x4b7d3c reads `[+0x728].id`), closes it on exit (0x4bb718) and leaves it open
  towards the kart (0x4bb6dc);
- the exit Change towards the kart (0x4bb550) acts on 0x12;
- the kart B (+0x3a8 = 0x12) finds it open again and closes it when going forward; the backward Change (0x4c3360) acts on 0x12;
- **0x16 is never opened with N > 4**.

It is therefore possible to remove `OpenNames`/`MultiNames`/`CloseNames`, the extra Change on 0x16 (`KartPreExitHook`), the explicit
closing of 0x16 (`KartExitHook`) and the Change on 0x12 in `KartEnterHook`.

### 2.4 Kart page
The kart already uses the 8pl as its layout (set B on 0x12, 8pl L_KartSlot, OKWin 0..7) [V step 5]: the kart's "second at 4" is 3D only
(3-frame stamp, §1.4). With the selection's set B, the Change on entry comes from the original code (0x4bb550 on 0x12)
instead of from `KartEnterHook`. `0x4c0490(page,1)` on the B selectors must be kept, because vanilla calls it at 0x4bb650 before the
kart swap [H]. Alternatively the kart swap is moved into `PageEnterHook` (§3, H1b).

### 2.5 Options
| option | what | pros | cons |
|---|---|---|---|
| **A** minimal | only 3D bound to the page state (H7) + Hide3D on entry | 0 new hooks; fixes the previews in selection, kart and return with B | the overlay remains (0x16 open with N_Players hidden, 0x12 on top); if the "4 panels" are 0x16 it does not remove them; Change 0x16/0x12 out of step |
| **B** recommended | A + selection bound to 0x12 (set B) from entry into state 3 | game flow with N = 8: a single CharaParts open, 8pl from the first image; less special code (no OpenNames/MultiNames/CloseNames and manual closures) | construction of a second set on entering the menu (~54 KB: 48×0x450 + 0x118 + cursor 0x1a8 + 0x20); swap of fields to be kept consistent |
| C | 8pl in 0x16 at construction | – | not feasible (§2.2) |

## 3. Plan (option B) – question 3

New state `namespace sel8b { uint8_t* built; bool isB; Set A, B; uint8_t* selPg; }`. Words and first instructions in `lyt8_verify.txt`.

**H1 (new) TRAMPOLINE `PageEnterHook` @0x8bb3e8**:
- first word `f81c0ff7 str x23,[sp,#-0x40]!` [V]; no existing hook on the same address [V].
- Signature: `void (uint8_t* page)`. x1 has already been saved in +0x160 by 0x8bb3e0, or is not used by the direct jumps
  0x49bf18/0x4b5390.
- It is the point of the game **before** the cursor restore (0x8bb454), the enter of the controls and the onEnter.
```
static void Callback(uint8_t* pg) {
    if (*(int32_t*)(pg + 0xe8) == 0x2e && *(uintptr_t*)pg == Base() + 0x1278940) {     /* Multi only */
        p4::one = Sel1Round(pg);                       /* same test as today, moved from CharselEnterHook */
        sel8b::Use(pg, p4::one && sel8b::built == pg);  /* set B or A */
        sel8b::selPg = pg; diag5c::Start(pg);           /* measurement M2 */
    }
    /* H1b (optional): if (id == 0x31 && p5::built == pg) p5::Use(pg, p4::one);  -> in KartEnterHook via the 2nd 0x8afc54 */
    Orig(pg);
}
```

**H2 (new function, in the existing hook `CharaPartsCreateHook` 0x4be8d0, branch id 0x12, after `p5::BuildB`)**:
```
sel = 0x8bf0ec(&0x2e); nm = p4::Names(); if (!sel || vptr(sel) != Base()+0x1278940 || !nm || sel8b::built == sel) return;
Save(sel, A);                                          /* +0x728 +0x738 +0x740[48] +0x1b0 +0x9d8 +0x198 [+0x178][0](0x18 B) */
g = **(sel+0x178); *(u64*)(g+8) = 0; *(u32*)g = 0;     /* 0x4b5870 must not free group A */
n198 = *(s32*)(sel+0x198);
0x8bafb8(sel, 50);                                     /* cursor B, like vt72 0x4bcfe8 (with 'CUR8' from Cur8CtorHook) */
*(u8**)(sel+0x728) = nm; 0x4b5688(sel);                /* 48 L_Chara + B_MP on the 8pl part; group = {0x12, 0x19} */
*(s32*)(sel+0x198) = n198; *(u8**)(sel+0x9d8) = A.p9d8; /* receiver +0x8d0 only once; +0x9d8 of A */
Save(sel, B); Load(sel, A); sel8b::built = sel; sel8b::isB = false;
```

**H3 `CharselEnterHook` (0x4b74a4, existing)**:
- keeps the diagnostics, the restore of entry 0x12 after a race, +0x8c0 = one ? 8 : 4, `SetWide` before Orig;
- writes +0xce8 = +0x728 always;
- **removes** `OpenNames`/`CloseNames`/`MultiNames`. Orig opens `[+0x728]`, i.e. 0x12 with set B and 0x16 with set A;
- with `MK8DX_P7_MENU3D8=0` calls `p5::Hide3D()` after Orig (Multi previews hidden from the first frame).

**H4 `CharselExitHook` (0x4bb6a0)**: removes `CloseNames`. The closing is that of 0x4bb718 on `[+0x728]`. `SetWide(false)` and
`p5::fromSel` remain.

**H5 `KartEnterHook` (0x4c0898)**: removes `CloseNames` and `p5::Change(+0x3a8, 1)`, because the Change has already been done by 0x4bb550 on
0x12. The B swap, the second `0x8afc54`, `SetWide`, `0x4c0490(page,1)` and `Hide3D` remain.

**H6 `KartPreExitHook` (0x4c3360) and `KartExitHook` (0x4c3564)**: remove the Change on 0x16 and the explicit closing
`0x8b258c(0x16)` + `MultiNames`. Vanilla closes +0x3a8 (= 0x12) and +0x3b0.

**H7 `m3d8::On8` (used by `MenuFrame` in the RLM 0x3cc218)**: bound to the open page instead of the per-frame of state 4.
```
static bool Open(uint8_t* pg) { /* like cur8::FocusExtra: pg in the list mgr+0xb58[0..mgr+0xb50) */ }
On8() = N8() && p4::one && (selOpen || (p5::isB && kartOpen) || frames - stamp <= 3);
```
- `selOpen`/`kartOpen` are computed on the UI side in `Cur8FocusFrameHook` (0x8bd6d8, per frame of the handler, already installed) with `Open(sel8b::selPg)`
  and `Open(p5::built)`.
- This way `MenuFrame` (render) reads only two bools.
- The list of open pages (0x8bd298/0x8bd2a4) is the same criterion the game uses to close (0x8bd26c) [V].
- State 7 (Out) stays in the list until closing [H, M2].

**H8 `MenuPagesSetupHook` (0x40476c)**: `sel8b::built = nullptr; isB = false; selPg = nullptr`, as for `p5`.

**Count**:
- 1 new trampoline (H1);
- 1 construction function in an existing hook (H2);
- 6 existing hooks modified (H3-H8);
- 0 additional patched words.

The 19 `+0x728→+0xce8` remain, now redundant (+0xce8 = +0x728). `CharaWinPosHook`, which depends on +0x8c0, and the A1 hooks of
0x12 remain too. JIT pool: +1 entry.

Recommended order of work:
1. **Step 0**: only measurement M2 on the current build, to confirm the cause.
2. **Step 1**: H7 + Hide3D in H3 (option A, small and reversible).
3. **Step 2**: H1 + H2 + H3-H6 + H8 (set B), behind an option `MK8DX_SEL8B=1` (default 0 until verified).

## 4. Risks for 1-4P
| risk | containment measure |
|---|---|
| H2 allocates set B on every entry into the menu, even in 1-4P (~54 KB; heap of 0x5902d0 [H]) | same choice already in use for the kart (BuildB always); log of `MaxAlloc` before/after; alternatively lazy construction at the first entry with N > 4 inside H1, before Orig |
| incomplete swap → mixed set (B cursor with A L_Chara) | `Use` all or nothing with check `*(sel+0x728) == (b ? 0x12 : 0x16)` and `Wide/CUR8` of the cursor; log at every swap |
| B controls in the +0x38 lists even in 1-4P | already so for the kart; M3 in 1-4P: no pane of 0x12 visible, 0x12 never in the open list |
| H1 runs on every page opening | only compare id and vptr; no action for other ids |
| `p4::one` computed earlier: `padui::active8`/`cw8::ready` not yet ready on entry | same test as today, only anticipated within the same transition; if false → set A (vanilla) |
| double Change (vanilla on 0x12 + mod) | H5/H6 remove the mod's ones |
| Single/WiFi (0x2c/0x2d) | excluded by the Multi vptr check |

## 5. Uncertain points
1. Nature of the "4 panels" [H]: the code hides the N_Players of 0x16 in the same onEnter [V]. Very probably they are the 4 Multi 3D
   cells/pedestals. M2 settles it by reading the visibility bit (pane+0x58 bit0, 0x8ade78 [V]).
2. Order within the same frame between UI update and RLM frame [H]: one frame of delay may remain. The frame of
   `shown = 1` relative to the entry has to be measured.
3. Registration of the cursor items in 0x8bc0c4/0x8ae384 [H]: the current cursor +0x1b0 is assumed, like the kart (verified at
   runtime at step 5).
4. Pages in state 7 still in the open list [H]; real duration of state 3 (animations + models) [H].
5. The gifts page (0x4b09dc) and the Mii/amiibo flows (+0x8c8 = 0x34/0x1d) read +0x740/+0x1b0. With the swap they see set B,
   consistent with what is on screen [H].
6. How Switch 2 does it (distinct pages per N or construction after the choice of the number) is unknown: no Switch 2 code available.

## 6. Measurements (log)
- **M1** (H1): `[5c] enter id=0x%x set=%c +0x728->0x%x cur=%p wide=%d f=%lu`, one line per entry; same for every `Use` swap.
- **M2**: diagnostics for the first 120 frames after the entry of 0x2e or 0x31, one line per frame, from `Cur8FocusFrameHook`
  (UI side). Fields:
  - `f-f0`;
  - +0x120/+0x124/+0x128 of 0x2e, 0x31, 0x16 and 0x12;
  - membership of 0x16 and 0x12 in the mgr+0xb58 list;
  - bit0 of pane+0x58 of `N_Player_00` of 0x16 and `N_Player_04` of 0x12;
  - `m3d8::shown`;
  - rect of sub3d[0];
  - cursor +0xbc.

  Expected on the current build (confirmation of the cause): `shown = 0` as long as 0x2e/0x31 has +0x120 = 3, `shown = 1` from the first frame with
  +0x120 = 4; in the kart `shown` 1 for ≤ 3 frames, then 0, then 1. Expected after step 1: `shown = 1` within f0+1. Expected after
  step 2: with N > 4 0x16 never appears in the open list and 0x12 enters it at f0.
- **M3** (1-4P regression): set A on every entry, 0x16 open, 0x12 never open, `shown` always 0, `+0x8c0 = 4`, no difference
  in the A2/M2 logs compared with today; 4P/3P up to the karts and return with B.

## 7. Files
- `step5c_data (unpublished data)/lyt8_verify.py` → `lyt8_verify.txt` (183 OK, 0 FAIL).
- Sources: `../img/main.bin`, `../img/main.ann.asm`, `../romfs-tmp/menu4/*.szs` (Page_Lyt Multi/8pl, CharaKartSlct Multi/8pl, SlctName_01/02,
  KartPartsSlctS_00), `step7b_data (unpublished data)/eden_log_flow8_parts.txt` (order of the logs).

## 8. Implementation (option B + A, 4 Nov 2026)

Everything behind `MK8DX_SEL8B` (default 0, `scripts/build.sh` passes `-DMK8DX_SEL8B`). With 0 the behaviour is that of step 4/5: every
new branch is under `MK8DX_SEL8B &&` or under `sel8b::isB`, which becomes true only if set B has been built (`sel8b::on`, i.e.
PageEnterHook installed, possible only with the option at 1). Static verification: `step5c_data (unpublished data)/sel8b_verify.py` → `sel8b_verify.txt`,
**94 OK, 0 FAIL** (first words of the trampolines, instructions of 0x4b5688/0x8bafb8/0x8bb2b8/0x8af1c4, absence of reads of x1 in
0x8bb3e8..0x8bb450, a single `InstallAtOffset` per address). `lyt8_verify.txt` stays the one of the plan: its check
"0x8bb3e8 not used" now fails on purpose (182/1).

Compilation: `MK8DX_P7_MENU3D8=1 MK8DX_SEL8B=1` and `MK8DX_P7_MENU3D8=1 MK8DX_SEL8B=0`, both without errors or warnings (-Wall -Werror).

### 8.1 Hooks and words
| plan id | where | what it does (with SEL8B=1) |
|---|---|---|
| H1 | **new** TRAMPOLINE `PageEnterHook` @0x8bb3e8 (`f81c0ff7 str x23,[sp,#-0x40]!`) | only for the Multi selection (id 0x2e and vptr 0x1278940): `p4::RestoreNamesPage()` (entry 0x12 after a race), `p4::CalcOne()` (= the single-turn test from before), `sel8b::Use(pg, one && built == pg && B.+0x728 == p4::Names())`, M1. For the kart with set B (0x31 == `p5::built`) only M1. Then Orig: restore of the chosen cursor (0x8bb454), enter of the controls, onEnter. Installed only if 0x8bb3e8/0x4b5688/0x8bafb8 have the expected words |
| H2 | `sel8b::BuildB` in `CharaPartsCreateHook` (0x4be8d0, branch 0x12, after `p5::BuildB`) | saves set A; zeroes the group `[+0x178][0]` (+0 capacity, +8 array, **+0x10 count**); `0x8bafb8(sel, 50)` (cursor B, 'CUR8' from Cur8CtorHook); +0x728 = 0x12; `0x4b5688(sel)`; restores +0x198 (receiver +0x8d0 added twice) and +0x9d8 (the A one is kept); saves set B, reloads A; `p4::namesPage = 0x12`. Log `selection set B built` with cursors, L_Chara_00, B_MP, group, heap before/after |
| H3 | `CharselEnterHook` 0x4b74a4 | restore of entry 0x12 and computation of `p4::one` moved into `p4::RestoreNamesPage`/`p4::CalcOne` (identical code): skipped if the entry has already gone through H1 (`sel8b::entered`). With set B, after Orig no `OpenNames`/`CloseNames` (Orig opened `[+0x728]` = 0x12 at 0x4b7d3c) and `p5::Hide3D()` (MENU3D8=0: Multi models hidden from the first frame; MENU3D8=1: stamp). With set A (1-4P, or 5-8P without set B) everything as before |
| H4 | `CharselExitHook` 0x4bb6a0 | with set B: variants windows → nothing; towards 0x2f..0x31 `p5::fromSel`; `SetWide(false)`; no closing (done by 0x4bb718 on `[+0x728]`, or it stays open towards the kart for 0x4bb6dc) |
| H5 | `KartEnterHook` 0x4c0898 | with the selection's set B no `p5::Change(+0x3a8, 1)` (0x4bb550 did it on 0x12); Use, 0x8afc54, SetWide, 0x4c0490, Hide3D remain |
| H6 | `KartPreExitHook` 0x4c3360 / `KartExitHook` 0x4c3564 | with the selection's set B no Change −1 on 0x16 and no explicit closing of 0x16 + `MultiNames` when going forward |
| H7 | `m3d8::On8` + `Cur8FocusFrameHook` 0x8bd6d8 | `On8 = N8 && p4::one && (stamp ≤ 3 frames || ((selOpen || kartOpen) && frames − openAt ≤ 3))`; `selOpen`/`kartOpen` computed on the UI side in `sel8b::Frame` (Multi selection / kart with `p5::isB` in the list mgr+0xb58[0..mgr+0xb50), like 0x8bd298); `openAt` avoids stale values if the handler does not run |
| H8 | `MenuPagesSetupHook` 0x40476c | zeroes `built/isB/selPg/entered/selOpen/kartOpen` before the registration of 0x12 |

Swapped fields (`sel8b::Set`): +0x728, +0x738, +0x740[48], +0x1b0, `[+0x178][0]` (0x18 B). `Use` is all or nothing; if the cursor being
left is wide it is first brought back to 4 (`SetWide(false)`, as on exit). No additional patched words; JIT pool +1 entry.

### 8.2 Differences from the plan
1. **Count of the animation group (correction)**: the plan zeroed only +0 and +8 of `[+0x178][0]`. 0x4b5688 does not touch +0x10 (count,
   0x4b5860..0x4b58b8) and 0x8af1c4 writes in `arr + n*0x20` only if capacity > n (0x8af1d8..0x8af1ec, otherwise it overwrites [0]) and then
   increments +0x10 (0x8af208). With +0x10 = 2 left over from set A, group B would have had {0x19 in [0], no 0x12} and n = 4. +0x10 is zeroed
   too, as `p5::BuildB` already does [V sel8b_verify].
2. **Restore of entry 0x12 before `p4::Names()`**: the plan moved only the single-turn test into H1; but after a race entry
   0x12 of the table and mgr+0x30[0x12] belong to the race until `CharselEnterHook` restores them, so in H1 `Names()` would be null.
   The restore has been moved into `p4::RestoreNamesPage()` and called in H1 before the test. `p4::namesPage` (used by the restore) is now
   set by `BuildB` too, because with set B `OpenNames` is no longer called.
3. **Condition for set B**: besides `p4::one && built == pg` it requires `B.+0x728 == p4::Names()` (same page 0x12 on which the set was
   built). If missing, set A with 0x12 overlaid as in step 4 (log `set B not available`).
4. **Fallback in `CharselEnterHook`**: if an onEnter of the Multi selection arrived without going through 0x8bb3e8 (not expected: all openings
   go through 0x8bb3e0/0x8bb3e8, 10 callers + 2 jumps verified), the set is chosen there and the cursor restored by hand with 0x8afc54
   (like `KartEnterHook`), with log `onEnter without PageEnterHook`.
5. H1b (kart swap in PageEnterHook) not done: the kart swap stays in `KartEnterHook`, as in step 5.
6. `KartExitHook`/`KartPreExitHook`/`KartEnterHook` keep the code of step 5 when the selection is in set A (fallback); the parts
   removed by the plan are skipped only with `sel8b::isB`.
7. M2 is printed also on entry into the kart B (to see 8 → 4 → 8).

### 8.3 Log (`[mk8dx-8p] sel8b:`)
- at startup: `opzione B attiva (PageEnterHook 0x8bb3e8, ...)`;
- on entering the menu: `selection set B built on 0x12 ...` (also in 1-4P; never `set B NOT built`);
- at every entry: `selection set A|B: +0x728=... (id 0x16|0x12) ... CUR8=1` (only when it changes) and
  `M1 enter id=0x2e set=B +0x728->0x12 cur=... wide=0 one=1 N=8 f=...` (wide becomes 1 right after, in onEnter);
- for 120 frames from the entry: `M2 [0x2e] f=<frame> sel=<+120>/<+124>/<+128> kart=... 16=.../L<in list> 12=.../L<in list>
  NP00(16)=<vis> NP04(12)=<vis> shown=<0|1> open=<sel><kart> rect0=... cur+bc=<4|8> set=<A|B>` (−1 = page/pane absent);
- exit: `selection exit (set B) towards 0x31, 0x12 left open by the game` / `... towards 0x.., 0x12 closed by the game`.

### 8.4 Tests in Eden (build `MK8DX_P7_MENU3D8=1 MK8DX_SEL8B=1`)
| test | what to look at |
|---|---|
| 1. 8P (and 5P/6P/7P): entry into the selection | on screen: 8pl panels and grid right away, never the 4 Multi panels; 3D previews at 8 from the first frame. Log: `set B`, M2 with `16=` state −1 or out of list (`L0`) for all 120 frames, `12=3/...` `L1` from f=0, `shown=1` within f≈1–2 while `sel=3/...` (In state), `cur+bc=8` |
| 2. 8P: character choice P1-P8, variants (Y/L/R window), Mii/gifts if used | input on all 8 slots as before; the variants window 5-8 is positioned on the 8pl panels |
| 3. 8P: forward to the kart | Change on 0x12 only once (no double jump of the panels); M2 `[0x31]`: `shown=1` without gaps (no 1 → 0 → 1), `12=` always `L1`, `16=` never `L1` |
| 4. kart → B → selection → B → number of players | return: 8pl right away, 3D at 8 during the 10/15 wait frames; exit: `0x12 closed by the game`, no panel left on screen in the previous menu |
| 5. 8P up to the race, race, return to the menu and selection again | after the race: `p4: entry 0x12 ... restored` / `names page ... put back` before `M1`, then `set B` and 8pl from the first frame |
| 6. 1-4P (4P, 3P, 1P) after and before an 8-player session | identical to vanilla: `selection set A`, `16=3/...` `L1`, `12=` `L0` for all frames, `shown=0`, `cur+bc=4`, `NP00(16)=1`; up to the karts and return with B |
| 7. 8P → back → 4P → selection → 8P | A/B/A swaps in the logs, no 5-8 cursor left in the 4-player selection, no crash |
| 8. `MK8DX_SEL8B=0` regression | log without `sel8b:` lines, behaviour of step 4/5 |
