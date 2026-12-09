# 内存优化

> 目标：在不影响功能的情况下降低 MPD 的空闲 RSS。
>
> [🇷🇺 Русский](performance.md)

---

## 测量

真实库：64,230 个文件，52,727 条数据库记录。
指标：来自 `/proc/PID/smaps` 的 `VmRSS`（非 `mallinfo2().hblkhd`——glibc 为每线程竞技场保留约 128 MiB，其中仅约 2.5 MiB 为活跃数据）。

| 测量点 | RSS | 备注 |
|--------|-----|------|
| 原始 MPD，空闲 | ~42 MiB | 数据库已加载，队列为空 |
| MPD-OG，启动 | **~7.3 MiB** | 数据库未触及（`low_memory`） |
| MPD-OG，首次数据库查询 | ~45.3 MiB | 加载 + 解析 |
| MPD-OG，读取整个队列标签的峰值 | ~55.9 MiB | 2500 首曲目含完整标签 |
| MPD-OG，空闲（数据库已卸载） | **~19.5 MiB** | `idle_unload_timeout` 已触发 |
| MPD-OG，重新加载 | ~19.5 MiB | 堆不再增长 |

卸载后空闲段：9.8 MiB anon-mmap（UriPool 保留）+ 7.0 MiB 文件映射 + 2.6 MiB 堆（之前为 32.7 MiB）。

---

## 机制

### 1. 懒加载数据库

`database` 块中的选项 `low_memory yes`。数据库**不在启动时读取**——在客户端首次访问时加载。

```conf
database {
    plugin "simple"
    path "~/.config/mpd/database"
    low_memory yes
}
```

原始 MPD：数据库始终在 `mpd_main()` 中加载，在 EventLoop 启动之前。

### 2. 空闲时卸载数据库

选项 `idle_unload_timeout N`（秒）。如果数据库在 N 秒内未被访问，则将其从内存中丢弃。下次请求时透明地重新读取。

```conf
database {
    ...
    idle_unload_timeout 300   # 5 分钟
}
```

幕后：`CoarseTimerEvent` 在每次通过 `TouchAccess()` 访问时重置。触发时——在 `db_mutex` 下调用 `UnloadLocked()`：树析构 + `malloc_trim(0)`。

安全性：`TouchAccess()` 通过 `InjectEvent` 工作，因为 `CoarseTimerEvent::Schedule()` 只能从 EventLoop 拥有者的线程调用（修复 V6）。

### 3. 懒加载队列

选项 `lazy_queue yes` + `max_loaded_songs N`（配置级别，非 database 块）。

```conf
lazy_queue yes
max_loaded_songs 2500
```

- 队列只存储 URI（作为 UriPool 中的 `string_view`）+ id/version/priority。`Queue::Item` 大小 — 40 字节。
- `DetachedSong` 在 `Queue::Get()` 中通过 `DatabaseDetachSong()` 按需加载。
- 数据库曲目的 `Append()` 不分配 `DetachedSong`。
- 非数据库曲目（绝对 URI、远程）始终完整存储。
- 驱逐（`EvictExcess`）——从队列末尾开始，跳过当前播放的曲目，然后 `malloc_trim(0)`。
- `TagModified()` / `StaleSong()` 不会仅为了 URI 而加载懒加载的歌曲。

### 4. SongArena

`DetachedSong` 的 bump 分配器，使用 2 MiB mmap 块。

- 块按需提交（并非一次性全部）。
- 当块中没有存活对象时，通过 `munmap` 释放。
- 竞技场所有权在 `DetachedSong` 自身中（字段 `owns_uri`，方法 `Destroy()`），因此 `Queue::Item` 不存储指向竞技场的指针。
- 无竞技场：每首 `DetachedSong` 是堆中的单独分配。有竞技场：一批歌曲 = 一个 mmap 块，释放 = 批量 munmap。

待办：竞技场内的空闲列表。目前 64 个存活对象保持整个 2 MiB 块不被 `munmap`。

### 5. UriPool v2

- 一个 `PROT_NONE | MAP_NORESERVE` 保留区，大小为 256 MiB（虚拟内存，非 RSS）。
- 以 256 KiB 为增量按需提交（物理内存随使用增长）。
- 开放寻址的扁平哈希表，取代 `deque<string>` + `unordered_map`。
- `Clear()` = 一个 `munmap`（整个表一次性）。
- 系统中所有 URI 都是此池中的 `string_view`。无需字符串复制。

### 6. 共享标签数组

`Tag` 使用引用计数的共享数组，而非复制元素。

- 复制 `Tag` = 递增引用计数，而非在 TagPool 中进行 N 次分配。
- `Directory.cxx:352`、`Builder.cxx:122`、`Tag.hxx:39`——所有消费者。
- 消除了数十万次带有互斥锁的 `tag_pool_dup_item()` 调用。

### 7. `malloc_trim(0)`

在以下情况下调用：
- 数据库加载后（转储解析树期间积累的页面）；
- 定时器触发的数据库卸载后；
- 懒加载队列驱逐后（`EvictExcess`）。

没有这个，glibc 不会将页面返回给操作系统，即使堆已释放，RSS 也会保持虚高。

---

## 验证

对 2500 首曲目的 ASAN 运行：加载 → 完整标签读取 → 驱逐 → 移动 → 随机 → 删除 → 裁剪 → 清除 → 两轮卸载/加载 → SIGTERM。

**结果：0 条消毒器消息。**

---

## 后续步骤

- **jemalloc** — 替代 glibc malloc。效果温和（空闲堆已为 2.6 MiB），但可提高分配可预测性。
- **SongArena 中的空闲列表** — 防止 64 个存活对象保持 2 MiB。
- **在 KILL/FINISH/CLOSE 时驱逐** — `ScheduleQueueEviction()` 未从 `src/client/Read.cxx` 在这些命令结果上调用。
