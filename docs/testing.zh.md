# 测试

> 基于 **doctest** 的单元测试套件，由 CMake 构建。26–28 个套件，
> `ctest` 中无一 `FAILED`。
>
> [🇷🇺 Русский](testing.md)

---

## 快速开始

```bash
cmake -B build -DBUILD_TESTING=ON && cmake --build build
ctest --test-dir build
```

仅在 `nix develop` 内构建——外部 `pkg-config` 找不到依赖项。

---

## 测试套件

### 核心

| 套件 | 测试内容 | 依赖项 |
|------|----------|--------|
| `test-net` | 地址和套接字解析 | — |
| `test-uri` | URI 解析 | — |
| `test-util` | 字符串工具、容器 | — |
| `test-time` | 时间间隔、时长 | — |
| `test-fs` | 文件路径、名称、保留名称 | — |
| `test-config` | ConfigRegistry、BlockView、解析 | — |
| `test-protocol` | RangeArg、Verify、FixString、空闲标志 | — |
| `test-io` | 缓冲读取 | — |
| `test-co` | 协议、ArgParser | — |

### 音频和标签

| 套件 | 测试内容 | 依赖项 |
|------|----------|--------|
| `test-pcm` | 10 个音频处理文件 | — |
| `test-tag` | 标签、mix-ramp | — |
| `test-encoder` | 通过缓冲区的 Ogg 页面 | Opus |

### 数据库

| 套件 | 测试内容 | 依赖项 |
|------|----------|--------|
| `test-db` | simple 数据库：解析 + 写入 + bzip2 | BZip2 |
| `test-storage` | 虚拟挂载树 | — |
| `test-sticker` | 标签白名单、过滤器构建 | SQLite |

### 队列和播放器

| 套件 | 测试内容 | 依赖项 |
|------|----------|--------|
| `test-queue` | IdTable、队列优先级 | — |
| `test-filter` | 滤波器链、convert/volume/normalize/routes | — |
| `test-buffer` | 块池（MusicChunk） | — |
| `test-output` | 输出插件注册表、格式协商 | — |

### 输入/输出和解码

| 套件 | 测试内容 | 依赖项 |
|------|----------|--------|
| `test-input` | 输入流、ICY 元数据解析 | — |
| `test-decoder` | PCM 解码器（2/16 用例，6/52 含 FFmpeg） | FFmpeg（部分） |
| `test-playlist` | 播放列表插件（PLS、XSPF） | Expat（XSPF） |

### 内存和分配器

| 套件 | 测试内容 | 依赖项 |
|------|----------|--------|
| `test-memory` | 页面分配器、切片池、稀疏缓存 | — |

### 其他

| 套件 | 测试内容 | 依赖项 |
|------|----------|--------|
| `test-icu` | 字符串规范化和比较 | ICU |
| `test-sqlite` | GenerateRows | SQLite |
| `test-song` | StringFilter、TagSongFilter | — |
| `test-live` | 通过一次性 mpd 的实时协议（需要 `MPD_TEST_MPD`） | 无 |
| `test-fuzzer` | 模糊测试器（非 ctest；`-DBUILD_FUZZER=ON`） | — |

---

## 测试配置

### 可选依赖项

注册的测试数量取决于启用的选项：

| 配置 | `ctest` | 备注 |
|------|---------|------|
| 最小 | 26 | 无 ICU、SQLite、Opus、BZip2、FFmpeg |
| +ICU +SQLite | 28 | 完整套件 |
| +Opus | 27 | 编码器套件添加 |
| +BZip2 | 27 | 数据库套件扩展 |
| +FFmpeg | 26 | 解码器套件扩展（6/52 而非 2/16），无新 `add_test` |
| +SQLite（sticker） | 27 | 贴纸：7/151 检查而非 3/62 |

### 实时协议（`test-live`）

仅在 cmake 配置前设置 `MPD_TEST_MPD` 时构建。在随机端口启动一次性 MPD，通过套接字运行协议命令，终止服务器。

---

## 编写测试

### 规则

1. **每个领域一个可执行文件。** 领域内的源文件列表由与库相同的标志控制。
2. **无空套件。** 如果依赖项缺失，套件不注册。
3. **使用 doctest，非 gtest。** 原始 MPD 使用 gtest；移植时所有测试都重写为 doctest。
4. **二进制断言。** `CHECK_EQ`、`CHECK_GT` — 比表达式分解断言快 57–68%。
5. **REQUIRE** — 立即退出（致命）。**CHECK** — 失败后继续。

### 添加新套件

1. 创建 `test/test-XXX.cxx`。
2. 在 `test/CMakeLists.txt` 中按示例添加条目：
   ```cmake
   add_mpd_test(test-XXX
     test-XXX.cxx
   )
   target_link_libraries(test-XXX PRIVATE XXX_glue)
   ```
3. 确保套件受控制：`if(ENABLE_XXX)` 包裹 `add_mpd_test()`。
4. 验证：`ctest` 显示新套件且 0 `FAILED`。
