# Stage 6: Code Audit Report

**Project:** MPD (Music Player Daemon) v0.26.x
**Commit:** 90d822c63 (Stage 5: Windows compatibility)
**Language:** C++17, ~84k lines, ~1644 source files
**Audit Date:** 2026-12-04
**Status re-verified against the working tree:** 2026-12-06 (see
«Current Status» below — the item bodies here are the original audit record
and were not rewritten)

---

## Summary

Audited 50+ key files across decoder, output, player, PCM, event, filter, input, and utility subsystems. Found **8 critical** (potential UB / leaks), **12 performance** (excess allocations, suboptimal containers, cache-unfriendly patterns), and **11 code-quality** issues (raw pointers at API boundaries, C-style casts, non-idiomatic C++). The codebase is generally well-structured with good use of RAII and modern C++ features (span, intrusive containers, unique_ptr), but several legacy C patterns persist in the decoder hot path, tag system, and queue management.

---

## Current Status (re-verified 2026-12-06)

Each line was checked in the working tree, not from memory.

### Fixed

| ID | Commit | Evidence in the tree |
|----|--------|----------------------|
| C1 | `3fd858d7f` | `AllocatedArray<long>` / `AllocatedArray<mad_timer_t>` — `MadDecoderPlugin.cxx:124-125,189` |
| C2 | `3fd858d7f` | `AllocatedArray<int16_t> stereo[CHANNELS]` — `ShineEncoderPlugin.cxx:32,41` |
| C3, Q2 | `3fd858d7f` | `std::vector<int> peaks` — `Normalizer.hxx:23,31` (no manual `delete[]`) |
| C4 | `3fd858d7f` | no `new TagItem` anywhere in `src/tag/`; `TagItems::Create()` — `Builder.cxx:122` |
| C5 | `3fd858d7f` | no `new char[` in `IcyMetaDataParser.cxx` (string_view/std::string) |
| C6 | `3fd858d7f` | `std::vector<Item> items` / `std::vector<unsigned> order` — `Queue.hxx:110,113`; `std::vector<int> data` — `IdTable.hxx:45` |
| C7 | `3fd858d7f` | `av_free(buffer)` on the `avio_alloc_context()` failure path — `FfmpegIo.cxx:105-106` |
| P2 | `204812abe` | `std::unordered_set` in the plugin registry API — `DecoderPlugin.hxx:44,49`, `InputPlugin.hxx:13` |
| P8 | `204812abe` | `std::atomic<unsigned> size` — `MusicPipe.hxx:28`, lock-free `GetSize()` |
| P11 | `204812abe` | `std::vector<ISongFilterPtr> items` — `AndSongFilter.hxx:15` |
| Q7 | `204812abe` | function-local static with a lambda initialiser — `FfmpegDecoderPlugin.cxx:800-812` |
| Q8 | `72b9f8613` | no `new[]` left in `fs/DirectoryReader.hxx` |
| Q9 | `72b9f8613` | no `new unsigned char[]` in `OpusEncoderPlugin.cxx`; the same commit also removed the four `new[]` sites listed under «Raw `new[]` the audit missed» |
| P7 | `2b4549214` | no `sprintf` in `pcm/AudioFormat.cxx` (`FmtToBuffer` / `FmtBuffer<N>`) |
| P10 | `0095b1fce` | `class PlaylistVector : protected std::vector<PlaylistInfo>` — `PlaylistVector.hxx:14`; `Walk.cxx` no longer caches `end()` across `erase()` |
| P1 | `0095b1fce` | `std::queue<PagePtr, std::deque<PagePtr>>` — `httpd/HttpdClient.hxx`, `httpd/HttpdInternal.hxx`; `SnapcastChunkQueue` — `snapcast/Chunk.hxx`; plus `CommandListBuilder`, `Client::messages`, `ProxyDatabasePlugin::ReceiveEntities` |
| Q1 | `2b4549214` | no C-style casts left in `FfmpegIo.cxx`, `AudiofileDecoderPlugin.cxx`, `LameEncoderPlugin.cxx` |
| Q3 | `2b4549214` | `#include <string.h>`: 103 files → 2, both legitimate (`util/format.c` is C, `tag/GenParseName.cxx:43` is a string literal emitted into generated code) |
| Q5 | `2b4549214` | no `sscanf` in `system/KernelVersion.cxx` (`ParseUnsigned` on `string_view`) |
| C8 / Q4 | `a2b996c9d` | `std::unique_ptr<PreparedEncoder> (*init)(const ConfigBlock &)` — `EncoderPlugin.hxx:18`, `CreateConfiguredEncoder` — `Configured.hxx:22`, `PreparedEncoder::Open` → `std::unique_ptr<Encoder>` — `EncoderInterface.hxx:110`; no `return new` left in `src/encoder/`; the four callers hold `std::unique_ptr<Encoder>` |
| Q6 | `189b2195a` | `UnsafeCopyString`/`UnsafeCopyStringP` deleted — the last `strcpy()` in `src/`, `grep -rn strcpy src/` now empty; landed as a stand-alone commit because `util/StringAPI.hxx` is included by nearly every TU (162/162 targets in `build/`, 157 TU recompiled in `build-full/`) |
| C8 (output half) | `4a0fc25f3` | `std::unique_ptr<AudioOutput> (*init)(EventLoop &, const ConfigBlock &)` — `output/OutputPlugin.hxx:41`, `ao_plugin_init()` — same file `:62`; all 26 output factories return `std::unique_ptr<AudioOutput>(new …)`; the four hand-rolled `Timer *` members are `std::optional<Timer>` — `plugins/NullOutputPlugin.cxx:13`, `plugins/FifoOutputPlugin.cxx:31`, `plugins/httpd/HttpdInternal.hxx:84`, `plugins/snapcast/Internal.hxx:74` |
| V5 (rest) | `d8aa79853` | the libvorbis probe is derived from the names that actually exist — `if(ENABLE_VORBIS_DECODER OR ENABLE_VORBISENC) set(ENABLE_VORBIS ON)`, and a miss sets both back to `OFF`; `flake.nix` no longer passes `-DENABLE_VORBIS=ON` |
| V6 B | `51e01e25d` | `LockUmountSteal()` is gone (`grep -rn LockUmountSteal src/` empty); `Unmount()` closes and `reset()`s `mounted_database` inside its own `ScopeDatabaseLock` — `SimpleDatabasePlugin.cxx:670-688` |
| V6 C | `8357e91b9` | `TouchAccess()` schedules an `InjectEvent` — `SimpleDatabasePlugin.hxx:148-153`; the `CoarseTimerEvent::Schedule()` call lives in `OnTouchAccess()` (`:159`), on the loop that owns the timer |
| D1 | `b0b502f61` | a failed lazy load discards the tree only while `!updating`, and under `db_mutex` — `SimpleDatabasePlugin.cxx:308-311`; sanitizer report before and clean run after, both under «V7» |
| D2 | `cadde02bd` | `Open()` runs `Check()` before `delete root` — `SimpleDatabasePlugin.cxx:209-217`; SIGABRT before, orderly startup failure after, under «V8» |

### Still open

