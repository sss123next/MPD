# MPD-OG — разработка

**Обзор:** Форк MPD v0.26.x с фокусом на стабильность, предсказуемость и
ресурсоэффективность. Документ описывает соглашения, сборку, тестирование
и архитектуру репозитория.

[🇨🇳 中文](DEVELOPMENT.zh.md) · Возможности и установка — в [README](README.md), отчёт аудита —
в [STAGE6-REPORT.md](STAGE6-REPORT.md).

---

## Содержание

- [Состояние проекта](#состояние-проекта)
- [Сборка](#сборка)
- [Тестирование](#тестирование)
- [Стандарты кода](#стандарты-кода)
- [Архитектура репозитория](#архитектура-репозитория)
- [Известные проблемы](#известные-проблемы)

---

## Состояние проекта

Проект развивался в 6 этапов:

| Этап | Статус |
|------|--------|
| 1 — Nix Flake окружение | ✅ |
| 2 — Nix Package (`nix profile install`) | ✅ |
| 3 — Meson → CMake порт (ядро) | ✅ (`src/`, `test/`, `test/fuzzer/`) |
| 4 — Удаление meson | ✅ (ни одного `meson.build`, `.wrap`, `meson_options.txt`) |
| 5 — Windows-совместимость | ✅ (кроме ресурса exe — иконка/версия) |
| 6 — Аудит кода и оптимизация | ✅ (критические C1–C7, Perf P1–P11, Code Q1–Q8) |

Открытые пункты (см. [STAGE6-REPORT.md](STAGE6-REPORT.md)):
- `systemd/CMakeLists.txt`
- `win32/CMakeLists.txt` (ресурс exe)
- P5: единый мьютекс в `EventLoop`
- P6: лимит размера элемента в `RemoteTagCache`
- Q10: контракты потокобезопасности
- Q11: итераторы в `CompositeStorage`

---

## Сборка

### CMake

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
ninja -C build
```

Ключевые опции:

| Опция | По умолчанию | Что делает |
|-------|-------------|------------|
| `-DBUILD_TESTING=ON` | OFF | Включает сборку юнит-тестов |
| `-DBUILD_FUZZER=ON` | OFF | Включает фаззер (clang/gcc) |
| `-DENABLE_ICU=ON` | ON | Поддержка ICU (каноникализация строк) |
| `-DENABLE_SQLITE=ON` | ON | Поддержка SQLite (стикеры) |

Сборка **только** внутри `nix develop` (см. ниже) — вне его `pkg-config`
не находит зависимости.

### Nix

```bash
nix develop                    # войти в dev-окружение
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
ninja -C build
ctest --test-dir build
```

Доступны три дерева сборки:
- `build/` — релизная конфигурация (166 целей)
- `build-full/` — максимальная конфигурация (645 целей)
- `build-asan/` — AddressSanitizer + UndefinedBehaviorSanitizer (645 целей)

```bash
# ASAN-сборка
cmake -B build-asan -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"
ninja -C build-asan
```

### Санитайзеры

Обязательны для изменений, затрагивающих управление памятью:
- `-fsanitize=address,undefined` — стандартная комбинация.
- Фаззер (`-DBUILD_FUZZER=ON`) проверяет парсеры, протокол и конфиг.

---

## Тестирование

### Фреймворк

**doctest** — самодостаточный header-only, без external runtime.
Каждый сьют — отдельный исполняемый файл в `test/`.

### Запуск

```bash
cmake -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build          # 26–28 тестов
```

### Написание тестов

- **Исполняемый на область.** Список исходников внутри области гейтится
  теми же признаками, что и библиотека.
- **Пустых сьютов нет.** Если тест требует зависимости, которой нет,
  он не регистрируется в `ctest`.
- **doctest-ассерты.** `REQUIRE` — немедленный выход; `CHECK` —
  продолжение после фейла. Бинарные ассерты (`CHECK_EQ`) быстрее
  expression-decomposing.

### Тестирование памяти

Сьют `test-memory` проверяет страничный аллокатор, пул срезов и
разреженный кэш. Запускать под ASAN обязательно.

---

## Стандарты кода

### C++ и стиль

- **C++23** (проект собирается флагом `-std=c++23`).
- **Без raw `new[]`/`delete[]`.** Все динамические массивы —
  `std::vector`, `AllocatedArray`, `std::unique_ptr<T[]>`. Аудит
  (Stage 6) не нашёл ни одного raw `new[]` в `src/`.
- **RAII везде.** Ресурсы (файлы, память, блокировки) освобождаются
  деструкторами.
- **Именование:** CamelCase для классов, camelCase для функций,
  `snake_case` для локальных переменных (следует upstream).
- **No C-style casts.** `static_cast`, `reinterpret_cast`,
  `std::bit_cast` соответственно. Аудит Q1 удалил последние C-casts.

### Память и аллокации

- **Без `malloc`/`free` в новом коде.** Заменять на `new` (с RAII),
  `std::make_unique`, аллокаторы.
- **`malloc_trim(0)`** — только после крупных выгрузок (БД, очередь).
- **Разделяемые ресурсы** — через refcount (Tag-массивы) или bump-арены
  (SongArena, UriPool).

### Конфигурация

- Новые опции регистрируются в `ConfigRegistry` — не пишутся
  как ещё один `ConfigBlock::GetValue()` в случайном месте.
- Новые плагины получают `block_params` для `--example-config`.

### Производительность

- `std::deque` для очередей FIFO (P1).
- `std::unordered_set` для реестров (P2).
- `std::atomic` для счётчиков (P8).
- Lock-free путь — только когда доказано профилированием.

---

## Архитектура репозитория

```
CMakeLists.txt          # корневой — все опции, find_package, таргеты
cmake/                  # Find-модули, compiler flags
src/
├── util/               # утилиты (строки, контейнеры)
├── uri/                # разбор URI
├── protocol/           # протокол MPD
├── config/             # ConfigRegistry, BlockView
├── pcm/                # аудиообработка
├── tag/                # теги, TagPool
├── song/               # SongArena, DetachedSong
├── queue/              # очередь воспроизведения
├── decoder/            # декодеры (plugins/)
├── encoder/            # энкодеры (plugins/)
├── output/             # аудиовыход (plugins/)
├── input/              # потоки ввода (plugins/)
├── filter/             # фильтры (plugins/)
├── mixer/              # микшеры (plugins/)
├── playlist/           # плейлисты (plugins/)
├── storage/            # хранилища (plugins/)
├── db/                 # база данных (plugins/simple/)
├── event/              # EventLoop, TimerEvent
├── thread/             # треды, мьютексы
├── fs/                 # файловые пути
├── net/                # сеть (сокеты)
├── lib/                # обёртки сторонних библиотек
├── unix/               # Linux-specific (daemon, signal)
└── win32/              # Windows-specific (main, HRESULT)
test/                   # doctest-сьюты
doc/                    # документация RST
systemd/                # systemd-юниты (не портированы)
win32/                  # ресурс exe (не портирован)
```

---

## Известные проблемы

1. **`test/CMakeLists.txt`** — собран, но вне `nix develop` половина
   зависимостей недоступна.
2. **`systemd/`** — не портирован на CMake. `-DENABLE_SYSTEMD=ON` падает.
3. **`win32/`** — не портирован. Ресурс exe (иконка, версия) не
   генерируется.
4. **CI Linux** — отсутствует. Единственный workflow — `release-windows.yml`.
5. **P5** — единый `Mutex` в `EventLoop`. Рефакторинг требует аудита
   всех потребителей.
6. **Q10** — контракты потокобезопасности описаны словами, а не
   аннотациями типов.
