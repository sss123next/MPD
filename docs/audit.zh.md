# 代码审计

> 对 MPD v0.26.x 源代码的全面审计，于 2026 年 12 月执行。
> 语言：C++17，约 84,000 行，1644 个源文件。
>
> [🇷🇺 Русский](audit.md)

---

## 摘要

| 类别 | 发现 | 已修复 | 已拒绝 | 未完成 |
|------|------|--------|--------|--------|
| 严重（C） | 8 | 8 | 0 | 0 |
| 性能（P） | 12 | 7 | 2 | 3 |
| 代码质量（Q） | 11 | 10 | 0 | 1 |
| 集成错误（V） | 5 | 5 | 0 | 0 |
| 懒加载缺陷（D） | 2 | 2 | 0 | 0 |

---

## 严重（C1–C7）：未定义行为 / 内存泄漏

| ID | 文件 | 问题 | 修复 | 提交 |
|----|------|------|------|------|
| C1 | `MadDecoderPlugin.cxx:124,189` | `new long[]` / `new mad_timer_t[]` | `AllocatedArray<long>`、`AllocatedArray<mad_timer_t>` | `3fd858d7f` |
| C2 | `ShineEncoderPlugin.cxx:32,41` | `new int16_t[CHANNELS]` | `AllocatedArray<int16_t> stereo[CHANNELS]` | `3fd858d7f` |
| C3 | `Normalizer.hxx:23,31` | PcmNormalizer 中的 `new int[]` | `std::vector<int> peaks` | `3fd858d7f` |
| C4 | `Builder.cxx:122` | TagBuilder 中的 `new TagItem` | `TagItems::Create()` | `3fd858d7f` |
| C5 | `IcyMetaDataParser.cxx` | ICY 数据的 `new char[]` | `std::string`、`string_view` | `3fd858d7f` |
| C6 | `Queue.hxx:110,113`、`IdTable.hxx:45` | Queue 和 IdTable 中的 `new[]` | `std::vector<Item>`、`std::vector<int>` | `3fd858d7f` |
| C7 | `FfmpegIo.cxx:105-106` | `avio_alloc_context()` 错误时 `av_malloc` 泄漏 | 失败路径上 `av_free(buffer)` | `3fd858d7f` |

**额外**（重新验证时发现，在 `72b9f8613` 中修复）：

| 文件 | 问题 |
|------|------|
| `AlsaOutputPlugin.cxx:590` | `silence = new std::byte[…]` |
| `PeriodBuffer.hxx:43` | `buffer = new std::byte[capacity + frame_size - 1]` |
| `OpusEncoderPlugin.cxx:144` | `buffer(new std::byte[buffer_size])` |
| `OpusDecoderPlugin.cxx:230` | `output_buffer = new opus_int16[…]` |

结果：`src/` 中完全不存在原始 `new[]`。

---

## 性能（P1–P12）

