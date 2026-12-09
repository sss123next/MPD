# MPD-OG: Make MPD Great Again

**Music Player Daemon — Old Generation** (aka MMGA)

[🇨🇳 中文](README.zh.md) · [Оригинальный репозиторий](https://github.com/MusicPlayerDaemon/MPD) · [Лицензия GPLv2](COPYING)

Форк [Music Player Daemon v0.26.x](http://www.musicpd.org) с фокусом на
**стабильность** и **сниженное потребление ресурсов**.

[Оригинальный репозиторий](https://github.com/MusicPlayerDaemon/MPD) ·
[Лицензия GPLv2](COPYING)

---

## Зачем

Оригинальный MPD прекрасен: лёгкий демон, верой и правдой проигрывающий
музыку двадцать лет подряд. Авторам — низкий поклон.

Но двадцать лет — это двадцать лет. Код оброс легаси, meson-обвязка делает
сборку ритуалом, половина плагинов регистрировалась «на глазок», а про
управление памятью в upstream просто забыли: БД грузится при старте и висит
в RSS до перезапуска, очередь хранит полные теги на каждый трек, `new[]`/`delete[]`
в декабре 2026-го выглядит как археологический артефакт.

Этот форк — попытка сделать MPD таким, каким он мог бы быть, если бы
рефакторинг не откладывался «на потом» два десятилетия подряд.

---

## Ключевые изменения

### Память

| Состояние | RSS |
|-----------|-----|
| Оригинал, простой | ~42 МиБ |
| MPD-OG, старт (БД не тронута) | **~7 МиБ** |
| MPD-OG, полная загрузка | ~45 МиБ |
| MPD-OG, пик чтения тегов | ~56 МиБ |
| MPD-OG, простой (БД выгружена) | **~19.5 МиБ** |

**Как:** ленивая БД и очередь, `SongArena` bump-аллокатор, `UriPool` v2,
разделяемые Tag-массивы, `malloc_trim` после выгрузок.
Подробнее — [docs/performance.md](docs/performance.md).

### Стабильность

Сплошной аудит 1644 исходных файлов (декабрь 2026) выявил и исправил:

- **8 критических** дефектов (UB, утечки): raw `new[]`/`delete[]` в
  MadDecoder, ShineEncoder, IcyMetaDataParser, Queue, Tag; утечка в FfmpegIo.
- **12 проблем производительности**: очереди на `std::deque`, `unordered_set`
  в реестрах, lock-free счётчики.
- **11 проблем качества**: C-casts, `#include <string.h>` в 103 файлах,
  `sscanf`/`sprintf`/`strcpy`, голые `new` на фабриках.
- **4 бага** интеграции: `SimpleDatabase::assert(false)`,
  3 рассогласованных guard-макроса (mikmod/bzip2/tremor), гонка таймера БД.

Подробнее — [docs/audit.md](docs/audit.md).

### Сборка

- **Meson → CMake + Ninja.** Единый инструмент на все платформы.
- **Nix Flake** (`nix develop` — и всё собралось).
- **CI** (Windows MSYS2/CLANG64, тег `v*` → релиз).
- **Fuzzer** встроен (`-DBUILD_FUZZER=ON`), проверен на реальном корпусе.

### Конфигурация

- **ConfigRegistry** — единый runtime-реестр опций вместо размазанных
  `ConfigBlock::GetValue()`.
- **`--example-config`** — настоящий синтаксис `{ }`-блоков, а не музей 2005-го.

### Тестирование

26–28 doctest-сьютов, `ctest` без единого `FAILED`. Детали —
[docs/testing.md](docs/testing.md).

### Windows

`printf` → `fmt::print` (юникод), `Clock.cxx`, `SetThreadDescription`,
фиксы CMake-регрессий, CI до ZIP-релиза.

---

## Установка

### Nix (flake, рекомендовано)

```bash
nix develop     # окружение разработки
nix build       # сборка пакета
```

### CMake

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja -C build
cmake --install build --prefix /usr/local
```

С тестами: `-DBUILD_TESTING=ON`. Опции — `grep '^option(' CMakeLists.txt`.

---

## Документация

| Документ | О чём |
|----------|-------|
| [docs/performance.md](docs/performance.md) | Оптимизация памяти: ленивая БД/очередь, арены, пулы, цифры |
| [docs/audit.md](docs/audit.md) | Полный аудит: критическое, производительность, качество, баги |
| [docs/testing.md](docs/testing.md) | Набор тестов, запуск, покрытие |
| [DEVELOPMENT.md](DEVELOPMENT.md) | Сборка, соглашения, архитектура репозитория |
| [PLAN.md](PLAN.md) | Архитектура изменений, 6 этапов, статус |
| [STAGE6-REPORT.md](STAGE6-REPORT.md) | Исходный отчёт аудита (исчерпывающий) |

Официальная документация MPD (применима и к этому форку):
[user](https://mpd.readthedocs.io/en/stable/user.html) ·
[protocol](https://mpd.readthedocs.io/en/latest/protocol.html) ·
[developer](https://mpd.readthedocs.io/en/latest/developer.html)

---

## Благодарности

- **смаке** и **трастпонт** — за предоставленные вычислительные мощности

## Лицензия

GNU General Public License version 2 — см. [`COPYING`](COPYING).

---

*«Make MPD Great Again» — потому что «просто работает» не значит
«работает оптимально».* © MMGA
