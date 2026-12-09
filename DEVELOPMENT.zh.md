# MPD-OG — 开发

**概述：** 基于 MPD v0.26.x 的分支，专注于稳定性、可预测性和资源效率。本文档描述约定、构建、测试和仓库架构。

[🇷🇺 Русский](DEVELOPMENT.md) · 功能和安装见 [README.zh.md](README.zh.md)，审计报告见 [STAGE6-REPORT.md](STAGE6-REPORT.md)。

---

## 目录

- [项目状态](#项目状态)
- [构建](#构建)
- [测试](#测试)
- [代码标准](#代码标准)
- [仓库架构](#仓库架构)
- [已知问题](#已知问题)

---

## 项目状态

项目分 6 个阶段进行：

| 阶段 | 状态 |
|------|------|
| 1 — Nix Flake 环境 | ✅ |
| 2 — Nix 软件包（`nix profile install`） | ✅ |
| 3 — Meson → CMake 移植（核心） | ✅（`src/`、`test/`、`test/fuzzer/`） |
| 4 — 移除 meson | ✅（无 `meson.build`、`.wrap`、`meson_options.txt`） |
| 5 — Windows 兼容性 | ✅（除 exe 资源——图标/版本） |
| 6 — 代码审计与优化 | ✅（严重 C1–C7、性能 P1–P11、代码质量 Q1–Q8） |

未完成项（参见 [STAGE6-REPORT.md](STAGE6-REPORT.md)）：
- `systemd/CMakeLists.txt`
- `win32/CMakeLists.txt`（exe 资源）
- P5：`EventLoop` 中的单一互斥锁
- P6：`RemoteTagCache` 中元素大小无限制
- Q10：线程安全契约
- Q11：`CompositeStorage` 中的迭代器

---

## 构建

### CMake

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
ninja -C build
```

关键选项：

| 选项 | 默认值 | 作用 |
|------|--------|------|
| `-DBUILD_TESTING=ON` | OFF | 启用单元测试构建 |
| `-DBUILD_FUZZER=ON` | OFF | 启用模糊测试器（clang/gcc） |
| `-DENABLE_ICU=ON` | ON | ICU 支持（字符串规范化） |
| `-DENABLE_SQLITE=ON` | ON | SQLite 支持（标签） |

**仅在** `nix develop` 内构建——外部没有 `pkg-config` 查找依赖项。

### Nix

```bash
nix develop                    # 进入开发环境
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
ninja -C build
ctest --test-dir build
```

三个构建树可用：
- `build/` — 发布配置（166 个目标）
- `build-full/` — 最大配置（645 个目标）
- `build-asan/` — AddressSanitizer + UndefinedBehaviorSanitizer（645 个目标）

```bash
# ASAN 构建
cmake -B build-asan -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"
ninja -C build-asan
```

### 消毒器

对于影响内存管理的变更是必需的：
- `-fsanitize=address,undefined` — 标准组合。
- 模糊测试器（`-DBUILD_FUZZER=ON`）检查解析器、协议和配置。

---

## 测试

### 框架

**doctest** — 自包含仅头文件，无外部运行时。
每个套件是 `test/` 中的一个单独可执行文件。

### 运行

```bash
cmake -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build          # 26–28 个测试
```

### 编写测试

- **按领域划分的可执行文件。** 领域内的源文件列表由与库相同的特性控制。
- **没有空套件。** 如果测试需要不存在的依赖项，它不会在 `ctest` 中注册。
- **doctest 断言。** `REQUIRE` — 立即退出；`CHECK` — 失败后继续。二进制断言（`CHECK_EQ`）比表达式分解断言更快。

### 内存测试

`test-memory` 套件检查页面分配器、切片池和稀疏缓存。必须在 ASAN 下运行。

---

## 代码标准

### C++ 和风格

- **C++23**（项目使用 `-std=c++23` 标志编译）。
- **无原始 `new[]`/`delete[]`。** 所有动态数组 — `std::vector`、`AllocatedArray`、`std::unique_ptr<T[]>`。审计（第 6 阶段）在 `src/` 中未发现任何原始 `new[]`。
- **处处 RAII。** 资源（文件、内存、锁）由析构函数释放。
- **命名：** 类使用 CamelCase，函数使用 camelCase，局部变量使用 `snake_case`（遵循上游）。
- **无 C 风格类型转换。** 相应使用 `static_cast`、`reinterpret_cast`、`std::bit_cast`。审计 Q1 删除了最后的 C 风格类型转换。

### 内存和分配

- **新代码中无 `malloc`/`free`。** 替换为 `new`（带 RAII）、`std::make_unique`、分配器。
- **`malloc_trim(0)`** — 仅在大块卸载后（数据库、队列）。
- **共享资源** — 通过引用计数（标签数组）或 bump 区域（SongArena、UriPool）。

### 配置

- 新选项在 `ConfigRegistry` 中注册——不要在随机位置编写另一个 `ConfigBlock::GetValue()`。
- 新插件获得 `block_params` 用于 `--example-config`。

### 性能

- 用于 FIFO 队列的 `std::deque`（P1）。
- 用于注册表的 `std::unordered_set`（P2）。
- 用于计数器的 `std::atomic`（P8）。
- 无锁路径——仅在分析证明后。

---

## 仓库架构

```
CMakeLists.txt          # 根目录——所有选项、find_package、目标
cmake/                  # Find 模块、编译器标志
src/
├── util/               # 工具（字符串、容器）
├── uri/                # URI 解析
├── protocol/           # MPD 协议
├── config/             # ConfigRegistry、BlockView
├── pcm/                # 音频处理
├── tag/                # 标签、TagPool
├── song/               # SongArena、DetachedSong
├── queue/              # 播放队列
├── decoder/            # 解码器（plugins/）
├── encoder/            # 编码器（plugins/）
├── output/             # 音频输出（plugins/）
├── input/              # 输入流（plugins/）
├── filter/             # 滤波器（plugins/）
├── mixer/              # 混音器（plugins/）
├── playlist/           # 播放列表（plugins/）
├── storage/            # 存储（plugins/）
├── db/                 # 数据库（plugins/simple/）
├── event/              # EventLoop、TimerEvent
├── thread/             # 线程、互斥锁
├── fs/                 # 文件路径
├── net/                # 网络（套接字）
├── lib/                # 第三方库包装器
├── unix/               # Linux 特定（守护进程、信号）
└── win32/              # Windows 特定（main、HRESULT）
test/                   # doctest 套件
doc/                    # RST 文档
systemd/                # systemd 单元（未移植）
win32/                  # exe 资源（未移植）
```

---

## 已知问题

1. **`test/CMakeLists.txt`** — 已构建，但在 `nix develop` 外半数依赖项不可用。
2. **`systemd/`** — 未移植到 CMake。`-DENABLE_SYSTEMD=ON` 失败。
3. **`win32/`** — 未移植。exe 资源（图标、版本）未生成。
4. **Linux CI** — 缺失。唯一的工作流是 `release-windows.yml`。
5. **P5** — `EventLoop` 中的单一 `Mutex`。重构需要审计所有消费者。
6. **Q10** — 线程安全契约用文字描述，而非类型注解。
