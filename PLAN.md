# MPD Build System Modernization — Общий План

## Этап 1: Nix Flake окружение ✅
- ✅ Проанализировать все зависимости MPD
- ✅ Создать `flake.nix` с devShell для `nix develop`
- ✅ Включить cmake + все системные зависимости
- ✅ Верифицировать: `nix develop` работает

## Этап 2: Nix Package (`nix profile install`) ✅
- ✅ Добавить package output в flake.nix
- ✅ Добавить nixpkgs-fmt / mkDerivation
- ✅ Проверить `nix build` и `nix profile install`

## Этап 3: Порт → cmake ⚠️ (ядро готово, обвязка нет)
- ✅ Создать корневой CMakeLists.txt
- ✅ Создать CMakeLists.txt для каждого модуля (`src/**`)
- ✅ Перенести опции и обнаружение зависимостей
- ✅ Перенести компиляторные флаги и линковку
- ✅ Обеспечить сборку (cmake + ninja, ~490+ объектных файлов)
- ✅ Проверить: cmake сборка работает
- ⬜ `test/CMakeLists.txt` — не создан. Корневой `add_subdirectory(test)`
  (строка 629) под `BUILD_TESTING` падает с «does not contain a
  CMakeLists.txt file»: 129 файлов из `test/` не собираются и не запускаются,
  включая собственные `test_lazy_queue.cxx` и `test_queue_priority.cxx`
- ⬜ `test/fuzzer/CMakeLists.txt` — не создан; опция `BUILD_FUZZER`
  объявлена (строка 40), но `-DBUILD_FUZZER=ON` падает на
  `add_subdirectory(test/fuzzer)` (строка 634)
- ⬜ `systemd/CMakeLists.txt` — не создан: `-DENABLE_SYSTEMD=ON` падает на
  `add_subdirectory(systemd)` (строка 644), юниты не устанавливаются
- ⬜ `win32/CMakeLists.txt` — не создан; в `CMakeLists.txt:611-614` пустой
  блок `if(IS_WINDOWS)` с комментарием «Will be done in win32/» — ресурс с
  иконкой и версией exe не генерируется
- ⬜ Верификация `ninja -C build test` из этого плана невозможна

