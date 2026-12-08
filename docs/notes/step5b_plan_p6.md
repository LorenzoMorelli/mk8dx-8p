# Step 5b step 6: persistent settings of P5-P8 (file on SD)

Goal of the step: "the settings and assists of P5-P8 remain after a restart".
This document contains only static analysis and design: `src/` has not been modified and no build has been made.
Data: `step5b_data (unpublished data)/p6_fs_symbols.txt`, `p6_sdk_autoabort.asm`, `p6_hooks.txt`.
Sources: `img/main.ann.asm`, `img/main.syms`, `img/sdk.syms`, `img/sdk.bin` (sdk of 4.0.1), `exlaunch/deploy/main.npdm`.

## 0. Summary
- **What to save**: `cfg8::sh[13*4]` (shadow of the 13 int[4] cfg+0x1fb4..+0x2083 for indices 4..7) and `aid8::code[3][4]` (Y/L/R assists of
  P5-P8). The file is 0x100 B, with magic, version and checksum.
- **Where**: our own file on the SD, `sd:/mk8dx-8p/p58.bin`, mounted with `nn::fs::MountSdCardForDebug("mk8p8sd")`. The game's save
  is not touched. In Eden the file ends up in `switch_env/eden/user/sdmc/mk8dx-8p/p58.bin`.
- **API**: the nn::fs functions exported by the `sdk` module, which subsdk9 imports by symbol. The mangled names were verified
  by compiling the declarations (§1.2).
- **Protection from aborts**: `nn::fs::ScopedAutoAbortDisabler` (exported ctor) around every call. In sdk 4.0.1 auto-abort is
  active by default, so without this protection an error such as a missing SD or permission denied would close the game (§1.3).
- **npdm permissions**: add bit 21 (SdCard) to `config.json`, from `0x4000000000040000` to `0x4000000000240000`. It is needed on
  Atmosphère; in Eden it should not be needed [HYPOTHESIS].
- **When to load**: only once, at the first `MenuEventHook` (0x4d92e8, always installed); as reinforcement also at the head of
  `ProfileToEntriesHook` (0x3fdd70) and `CharselEnterHook` (0x4b74a4). All three precede any read or write of the shadow.
- **When to save**: at the tail of `AidsSaveHook` (0x3fe040). The game calls it at kart confirmation (0x4c3c1c, when all parts
  are decided) and at the end of the race (0x535404, after the toggles in pause). It writes only if the image has changed.

## 1. nn::fs APIs usable from the module

### 1.1 Symbols [VERIFIED]
`p6_fs_symbols.txt`: all the functions are **exported (D) by the sdk module**. The main imports most of them; it does not import
`MountSdCard*`, `RenameFile` and the FsContext/AutoAbort functions, but for subsdk9 the sdk's exports are enough.

| function | symbol | sdk | main |
|---|---|---|---|
| MountSdCardForDebug(const char*) | `_ZN2nn2fs19MountSdCardForDebugEPKc` | 0x6b6fc | no |
| MountSdCard(const char*) | `_ZN2nn2fs11MountSdCardEPKc` | 0x6b478 | no |
| CreateDirectory(const char*) | `_ZN2nn2fs15CreateDirectoryEPKc` | 0x4f610 | yes |
| CreateFile(const char*, long) | `_ZN2nn2fs10CreateFileEPKcl` | 0x4f4ac | yes |
| OpenFile(FileHandle*, const char*, int) | `_ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci` | 0x50080 | yes |
| ReadFile(unsigned long*, FileHandle, long, void*, unsigned long) | `_ZN2nn2fs8ReadFileEPmNS0_10FileHandleElPvm` | 0x4f040 | yes |
| WriteFile(FileHandle, long, const void*, unsigned long, const WriteOption&) | `_ZN2nn2fs9WriteFileENS0_10FileHandleElPKvmRKNS0_11WriteOptionE` | 0x4f068 | yes |
| GetFileSize(long*, FileHandle) | `_ZN2nn2fs11GetFileSizeEPlNS0_10FileHandleE` | 0x4f370 | yes |
| SetFileSize(FileHandle, long) | `_ZN2nn2fs11SetFileSizeENS0_10FileHandleEl` | 0x4f27c | yes |
| CloseFile(FileHandle) | `_ZN2nn2fs9CloseFileENS0_10FileHandleE` | 0x4ed70 | yes |
| ScopedAutoAbortDisabler::ScopedAutoAbortDisabler() | `_ZN2nn2fs23ScopedAutoAbortDisablerC1Ev` | 0x473d4 | no |
| SetCurrentThreadFsContext(const FsContext*) | `_ZN2nn2fs25SetCurrentThreadFsContextEPKNS0_9FsContextE` | 0x47448 | no |
| CommitSaveData(const char*) (only for the save alternative, §1.5) | `_ZN2nn2fs14CommitSaveDataEPKc` | 0x503bc | yes (0xa803c0) |

