# Stage 6: Code Audit Report

**Project:** MPD (Music Player Daemon) v0.26.x  
**Commit:** 90d822c63 (Stage 5: Windows compatibility)  
**Language:** C++17, ~84k lines, ~1644 source files  
**Audit Date:** 2026-12-04  

---

## Summary

Audited 50+ key files across decoder, output, player, PCM, event, filter, input, and utility subsystems. Found **8 critical** (potential UB / leaks), **12 performance** (excess allocations, suboptimal containers, cache-unfriendly patterns), and **11 code-quality** issues (raw pointers at API boundaries, C-style casts, non-idiomatic C++). The codebase is generally well-structured with good use of RAII and modern C++ features (span, intrusive containers, unique_ptr), but several legacy C patterns persist in the decoder hot path, tag system, and queue management.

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

### Q6. `StringAPI.hxx:100` — `strcpy` Wrapper

```cpp
strcpy(dest, src);
```
Wraps raw `strcpy` without size checking. Only used internally by `StringCopy`, but the risk of buffer overflow exists at every call site.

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

## Verification Notes

- All `shared_ptr` usages were cross-checked: `Page` (httpd output) legitimately needs shared ownership; `MusicPipe` is owned by single decoder thread; other `shared_ptr` uses are in plugin infrastructure where shared ownership is justified.
- `dynamic_cast` uses are limited to 7 source files, all in non-performance-critical paths (command dispatching, database type checking).
- The `SliceBuffer` placement-new pattern is safe and well-encapsulated.
- `goto` statements: **none found** — discipline is excellent.
- Thread safety: `Mutex` is either `std::mutex` or Windows `CriticalSection`; `Cond` wraps `std::condition_variable`. Lock ordering appears consistent (decoder mutex → pipe mutex → chunk mutex).
- No `std::async` usage found; threading is via `EventLoop` + `EventThread` (custom thread pool).

---

*Report generated by Stage 6 automated audit. All findings should be verified before acting upon.*