## Этап 4: Удаление ✅
- ✅ Удалены все meson.build (не осталось ни одного)
- ✅ Удалены subprojects/*.wrap
- ✅ Удалён meson_options.txt
- ✅ flake.nix очищен от упоминаний meson

## Этап 5: Windows совместимость ✅ (кроме ресурса exe)
- ✅ 5.1: printf/fprintf → fmt::print (юникодный вывод)
- ✅ 5.2: Пути в БД — унифицированы (проверено, OK)
- ✅ 5.3: Clock.cxx добавлен, аудит остального (OK)
- ✅ 5.4: SetThreadDescription (имена тредов на Windows)
- ⬜ 5.3.7: ресурс exe (иконка/версия) не генерируется — `win32/` без
  `CMakeLists.txt`, `CMakeLists.txt:611-614` пустая заготовка

## Этап 6: Аудит кода и оптимизация ✅ (критическое исправлено, остальное открыто)
- ✅ Проведён анализ (STAGE6-REPORT.md)
- ✅ Исправлены критические проблемы (C1–C7):
  - RAII для raw new[]/delete[] (MadDecoder, ShineEncoder, Tag, Queue и др.)
  - FfmpegIo buffer leak
  - PcmNormalizer, IcyMetaDataParser — std::vector/string
- ⬜ Performance (Priority 2): `std::list`→ring buffer (P1) — открыто;
  `unordered_set` для реестров плагинов (P2) — сделано, как и P8/P11/Q7
  (`204812abe`); P3–P7, P9, P10, P12 не трогались
- ⬜ Code Quality (Priority 3): C-style casts, encoder API unique_ptr —
  полностью открыто (C8/Q4, Q1, Q6); Q3 — 103 файла с `#include <string.h>`
- Статус каждого пункта аудита по файлам и строкам — в таблице
  «Current Status» отчёта STAGE6-REPORT.md

---
**Прогресс:** Этапы 1, 2 и 4 завершены полностью. Этап 3 завершён для `src/`:
обвязка (`test/`, `test/fuzzer/`, `systemd/`, `win32/`, `android/`) не
перенесена, см. пункты ⬜ выше. Этап 5 закрыт, кроме ресурса exe (5.3.7).
Этап 6: аудит и критические фиксы (C1–C7) сделаны, Priority 2 частично,
Priority 3 не начиналась. Проект собирается cmake+ninja на Linux с поддержкой
Windows (юникодный вывод, имена тредов, GitHub CI); юнит-тесты в сборку не
включены и не выполняются, Linux-сборка в CI отсутствует (единственный
workflow — `release-windows.yml`).

## Windows CI

- ✅ `release-windows.yml` — нативная сборка MSYS2/CLANG64 + ZIP-паковка DLL
- ✅ Триггеры: push тэга `v*` → сборка + загрузка в GitHub Release
- ✅ Исправлены регрессии Meson→CMake: `HAVE_UN`, `ENABLE_WINMM_OUTPUT`,
    `-Wl,-z,relro` на Windows LLD, недостающие линковки (win32, output_plugins)

## Оптимизация памяти (реальная библиотека: 64230 файлов / 52727 записей БД)

Первоначальная оценка «200–300 MB при теоретическом минимуме ~37 MB» была
гипотезой о фрагментации glibc malloc и **измерений не выдержала**: замер по
`VmRSS` из `/proc/PID/smaps` дал 41.8 МиБ в простое ещё до начала серии
изменений. Реальный эффект оказался не в «раздутии аллокатора», а в жизненном
цикле памяти — БД и очередь держали всё загруженное навсегда.

Замерять нужно сумму `VmRSS` из smaps. `mallinfo2().hblkhd` для этого
непригоден: glibc резервирует ~128 МиБ под per-thread арену, имея в ней
~2.5 МиБ резидентной памяти.

### Выполненные оптимизации

1. ✅ **`malloc_trim(0)` после загрузки БД** (`SimpleDatabasePlugin.cxx`)
   - Возвращает неиспользуемые страницы арен glibc в ОС

2. ✅ **Shared refcounted Tag items array** (`tag/Items.hxx`, `Tag.hxx`,
     коммит `8ff463c3e`)
   - Копирование Tag больше не аллоцирует новый массив и не инкрементирует
     N индивидуальных refcount'ов в TagPool
   - Устранение сотен тысяч вызовов `tag_pool_dup_item()` с блокировкой мьютекса
   - Реально подключено: `Directory.cxx:352`, `Builder.cxx:122`, `Tag.hxx:39`

3. ✅ **Общий префикс тегов на уровне каталога + пул URI**
   (`ExtractCommonTagsRecursive`, `src/util/UriPool.*`, коммит `ebd16f966`)

4. ⚠️ ~~**Arena-аллокатор для TagPool** (`tag/Arena.hxx`, `Pool.cxx`)~~ —
   **откатан**, коммит `b68d9d857`. Арена была мертва: `Pool.cxx` по-прежнему
   выделял элементы через `std::malloc` (строка 75), а `TagPoolArena` не
   вызывался ни из одной точки. Файл `src/tag/Arena.hxx` удалён, в `src/tag/`
   слова «arena» нет. Настоящая экономия на тегах — пункт 2.

5. ✅ **Ленивая БД** — `low_memory "yes"` в блоке `database`. БД не читается
   при старте, а грузится при первом обращении. Полное описание —
   `doc/plugins.rst`.

6. ✅ **Выгрузка БД по простою** — `idle_unload_timeout N` (сек). Через N
   секунд без обращений БД выбрасывается из памяти и прозрачно читается
   заново. Работает только вместе с `low_memory`.

7. ✅ **Ленивая очередь** — `lazy_queue "yes"` + `max_loaded_songs N`
   (уровень конфига, не блока database). Очередь хранит только URI,
   `DetachedSong` подгружается в `Queue::Get()` и вытесняется при
   превышении лимита. Полное описание — `doc/user.rst`.
   - `Queue::Item` = 40 байт: `uri` (`string_view` в `UriPool`) + `song`
     (может быть nullptr) + id/version/priority
   - `Get()` вызывает `LoadLazy()` → `DatabaseDetachSong()`
   - `Append()` в lazy-режиме не аллоцирует `DetachedSong` для BD-треков
   - Не-BD треки (absolute URI, remote) всегда хранятся полностью
   - `Item` перемещаем и имеет destructor — безопасное владение song
   - `EvictExcess(protect)` вызывается после завершения команды клиента,
     вытесняет с **конца** очереди, пропуская играющий/поставленный в очередь
     (`ScheduleQueueEviction()` в `Partition.hxx`), затем `malloc_trim(0)` —
     так освобоженные страницы действительно уходят в ОС (`ff28ba1e3`)
   - `TagModified()` / `StaleSong()` не загружают ленивые песни ради
     сравнения URI

8. ✅ **`SongArena`** — bump-аллокатор `DetachedSong` в блоках mmap по 2 МиБ
   (`src/song/SongArena.*`, коммиты `98978296e`, `7cb00314e`). Блок
   освобождается через `munmap`, когда в нём не остаётся живых объектов;
   владение ареной лежит в самом `DetachedSong` (`Destroy()`, `owns_uri`),
   поэтому `Queue::Item` не хранит указатель на арену (`16587b6a2`).

9. ✅ **`UriPool` v2** — одна резервация `PROT_NONE | MAP_NORESERVE` на
   256 МиБ, растущая коммитами по 256 КиБ, плюс плоская хеш-таблица с
   открытой адресацией вместо `deque<string>` + `unordered_map`
   (`a4b8655ea`). `Clear()` = один `munmap`.

### Измеренный эффект

Реальная библиотека, `low_memory` + `idle_unload_timeout` + `lazy_queue`,
замер `VmRSS` по smaps без профайлеров:

| Точка | RSS |
|-------|-----|
| После старта (БД ещё не тронута) | 7.3 МиБ |
| Первый запрос к БД | 45.3 МиБ |
| Пик при активном чтении тегов всей очереди | 55.9 МиБ |
| **Простой, БД выгружена** | **19.5 МиБ** (было 41.8 МиБ) |
| После повторной загрузки | 19.5 МиБ |

Куча в использовании после выгрузки: 32.7 → 2.6 МиБ (52727 позиций).
Сегменты в простое: 9.8 МиБ anon-mmap (резерв `UriPool`) + 7.0 МиБ
file-backed + 2.6 МиБ куча.

Пик при активном чтении почти не изменился (57.0 → 55.9 МиБ) — это ожидаемо:
выигрыш не в размере живых данных, а в том, что вне активности они не
занимают память вообще. Проверка на ASAN (2500 треков, load / полное чтение
тегов с вытеснением, move, shuffle, random, del, crop, clear, два цикла
выгрузка/загрузка, TERM) — ни одного сообщения санитайзера.

### Дальнейшие шаги

- ⬜ **jemalloc** — замена glibc malloc на jemalloc (в nixpkgs как
    `pkgs.jemalloc`); эффект теперь скромный, куча в простое — 2.6 МиБ
- ⬜ **free-list в `SongArena`** — сейчас 64 выживших объекта держат весь
    блок в 2 МиБ от `munmap`
- ⬜ **Вытеснение при `KILL`/`FINISH`/`CLOSE`** — `ScheduleQueueEviction()`
    не вызывается из `src/client/Read.cxx` на этих исходах команды
- ⬜ **`std::list→ring buffer`** (P1 из аудита) — httpd output, snapcast

**Известные проблемы:**
- Android-сборка не портирована на cmake (нужен NDK toolchain)
- Юнит-тесты (`test/`, 129 файлов) не подключены к сборке и не выполняются;
  Linux-сборка в CI отсутствует
- Локальные коммиты не запушены в `origin/master` (счётчик здесь не указываем —
  он устаревает с каждым коммитом; актуальный: `git rev-list --count
  origin/master..HEAD`)