### 1.2 Linking [VERIFIED static]
- `exlaunch/misc/specs/module.specs` links with `--shared --export-dynamic` and without `-z defs`, so undefined symbols remain
  dynamic imports that the system's rtld resolves at load time, together with those of the main and the sdk.
- **Do not include exlaunch's `nn/fs.hpp`.** Several `ReadFile` overloads are declared there without `size`; the file pulls in
  `nn/svc.hpp` and `nn/time.hpp`, next to `lib/nx/kernel/svc.h` which is already included; and `GetEntryType`/`SetFileSize` are not declared.
  It is better to declare in `main.cpp` the few signatures needed (§4.1). I compiled them with
  `clang++ -std=c++20 -target aarch64-none-elf -c` and checked them with `llvm-nm`: **all the mangled U symbols match the sdk's
  exports**. The same check holds for the AbortDisabler ctor and for SetCurrentThreadFsContext.
- `nn::Result` is returned in w0 as a 4 B integer, so it must be declared as `uint32_t`. `FileHandle` is an 8 B struct passed
  in x; `WriteOption` is `{int flags}` passed by reference (`WriteOptionFlag_Flush = 1`). OpenFile modes: Read = 1, Write = 2,
  AllowAppend = 4.

### 1.3 sdk auto-abort [VERIFIED static, `p6_sdk_autoabort.asm`]
- `SetEnabledAutoAbort` (0x473a4) writes a global byte in .data **0x9429f8, which in the file is 1**: auto-abort is active by default,
  and the main does not import `SetEnabledAutoAbort`.
- `IsAbortNeeded` (0x4b75c) uses the thread's FsContext handler. The default one (0x473b4) returns 2, i.e. no abort, only
  if auto-abort is off. Otherwise the result causes an abort, **except** when the module is fs (2) **and** the description is < 1000.
  So PathNotFound (descr. 1) and PathAlreadyExists (2) pass. A missing or inaccessible SD (2001 and similar),
  PermissionDenied (about 6400) and exhausted space instead cause an abort.
- `ScopedAutoAbortDisabler()` (0x473d4) saves in `[this]` the current context (or the default one, if null) and sets a context
  whose handler (0x473cc) always returns 2. The destructor is not exported because it is inline in the SDK header: we rewrite it
  as `SetCurrentThreadFsContext(m_prev)` (0x47448 = `SetTlsValue(slot, x0)`, symmetric to 0x4741c). The context is
  **per thread**, so it does not touch the game's fs calls on the other threads.
  → Do not use `SetEnabledAutoAbort(false)`, which is global.

### 1.4 Filesystem permissions (npdm) [VERIFIED npdm / strong HYPOTHESIS for the bit]
- In the generated `main.npdm`, both the ACID's FAC and the ACI0's FAH are `0x4000000000040000`, i.e. bit 62 (Debug) + bit 18
  (DeviceSaveData). Bit 18 corresponds to the use of `MountDeviceSaveData("CommonSave")` at 0x8a077c, which confirms the numbering.
  npdmtool writes the same permissions in ACID and ACI0.
- `MountSdCardForDebug` and `MountSdCard` both go through fsp-srv `OpenSdCardFileSystem`. In FS on retail firmware (Atmosphère)
  the bit **SdCard = 1<<21** is needed [strong HYPOTHESIS: Atmosphère numbering `fssrv::AccessControlBits`]. The Debug bit grants everything only
  when FS's debug flag is active, which does not happen on retail.
  → **Change to `config.json`** (outside src/): `"permissions": "0x4000000000240000"`. The npdm is already regenerated and unsigned (STATE.md:
  fine for Eden and Atmosphère), so the change adds no requirements.
- Eden/yuzu does not apply FS access control and implements `OpenSdCardFileSystem` on `user/sdmc` [strong HYPOTHESIS, from the yuzu
  source]. The bit is not needed in Eden, but it is harmless.
- If the mount fails anyway, the AbortDisabler avoids the crash: the function stays off for the session and the log writes
  `p6: MountSdCardForDebug fallito r=...`.
