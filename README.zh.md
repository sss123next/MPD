# MPD-OG：让 MPD 再次伟大

**Music Player Daemon — Old Generation**（又名 MMGA）

[🇷🇺 Русский](README.md) · [原始仓库](https://github.com/MusicPlayerDaemon/MPD) · [GPLv2 许可证](COPYING)

基于 [Music Player Daemon v0.26.x](http://www.musicpd.org) 的分支，专注于**稳定性**和**降低资源消耗**。

---

## 为什么

原始 MPD 很棒：一个轻量级守护进程，二十年来忠实地播放音乐。向原作者们致敬。

但二十年就是二十年。代码积累了遗留债务，meson 构建系统让编译成为一种仪式，半数插件"凭感觉"注册，而上游完全忘记了内存管理：数据库在启动时加载并在 RSS 中驻留到重启，队列为每首曲目存储完整的标签，`new[]`/`delete[]` 在 2026 年看起来像是考古文物。

这个分支试图让 MPD 成为它本来可以成为的样子——如果重构没有被一拖再拖二十年。

---

## 主要变更

### 内存

| 状态 | RSS |
|------|-----|
| 原始 MPD，空闲 | ~42 MiB |
| MPD-OG，启动（数据库未加载） | **~7 MiB** |
| MPD-OG，完全加载 | ~45 MiB |
| MPD-OG，读取标签峰值 | ~56 MiB |
| MPD-OG，空闲（数据库已卸载） | **~19.5 MiB** |

**方式：** 懒加载数据库和队列、`SongArena` bump 分配器、`UriPool` v2、共享标签数组、卸载后 `malloc_trim`。
详情 — [docs/performance.zh.md](docs/performance.zh.md)。

### 稳定性

对 1644 个源文件的全面审计（2026 年 12 月）发现并修复了：

- **8 个严重**缺陷（未定义行为、内存泄漏）：MadDecoder、ShineEncoder、IcyMetaDataParser、Queue、Tag 中的原始 `new[]`/`delete[]`；FfmpegIo 中的泄漏。
- **12 个性能**问题：`std::deque` 队列、注册表中的 `unordered_set`、无锁计数器。
- **11 个代码质量**问题：C 风格类型转换、103 个文件中的 `#include <string.h>`、`sscanf`/`sprintf`/`strcpy`、工厂中的裸 `new`。
- **4 个集成**错误：`SimpleDatabase::assert(false)`、3 个不匹配的 guard 宏（mikmod/bzip2/tremor）、数据库计时器竞态。

详情 — [docs/audit.zh.md](docs/audit.zh.md)。

### 构建

- **Meson → CMake + Ninja。** 统一工具链。
- **Nix Flake**（`nix develop` — 然后一切正常构建）。
- **持续集成**（Windows MSYS2/CLANG64，`v*` 标签 → 发布）。
- **内建模糊测试器**（`-DBUILD_FUZZER=ON`），已在真实语料库上验证。

### 配置

- **ConfigRegistry** — 统一运行时选项注册表，取代散布各处的 `ConfigBlock::GetValue()`。
- **`--example-config`** — 显示真实的 `{ }` 块语法，而不是 2005 年的博物馆展品。

### 测试

26–28 个 doctest 测试套件，`ctest` 无一 `FAILED`。详情 — [docs/testing.zh.md](docs/testing.zh.md)。

### Windows

`printf` → `fmt::print`（Unicode）、`Clock.cxx`、`SetThreadDescription`、CMake 回归修复、持续集成到 ZIP 发布。

---

## 安装

### Nix（flake，推荐）

```bash
nix develop     # 开发环境
nix build       # 构建软件包
```

### CMake

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja -C build
cmake --install build --prefix /usr/local
```

如需测试：`-DBUILD_TESTING=ON`。选项：`grep '^option(' CMakeLists.txt`。

---

## 文档

| 文档 | 内容 |
|------|------|
| [docs/performance.zh.md](docs/performance.zh.md) | 内存优化：懒加载数据库/队列、区域、池、数据 |
| [docs/audit.zh.md](docs/audit.zh.md) | 全面审计：严重、性能、代码质量、错误 |
| [docs/testing.zh.md](docs/testing.zh.md) | 测试套件、运行、覆盖 |
| [DEVELOPMENT.zh.md](DEVELOPMENT.zh.md) | 构建、约定、仓库架构 |
| [PLAN.md](PLAN.md) | 变更架构，6 个阶段，状态 |
| [STAGE6-REPORT.md](STAGE6-REPORT.md) | 原始审计报告（详尽） |

原始 MPD 官方文档（同样适用于此分支）：
[用户手册](https://mpd.readthedocs.io/en/stable/user.html) ·
[协议规范](https://mpd.readthedocs.io/en/latest/protocol.html) ·
[开发者手册](https://mpd.readthedocs.io/en/latest/developer.html)

---

## 致谢

- **смаке** 和 **трастпонт** — 提供计算资源

## 许可证

GNU General Public License version 2 — 参见 [`COPYING`](COPYING)。

---

*"让 MPD 再次伟大"——因为"能用"不等于"最优"。* © MMGA