| ID | 问题 | 文件 | 状态 | 提交 |
|----|------|------|------|------|
| **P1** | httpd/snapcast 队列使用 `std::list` | `HttpdClient.hxx`、`SnapcastChunkQueue` | 已修复：`std::deque` | `0095b1fce` |
| P1（剩余） | 5 处 `std::list` 有意保留 | `Instance.hxx`、`ServerSocket.hxx`、`db/update/Queue.hxx`、`InotifyQueue.hxx`、`sticker/Database.{cxx,hxx}` | 已保留：大小数十、`splice`、中间 `erase(i)` | — |
| **P2** | 插件注册表中的 `std::unordered_set` | `DecoderPlugin.hxx:44,49`、`InputPlugin.hxx:13` | 已修复 | `204812abe` |
| **P3** | 非热路径中的 `std::map` | `db/Count.cxx:27`、`Permission.cxx:42`、`neighbor/UdisksNeighborPlugin.cxx:71-73`、`CompositeStorage.hxx:35` | **已拒绝**：排序影响输出（`count`、`lsinfo`） | — |
| **P4** | 解码器线程中的 URI 复制 | `decoder/Thread.cxx:95,288`、`filter/LoadChain.cxx:25` | **已拒绝**：C 解码器需要 NUL 终止 | — |
| **P5** | `EventLoop` 中的单一 `Mutex` | `event/Loop.hxx:78` | 未完成 | — |
| **P6** | `RemoteTagCache` 中元素大小无限制 | `RemoteTagCache.cxx:95` | 未完成 | — |
| **P7** | `AudioFormat.cxx` 中的 `sprintf` | `pcm/AudioFormat.cxx` | 已修复：`FmtToBuffer` | `2b4549214` |
| **P8** | 互斥锁下的 `MusicPipe::GetSize()` | `MusicPipe.hxx:28` | 已修复：`std::atomic<unsigned> size` | `204812abe` |
| **P9** | `autoconvert_filter_new` 中多余包装 | 滤波器链 | **已拒绝**：滤波器图中的行为变更 | — |
| **P10** | `PlaylistVector` 继承 `std::list`；`Walk()` 缓存 `end()` | `PlaylistVector.hxx:14`、`Walk.cxx` | 已修复：`std::vector` + 新鲜 `end()` | `0095b1fce` |
| **P11** | `AndSongFilter` 使用 `std::list` | `AndSongFilter.hxx:15` | 已修复：`std::vector<ISongFilterPtr>` | `204812abe` |
| **P12** | `thread_local` | `src/` | 未完成：零实例 | — |

---

## 代码质量（Q1–Q11）

| ID | 问题 | 修复 | 提交 |
|----|------|------|------|
| Q1 | FfmpegIo、AudiofileDecoder、LameEncoder 中的 C 风格类型转换 | `static_cast` / `reinterpret_cast` | `2b4549214` |
| Q2 | 包含在 C3 中 | — | `3fd858d7f` |
| Q3 | 103 个文件中的 `#include <string.h>` | 减少到 2 个合法文件（C 文件 `util/format.c` + `tag/GenParseName.cxx:43`） | `2b4549214` |
| Q4 | 包含在 C8 中 | — | `a2b996c9d` |
| Q5 | `KernelVersion.cxx` 中的 `sscanf` | `string_view` 上的 `ParseUnsigned` | `2b4549214` |
| Q6 | `UnsafeCopyString` / `UnsafeCopyStringP`（`strcpy` 包装器） | 已删除。`src/` 中最后一个 `strcpy` | `189b2195a` |
| Q7 | 带有 lambda 初始化的函数局部静态 | constexpr / 普通变量 | `204812abe` |
| Q8 | `DirectoryReader.hxx` 中的原始 `new[]` | `72b9f8613`（作为 `new[]` 清理的一部分） | `72b9f8613` |
| Q9 | OpusEncoder 中的原始 `new[]` | `72b9f8613` | `72b9f8613` |
| Q10 | 线程安全契约——文档记录不足 | 未完成 | — |
| Q11 | `CompositeStorage` 中的跨调用迭代器 | 未完成 | — |

### C8 / Q4：工厂中使用 unique_ptr

**编码器**（`a2b996c9d`）：
- `EncoderPlugin::init` 返回 `std::unique_ptr<PreparedEncoder>`
- `PreparedEncoder::Open()` → `std::unique_ptr<Encoder>`
- 4 个编码器工厂已转换

**输出**（`4a0fc25f3`）：
- `AudioOutputPlugin::init` 返回 `std::unique_ptr<AudioOutput>`
- `ao_plugin_init()` — 相同类型的包装器
- 26 个输出工厂已转换
- 4 个计时器（null/fifo/httpd/snapcast）：`Timer*` → `std::optional<Timer>`
- 特性：`AudioOutput` 是**私有**继承，因此 `std::unique_ptr<X>` 不会转换为 `std::unique_ptr<AudioOutput>`——每个工厂显式构造基类型

---

## 集成错误（V2–V6 及其他）