- `MountSdCardForDebug` (0x6b6fc) is a simple internal call without access log; `MountSdCard` (0x6b478) adds the access log.
  I choose **ForDebug**, the same one used by the other exlaunch mods and already declared in `exlaunch/source/nn/fs/fs_mount.hpp`.

### 1.5 Alternative: file in the game's save (discarded)
The game mounts `CommonSave` (device save, 0x8a077c), `UserSave` (user, 0x8a07bc, file `userdata.dat`) and `SubSave0..7` (0x8a09b4,
table 0x12d2f48). It commits with the sead FileDevice 0xa8039c, which calls `CommitSaveData(name)` at 0xa803c0.
One could create `CommonSave:/mk8p8.bin` and then call `CommitSaveData("CommonSave")`. Risks:
1. **Fixed space and journal** (NACP sizes): `CreateFile`/`WriteFile` can fail with UsableSpaceNotEnough (descr. ≥ 1000,
   hence abort without disabler) or exhaust the game's journal.
2. **Concurrent commit**: `CommitSaveData` makes final *also* the game's pending writes. If the save thread is
   writing, there is a risk of consolidating a half-written file, i.e. of **corrupting the save**.
3. The foreign file would end up in backups (JKSV/Checkpoint) and in the cloud, and would remain in the save after removing the mod.
→ The SD is isolated: in the worst case our file is corrupt, the checksum notices and we go back to the defaults.

## 2. When to load and when to save

### 2.1 What vanilla persists [VERIFIED static / strong HYPOTHESIS]
- The cfg (menu object 3, +0x30) is in RAM: the substructure cfg+0x1fa4 is built at every start by 0x3fd32c (cfg ctor
  0x402ec4, then 0x48adc0).
- **P1** (index 0, account) is saved in the user's word: body cfg+0x1fd4 ≤ 0x28 → `0x42581c(0)+0x2054` bits 6..11
  (0x4c3a70..0x4c3a84), plus tires and glider right after (0x4c3af4, 0x4c3b78). The assists go in save+0x13618 bits 26..31 (0x3fe0bc).
- **Guests** P2-P4: the assists are in cfg+0x2310/+0x2320/+0x2330, characters and parts in cfg+0x1fb4.. No code copies them into the
  save buffer: the search for immediate offsets finds only selection sites [strong HYPOTHESIS]. **So for guests
  vanilla keeps nothing at restart.** The persistence of P5-P8 goes beyond vanilla; it is intended, because it is the acceptance criterion of the step.

### 2.2 Loading
The shadow is read or written only by the character selection (38 `kCfgAdd` adds), by the kart page, by 0x3fdd70 (assists) and by the race;
none of these is reachable without going through the multiplayer menu.
- **Main point**: `MenuEventHook` (0x4d92e8, word `d105c3ff`, always installed in `exl_main`), at the first event.
  - It runs on the main thread.
  - The game's save is already mounted: 0x89fff8 (MountSaveData) runs before the menu.
  - It is always before the 5p-8p choice, because the number of players is chosen at every session: cfg+0x1fa4 is in RAM and the ctor
    sets it to 1.
- **Reinforcements** (they do nothing after the first call): at the head of `ProfileToEntriesHook` (0x3fdd70, `d10203ff`), *before* the
  `return` for n ≤ 4, and at the head of `CharselEnterHook` (0x4b74a4, `d10783ff`, installed only with S5.4).
- **Never at `exl_main`**: there the game has not yet initialised nn::fs (allocator, context) [strong HYPOTHESIS].
- **Anti-overwrite rule**: loading is attempted only once (`tried`). If a `Save` arrives before any
  loading, it sets `tried = true` and from then on the RAM wins: the file is no longer reloaded over more recent data.

### 2.3 Saving
- **At the tail of `AidsSaveHook`** (0x3fe040, `d10283ff`), after the update of `aid8::code`, only on the n > 4 branch and `padui::active8`.
  Callers [VERIFIED]:
  - 0x4c3c1c in 0x4c3a04: kart confirmation. At this point characters, variants and parts of all 8 are final, and the same
    function also writes P1's parts in the user save;
  - 0x535404 in 0x535358, virtual method of the race pages (pointed to by 0x12873f0/0x12879e0/0x1287cd8): end of race, hence after any
    assist toggles in pause. In the Eden log it appears once per race (`step7_data/eden_log_7_hud_mappa_aiuti.txt`).
- **Write only if it changes**: the 0x100 B image is compared with the last one read or written; at every race without changes there is
  no I/O.