| ID | Verified current state |
|----|------------------------|
| P5 | single `Mutex mutex` — `event/Loop.hxx:78` |
| P6 | `MAX_SIZE` eviction only, no per-item size cap — `RemoteTagCache.cxx:95` |
| P12 | zero `thread_local` in `src/` |
| Q10 | thread-safety contracts still under-documented |
| Q11 | cross-call iterators over a local `std::set` — `CompositeStorage.cxx:25-26` |
| P1 (rest) | 5 `std::list` sites left on purpose: `Instance.hxx:132` (`partitions`, referenced by clients), `event/ServerSocket.hxx:25` (`AddAddress()` returns a reference to an element), `db/update/Queue.hxx:43` + `InotifyQueue.hxx:17` (FIFO with `erase(i)` in the middle, size in the tens), `sticker/Database.{cxx,hxx}` + `CleanupService.cxx:63` (`list::splice`) |
| V6 (residue) | `db/update/Service.cxx:72,83` and `:195,199` dereference `lr.directory` / `mounted_database` after their `ScopeDatabaseLock` block (`:68`, `:191`).  Not fixed: it is unreachable while `CancelMount()` joins the update thread before a mount can disappear, and `db/DatabaseLock.hxx` already states the contract («Obtain the global database lock.  This is needed before dereferencing a #song or #directory»).  There is still no end-to-end mount/unmount test either — `local_storage_plugin` has no `create_uri` and `flake.nix` sets `ENABLE_WEBDAV FALSE`, so no plugin in these trees can mount anything |

### Declined / not applied (analysed 2026-12-06)

| ID | Why it was not applied |
|----|------------------------|
| P3 | The remaining `std::map` keys are not hot enough to pay for a hash map, and two of them carry their ordering into user-visible output: `db/Count.cxx:27` (`TagCountMap` is iterated to emit `count` results in sorted order), `storage/CompositeStorage.hxx:35` (children/mount order feeds `VisitMounts()` → `lsinfo`). `Permission.cxx:42` does one lookup per `password` command at connect time; `neighbor/UdisksNeighborPlugin.cxx:71-73` stores `ByUri::iterator` values and holds them across calls. |
| P4 | `decoder/Thread.cxx:95` passes a URI to `decoder_plugin.decode_uri`, which every C decoder (ffmpeg, curl, mpg123 …) needs NUL-terminated — a `string_view` would be re-materialised into a C string anyway. `Thread.cxx:288` runs only for URIs carrying a `?gain=` fragment (once per decode of such a URI, not per frame). `filter/LoadChain.cxx:25` runs once per configured filter at chain-load time; removing the copy means threading `string_view` through `FilterFactory::MakeFilter` → `ConfigData::FindBlock` → `MakeBlock`/`AddBlockParam`, which take `const char *` in all directions. Cost of the change > cost of the one short allocation it removes. |
| P9 | `autoconvert_filter_new()` does add one wrapper per filter, but a filter chain is built per *output open*, not per sample; the wrapper then costs one extra virtual call per audio buffer (tens of thousands of samples each). Fixing it means `PreparedAutoConvertFilter` must own the inner filter directly and `ChainFilters()` has to merge the two format names — a behavioural change in the filter graph for no measurable gain. |
| Q6 (removal) | **Applied later, in `189b2195a`.** At the time of this pass `UnsafeCopyString`/`UnsafeCopyStringP` had no callers left, so the last `strcpy()` in `src/` was dead; it was not removed inline because `util/StringAPI.hxx` is included by nearly every translation unit: deleting two inline functions rebuilds the whole tree (both the release and the sanitizer tree) to remove code that never runs. It was therefore landed in a commit that did nothing else, exactly as planned here. The wchar twins in `util/WStringAPI.hxx` (`wcscpy`/`wcpcpy`) were left alone: they sit behind `#ifdef _UNICODE`, which is never defined in this build, so they cannot be compiled or checked here. |
| C8 (rest) | **Applied later, in `4a0fc25f3`.** `AudioOutputPlugin::init` and `ao_plugin_init()` returned raw `AudioOutput *`, with `return new X(block)` in 26 factories and `timer = new Timer(…)` in null/fifo/httpd/snapcast. Note the wording of this item (`AudioOutputPlugin::create` / `OutputPlugin::init`) describes one API in this tree — the `AudioOutputPlugin::init` field plus the `ao_plugin_init()` wrapper; there is no separate `OutputPlugin::init`. Two findings came out of doing it: output classes inherit `AudioOutput` **privately**, so `std::unique_ptr<X>` does not convert to `std::unique_ptr<AudioOutput>` and each factory must construct the base type in one expression (`return std::unique_ptr<AudioOutput>(new X(…))`); and the raw `Timer *` had been masking a const violation — `Delay()` is `const` because `AudioOutput` says so, yet it called `timer->Reset()`, which a smart pointer no longer permits (httpd and snapcast now mark the member `mutable`). |

### Raw `new[]` the audit missed

Same class of problem as C1–C6/Q8/Q9, found while re-verifying; none of these
is listed above. All four were removed in `72b9f8613`, so no raw `new[]`
allocation is left anywhere in `src/`:

- `src/output/plugins/AlsaOutputPlugin.cxx:590` — `silence = new std::byte[…]`
- `src/lib/alsa/PeriodBuffer.hxx:43` — `buffer = new std::byte[capacity + frame_size - 1]`
- `src/encoder/plugins/OpusEncoderPlugin.cxx:144` — `buffer(new std::byte[buffer_size])`
  (the audit listed only `:334` = Q9)
- `src/decoder/plugins/OpusDecoderPlugin.cxx:230` — `output_buffer = new opus_int16[…]`

### Testing caveat

None of the fixes above was validated by unit tests: `test/` is not part of
the build (see STAGE3-PLAN.md). Validation was compile + runtime smoke tests +
ASAN runs, listed below.

### Verification of this stage's four commits

All three trees were built inside `nix develop` on the final tree:

| Tree | Result |
|------|--------|
| `build/` (feature-minimal) | `[165/166] Linking CXX executable src/mpd`, exit 0, no errors |
| `build-full/` (645 targets, all optional features) | current, exit 0 (`ninja: no work to do`) |
| `build-asan/` (same feature set + AddressSanitizer) | `[645/645] Linking CXX executable src/mpd`, exit 0 |

Runtime passes over the real library (`~/music`, 64230 files / 52727 DB
entries), scratch helpers in `build/` (not part of the sources):

- `build/asan.sh` — `low_memory` lazy load + `idle_unload_timeout` eviction,
  a 2500-song queue, move/shuffle/delete/crop/clear (drives `UriPool::Clear()`
  and the arena), three unload cycles, clean `SIGTERM`. Result: `no sanitizer
  log files produced`, 0 `AddressSanitizer` mentions, 0 lazy-load failures.
- `build/enc.sh` / `build/enc-httpd.sh` — the encoder API boundary of `a2b996c9d`
  under ASAN, playing real FLACs through three outputs at once:
  `recorder` with a fixed `path` (vorbis) wrote a 381 KiB
  `Ogg data, Vorbis audio, stereo, 44100 Hz` file; `recorder` with
  `format_path` (flac) created one file per track, the second one during a
  mid-play track change (the `FinishFormat`/`ReopenFormat` path), 2.5 MiB and
  0.8 MiB of valid FLAC; `httpd` + `opus` answered `GET /stream` with HTTP 200
  and 187 KiB of `OggS`/`OpusHead` in 20 s. Result: `none` from the sanitizer,
  0 `AddressSanitizer` mentions.
  (`bind to '0.0.0.0:18080' failed … continuing anyway, because binding to
  '[::]:18080' succeeded` in that log is the httpd output's own IPv4 bind
  losing to its IPv6 wildcard listener — the port is free while MPD is down
  and IPv4 clients are served by the v6 socket. Pre-existing, unrelated.)

---

## Defects found while verifying

All surfaced during the runs above and none is caused by the Stage-6 changes;
each is pre-existing in this fork.  **V1–V5 are fixed**: V2, V3 and V4 in the
follow-up code pass described below, V1 in `e37494530` (it is a
`CMakeLists.txt` change, which is why it was held back from the code pass, not
because it was forgotten), V5 in `91a6a8693` + `9f74cf231` + `790473107`.
Unlike V1–V4, V5 never surfaced in a run — it came out of auditing the feature
macros once V1 had shown what to look for.  Closing it turned up the
`low_memory` locking gaps recorded under V6.

### V1. `shout` is compiled, linked, and impossible to configure — **fixed**

`audio_output { type "shout" … }` aborts startup with
`Failed to configure output in line N; No such audio output plugin: shout`.

The feature macro and the registration guard do not use the same name:

- `build-full/CMakeCache.txt`: `ENABLE_SHOUT:BOOL=ON`, `SHOUT_FOUND:INTERNAL=1`
- the plugin is compiled: `build-full/src/output/plugins/CMakeFiles/output_plugins.dir/ShoutOutputPlugin.cxx.o`
- `src/output/Features.h.cmake` asks for `#cmakedefine HAVE_SHOUT`, and the
  generated `build-full/src/output/Features.h` has `/* #undef HAVE_SHOUT */`,
  because `src/output/CMakeLists.txt:44-80` sets `HAVE_FIFO`, `HAVE_OPENAL`,
  `ENABLE_HTTPD_OUTPUT`, … but has **no** `if(ENABLE_SHOUT) set(HAVE_SHOUT 1) endif()`
- `src/output/Registry.cxx:36` therefore drops `&shout_output_plugin,` from the
  table: `nm -C build-full/src/mpd | grep -oE '\b[a-z_]+_output_plugin\b'`
  lists alsa, fifo, httpd, jack, null, pipe, pipewire, pulse, recorder,
  snapcast — no shout — while `nm liboutput_plugins.a` still shows one
  `shout_output_plugin` definition (compiled, never registered).

The fix is that missing `if(ENABLE_SHOUT) set(HAVE_SHOUT 1) endif()` in
`src/output/CMakeLists.txt`. The same file is the place to audit the other
guards — the macro plumbing (`mpd_find_package`, `CMakeLists.txt:389-401`)
defines `ENABLE_<PKG>`, the output side uses a mix of `HAVE_*` and
`ENABLE_*_OUTPUT`, which is how this slipped through.

`HAVE_OSX` was the same defect and no more visible: `OSXOutputPlugin.cxx` is
added under `if(IS_DARWIN)` while its guard macro was defined nowhere, so on
macOS the output would have been compiled and silently absent from the list. It
cannot be exercised here (Linux); after the change `HAVE_OSX` is still `#undef`
in these trees, and the edit there is the same single line.

**Status: fixed** in `e37494530`. Statically: `Registry.cxx.o` gained
`U shout_output_plugin` (before: no mention at all) and the generated
`build-full/src/output/Features.h` has `#define HAVE_SHOUT`. At run time under
ASAN with `audio_output { type "shout" … }`: start, `mpc outputs` lists it,
`stats` = 0, `SIGTERM` → exit 0, no sanitizer report. The same config aborted
startup before the change. All three trees build.

**Correction to what this section used to say.**  It claimed that
`src/output/plugins/ShineOutputPlugin.cxx` was a file present in the tree but
referenced by no `CMakeLists.txt`.  There is no such file.  `ls
src/output/plugins/` has no `Shine*`, and `git log --all --
src/output/plugins/ShineOutputPlugin.cxx` returns no commits at all, so it never
existed in this repository's history either.  The claim was an artefact of
grep-matching the string inside these documents; the only libshine user is
`src/encoder/plugins/ShineEncoderPlugin.cxx`, which *is* wired
(`src/encoder/plugins/CMakeLists.txt:30,66`) and *is* registered
(`nm -C build-full/src/mpd | grep -c shine_encoder_plugin` = 1, checked after
`790473107`).  Nothing was ever skipped on account of it.

### V2. `SimpleDatabase::LoadIfNeeded()` asserts when the DB failed to load in normal mode — **fixed**

Reproduced on `build-asan/src/mpd`: a config with `db_file` pointing at a
missing file and **no** `low_memory` (i.e. the fork's default behaviour), which
is exactly the case `Open()` is written to tolerate:

```text
exception: Failed to open "/home/sss/git/MPD/build/enc.db": No such file or directory
mpd-enc-bin: src/db/plugins/simple/SimpleDatabasePlugin.cxx:231:
  void SimpleDatabase::LoadIfNeeded() const: Assertion 'false' failed.
Аварийный останов
```

`loaded` is set true in only two places — `:195` after a successful `Load()`
inside `Open()`, and `:239` on the `low_memory` path. `Open()`'s `catch`
(`:200-206`) logs the error, `delete root`, calls `Check()` and installs a
fresh empty root, but leaves `loaded == false`. The next database access
(`GetSong`/`Visit`/`GetStats`/`Save`, i.e. essentially any `mpc` command) calls
`LoadIfNeeded()`, whose non-`low_memory` branch is `assert(false)`.

Consequence by build type:

- debug / sanitizer (`NDEBUG` off): `SIGABRT` — MPD cannot start at all on a
  database it failed to read, where upstream MPD would start with an empty
  tree and rebuild it on the next update.
- release (`assert` compiled out): `LoadIfNeeded()` returns silently, MPD
  serves an empty database, and `Save()` goes through the same
  `LoadIfNeeded()` and writes that empty tree over the existing file, because
  `FileExists()` is false while `mtime` is still `time_point::min()`.

The second point needs a correction to my first write-up, which called that
"the first `update` after such a start discards the whole database" and implied
it was fork-specific harm.  It is not: upstream MPD behaves identically for a
database file it cannot read — `Open()` fails, the tree stays empty, `mtime`
stays `min()`, and the next update saves over the file.  What this fork added is
the debug-build `SIGABRT` (MPD refuses to start at all) and a release build that
answers every command with an empty database instead of the "file is unusable,
rescanning" path.  The data-loss story is upstream's; the crash is ours.

Introduced by this fork's own `e629ab0cc feat: lazy database loading
(low_memory mode)` — upstream has neither `loaded` nor `LoadIfNeeded()`.  The
`assert(false)` encoded the assumption "in normal mode `Open()` always loaded
the tree", which `Open()`'s own `catch` block contradicts.

**Fix.** `loaded = true` in that `catch` — the tree genuinely is a valid empty
root at that point, and `mtime` stays `min()` so `FileExists()` remains false
and the next update rebuilds it, which is upstream's outcome for an unreadable
database.  Verified with `build/dbfix.sh` (a missing `db_file`, normal mode and
`low_memory`), before / after on the same ASAN binary:

```text
before:  exception: Failed to open "…/dbfix-a.db": No such file or directory
         Assertion 'false' failed.  Аварийный останов   (exit 134)
after:   started, pid=… alive=yes
         lsinfo ok (2 lines)   ls exit=0   stats exit=0   update exit=0
         -rw-r--r-- 1 … 296 dbfix-a.db     (rebuilt by the update)
         clean exit=0 → restarted ok → ls exit=0 → exit=0
         === sanitizer reports === none
```

`lsinfo` is asked over the protocol (`printf 'lsinfo ""\nclose\n' | nc -U …`):
`mpc` 0.35 has no such subcommand, and the first version of this repro read
that client-side error as a server failure.  Same story for `find`, which `mpc`
only accepts as `find <tag> <query>` pairs — `mpc find "*"` never reached MPD
(`too few arguments for "find"`), so the line above deliberately does not claim
a `find` exit code.

---

### V3. In `low_memory` mode a failed lazy load escaped and then failed every later command — **fixed**

V2's sibling, found by re-running the same repro against an *unreadable*
database file rather than a missing one.  That distinction matters: a missing
file triggers the startup `auto_update`, which rebuilds the tree and hides the
fault, while a corrupt file has a known `mtime`, so MPD does not rescan and
serves the broken state.  `build/dbfix2.sh` writes 4 KiB of `/dev/urandom` into
the database file and starts MPD in both modes:

```text
case dbfix-d (low_memory "yes"):
  exception: Database corrupted
  ls       -> FAILED (exit 1)   stats -> ok
```

`Load()` throws through `LoadIfNeeded()` and leaves `loaded == false`, and every
accessor calls `LoadIfNeeded()` — so the failure is not one bad command but
every command for the rest of the process' life, each one re-reading the file
from disk first.

**Fix.** the same fallback as `Open()`: log, `delete root`, install an empty
root, set `loaded`.  `LoadIfNeeded()` also gained the `assert(low_memory)` its
predecessor only implied — after this fix nothing else can reach it unloaded.
After the change, both cases read:

```text
case dbfix-c (normal):     ls ok   stats ok   lsinfo ok (2 lines)   exit=0
case dbfix-d (low_memory): ls ok   stats ok   lsinfo ok (2 lines)   exit=0
=== sanitizer reports === none
```

### V4. The database root leaked at teardown — **fixed**

Invisible to every harness in this stage because they run with
`detect_leaks=0` (MPD's pools and third-party libraries keep allocations on
purpose).  Re-running the shutdown path with LeakSanitizer enabled:

```text
Direct leak of 160 byte(s) in 1 object(s) allocated from:
    #1 Directory::NewRoot() src/db/plugins/simple/Directory.hxx:106
    #2 SimpleDatabase::Unload() src/db/plugins/simple/SimpleDatabasePlugin.cxx:269
    #3 Instance::~Instance() src/Instance.cxx:58
    #4 MainConfigured src/Main.cxx:527
SUMMARY: AddressSanitizer: 160 byte(s) leaked in 1 allocation(s).
```

It reproduces on a **healthy** database with a plain `SIGTERM` shutdown
(`build/leakprobe.sh`) — no corrupt file involved, so it is not a consequence of
the V2/V3 fixes; those merely stop the process from dying before it reaches
teardown.  Provenance is again `e629ab0cc`: it rewrote `Close()` from
`delete root;` to `Unload();`, and `Unload()` deliberately keeps a valid empty
root alive because `UpdateService::Enqueue()` / `CancelMount()` reach `GetRoot()`
without loading first.  Nobody owned that last root.

**Fix.** `SimpleDatabase::~SimpleDatabase() { delete root; }`.  `Directory`'s
own destructor disposes of `songs` and `children` recursively, so this frees the
whole tree on any path that reaches destruction with a loaded database, and
`Close()` → `Unload()` never leaves `root` dangling, so there is no second free.
Verified: both runs of `build/leakprobe.sh` now exit 0 with `detect_leaks=1` and
produce no sanitizer log (previously exit 1 with the report above).

### V5. Three more guard-macro mismatches — one of them live in these trees — **all fixed**

The sentence V1 used to end with — that `shout` is the only genuine mismatch —
was scoped to the plugins compiled in these trees, and it was too narrow.  Every
`#cmakedefine` in every `src/**/Features.h.cmake` (58 macros) has now been
checked for a CMake-side assignment:

```bash
for f in $(find src -name Features.h.cmake); do
  grep -oE '^[[:space:]]*#cmakedefine[[:space:]]+[A-Za-z0-9_]+' "$f"
done | awk '{print $2}' | sort -u | while read -r g; do
  grep -rqE "(set|option)\([[:space:]]*$g|add_compile_definitions\(.*\b$g\b" \
    --include=CMakeLists.txt --include=*.cmake . || echo "MISSING: $g"
done
```

Three are never assigned (`HAVE_SHOUT`/`HAVE_OSX` now are, and drop out of the
report):

| Guard macro | Option that should drive it | Verified state |
|-------------|-----------------------------|----------------|
| `ENABLE_LIBMIKMOD` | `option(ENABLE_MIKMOD …)` — `CMakeLists.txt:97` | **Live in `build-full/` and `build-asan/` as they stand** (`ENABLE_MIKMOD:BOOL=ON`). `mpd_find_package(MIKMOD libmikmod)` (`CMakeLists.txt:457`) succeeds, `MikmodDecoderPlugin.cxx` compiles and *defines* `mikmod_decoder_plugin` (`nm …/decoder_plugins.dir/MikmodDecoderPlugin.cxx.o` → `D mikmod_decoder_plugin`), but `build-full/src/decoder/Features.h:15` is `/* #undef ENABLE_LIBMIKMOD */` — the macro name carries `LIB`, and nothing sets it — so `DecoderList.cxx:82` drops the table entry and `nm -C build-full/src/mpd \| grep -c mikmod` is **0**, while the same binary does reference `modplug_decoder_plugin`. `flake.nix:208` passes `-DENABLE_MIKMOD=ON`, so the nix package build carries it too. Same one-line shape as V1, on the decoder side |
| `ENABLE_BZ2` | `option(ENABLE_BZIP2 …)` — `CMakeLists.txt:80` | `archive/ArchiveList.cxx:20` guards the table entry with a name nothing sets, so with the option ON `Bzip2ArchivePlugin.cxx` would compile and link (`archive/plugins/CMakeLists.txt:8-10,19-21`) and still be unregistered. Not a one-liner: there is no detection behind the option at all — `bz2` is a bare link name, no `mpd_find_package(BZIP2 …)` call exists, and `bzlib.h` is absent from the dev shell (`gcc -E -include bzlib.h` fails), so the option cannot be turned on here to observe it |
| `HAVE_TREMOR` | `option(ENABLE_TREMOR …)` — `CMakeLists.txt:106` | Never defined, so `VorbisDecoderPlugin.cxx` and `lib/xiph/VorbisComments.cxx` always take the libvorbis branch. `ENABLE_TREMOR=ON` would additionally link `${VORBISIDEC_LIBRARIES}` (`lib/xiph/CMakeLists.txt:46`) — a variable occurring exactly once in the tree and never populated. No tremor in `flake.nix`, so this one is recorded, not reproduced |

What the audit deliberately does *not* report: `HAVE_NLOHMANN_JSON` and
`HAVE_RESID_BUILDER` are assigned through `add_compile_definitions`
(`CMakeLists.txt:607`, `src/lib/nlohmann_json/CMakeLists.txt:4`,
`src/decoder/plugins/CMakeLists.txt:137`) rather than `set()`, which is why the
pattern above accepts that form — a narrower grep calls them missing. For
`HAVE_NLOHMANN_JSON` the `#cmakedefine` in `config.h.cmake:57` does still
expand to `#undef`, because `add_compile_definitions` populates the compiler
command line and not the CMake variable; the macro reaches the compiler either
way, so it is not a defect.

**All three fixed**, one commit each, all of them CMake-side.  Renaming a guard
macro would have moved the bug rather than closing it: the deleted Meson tree
shows the mismatched names are deliberate upstream
(`decoder_features.set('ENABLE_LIBMIKMOD', libmikmod_dep.found())`,
`archive_features.set('ENABLE_BZ2', libbz2_dep.found())`), so the CMake variable
has to be filled in — never the `#cmakedefine` renamed.

- **`ENABLE_LIBMIKMOD` — fixed in `91a6a8693`**, `if(ENABLE_MIKMOD)
  set(ENABLE_LIBMIKMOD 1) endif()` in `src/decoder/CMakeLists.txt`.  Same tree,
  before → after: `Features.h:15` `/* #undef ENABLE_LIBMIKMOD */` → `#define
  ENABLE_LIBMIKMOD`, and `nm -C build-full/src/mpd | grep -c
  mikmod_decoder_plugin` 0 → 1 (`modplug_decoder_plugin` = 1 in both).  Runtime
  on the ASAN binary (`build/mikmod.sh`): one real S3M from the pingus package,
  placed twice as `gd-giirm.s3m` and `gd-giirm.uni` — before, only the `.s3m` is
  recognised; after, both decode through `probing plugin mikmod`.  Clean
  `SIGTERM`, exit 0, no sanitizer report.
- **`ENABLE_BZ2` — fixed in `9f74cf231`.**  Two defects, not one: there was no
  detection at all (`bz2` was a bare link name, and bzip2 ships no `.pc` file, so
  `mpd_find_package` could never have worked — it is `mpd_find_library(BZIP2 bz2
  …)` now, mirroring Meson's `c_compiler.find_library`), and the guard macro was
  never set.  Verified end to end: an `inner.s3m.bz2` archive goes from
  `add → No such directory` to `lsinfo / → directory: inner.s3m.bz2`,
  `update: added inner.s3m.bz2/inner.s3m`,
  `player: played "inner.s3m.bz2/inner.s3m"`.
- **`HAVE_TREMOR` — fixed in `790473107`.**  Three gaps at once: `libvorbisidec`
  was never detected (`${VORBISIDEC_LIBRARIES}` occurred exactly once and was
  never populated), `HAVE_TREMOR` was never defined, and `ENABLE_VORBIS_DECODER`
  gated both the sources and the registry entry — so even with the first two
  fixed, a tremor build would link a decoder it never registers.  Upstream
  `src/decoder/plugins/meson.build:40-46` shows tremor is *not* a second decoder:
  `ENABLE_VORBIS_DECODER` is derived from an internal `vorbis_dep` that Meson also
  resolves for `libvorbisidec`, so the option must stay off while the sources, the
  link and the registration are gated on `ENABLE_VORBIS_DECODER OR ENABLE_TREMOR`.
  Verified on three configure trees: option ON without the library → self-disable
  and both `#undef`; ON together with `ENABLE_VORBIS_DECODER` → Meson's own
  `FATAL_ERROR` text verbatim; ON against a stub `vorbisidec.pc` → both `#define`s,
  `-lvorbisidec` on the link line with `-lvorbis` count 0, and the include dir
  present in the `INCLUDES` of `xiph/VorbisComments.cxx.o`,
  `vorbis/VorbisComments.cxx.o`, `decoder_plugins/VorbisDecoderPlugin.cxx.o` and
  `VorbisDomain.cxx.o` (that `-I` was missing at first and the OFF build cannot
  reveal it).  The positive branch is **not buildable here** — `nixpkgs#tremor` has
  been removed («removed because it is unmaintained») — so this is configure and
  link-line evidence, not a compiled decoder.

OFF-regression for all three: `build/`, `build-full/` and `build-asan/` rebuilt,
`vorbisidec` appears 0 times in `build-full/build.ninja`, and the registry
symbols for the vorbis / mikmod / modplug decoders plus `bz2_archive_plugin` and
`shine_encoder_plugin` are each exactly 1.

Gap this work found and left open, closed afterwards in `d8aa79853`:
`ENABLE_VORBIS_DECODER` was a bare `option()` (`CMakeLists.txt:108`) with no
detector of its own.  Libvorbis is probed under a *different* name —
`mpd_find_package(VORBIS vorbis)` (`:426`) keys on `ENABLE_VORBIS`, a variable no
`option()` declares and no source reads, because the two users of the library call
themselves `ENABLE_VORBIS_DECODER` and `ENABLE_VORBISENC`.  Its
`add_compile_definitions(ENABLE_VORBIS_DECODER)` cannot reach
`decoder/Features.h.cmake` either — `#cmakedefine` reads CMake variables, not
compiler command lines — and nothing was shaped like a self-disable of the option
that is actually asked for.  Inside the flake the pairing held only because
`flake.nix` passed `-DENABLE_VORBIS=ON`; a bare `-DENABLE_VORBIS_DECODER=ON`
outside it compiled the decoder against empty `VORBIS_LIBRARIES`.  The fix derives
the probe from the names that exist (`if(ENABLE_VORBIS_DECODER OR ENABLE_VORBISENC)
set(ENABLE_VORBIS ON)`) and propagates a miss back to both, and the flake's
`-DENABLE_VORBIS=ON` is gone.  All three branches were configured and built:
request + libvorbis (decoder in the link line, and `vorbis: Xiph.Org libVorbis
1.3.7` in the runtime banner of the resulting binary), request without libvorbis
(both options forced off, no `vorbis` string left in `build.ninja`), no request
(behaves as before).

### V6. `Unload()` destroyed the tree with no lock at all — **fixed**

`low_memory` mode frees the whole tree from a `CoarseTimerEvent` on the main
loop and excluded everyone else with a single atomic, `updating`.  The flag is
per `SimpleDatabase` instance while `db_mutex` is one global mutex:
`UpdateService::StartThread` (`db/update/Service.cxx:159`) sets it on `next.db`,
which for a mount is the **mounted** instance (`:199`), whereas the idle timer and
the flag that guards it belong to the **root** instance.  The update thread takes
that global lock in six places (`db/update/Walk.cxx:59,135,239,414,436,551`) and
walks the tree under it.  A `low_memory` root database with a mount being updated
therefore had a timer free to fire mid-walk, and `Unload()` would `delete root`
underneath it.

Fixed in `1da757d48`: `UnloadLocked()` (`ScopeDatabaseLock` + `Unload()`) is what
`OnIdleUnload()` calls now.  `Close()` deliberately stays unlocked, and says so at
its definition: a mounted database reaches it from the destructor of the
`Directory` that mounts it, i.e. while the caller already holds db_mutex, which is
exactly what `db_lock()` asserts against.

What the fix does **not** claim: there is no reproducer, and none of the four ASAN
attempts produced a report — they could not.  The window needs a `low_memory` root
**and** a mount **and** an update of that mount, and no harness had all three;
client traffic cannot stand in for it either, because `Partition.cxx:38` puts
`ClientListener` on `instance.event_loop`, the same loop that runs the timer, so
clients and the timer can never interleave.  Walks are short as well:
`build/walktiming.sh` measures `listall` over 12000 tracks at 17 ms against a
timer with ~1 s granularity.  This is a lock-discipline fix argued from the thread
topology; after it, the same 24000-track harness ran 8 iterations with 5 unloads
going through `UnloadLocked()`, no sanitizer report, clean `SIGTERM`.

Read in the same pass and reported as unfixed.  All three were dealt with in the
follow-up, and one of them turned out not to be a race at all:

- **`LockUmountSteal()` — fixed in `51e01e25d`.**  It returned a `DatabasePtr`
  whose destructor ran after its `ScopeDatabaseLock` was released, so the last
  `delete` of the stolen tree happened unlocked.  The method is gone; `Unmount()`
  (`SimpleDatabasePlugin.cxx:670-688`) closes and `reset()`s `mounted_database`
  while it still holds the lock, which is where that tree was always meant to die.
- **`TouchAccess()` — fixed in `8357e91b9`.**  It called
  `CoarseTimerEvent::Schedule()` from whichever client thread last touched the
  database, which `CoarseTimerEvent.hxx` forbids in its own header («all methods
  must be called from the thread that runs the #EventLoop»), and it is also why the
  deadline was not recomputed while the loop slept.  It now schedules an
  `InjectEvent` (`SimpleDatabasePlugin.hxx:148-153`) and `OnTouchAccess()` (`:159`)
  re-arms the timer on the loop that owns it, re-checking `updating` because an
  update may have started while the injection was in flight.
- **`Directory::~Directory()` — not a race, and saying so is part of the result.**
  It does destroy `mounted_database` outside db_mutex, and
  `db/update/Service.cxx:68,191` do lock around the very same `LookupDirectory`,
  which is what made this read as a gap.  But when that destructor runs the
  instance is unreachable: the `Directory` mounting it is itself being destroyed,
  and `Close()` asserts `borrowed_song_count == 0`.  A client crossing a mount
  point stands in the mounted tree **under** db_mutex — `Directory::Walk()` drops
  the lock only because the mounted `SimpleDatabase::Visit()` acquires it again,
  and `WalkMount()` (`Mount.cxx:51-88`) locks nothing at all.  What does read the
  tree outside the lock is the caller: `db/update/Service.cxx:72,83` and `:195,199`
  dereference `lr.directory` / `mounted_database` after their lock block.  That is
  unreachable while `CancelMount()` joins the update thread, it is recorded under
  «Still open», and it is precisely the contract `db/DatabaseLock.hxx` states in
  words: «Obtain the global database lock.  This is needed before dereferencing a
  #song or #directory.»

### V7. A failed lazy load freed the tree out from under the update thread — **fixed**

The V2/V3 fallback inside `LoadIfNeeded()` — log, replace the tree with an empty
one, mark it loaded — freed `root` with no lock at all. Unlike V6, this one is not
an argument from thread topology: `build/loadfailrace.sh` makes ASAN abort on the
pre-fix binary, and `b0b502f61` is the fix.

Why the four earlier ASAN attempts missed it: `lazyloadcheck.sh` writes the cache
file in its first phase and `unloadrace3.sh` has the db file on disk before its
race loop, so in both the load *succeeds* and the catch never executes. The crash
needs the load to throw, and the way to make it throw is not to corrupt the file —
it is to not have it yet. mpd schedules its own initial update at startup, so
`low_memory "1"`, no db file, and a client issuing `stats`/`listall` while that
update populates the tree is a state any first launch can reach:

    exception: Failed to load database: Failed to open "/tmp/unload3.db": No such file or directory
    update: added a024/b06/s04867.wav

`Load()` throws in `AutoGunzipFileLineReader`'s `open()`, before `directory_load()`
ever runs, so the tree the catch then discards is entirely the update thread's own
work.  On the pre-fix binary (12000 generated files, 40 client requests, SIGABRT,
exit 134, 1322 tracks added before the crash):

    ==450117==ERROR: AddressSanitizer: heap-use-after-free on address 0x7cdfee2161c8
    READ of size 8 at 0x7cdfee2161c8 thread T3
    #2 Directory::AddSong           src/db/plugins/simple/Directory.cxx:188
    #3 UpdateWalk::UpdateSongFile2  src/db/update/UpdateSong.cxx:72
    SUMMARY: AddressSanitizer: heap-use-after-free src/util/IntrusiveList.hxx:600 in IntrusiveList<Song, ...>::insert(...)

    freed by thread T0 here:
    #4  Directory::~Directory()            src/db/plugins/simple/Directory.cxx:52
    #9  SimpleDatabase::LoadIfNeeded() const src/db/plugins/simple/SimpleDatabasePlugin.cxx:257
    #10 SimpleDatabase::Visit() const      src/db/plugins/simple/SimpleDatabasePlugin.cxx:407
    #12 handle_listall()                   src/command/DatabaseCommands.cxx:286

The reader held the lock, the freer did not.  Two changes were needed:

- The teardown takes `db_mutex`.  It can not be hoisted to cover the whole load:
  `db_load_internal()` takes that lock itself for the whole of `directory_load()`
  (`DatabaseSave.cxx:123`) and `db_lock()` asserts `!holding_db_lock()`, so an
  outer `ScopeDatabaseLock` is an assertion in a debug build and a self-deadlock in
  a release one.  By the time the catch runs, unwinding has destroyed that scope,
  so taking the lock here does not nest.
- The lock alone is still insufficient.  `UpdateWalk` holds `Directory &` across
  the intervals where it drops db_mutex itself (`Walk.cxx:135,239,414,436,551`) and
  would go on writing into memory freed under its hands.  The teardown is gated on
  `!updating`, the same guard `OnIdleUnload()` uses — which is also the common case
  in this particular failure, because what throws here is a file the update is
  still about to create.

`load_mutex` — the obvious first instinct, keeping two threads out of
`LoadIfNeeded()` — was implemented, measured, and deleted.  Nothing else calls the
method: client commands are read by `ClientListener` on `instance.event_loop`
(`Partition.cxx:38`), the one command class that runs on its own thread
(`chromaprint`, `FingerprintCommands.cxx:31`) carries a URI and never enters the
tree, the update thread enters through `GetRoot()` (`db/update/Service.cxx:116`),
and the idle unload timer is a `CoarseTimerEvent` on that same loop.  32
simultaneous clients against a cold 12000-entry database over 10 unload/reload
cycles produced exactly one load per cycle.  The topology is now written down at
`loaded` and `LoadIfNeeded()` rather than paid for with a mutex that never blocks.

After the fix the same run reports the same `Failed to load database` — the window
still fires, which is the point — but the server answers all 40 requests,
`Songs: 12000`, the db file is written (38275 bytes), no sanitizer report, exit 0.
Regressions on the fixed binary: `build/unloadrace3.sh` 12000 files / 25
iterations → 13 unload events, no report, exit 0; `build/lazyloadcheck.sh` → 6
loads / 5 unloads over 6 cycles, 0 load errors, `DONE OK`.  What is *not* claimed:
`loadfailrace.sh` has not been run against a build of the exact pre-fix commit
after the comment-only rewording, i.e. the negative control used
`/tmp/mpd-prefix-asan` produced by `build/prefixcontrol.sh` (source of this commit
with the fix reverted), and the mount/unmount paths are untouched by this test.

### V8. `Open()` left a dangling root when `Check()` threw — **fixed**

The non-`low_memory` branch of `Open()` did this on a db file it could not read:

    delete root;
    Check();
    root = Directory::NewRoot();

and `Check()` throws exactly when the file is missing and its parent directory is
unstatable — `PathExists(path)` false, `FileInfo(dirPath)` throws,
`std::throw_with_nested(std::runtime_error("On parent directory of db file"))`
(`SimpleDatabasePlugin.cxx:102-120`).  That is the ordinary configuration
accident: the directory for the db file was deleted or is not mounted.  The
instance was then left with a freed `root`.

Not benign, because `Open()` runs on an instance the caller already owns:
`Main.cxx:195` calls `db->Open()` and only `:200` publishes
`instance.database = std::move(db)`, `DatabasePtr` is `std::unique_ptr<Database>`
(`db/Ptr.hxx:12`), and `Database` has a virtual destructor — so the throw destroys
the instance, `~SimpleDatabase` does `delete root` a second time, and the first
operation on that tree reads freed memory.  `cadde02bd` moves `Check()` ahead of
the `delete`; `Check()` only stats the file system, so nothing else in the branch
moves.

Evidence, same harness (`build/lazyloadcheck.sh`, phase 3 points the config at a
directory deleted just before launch), pre-fix binary:

    ==447839==ERROR: AddressSanitizer: heap-use-after-free on address 0x7cdfee1e0288
    SUMMARY: AddressSanitizer: heap-use-after-free src/db/plugins/simple/Directory.cxx:41 in Directory::~Directory()

with the first delete visible in the freed-by stack —
`SimpleDatabase::Open() … SimpleDatabasePlugin.cxx:203` ←
`glue_db_init_and_load src/Main.cxx:195` ← `InitDatabaseAndStorage :218`.
`Directory.cxx:41` is `if (mounted_database != nullptr)`, the destructor's first
read of the object it is already halfway through destroying.  Reproduced twice
(PIDs 447839 and 448874).  After the fix: exit 1, `Failed to open database plugin`
/ `On parent directory of db file` / `Failed to access /tmp/lazy-cache`, no
reports.  No db_mutex here, unlike V7, and for a reason rather than by omission:
at this moment nobody else can reach the instance — `Main.cxx` publishes it after
`Open()` returns, and `Mount()` mounts only an already-open database.

### Things investigated and deliberately left alone

- **`Unload()` freeing the tree without the database lock** used to be listed
  here as a bare observation, backed by two ASAN attempts that came up empty —
  `build/unloadrace.sh` (52727 `listall` lines against one unload) and
  `build/unloadrace2.sh` (a stalled client drained of 6401558 bytes across an
  unload, `reading DB` ×1 and `unloaded database` ×1 in the log, clean exit, no
  report).  The condition this bullet imposed — a real reproducer, or a decision
  about what `db_mutex` actually protects — is now met through the second option:
  V6 has the thread topology that makes `updating` insufficient and `1da757d48` is
  the change.  The two empty runs remain valid for what they were: they were
  aimed at the wrong window, not at a benign one.
- **Harness bugs that looked like MPD bugs.**  Four of them, each of which
  produced a defect report that was not about MPD:
  * `mpc` 0.35 has no `lsinfo` subcommand (`unknown command "lsinfo"`) and
    rejects positional ranges (`mpc playlist 0 200` →
    `usage: mpc playlist [<playlist>]`) and bare patterns (`mpc find "*"` →
    `too few arguments for "find"`), so those probes reported failures that
    never reached the server — one of them was briefly filed here as a
    `Visit()`-vs-`GetStats()` asymmetry.  Speaking the protocol instead
    (`printf 'lsinfo ""\nclose\n' | nc -U …`) returns `OK` on a
    corrupt-database instance in both modes.
  * a dead MPD leaves its unix socket file behind, so `[[ -S $sock ]]` is not a
    liveness test: `build/dbfix.sh` "restarted" MPD against the stale path and
    got `Connection refused`, which read as the restart failing to open the
    rebuilt database.
  * `PID 1` here is `ts-exec`, which never reaps, so every MPD whose parent
    shell exited stays in the table as a zombie for the rest of the container's
    life, and a `pgrep | while` pipeline exits 0 whenever `pgrep` matched
    anything, zombies included — so testing its *status* instead of its output
    reported "still alive" forever.
  * that last one is what produced the "shutdown takes two minutes" scare.
    `pgrep` lists ascending, so the helper's "first live mpd" was the *lowest*
    pid — an instance left running by an earlier run, holding the same socket
    path.  The signal and every measurement went to that process, and the log
    line that seemed to be its last (`Failed to open tag cache …`, which the
    current config does not even enable) belonged to whoever wrote there last of
    several instances sharing `asan.log`.
  Everything in `build/asan.sh` now keys on the pid it spawned, and it refuses
  to start when another instance is still alive.  Re-measured on the 2500/2750
  lazy queue with `low_memory` + `idle_unload_timeout`: **`TERM -> exit took
  1s`, exit code 0**, teardown included.  A separate run that loaded 52726
  songs first shut down in under 10 s.  There is no slow shutdown.
  (This is worth spelling out because the obvious alternative explanation —
  that the harness had signalled a parent which had forked away — does not
  apply here: MPD does not fork at all anymore.  Upstream's `b608dc2f7`
  ("Now that MPD does not fork anymore…") deleted the rest of
  `src/unix/Daemon.cxx`, there is no `foreground` setting and no
  `--no-daemon` option left, and `doc/user.rst` says plain `mpd` starts in the
  foreground.  So the pid a harness spawns *is* the server.)

Bugs found later, while chasing the lazy-loading defects (V7, V8); several of
these had already invalidated an earlier test without leaving a trace:

- **The parent directory of the db file has to exist.**  The first lazy-load
  repro pointed `cache_directory` at a directory the script never created, and
  `Open()` rejected the whole plugin for that reason alone.  It invalidated
  several tests before it was noticed — and it is precisely that condition
  which reproduces V8, so the missing `mkdir -p` is what found the defect.
- **`stats` does not load the database.**  It answers from the cached
  #DatabaseStats.  A burst of `stats` that was meant to force a cold load
  measured nothing: the counters reported "0 reads" for a server that was
  running quite happily.  `listall` walks the tree and does load, so a load
  test has to state which command drives it.
- **`foreground` is not a configuration parameter** — passing it makes mpd exit
  on an unknown parameter, which a harness reads as "the server died".  And mpd
  must be started with `--stderr`: without it there is no log file at all, so
  every log-based counter in the harness silently reads zero.
- **`wait` with no arguments waits for the server**, not for the clients it was
  meant to join, so the liveness check ran before the burst and always passed.
- **Nothing outside `nix develop` is on `PATH` here** — `python3`, `nm`, `cmake`
  and `ctest` among them.  A failed `nm` prints one line ("command not found"),
  which a following `grep -c` turns into a convincing `0 matches`.  `strings`
  exists in neither this shell nor the dev shell; `nm -C` is the replacement.
- **`pkill -x mpd-loadfail-bin` matched nothing, ever** — Linux `comm` truncates
  to 15 characters, so the process is `mpd-loadfail-bi`.  Dead copies of the
  binary piled up and answered the test's own port; `pkill -f "<full path>"` is
  the form that works.
- **An `ON` in `CMakeCache.txt` does not mean the code is in the binary.**
  Several local caches have `ENABLE_SMBCLIENT=ON`, yet
  `find build-asan -name '*Smbclient*'` yields no objects and `nm` over
  `build-asan/src/mpd` contains no smbclient symbol at all — only
  `local_storage_plugin` and `udisks_storage_plugin` are linked.  The `smb://`
  URI strings come from the *input* and *neighbor* plugins
  (`SmbclientInputPlugin.cxx:132`, `SmbclientNeighborPlugin.cxx:111,126`), not
  from storage.  Likewise `build/build.ninja` mentions `asound` 21 times and all
  21 are CMakeLists paths and install rules: that build never links ALSA.
  Recorded rather than reasoned away, because the shape is exactly V5's.

---

## Critical Issues

### C1. Raw `new[]` / `delete[]` Without RAII in Decoder Hot Path

**File:** `src/decoder/plugins/MadDecoderPlugin.cxx:190-191`  
**Severity:** High — potential memory leak on exception, use-after-free risk

```cpp
frame_offsets = new long[max_frames];
times = new mad_timer_t[max_frames];
```

These two raw arrays are allocated with `new[]` and freed in the destructor with `delete[]`. If an exception is thrown between the two allocations, or during subsequent initialization, the first allocation leaks. Should use `std::vector<long>` / `AllocatedArray<long>` for exception safety and RAII.

### C2. Raw `new[]` in ShineEncoder (Encoder Hot Path)

**File:** `src/encoder/plugins/ShineEncoderPlugin.cxx:40`  
**Severity:** High — leak on construction failure

```cpp
stereo{new int16_t[frame_size], new int16_t[frame_size]}
```

Two raw C arrays. If the second `new[]` throws, the first leaks. Manually `delete[]`d in destructor. Should use `std::vector<std::array<int16_t, 2>>` or `AllocatedArray`.

### C3. Raw `new[]` in PcmNormalizer

**File:** `src/pcm/Normalizer.hxx:31`  
**Severity:** High — unnecessary manual memory management

```cpp
int *const peaks = new int[history]{};
```

With `delete[] peaks` in destructor. Trivial to replace with `std::vector<int>`.

### C4. Raw `new[]` Arrays in Tag System

**Files:** `src/tag/Tag.cxx:42`, `src/tag/Builder.cxx:125`  
**Severity:** Medium — potential leak if copy constructor throws

```cpp
items = new TagItem *[num_items];   // Tag.cxx
tag.items = new TagItem *[n_items]; // Builder.cxx
```

Manually managed pointer arrays. Should be `std::vector<TagItem*>`.

### C5. Raw `new[]` in IcyMetaDataParser

**File:** `src/tag/IcyMetaDataParser.cxx:186`  
**Severity:** Medium

```cpp
meta_data = new char[meta_size + 1];
```

Manually `delete[]`d. Could be `std::string` or `AllocatedArray<char>`.

### C6. Raw `new[]` in Queue / IdTable (Core Data Structures)

**Files:** `src/queue/Queue.cxx:12-13`, `src/queue/IdTable.hxx:34`  
**Severity:** Medium

```cpp
items(new Item[max_length]),       // Queue
order(new unsigned[max_length]),   // Queue
int *const data = new int[size];   // IdTable
```

While these use RAII at class level, internal manual array management is risky for future maintenance. Consider `std::span` + `AllocatedArray`.

### C7. FfmpegIo — Potential Buffer Leak on avio_alloc_context Failure

**File:** `src/decoder/plugins/FfmpegIo.cxx:89-97`  
**Severity:** High — documented by developer comment

```cpp
auto buffer = (unsigned char *)av_malloc(BUFFER_SIZE);
if (buffer == nullptr)
    return false;

io = avio_alloc_context(buffer, BUFFER_SIZE, false, this, ...);
/* If avio_alloc_context() fails, who frees the buffer?
   The libavformat API documentation does not specify this... */
return io != nullptr;  // If false → buffer leaked!
```

When `avio_alloc_context()` returns nullptr, the pre-allocated buffer is never freed. Workaround needed (e.g., wrap buffer in RAII guard that frees it unless adopted by AVIOContext).

### C8. Encoder Plugin API — Raw `PreparedEncoder*` at Boundary

**File:** `src/encoder/EncoderPlugin.hxx:16`, `src/encoder/Configured.cxx:36`  
**Severity:** Medium — unsafe API pattern

```cpp
PreparedEncoder *(*init)(const ConfigBlock &block);
PreparedEncoder *CreateConfiguredEncoder(...);
```

All 16 encoder plugin `init` functions return raw `new`-allocated pointers. Callers immediately wrap in `unique_ptr` but the API itself doesn't enforce ownership transfer. Should return `std::unique_ptr<PreparedEncoder>`.

**Fixed** in `a2b996c9d` — the whole boundary (`EncoderPlugin::init`,
`CreateConfiguredEncoder`, `PreparedEncoder::Open`) now moves
`std::unique_ptr`, and no `return new` is left in `src/encoder/`.
The sentence this paragraph used to close with — that
`src/output/plugins/ShineOutputPlugin.cxx` was left alone because it is
registered in no `CMakeLists.txt` — described a file that does not exist; see the
correction under «V1».  Nothing was skipped in the migration.

**Output half done in `4a0fc25f3`.** The same pattern on the output side:
`AudioOutputPlugin::init` and `ao_plugin_init()` returned a bare `AudioOutput *`
with 26 factories doing `return new X(…)`, and four plugins (null, fifo, httpd,
snapcast) hand-rolled `timer = new Timer(…)` / `delete timer`. The boundary is
`std::unique_ptr<AudioOutput>` now — `output/OutputPlugin.hxx:41,62`. Two
findings shaped how the migration had to be written:

- The output classes inherit `AudioOutput` **privately** (`class NullOutput
  final : AudioOutput`), so `std::unique_ptr<X>` is *not* convertible to
  `std::unique_ptr<AudioOutput>`: the conversion exists only inside the single
  expression that also performs `X* → AudioOutput*`. Each factory therefore
  builds the base type directly — `std::move` of a derived `unique_ptr` fails
  with `could not convert «p» from «unique_ptr<D>» to «unique_ptr<Base>»`.
- The raw `Timer *` had been hiding a const violation. `Delay()` is `const`
  because `AudioOutput` declares it that way, yet it called `timer->Reset()` —
  legal through a raw pointer, rejected as `passing 'const Timer' as 'this'
  argument discards qualifiers` through a smart one. httpd and snapcast now mark
  the member `mutable` (with a comment saying why); null and fifo do the same
  work from their non-const branch.

That commit is compiled in 11 of the 26 plugins — the ones enabled in these
trees. `oss`, `openal` and `sndio` were additionally syntax-checked against the
store headers; `ao`, `tinyalsa`, `osx`, `solaris`, `winmm`, `wasapi` and `sles`
cannot be built here at all (no libao, tinyalsa, CoreAudio, Windows or Android
SDK in the dev shell) and were verified by reading only.

---

## Performance Issues

### P1. Extensive `std::list` Usage (Cache-Unfriendly)

**Files with std::list:**
- `src/output/plugins/httpd/HttpdClient.hxx:44` — `std::queue<PagePtr, std::list<PagePtr>>`
- `src/output/plugins/httpd/HttpdInternal.hxx:98` — same pattern
- `src/output/plugins/snapcast/Chunk.hxx:30` — `std::queue<SnapcastChunkPtr, std::list<...>>`
- `src/event/ServerSocket.hxx:25` — `std::list<OneServerSocket>`
- `src/db/PlaylistVector.hxx:12` — inherits `std::list<PlaylistInfo>`
- `src/song/AndSongFilter.hxx:15` — `std::list<ISongFilterPtr>`
- `src/sticker/Database.cxx:458` — `std::list<StickerTypeUriPair>`
- `src/db/update/InotifyQueue.hxx:17`, `Queue.hxx:43`

**Impact:** `std::list` allocates heap nodes per-element, destroys data locality, and is never the right choice for performance-sensitive paths. Especially problematic in the HTTP output (audio streaming path — every pushed page causes a malloc).

**Recommendation:** Replace most `std::list` with `std::vector`, `IntrusiveList`, or `boost::container::stable_vector` where iterator stability is required. The httpd output queue could use a ring buffer or `std::deque`.

### P2. `std::set` vs `std::unordered_set` for Plugin Registries

**Files with ordered set (looked up on every decode):**
- `src/decoder/DecoderPlugin.hxx:43,48` — suffixes & protocols are `std::set<std::string>`
- `src/decoder/plugins/FfmpegDecoderPlugin.cxx:805` — `ffmpeg_suffixes_cache`
- `src/decoder/plugins/VgmstreamDecoderPlugin.cxx:327` — suffixes
- `src/input/InputPlugin.hxx:55` — protocols
- `src/input/plugins/CurlInputPlugin.cxx:630` — protocols
- `src/input/plugins/FfmpegInputPlugin.cxx:85` — protocols

**Impact:** These sets are built once (at startup) and looked up on every file open. `std::set` is a balanced tree with O(log n) lookup; `std::unordered_set` is O(1) average. For typical plugin counts (5-30), the difference is small but measurable in the file-open hot path.

### P3. `std::map` Where `std::unordered_map` Would Suffice

- `src/Permission.cxx:42` — `permission_passwords`
- `src/db/Count.cxx:27` — `TagCountMap`
- `src/neighbor/plugins/UdisksNeighborPlugin.cxx:71-73`
- `src/storage/CompositeStorage.hxx:35`

### P4. Unnecessary `std::string` Temporaries in Decoder Hot Path

**File:** `src/decoder/Thread.cxx:95`
```cpp
plugin.UriDecode(bridge, std::string{uri}.c_str());
```
Creates a temporary `std::string` from `std::string_view` just to get a `const char*` for a legacy C API. Minor but repeated.

**File:** `src/decoder/Thread.cxx:288`
```cpp
std::string(gain).c_str()
```
Same pattern.

**File:** `src/filter/LoadChain.cxx:25`
```cpp
autoconvert_filter_new(factory.MakeFilter(std::string(template_name).c_str()))
```
Explicit copy for null-termination. If `MakeFilter` accepted `std::string_view`, the copy would be unnecessary.

### P5. Event Loop Mutex Contention (High Core Count)

**File:** `src/event/Loop.hxx:55`  
The `EventLoop` holds a single `Mutex mutex` protecting the `inject` list. On systems with many clients/partitions, `InjectEvent` operations contend on this single lock. On multi-socket / high-core-count systems, this may show up as lock contention.

### P6. `RemoteTagCache` Unbounded Growth

**File:** `src/RemoteTagCache.cxx:92`  
```cpp
while (map.size() > MAX_SIZE && !idle_list.empty()) { ... }
```
`MAX_SIZE` is 256. While there is an eviction policy, the cache can hold up to 256 items × (URI + tag) potentially consuming tens of megabytes with large libraries. No limit on individual item size.

### P7. AudioFormat::ToString Uses `sprintf` (Not Performance-Critical But Non-Ideal)

**File:** `src/pcm/AudioFormat.cxx:39-53`  
```cpp
p += sprintf(p, "dsd%u:", af.sample_rate * 8 / 44100);
```
Safe because `StringBuffer<24>` bounds the output, but `fmt::format_to` or `std::to_chars` would be more idiomatic C++17.

### P8. `MusicPipe` Mutex Locking on Every `Peek()` / `GetSize()`

**File:** `src/MusicPipe.hxx:64,88`  
Every call to `Peek()` and `GetSize()` takes a `lock_guard`. The player thread calls these frequently. Consider using `std::atomic<unsigned>` for `size` and making `Peek()` lock-free with an atomic head pointer.

### P9. Filter Chain — Two Allocations per Filter Append

**File:** `src/filter/LoadChain.cxx:25`, `src/filter/plugins/AutoConvertFilterPlugin.cxx:53`  
Each filter in the chain creates a wrapper unique_ptr allocation on top of the actual filter. With deep chains (common for complex audio setups), allocation overhead adds up.

### P10. `PlaylistVector` Inherits `std::list`

**File:** `src/db/PlaylistVector.hxx:12`  
Inherits from std::list publicly, exposing all list methods. Could be `std::vector` (lookups are by position, O(1) indexing would help).

### P11. `AndSongFilter::items` Uses `std::list`

**File:** `src/song/AndSongFilter.hxx:15`  
Filter evaluation is in the song-matching hot path. `std::list` iteration is cache-hostile.

### P12. No `thread_local` Usage Anywhere

Zero occurrences of `thread_local` or `__thread` in the codebase. Some decoder plugins (e.g., FfmpegDecoderPlugin with static suffix caches) could benefit from thread-local storage to avoid static initialization order issues.

---

## Code Quality Issues

### Q1. C-Style Casts in FFmpeg Interop

**File:** `src/decoder/plugins/FfmpegIo.cxx:74-82`
```cpp
AvioStream &stream = *(AvioStream *)opaque;
```
Should use `static_cast<AvioStream*>(opaque)` for well-defined pointer conversion.

**File:** `src/decoder/plugins/AudiofileDecoderPlugin.cxx:117`
```cpp
auto vf = (AFvirtualfile *)malloc(sizeof(AFvirtualfile));
```
C-style cast + malloc.

### Q2. `Normalizer.hxx` — Manual delete in Header

**File:** `src/pcm/Normalizer.hxx:37`
```cpp
~PcmNormalizer() noexcept { delete[] peaks; }
```
Destructor in header with raw delete. One maintenance change away from a leak (if someone adds a second raw pointer field).

### Q3. Multiple `#include <string.h>` Instead of C++ Headers

Several files use `#include <string.h>` (C header) instead of `#include <cstring>` (C++ wrapper). While functionally equivalent on most implementations, it's non-standard C++.

**Files found in:** FfmpegDecoderPlugin, FfmpegIo, various decoder plugins.

### Q4. Encoder `init` Functions Return Raw `new` Pointers

All 16 encoder plugin `init` functions (FlacEncoderPlugin.cxx:110, LameEncoderPlugin.cxx:92, OpusEncoderPlugin.cxx:135, etc.) return `return new PreparedXxxEncoder(block)`. The API signature accepts this as `PreparedEncoder *`, but the contract expects the caller to wrap in `unique_ptr`. Returning `unique_ptr` from the factory would be safer.

### Q5. `procfs` / Process File Probing in KernelVersion

**File:** `src/system/KernelVersion.cxx:19`
```cpp
switch (sscanf(u.release, "%u.%u.%u", &major, &minor, &patch)) {
```
Uses `sscanf` on Linux version string. While functional, `std::from_chars` or C++ parsing would be more rigorous.

### Q6. `StringAPI.hxx:100` — `strcpy` Wrapper — **fixed**

```cpp
strcpy(dest, src);
```
Wraps raw `strcpy` without size checking. Only used internally by `StringCopy`, but the risk of buffer overflow exists at every call site.

Re-checked while fixing: the framing above is too alarming. `UnsafeCopyString`
had **no** callers left anywhere in the tree once the code moved to
`std::string`/`AllocatedString` — only `UnsafeCopyStringP` called it, on the
Windows branch, and nothing called those two. So it was dead code, not a live
overflow hazard. Both were deleted in `189b2195a`, which changed nothing else
(the point of holding them back), and `grep -rn strcpy src/` is now empty. The
`wchar_t` twins in `util/WStringAPI.hxx` are still there behind `#ifdef
_UNICODE`, which this build never defines and which can only be checked under
MSVC.

### Q7. Global Static Caches in `FfmpegDecoderPlugin`

**File:** `src/decoder/plugins/FfmpegDecoderPlugin.cxx:805-807`
```cpp
static std::set<std::string, std::less<>> ffmpeg_suffixes_cache = {};
static std::set<std::string, std::less<>> ffmpeg_protocols_cache;
```
Static global constructors at namespace scope. These introduce static initialization order fiasco risk if accessed from other static initializers. Could be `static local` inside the function (lazy init) or `thread_local`.

### Q8. `DirectoryReader.hxx` — Raw `new[]` for Path Buffer

**File:** `src/fs/DirectoryReader.hxx:28`
```cpp
path = new PathTraitsFS::value_type[l + 3];
```
Manually allocated directory path buffer. Potential leak if construction throws after allocation.

### Q9. `OpusEncoderPlugin.cxx:334` — Raw `new[]`

```cpp
auto *comments = new unsigned char[comments_size];
```
Manually freed with `delete[] comments` at :378. Should use `std::vector<unsigned char>`.

### Q10. `BuildInstructions` / Comment Quality

Some plugin files lack adequate comments about thread safety contracts and error handling paths (e.g., which methods assume mutex is held). `DecoderPlugin.hxx`'s virtual method contracts are under-documented.

### Q11. `CompositeStorage` — Iterator-based traversal pattern

**File:** `src/storage/CompositeStorage.cxx:25-26`
```cpp
std::set<std::string, std::less<>> names;
std::set<std::string, std::less<>>::const_iterator current, next;
```
Maintains iterators across function calls (stored as member). This is fragile — any modification to the set invalidates the iterators.

---

## Recommendations

> **Status as of 2026-12-06 — all three priorities closed out.** Priority 1 is
> done in full (`3fd858d7f`), plus the four `new[]` sites the audit missed
> (`72b9f8613`); no raw `new[]` allocation is left in `src/`. Priority 2:
> P2/P8/P11 done in `204812abe`; P1 done for the audio path in `0095b1fce`;
> P3/P4/P9 declined — see «Declined / not applied» above; P5/P6/P12 left open,
> each of them needing a design decision (event-loop lock granularity, a
> per-item size cap in the remote tag cache, a concrete reason to want
> thread-local state) rather than a mechanical sweep. Priority 3: C8/Q4 done in
> `a2b996c9d`, Q1/Q3/Q5 in `2b4549214`, Q7 in `204812abe`; Q6 turned out to be
> dead code and was deleted in `189b2195a`; the output half of C8 — 26 plugin
> factories and four hand-rolled `Timer` members — landed in `4a0fc25f3`. That
> leaves Q10/Q11 open. The effort column below is the original estimate and
> was not revisited — per-item state and the evidence for it live in
> «Current Status» at the top of this file.

### Priority 1 (Fix Now — UB / Leak Risk)

| ID | Action | Est. Effort |
|----|--------|-------------|
| C1 | Replace `new[]`/`delete[]` in `MadDecoderPlugin` with `std::vector<long>` / `AllocatedArray` | 2h |
| C2 | Replace raw arrays in `ShineEncoder` with `AllocatedArray` or `std::vector` | 1h |
| C7 | Fix buffer leak in `FfmpegIo::Open()` with RAII wrapper for av_malloc'ed buffer | 1h |
| C3 | Replace `Normalizer` raw array with `std::vector<int>` | 0.5h |
| C4 | Replace `Tag`/`Builder` raw pointer arrays with `std::vector<TagItem*>` | 2h |

### Priority 2 (Performance — Measurable Impact)

| ID | Action | Est. Effort |
|----|--------|-------------|
| P1 | Replace `std::list` in audio streaming path (httpd, snapcast) with ring buffer / `std::deque` | 4h |
| P2 | Change plugin registry sets to `std::unordered_set` | 1h |
| P8 | Make `MusicPipe::size` atomic; reduce lock scope | 2h |
| P11 | Replace `std::list` in `AndSongFilter` with `std::vector` | 0.5h |

### Priority 3 (Code Quality — Best Practices)

| ID | Action | Est. Effort |
|----|--------|-------------|
| C8 | Change encoder plugin API to return `std::unique_ptr<PreparedEncoder>` | 2h |
| Q1 | Replace C-style casts with `static_cast` | 1h |
| Q7 | Convert static globals in `FfmpegDecoderPlugin` to function-local statics | 0.5h |
| P4 | Accept `std::string_view` in `MakeFilter` to avoid temporary copies | 1h |
| Q6 | Replace `strcpy` wrapper with `strncpy` or remove (use `std::string`) | 0.5h |

---

## Files Audited

| Subsystem | Files |
|-----------|-------|
| **decoder/** | Bridge.cxx/hxx, Thread.cxx, Control.cxx/hxx, DecoderPlugin.cxx/hxx, Client.hxx, plugins/FfmpegDecoderPlugin.cxx, plugins/FfmpegIo.cxx, plugins/MadDecoderPlugin.cxx, plugins/Flac*Decoder*.*, plugins/OpusDecoderPlugin.cxx, plugins/VgmstreamDecoderPlugin.cxx, plugins/Mpg123DecoderPlugin.cxx |
| **output/** | Filtered.cxx/hxx, Interface.hxx, Control.cxx/hxx, MultipleOutputs.hxx, Init.cxx, plugins/httpd/*, plugins/snapcast/*, plugins/PulseOutputPlugin.cxx, plugins/ShoutOutputPlugin.cxx, plugins/RecorderOutputPlugin.cxx |
| **player/** | Thread.cxx |
| **pcm/** | AudioFormat.cxx, Normalizer.hxx, Convert.cxx/hxx, Volume.cxx, Dither.cxx, MixRampGlue.cxx |
| **event/** | Loop.cxx/hxx, SocketEvent.hxx, ServerSocket.hxx/cxx, TimerWheel.cxx, PollBackend.cxx |
| **filter/** | Observer.cxx, LoadChain.cxx, Factory.cxx, Prepared.hxx, plugins/AutoConvertFilterPlugin.*, plugins/ConvertFilterPlugin.* |
| **input/** | plugins/CurlInputPlugin.cxx, plugins/FfmpegInputPlugin.cxx, cache/Manager.cxx, BufferingInputStream.cxx, AsyncInputStream.cxx |
| **encoder/** | EncoderPlugin.hxx, Configured.cxx, plugins/ShineEncoderPlugin.cxx, plugins/OpusEncoderPlugin.cxx, plugins/FlacEncoderPlugin.cxx |
| **tag/** | Tag.cxx, Builder.cxx, IcyMetaDataParser.cxx |
| **queue/** | Queue.cxx, IdTable.hxx |
| **net/** | FormatAddress.cxx, IPv4Address.cxx, IPv6Address.cxx, Resolver.cxx, SocketError.cxx |
| **util/** | DynamicFifoBuffer.hxx, SliceBuffer.hxx, AllocatedArray.hxx, AllocatedString.hxx, DisposablePointer.hxx |
| **song/** | Filter.cxx, OptimizeFilter.cxx, AndSongFilter.hxx |
| **other** | RemoteTagCache.cxx, Permission.cxx, MusicPipe.hxx, MusicChunk.hxx, fs/DirectoryReader.hxx, system/KernelVersion.cxx, lib/avahi/Publisher.cxx |

---

## Memory Analysis (Added 2026-12-05)

> **⚠️ Superseded 2026-12-06.** The numbers in "Problem" and "Root Cause"
> below are projections that were never measured and did not survive
> measurement: RSS at idle was 41.8 MiB (not 200-300 MB), and the gap was not
> malloc fragmentation but lifecycle — the database and the queue kept
> everything loaded forever. See "Measured impact" at the end of this section.
> Kept verbatim as the record of what was assumed at the time.

### Problem
With 65,000 tracks in the database and playlist, MPD consumes 200-300 MB RSS.
The theoretical minimum for the data structures is ~37 MB:
- Song structs: 144 bytes × 65k = 9.4 MB
- Tag items arrays: 80 bytes × 65k = 5.2 MB (DB) + 5.2 MB (queue)
- Tag pool unique strings: ~100k × 44 bytes = 4.4 MB
- Queue arrays: 3 MB
- DetachedSong objects: 128 bytes × 65k = 8.3 MB
- Filename strings: ~3 MB

### Root Cause
The 163-263 MB gap is primarily due to **glibc malloc fragmentation**:
1. **100K+ individual mallocs** for TagPool items (one per unique tag string)
2. **130K Tag items arrays** (one per Song + one per DetachedSong in queue)
3. **Per-allocation metadata overhead**: ~16 bytes per allocation
4. **Thread arena bloat**: glibc creates separate arenas per thread, each holding 64 MB+
5. **Memory not returned to OS**: glibc doesn't release freed pages

### Fixes Applied

#### 1. Shared Tag Items Array (`src/tag/Items.hxx`)
**Before:** `Tag` stored `std::unique_ptr<TagItem*[]>` — every copy allocated a new
array and incremented N individual refcounts in the tag pool (with mutex lock).
**After:** `Tag` stores `TagItems*` (refcounted flexible array). Copying a Tag
just bumps the array's refcount — no allocation, no pool lock, no per-item ops.

- Eliminates 65k+ items array allocations when loading songs into queue
- Eliminates 650k+ `tag_pool_dup_item()` calls with mutex contention
- Saves ~5 MB (one shared array instead of per-copy duplicates)

#### 2. ~~Arena Allocator for TagPool (`src/tag/Arena.hxx`)~~ — **REVERTED**

**Status: this "fix" never worked and has been deleted** (commit `b68d9d857`).
`TagPoolArena` was not called from anywhere: `src/tag/Pool.cxx` allocated every
item through `std::malloc` (`:75`) and freed it with `std::free` (`:138`), so
the arena was dead code from the day it was added. `src/tag/Arena.hxx` is
gone; `grep -i arena src/tag/` now returns nothing.

The claims below ("eliminates 100K+ individual mallocs", "no per-allocation
metadata overhead", "better cache locality") were **estimates that were never
measured, and the mechanism they describe did not run**. The real tag-side win
is item 1 (shared `TagItems`), which is genuinely wired:
`Directory.cxx:352`, `Builder.cxx:122`, `Tag.hxx:39`.

Actual arenas in the tree live elsewhere and were added later, after
measuring: `src/song/SongArena.{hxx,cxx}` (bump allocator for `DetachedSong`
in 2 MiB mmap blocks) and `src/util/UriPool.{hxx,cxx}` (URI interning over one
`PROT_NONE | MAP_NORESERVE` reservation).

#### 3. `malloc_trim(0)` After DB Load (`SimpleDatabasePlugin.cxx`)
- Returns unused glibc arena pages to the OS

#### 4. Changes made after this report, on measured evidence (2026-12-06)

The "200-300 MB" figure below never reproduced; see "Measured impact". The
work that actually moved RSS targeted the lifetime of memory rather than the
allocator:

- `low_memory` + `idle_unload_timeout` in the `simple` database plugin —
  the DB is read on first access and dropped from memory after N idle seconds
- `lazy_queue` + `max_loaded_songs` — the queue stores URIs and loads
  `DetachedSong` on demand (`Queue::Get()`), capped by `EvictExcess()`
- `Queue::EvictExcess()` evicts from the **end** of the queue and is followed
  by `malloc_trim(0)`, so the freed pages actually leave the process
  (`ff28ba1e3`, `0a7564455`)
- `SongArena` — `DetachedSong` objects come from 2 MiB mmap blocks released
  with `munmap`; ownership lives in `DetachedSong::Destroy()`, so
  `Queue::Item` no longer carries an arena pointer (48 → 40 bytes,
  `98978296e`, `7cb00314e`, `16587b6a2`)
- `UriPool` v2 — one `PROT_NONE | MAP_NORESERVE` reservation grown in 256 KiB
  commits plus a flat open-addressed table, replacing
  `deque<string>` + `unordered_map` (`a4b8655ea`); `Clear()` is one `munmap`
- Directory-level shared tag prefix (`ExtractCommonTagsRecursive`,
  `ebd16f966`)

### Measured impact (replaces "Expected Impact")

Real library — 64230 files, 52727 database entries; `VmRSS` summed from
`/proc/PID/smaps`, no profiler attached; `low_memory` +
`idle_unload_timeout` + `lazy_queue`:

| Point | RSS |
|-------|-----|
| After startup, DB untouched | 7.3 MiB |
| First database access | 45.3 MiB |
| Peak while reading tags of the whole queue | 55.9 MiB |
| **Idle, DB unloaded** | **19.5 MiB** (was 41.8 MiB before this series) |
| After a reload | 19.5 MiB |

Heap in use after unload: 32.7 → 2.6 MiB. Idle segments: 9.8 MiB of anonymous
mmap (the `UriPool` reservation) + 7.0 MiB file-backed + 2.6 MiB heap.

The peak barely moved (57.0 → 55.9 MiB) — expected: the win is that live data
is not held while nothing is happening, not that live data got smaller.
"200-300 MB → ~40-80 MB" and "230K+ mallocs → a dozen arena blocks" were
projections and should not be quoted as results.

Note on measurement: `mallinfo2().hblkhd` is useless here — glibc reserves
~128 MiB of per-thread arena while keeping ~2.5 MiB of it resident.

ASAN run (2500 songs; load, full tag read with eviction, move, shuffle,
random, delete, crop, clear + `UriPool::Clear()`, two unload/reload cycles,
SIGTERM): no sanitizer reports. Not covered by unit tests — `test/` is not in
the build.

### Files Changed
| File | Change |
|------|--------|
| `src/tag/Tag.hxx` | `unique_ptr<TagItem*[]>` → `TagItems*` (refcounted shared array) |
| `src/tag/Tag.cxx` | Updated copy/destroy for shared items |
| `src/tag/Builder.cxx` | Updated Commit() to use `TagItems::Create()` |
| `src/tag/Items.hxx` | **NEW** — refcounted `TagItems` struct with flexible array |
| ~~`src/tag/Arena.hxx`~~ | ~~NEW — bump-pointer arena allocator for tag pool~~ — added in `8ff463c3e`, **deleted as dead code in `b68d9d857`** |
| ~~`src/tag/Pool.cxx`~~ | ~~Use arena for allocations~~ — the arena was never called; `Pool.cxx:75` allocates with `std::malloc` again |
| `src/db/plugins/simple/SimpleDatabasePlugin.cxx` | Added `malloc_trim(0)` after DB load |

### Future Work
- Link with **jemalloc** (`pkgs.jemalloc`) — still open, though the payoff is
  now small: with the database unloaded the heap holds 2.6 MiB
- Replace `std::list` with a ring buffer in the audio output path (httpd,
  snapcast) — **done** in `0095b1fce`; both queues are `std::deque`-backed now
  (`std::queue<PagePtr, std::deque<PagePtr>>`, `SnapcastChunkQueue`), which was
  enough: a ring buffer would have to bound the encoder backlog and drop audio
- Same API migration for the output plugins: `AudioOutputPlugin::create` and
  `OutputPlugin::init` still hand out raw `AudioOutput *` / `Output *` (the
  encoder side got `std::unique_ptr` in `a2b996c9d`)
- Give `SongArena` a free list: 64 surviving objects currently pin a whole
  2 MiB block and keep it from `munmap`
- `ScheduleQueueEviction()` is not called when a command ends in
  `KILL`/`FINISH`/`CLOSE` (`src/client/Read.cxx`), so such a command can leave
  the queue fully loaded
- Make `MusicPipe::size` atomic — **done** in `204812abe`, see Current Status