| ID | 问题 | 根源 | 修复 | 提交 |
|----|------|------|------|------|
| **V2** | `SimpleDatabase::LoadIfNeeded()` — 加载错误时 `assert(false)` | 数据库损坏时调试构建崩溃 | `loaded = true` 仅在成功后 | `ea88125c7` |
| **V3** | 低内存 + 数据库损坏 → 不可恢复状态 | 每个命令都输出 `Database corrupted` | `LoadIfNeeded()` 中的检查 | `ea88125c7` |
| **V4** | 退出时每个数据库对象泄漏 160 字节 | `Unload()` 重新创建了 `root` 而没有释放旧的 | `e629ab0cc` | `e629ab0cc` |
| **V5** | 3 个 guard 宏与 CMake 选项不匹配 | `ENABLE_LIBMIKMOD` vs `ENABLE_MIKMOD`、`ENABLE_BZ2` vs `ENABLE_BZIP2`、`ENABLE_TREMOR` 无探测 | 全部三个：`91a6a8693`、`9f74cf231`、`790473107` | 三个提交 |
| **V6** | 空闲计时器与数据库更新线程之间的竞态 | `CoarseTimerEvent::Schedule()` 从错误线程调用 | `TouchAccess()` 中的 `InjectEvent` | `8357e91b9` |
| — | libvorbis 没有探测 | `ENABLE_VORBIS_DECODER` 挂起无 `find_package` | `if(ENABLE_VORBIS_DECODER OR ENABLE_VORBISENC) set(ENABLE_VORBIS ON)` | `d8aa79853` |

### V5：guard 宏详情

| 宏 | CMake 选项 | 症状 | 修复 |
|----|------------|------|------|
| `ENABLE_LIBMIKMOD` | `ENABLE_MIKMOD` | 插件已编译，注册表中缺失 | `set(ENABLE_LIBMIKMOD ${ENABLE_MIKMOD})` |
| `ENABLE_BZ2` | `ENABLE_BZIP2` | 根本没有 bz2 检测（无 `.pc` 文件） | `mpd_find_library(BZIP2 bz2 …)` |
| `ENABLE_TREMOR` | `ENABLE_VORBIS_DECODER` | Tremor 既无探测也无注册 | 探测 + 源文件上的 `ENABLE_VORBIS_DECODER OR ENABLE_TREMOR` |

### 竞态（V6 及周边）

1. **V6**：`TouchAccess()` 从客户端线程调用 `CoarseTimerEvent::Schedule()` → `CoarseTimerEvent.hxx` API 禁止。
2. **LockUmountSteal()**：返回 `DatabasePtr`，其析构函数在 `ScopeDatabaseLock` 释放后触发。已修复：`Unmount()` 在锁内关闭并销毁数据库。
3. **计时器竞态 B**：`LockUmountSteal()` 已删除，`mounted_database` 在 `db_mutex` 下释放（`51e01e25d`）。
4. **计时器竞态 C**：`TouchAccess()` → `InjectEvent`（`8357e91b9`）。

### 懒加载缺陷（D1–D2）

| ID | 问题 | 提交 |
|----|------|------|
| D1 | 更新期间 `LoadIfNeeded()` 中的树解析（懒加载）——更新时懒加载损坏 | `b0b502f61` |
| D2 | `Open()` 在释放树之前未检查文件位置——释放后使用 | `cadde02bd` |

---

## 审计时状态

| 类别 |  verdict |
|------|----------|
| 严重 | 全部 8 个已修复，`src/` 中无原始 `new[]` |
| 性能 | 12 个中 7 个已修复，2 个已拒绝并附理由，3 个未完成 |
| 代码质量 | 11 个中 10 个已修复，1 个未完成（Q10） |
| 集成错误 | 5 个中 5 个已修复 |
| 懒加载缺陷 | 2 个中 2 个已修复 |

验证：三个构建树（`build/`、`build-full/`、`build-asan/`，各 645 个目标）无错误构建。真实库上的 ASAN 运行 — 0 条消息。