- [HYPOTHESIS] If one leaves the race from the pause menu, 0x535358 should run anyway (page exit vt). If not, the toggles of
  that race are saved at the next race; characters and parts are already saved at kart confirmation.
- I do not save in `CharselExitHook` (0x4bb6a0): one goes back even without confirming, and the real confirmation is 0x4c3c1c.
  Optional: add `p6::Save("selection")` there, which costs nothing thanks to the comparison.

## 3. Format of the file `sd:/mk8dx-8p/p58.bin` (0x100 B, little endian)

| off | type | field |
|---|---|---|
| 0x00 | u32 | magic `'M8P8'` = 0x3850384d |
| 0x04 | u16 | version = 1 |
| 0x06 | u16 | size = 0x100 |
| 0x08 | s32[13][4] | `cfg8::sh`: [k][i-4], k = (off_cfg − 0x1fb4)/0x10 (0 character, 1 variant, 2 body, 3 tires, 4 glider, 5..12 = +0x2004..+0x2074) |
| 0xd8 | u8[3][4] | `aid8::code`: [0] Y, [1] L, [2] R for P5..P8; 0 = default, 1 = on, 2 = off |
| 0xe4 | u8[0x18] | reserved (0) |
| 0xfc | u32 | FNV-1a 32 of 0x00..0xfb |

Error handling:
- File missing (PathNotFound, does not abort): the defaults are kept (zero shadow) and the file is created at the first save.
- Wrong magic, version, size or checksum, or short read: the file is ignored (log) and rewritten at the next opportunity.
- Check of the values after reading:
  - `sh`: accepted values −1..255, otherwise 0 (−1 = not set, as in 0x4b75fc).
  - `aid`: values 0..2, otherwise 0.
  - The game's validation (0x4b75ec, at every entry into the selection) resets invalid characters to 0 anyway.
- Mount failed: the function stays off for the session, with a single log.
- All calls are under `ScopedAutoAbortDisabler`, so no abort.
- Writing: overwrite in the same file (Open Write|AllowAppend, SetFileSize 0x100, WriteFile with Flush). An interruption halfway
  leaves a wrong checksum and hence a return to the defaults: no tmp+rename, because `RenameFile` fails if the destination exists.
- The other shadow data of the mod (`cur8::mem8` cursors per page, `cur8::foc` focus) are only UI state and must not be persisted; the
  0x18 reserved B leave room for a version 2.

## 4. Code (main.cpp style)

### 4.1 nn::fs declarations (after the `#include`s, at global level)
```cpp
/* ---- step 5b step 6: nn::fs from the sdk module (verified symbols: step5b_data (unpublished data)/p6_fs_symbols.txt) ---- */
namespace nn::fs {
    struct FileHandle  { void* handle; };
    struct WriteOption { int flags; };                       /* 1 = Flush */
    struct FsContext;
    uint32_t MountSdCardForDebug(const char* name);          /* sdk 0x6b6fc */
    uint32_t CreateDirectory(const char* path);              /* sdk 0x4f610 */
    uint32_t CreateFile(const char* path, long size);        /* sdk 0x4f4ac */
    uint32_t OpenFile(FileHandle* out, const char* path, int mode);   /* 1 Read, 2 Write, 4 AllowAppend */
    uint32_t ReadFile(unsigned long* outRead, FileHandle h, long off, void* buf, unsigned long size);
    uint32_t WriteFile(FileHandle h, long off, const void* buf, unsigned long size, const WriteOption& opt);
    uint32_t GetFileSize(long* out, FileHandle h);
    uint32_t SetFileSize(FileHandle h, long size);
    void     CloseFile(FileHandle h);
    void     SetCurrentThreadFsContext(const FsContext* ctx);   /* sdk 0x47448 */
    class ScopedAutoAbortDisabler {                          /* ctor sdk 0x473d4 saves the context in [this]; dtor inline in the SDK */
        const FsContext* m_prev; uint64_t m_pad;
    public:
        ScopedAutoAbortDisabler();
        ~ScopedAutoAbortDisabler() { SetCurrentThreadFsContext(m_prev); }
    };
}
```

### 4.2 Forward declaration (before `MenuEventHook`, line ~1051, near `namespace cur8 { static void Reset(); }`)
```cpp
namespace p6 { static void EnsureLoaded(); static void Save(const char* why); }   /* step 5b step 6, defined further below */
```

### 4.3 Module p6 (right after `namespace cfg8 { ... }`, line ~2353: requires cfg8::sh and aid8::code)
```cpp
/* ---- step 5b step 6 (step5b_plan_p6.md): cfg8::sh and aid8::code persistent on SD ------------------- */
namespace p6 {
    static constexpr const char* kMount = "mk8p8sd";
    static constexpr const char* kDir   = "mk8p8sd:/mk8dx-8p";
    static constexpr const char* kPath  = "mk8p8sd:/mk8dx-8p/p58.bin";
    static constexpr uint32_t kMagic = 0x3850384d;            /* 'M8P8' */
    struct File {
        uint32_t magic; uint16_t version, size;
        int32_t  sh[13 * 4];                                  /* 0x08 */
        uint8_t  aid[3][4];                                   /* 0xd8 */
        uint8_t  reserved[0x18];                              /* 0xe4 */
        uint32_t sum;                                         /* 0xfc FNV-1a of 0x00..0xfb */
    };
    static_assert(sizeof(File) == 0x100 && offsetof(File, aid) == 0xd8 && offsetof(File, sum) == 0xfc, "p6::File");
    static_assert(sizeof(cfg8::sh) == sizeof(File::sh) && sizeof(aid8::code) == sizeof(File::aid), "p6 shadows");
    static bool tried, mounted, disabled;
    static File last;                                         /* last image read/written (zero = none) */

    static uint32_t Fnv(const void* p, size_t n) {
        const uint8_t* b = (const uint8_t*)p; uint32_t h = 0x811c9dc5;
        for (size_t i = 0; i < n; i++) { h ^= b[i]; h *= 0x01000193; }
        return h;
    }
    static void Build(File& f) {
        memset(&f, 0, sizeof(f));
        f.magic = kMagic; f.version = 1; f.size = sizeof(File);
        memcpy(f.sh, cfg8::sh, sizeof(f.sh)); memcpy(f.aid, aid8::code, sizeof(f.aid));
        f.sum = Fnv(&f, offsetof(File, sum));
    }
    static bool Mount() {                                     /* call under ScopedAutoAbortDisabler */
        if (mounted) return true;
        if (disabled) return false;
        uint32_t r = nn::fs::MountSdCardForDebug(kMount);
        if (r) { disabled = true;
                 Logging.Log("[mk8dx-8p] p6: MountSdCardForDebug failed r=0x%x (module %u desc %u): 5-8 persistence off", r, r & 0x1ff, (r >> 9) & 0x1fff);
                 return false; }
        mounted = true; return true;
    }
    static void EnsureLoaded() {                              /* once, before every use of the shadow */
        if (tried) return;
        tried = true;
        nn::fs::ScopedAutoAbortDisabler na;
        if (!Mount()) return;
        nn::fs::FileHandle h; uint32_t r = nn::fs::OpenFile(&h, kPath, 1);
        if (r) { Logging.Log("[mk8dx-8p] p6: %s missing (r=0x%x): P5-P8 at default values", kPath, r); return; }
        File f; unsigned long got = 0; long sz = 0;
        nn::fs::GetFileSize(&sz, h);
        r = nn::fs::ReadFile(&got, h, 0, &f, sizeof(f));
        nn::fs::CloseFile(h);
        if (r || got != sizeof(f) || sz != (long)sizeof(f) || f.magic != kMagic || f.version != 1 || f.size != sizeof(f)
            || f.sum != Fnv(&f, offsetof(File, sum))) {
            Logging.Log("[mk8dx-8p] p6: invalid file (r=0x%x read=%lu size=%ld magic=%x ver=%u), ignored", r, got, sz, f.magic, f.version);
            return;                                           /* last stays at zero: it will be rewritten at the next save */
        }
        for (int k = 0; k < 13 * 4; k++) { int32_t v = f.sh[k]; cfg8::sh[k] = (v >= -1 && v <= 0xff) ? v : 0; }
        for (int a = 0; a < 3; a++) for (int i = 0; i < 4; i++) aid8::code[a][i] = f.aid[a][i] <= 2 ? f.aid[a][i] : 0;
        Build(last);
        Logging.Log("[mk8dx-8p] p6: loaded P5-P8 from SD: char={%d,%d,%d,%d} kart={%d,%d,%d,%d} Y={%d,%d,%d,%d} L={%d,%d,%d,%d} R={%d,%d,%d,%d}",
                    cfg8::sh[0], cfg8::sh[1], cfg8::sh[2], cfg8::sh[3], cfg8::sh[8], cfg8::sh[9], cfg8::sh[10], cfg8::sh[11],
                    aid8::code[0][0], aid8::code[0][1], aid8::code[0][2], aid8::code[0][3], aid8::code[1][0], aid8::code[1][1],
                    aid8::code[1][2], aid8::code[1][3], aid8::code[2][0], aid8::code[2][1], aid8::code[2][2], aid8::code[2][3]);
    }
    static void Save(const char* why) {
        tried = true;                                         /* from here on RAM is the source: never reload over it */
        if (disabled) return;
        File f; Build(f);
        if (!memcmp(&f, &last, sizeof(f))) return;           /* nothing new: no I/O */
        nn::fs::ScopedAutoAbortDisabler na;
        if (!Mount()) return;
        nn::fs::CreateDirectory(kDir);                        /* PathAlreadyExists ignored */
        nn::fs::FileHandle h; uint32_t r = nn::fs::OpenFile(&h, kPath, 2 | 4);
        if (r) { nn::fs::CreateFile(kPath, sizeof(f)); r = nn::fs::OpenFile(&h, kPath, 2 | 4); }
        if (r) { Logging.Log("[mk8dx-8p] p6: write open of %s failed r=0x%x (%s)", kPath, r, why); return; }
        nn::fs::SetFileSize(h, sizeof(f));
        nn::fs::WriteOption wo{1};
        r = nn::fs::WriteFile(h, 0, &f, sizeof(f), wo);
        nn::fs::CloseFile(h);
        if (r) { Logging.Log("[mk8dx-8p] p6: write failed r=0x%x (%s)", r, why); return; }
        last = f;
        Logging.Log("[mk8dx-8p] p6: saved P5-P8 to SD (%s)", why);
    }
}
```

### 4.4 Changes to the existing hooks
```cpp
/* MenuEventHook (0x4d92e8, d105c3ff), first line of Callback: */
        p6::EnsureLoaded();
/* ProfileToEntriesHook (0x3fdd70, d10203ff), first line of Callback (before the return for n <= 4): */
        p6::EnsureLoaded();
/* CharselEnterHook (0x4b74a4, d10783ff), first line of Callback: */
        p6::EnsureLoaded();
/* AidsSaveHook (0x3fe040, d10283ff), after the final Logging.Log (branch n > 4 && padui::active8): */
        p6::Save("0x3fe040");      /* caller (kart confirmation 0x4c3c1c / race end 0x535404) from the previous log */
```
Needs `#include <cstring>` and `<cstddef>` (memcpy/memcmp/offsetof) if they are not already included through lib.hpp: main.cpp already uses
memcpy/memset, so [strong HYPOTHESIS] they are there.

### 4.5 Outside src/
- `config.json`: `"filesystem_access": { "permissions": "0x4000000000240000" }`, which adds SdCard (bit 21). It is necessary for
  Atmosphère; in Eden it is harmless.
- No new hook and no word to verify in `exl_main`: 4 already installed hooks are reused, whose first words were
  rechecked (`p6_hooks.txt`). The trampoline pool does not change.

## 5. Residual risks
- [HYPOTHESIS] Thread: all the hook points run on the main thread of the menus and the race. The fs calls are synchronous, on a
  0x100 B file written only when it changes, so a few ms on the SD.
- [HYPOTHESIS] Guests with account in position 5-8: vanilla would write the assists in the account word, whereas we keep them
  in the shadow and in the file. It is consistent with step 7.
- The file is valid for the whole device (not per account), like the guests P2-P4 in the cfg.
- If the mod is removed, only `sd:/mk8dx-8p/p58.bin` remains; the game's save has not been touched.

## 6. Proposed verification (Eden)
1. First run: `p6: ... missing` in the log. Play with 8 players, choose different characters and karts for P5-P8, turn the assists on or off
   in pause, finish the race. The log must show `p6: saved ... (0x3fe040)` and the file
   `switch_env/eden/user/sdmc/mk8dx-8p/p58.bin` of 256 B (`xxd`: magic `4d 38 50 38`).
2. Restart Eden and go back to 8 players. In the log: `p6: loaded P5-P8 from SD: char={...}` with the same values. In the character
   selection the cursors or icons of P5-P8 must be on the saved characters, in the kart page the parts (log `C: sel4..7 cfg=`)
   and in the race the assists (log `aid8: loaded assists 5-8 ... R=`).
3. Corruption: alter a byte of the file, restart, check the log `invalid file` and that the game does not crash.
4. Atmosphère, if and when it is tried: without bit 21 `MountSdCardForDebug failed` must appear (without a crash); with the bit, the file
   in `sd:/mk8dx-8p/`.
