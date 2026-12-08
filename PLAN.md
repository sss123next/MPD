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
- ⬜ `test/CMakeLists.txt` — набор переписывается **по решению**, старые 129
  файлов как есть не воспроизводим.  Каркас meson-эталона сохранён: doctest +
  trompeloeil из nixpkgs, один исполняемый на область, список исходников
  внутри области гейтится теми же признаками, что и сама библиотека, пустых
  сьютов в наборе нет.  Из пятнадцати тестов, которые регистрировал meson
  (`test(` по всему `test/` в 174a842f^), перенесены двенадцать — все, кроме
  трёх `test_archive_*` (причины в «Известных проблемах»).  Одиннадцать
  gtest-файлов нашли себе места: `TestAudioFormat` + девять `test_pcm_*` →
  `test/pcm`, `TestIcu` → `test/icu` (разобран на два), `TestIdTable` →
  `test/queue`, `TestDatabaseLoad` → `test/db`, `TestOggEncoder` →
  `test/encoder`, `TestStringFilter` и `TestTagSongFilter` → `test/song`,
  четыре входных потока → `test/input`.  Написано заново то, чего в
  meson-выборке не было вовсе: адреса, URI, пути, буферное чтение, разбор
  настроек, теги и mix-ramp, декодеры и плейлисты, обе половины simple-БД —
  разбор и запись, — чтение bzip2-архива, whitelist тегов стикеров со
  сборкой их фильтров, виртуальное дерево монтирований вместе с реестром
  плагинов хранилищ, живой протокол поверх сокета, фильтры аудиотракта
  (цепочка, реестр, routes, convert/volume/normalize) и пул чанков,
  конфигурация аудио-выхода вместе с реестром его плагинов и согласованием
  формата (устройство в этом сьюте — фиктивное).  В `src/output` не покрыт
  один `State.cxx` (сохранение и чтение `audio_device_state:`): обе его
  функции принимают `MultipleOutputs`, а это уже плеер, а не область.  Мерка
  снята `nm -u` с объектов `output_glue`: `MultipleOutputs.cxx` требует
  `MusicPipe::Push/Clear/Shift`, `MusicChunkInfo::CheckFormat` и половины
  `AudioOutputControl`, `Control.cxx` — `AudioOutputSource`, `Thread::Join`,
  `SharedPipeConsumer`, `Mixer::LockOpen`, а `OutputCommand.cxx` дотягивает до
  `PlayerControl::LockUpdateAudio` и `Instance::FindOwningPartition`.  Тащить
  в юнит-тест тред вывода и очередь чанков ради разборки одной строки —
  неверное соотношение; то же самое по силам только `test-live`.
  Вызовов `add_test` 31, а регистрируются 26 в конфигурации без опциональных
  зависимостей (мерялось: «100% tests passed out of 26»), 28 при
  `-DENABLE_ICU=ON -DENABLE_SQLITE=ON`, 27 при `-DENABLE_OPUS=ON` и 27 при
  `-DENABLE_BZIP2=ON`; при `-DENABLE_FFMPEG=ON` остаётся 26 — ffmpeg-половинка
  входит в источники
  уже существующего `test-decoder` (кейсов в нём с флагом становится 6/52
  вместо 2/16), нового вызова `add_test` не появляется; тот же фокус у
  `test-sticker`, у которого без SQLite собирается только половина
  источников — 3 кейса / 62 проверки вместо 7 / 151; живой сьют появляется
  только если `MPD_TEST_MPD` была
  задана ещё до `cmake`
- ✅ `test/fuzzer/CMakeLists.txt` — создан; `-DBUILD_FUZZER=ON` конфигурируется,
  собирается (0 предупреждений), прогоняется.  Обе объявленные опции теперь
  действительно читаются: `BUILD_FUZZER` подключает каталог, `LIBFUZZER`
  выбирает режим.  Режим берётся из ПРОВЕРКИ `-fsanitize=fuzzer,address,undefined`
  (`check_cxx_compiler_flag` линковал сниппет, то есть «флаг есть» = «линкается»),
  а не из догадки о компиляторе: в dev-шелле этого дерева GCC 16.2.0, он отвечает
  «unrecognized argument to -fsanitize= option»; на clang 21.1.8 ответ тоже «нет»
  — `-print-runtime-dir` указывает в каталог, где fuzzer-архивов нет, линковка
  падает на `undefined reference to __sanitizer_cov_8bit_counters_init`, хотя
  архив в store compiler-rt рядом лежит.  Без libFuzzer цель собирается
  `StandaloneDriver.cxx` (прогон `test/fuzzer/corpus/` с address+undefined на
  месте, теряется только генерация входов); сам libFuzzer проверен отдельно — те
  же TU с подлинкованными вручную архивами: корпус принят, 400 счётчиков
  coverage, 322791 прогон за 21 с.  Корпус в ctest НЕ зарегистрирован намеренно:
  фаззер — не тест, а прогон пустого каталога выглядел бы как «Passed».
  Красное-перед-зелёным измерено: мутация `cue_next_unsigned`
  (`IsDigitASCII(src.front())` вместо `IsDigit(src)`) даёт на `no-eol.cue`
  `AddressSanitizer: heap-buffer-overflow` и rc=1; откатано.
- ⬜ `systemd/CMakeLists.txt` — не создан: `-DENABLE_SYSTEMD=ON` падает на
  `add_subdirectory(systemd)` (`CMakeLists.txt:770`), юниты не устанавливаются
- ⬜ `win32/CMakeLists.txt` — не создан; пустые блоки с комментарием
  «Will be done in win32/» остались в `CMakeLists.txt:730` и
  `src/CMakeLists.txt:257` — ресурс с иконкой и версией exe не генерируется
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

## Этап 6: Аудит кода и оптимизация ✅ (закрыт: критическое + Priority 2/3)
- ✅ Проведён анализ (STAGE6-REPORT.md)
- ✅ Исправлены критические проблемы (C1–C7):
  - RAII для raw new[]/delete[] (MadDecoder, ShineEncoder, Tag, Queue и др.)
  - FfmpegIo buffer leak
  - PcmNormalizer, IcyMetaDataParser — std::vector/string
- ✅ Сырого `new[]` в `src/` не осталось: Q8/Q9 и четыре места, которые аудит
  пропустил (AlsaOutput `silence`, `PeriodBuffer`, OpusEncoder `buffer`,
  OpusDecoder `output_buffer`) — `72b9f8613`
- ✅ Performance (Priority 2): P2/P8/P11/Q7 — `204812abe`; P1 (очереди httpd и
  snapcast на `std::deque`) и P10 (`PlaylistVector` → `std::vector`) —
  `0095b1fce`; P3/P4/P9 разобраны и отклонены с обоснованием в отчёте
- ✅ Code Quality (Priority 3): C8/Q4 — API энкодеров возвращает
  `std::unique_ptr<PreparedEncoder>`, `PreparedEncoder::Open()` →
  `std::unique_ptr<Encoder>` (`a2b996c9d`); Q1 (C-casts), Q3 (`#include
  <string.h>`: 103 файла → 2), Q5 (`sscanf`), P7 (`sprintf`) — `2b4549214`;
  вторая половина C8 — `AudioOutputPlugin::init` / `ao_plugin_init()` отдают
  `std::unique_ptr<AudioOutput>`, 26 фабрик вывода плюс четыре таймера на
  `std::optional` (`4a0fc25f3`); Q6 — мёртвая `strcpy`-обёртка
  `UnsafeCopyString` удалена (`189b2195a`)
- ⬜ Открыто: P5 (один мьютекс в `EventLoop`), P6 (нет лимита на размер
  элемента в `RemoteTagCache`), P12 (`thread_local`), Q10 (контракты
  потокобезопасности в комментариях), Q11 (итераторы через вызовы в
  `CompositeStorage`)
- Статус каждого пункта аудита по файлам и строкам — в таблице
  «Current Status» отчёта STAGE6-REPORT.md
- ✅ Проверка финального состояния: `build/` (166 целей), `build-full/`
  (645 целей) и `build-asan/` (645 целей) собираются без ошибок; два ASAN-прогона
  на реальной библиотеке (64230 файлов / 52727 записей БД) — ленивая загрузка +
  выгрузка, очередь на 2500 треков, move/shuffle/del/crop/clear, три цикла
  unload — и прогон путей энкодеров (`recorder` с фиксированным `path` и с
  `format_path`, `httpd` + `opus`): ни одного отчёта санитайзера. Завершение по
  `SIGTERM` — 1 с (замер по pid, который запустил харнесс; «две минуты
  teardown» оказались меркой, снятой с живого остатка прошлого прогона —
  `pgrep` перечисляет по возрастанию pid, а PID 1 здесь зомби не подбирает)
- 🐞 Проверка нашла четыре дефекта этого форка (подробно в STAGE6-REPORT.md,
  раздел «Defects found while verifying»); все исправлены. **V1** — `shout`
  собирался и линковался, но не регистрировался (`ENABLE_SHOUT` против
  guard-макроса `HAVE_SHOUT`, которого `src/output/CMakeLists.txt` не задаёт),
  любая конфигурация с `type "shout"` обрывала запуск — `e37494530`, там же
  `HAVE_OSX` (тот же дефект на macOS). Три в `SimpleDatabase`: **V2** —
  `assert(false)` в `LoadIfNeeded()` на «не low_memory и БД не загрузилась»
  (debug-сборка не стартовала вообще); **V3** — там же в `low_memory`
  неустранимое состояние после испорченного файла БД (каждая команда кидала
  `Database corrupted`); **V4** — 160 байт утечки на объект БД при завершении
  (`Unload()` пересоздаёт `root`, освобождать его стало некому)
- ✅ **V5** — аудит всех 58 guard-макросов (`#cmakedefine` во всех
  `src/**/Features.h.cmake`) нашёл ещё три незакрытых рассогласования того же
  класса, что V1. Живой: `ENABLE_MIKMOD` против `ENABLE_LIBMIKMOD` — в
  `build-full/` и `build-asan/` стоит `ENABLE_MIKMOD=ON`, `MikmodDecoderPlugin.cxx`
  собирается и определяет `mikmod_decoder_plugin`, а в `DecoderList` запись
  сторожится макросом с `LIB` в имени, которого никто не задаёт, — в
  `build-full/src/mpd` символ `mikmod_decoder_plugin` не встречается вообще (при
  присутствующем `modplug_decoder_plugin`). Ещё два — `ENABLE_BZIP2` против
  `ENABLE_BZ2` (там же отсутствует и само обнаружение: `bz2` линкуется голым
  именем, `bzlib.h` в dev shell нет) и `HAVE_TREMOR` (`ENABLE_TREMOR` не
  подвязан ни к чему, `${VORBISIDEC_LIBRARIES}` не заполняется нигде). Все три
  закрыты в этом прогоне: `91a6a8693`, `9f74cf231`, `790473107` — правкой CMake,
  без переименования guard-ов (имена upstream осознанные); замеры у каждого пункта
  ниже и в STAGE6-REPORT.md

---
**Прогресс:** Этапы 1, 2 и 4 завершены полностью. Этап 3 завершён для `src/` и
для обвязки `test/` + `test/fuzzer/`; `systemd/`, `win32/`, `android/`
не перенесены, см. пункты ⬜ выше. Этап 5 закрыт, кроме ресурса exe (5.3.7), и
закрыты все найденные при проверке дефекты V1–V6: `e37494530` (V1),
`ea88125c7` (V2+V3), `e629ab0cc` (V4), `91a6a8693` + `9f74cf231` + `790473107`
(V5), `1da757d48` (V6). Пункт про `output/plugins/ShineOutputPlugin.cxx` был
фантомом этого документа — файла не существовало никогда. Этап 6 закрыт: критическое (C1–C7), Priority 2 целиком разобрана (P1/P2/P8/P10/P11
исправлены, P3/P4/P9 отклонены по мотивам из отчёта), Priority 3 — C8 в обеих
половинах (энкодеры `a2b996c9d`, вывод `4a0fc25f3`), Q1, Q3, Q5, Q6, Q7 сделаны;
открыты P5, P6, P12, Q10, Q11 (см. «Still open» в отчёте). Три гонки вокруг
монтирования и таймера бездействия закрыты (`51e01e25d`, `8357e91b9`; третья при
разборе гонкой не оказалась — см. V6 в отчёте), обнаружение у
`ENABLE_VORBIS_DECODER` добавлено (`d8aa79853`).  Проверка этих правок вскрыла ещё
два дефекта ленивой загрузки, оба исправлены и воспроизведены санитайзером:
`cadde02bd` (висячий `root` в `Open()`) и `b0b502f61` (разбор дерева в
`LoadIfNeeded()` во время обновления).
Проект собирается cmake+ninja на Linux с поддержкой
Windows (юникодный вывод, имена тредов, GitHub CI); юнит-тесты в набор есть,
но собираются и прогоняются только при `-DBUILD_TESTING=ON`, в CI — никогда;
Linux-сборка в CI отсутствует (единственный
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
- ✅ ~~**`AudioOutputPlugin::create` / `OutputPlugin::init`** — отдают сырые
    `AudioOutput *` / `Output *`~~ — сделано в `4a0fc25f3`: поле
    `AudioOutputPlugin::init` и обёртка `ao_plugin_init()` отдают
    `std::unique_ptr<AudioOutput>`, 26 фабрик переведены, четыре таймера
    (null/fifo/httpd/snapcast) с ручного `new`/`delete` на `std::optional`.
    Формулировка пункта описывает один API: отдельного `OutputPlugin::init` в
    этом дереве нет. Наследование от `AudioOutput` закрытое, поэтому
    `std::unique_ptr<X>` в `std::unique_ptr<AudioOutput>` не конвертируется и
    каждая фабрика строит базовый тип сама. В сборку этого форка входят 11
    плагинов вывода из 26 — остальные проверялись `-fsyntax-only` (oss, openal,
    sndio) или чтением (ao, tinyalsa, osx, solaris, winmm, wasapi, sles)
- ✅ ~~**V1: вернуть `shout`** — одна строка в `src/output/CMakeLists.txt`:
    `if(ENABLE_SHOUT) set(HAVE_SHOUT 1) endif()`; сейчас плагин собирается и
    линкуется, но не попадает в `audio_output_plugins[]`, и конфигурация с
    `type "shout"` обрывает запуск («No such audio output plugin: shout»)~~ —
    исправлено в `e37494530`, там же `HAVE_OSX` (та же одна строка; на Linux не
    проверяется — `IS_DARWIN` ложен). Приписка про `output/plugins/ShineOutputPlugin.cxx`
    была выдумана этим же документом: файла нет в дереве, а `git log --all` по тому
    пути не даёт ни одного коммита — т.е. его никогда не существовало. Единственный
    потребитель libshine — `src/encoder/plugins/ShineEncoderPlugin.cxx`, он и
    подвязан (`src/encoder/plugins/CMakeLists.txt:30,66`), и зарегистрирован
    (`nm -C build-full/src/mpd | grep -c shine_encoder_plugin` = 1)
- ✅ ~~**V5: три незакрытых guard-макроса** (тот же класс, что V1; аудит всех 58
    `#cmakedefine` во всех `src/**/Features.h.cmake`)~~ — закрыты все три, каждый
    своим коммитом, и все правкой CMake: имена guard-ов в upstream осознанные
    (`decoder_features.set('ENABLE_LIBMIKMOD', …)`, `archive_features.set('ENABLE_BZ2', …)`),
    так что переименование guard-а переехало бы баг, а не закрыло его.
    **`91a6a8693`** — `ENABLE_MIKMOD` → `ENABLE_LIBMIKMOD`; `Features.h:15`
    `/* #undef */` → `#define`, `nm -C build-full/src/mpd | grep -c
    mikmod_decoder_plugin` 0 → 1; на ASAN-бинарнике один и тот же настоящий S3M из
    пакета pingus до правки узнаётся только как `.s3m`, после декодируется и под
    `.uni` (`build/mikmod.sh`).
    **`9f74cf231`** — `ENABLE_BZIP2` → `ENABLE_BZ2` плюс само обнаружение, которого
    не было вовсе: `.pc` файла у bzip2 нет, поэтому `mpd_find_library(BZIP2 bz2 …)`
    (как `c_compiler.find_library` в meson), а не `mpd_find_package`; проверено
    вживую — `inner.s3m.bz2` из `add → No such directory` превращается в
    `player: played "inner.s3m.bz2/inner.s3m"`.
    **`790473107`** — tremor: не было ни обнаружения `libvorbisidec`
    (`${VORBISIDEC_LIBRARIES}` не заполнялся нигде), ни `HAVE_TREMOR`, ни
    регистрации — `ENABLE_VORBIS_DECODER` сторожил и исходники, и запись в
    `DecoderList`, т.е. даже с первыми двумя исправлениями tremor линковал бы
    декодер, отсутствующий в реестре. По meson-ораклу
    (`src/decoder/plugins/meson.build:40-46`) tremor — не второй декодер:
    `ENABLE_VORBIS_DECODER` выводится там из внутреннего `vorbis_dep`, который
    meson находит и для `libvorbisidec`; потому опция остаётся выключенной, а
    исходники, линка и регистрация сторожатся `ENABLE_VORBIS_DECODER OR
    ENABLE_TREMOR`. Проверено на трёх конфигурационных деревьях: нет библиотеки →
    самотключение + оба `#undef`; вместе с `ENABLE_VORBIS_DECODER` → ровно тот же
    `FATAL_ERROR`, что у meson; заглушка `vorbisidec.pc` → оба `#define`,
    `-lvorbisidec` в линк-строке при нуле `-lvorbis`, и include-дир дошёл до
    `INCLUDES` всех четырёх нужных `.o` (без него сборка tremor не собралась бы, а
    OFF-сборка этого дефекта не показывает). Позитивная ветка не собираема:
    `nixpkgs#tremor` удалён («removed because it is unmaintained»), так что это
    доказательства уровня configure/линк-строки, а не собранный декодер
- ✅ ~~**V5-остаток: у `ENABLE_VORBIS_DECODER` нет собственного обнаружения**~~ —
    исправлено в `d8aa79853`.  Libvorbis ищется под именем `ENABLE_VORBIS`, которое
    ни один `option()` не объявляет и ни один исходник не читает (пользователи
    библиотеки называются `ENABLE_VORBIS_DECODER` и `ENABLE_VORBISENC`), поэтому
    теперь `if(ENABLE_VORBIS_DECODER OR ENABLE_VORBISENC) set(ENABLE_VORBIS ON)`, а
    промах проба гасит оба запроса обратно (`SELF-DISABLE`).  Заодно из `flake.nix`
    убран `-DENABLE_VORBIS=ON`, который эту пару держал на месте только внутри
    flake.  Проверены три ветки: запрос + libvorbis (декодер в линк-строке),
    запрос без libvorbis (_both_ опции гасятся, в `build.ninja` ни `vorbis`-, ни
    `vorbisidec`-строк), отсутствие запроса (как раньше)
- ✅ ~~**V6: `SimpleDatabase::Unload()` освобождал дерево без db_mutex**~~ —
    исправлено в `1da757d48`. Доказательство — топология тредов, а не тайминг:
    `updating` на экземпляр, а `db_mutex` один на все базы; `StartThread`
    (`db/update/Service.cxx:159`) ставит флаг на `next.db`, т.е. при обновлении
    монтирования — на смонтированный экземпляр (:199), тогда как таймер бездействия
    и его флаг принадлежат корневому; а тред обновления берёт глобальный мьютекс в
    шести местах (`db/update/Walk.cxx:59,135,239,414,436,551`) и обходит под ним
    дерево. Теперь `OnIdleUnload()` зовёт `UnloadLocked()` (`ScopeDatabaseLock` +
    `Unload()`); `Close()` намеренно остаётся без мьютекса — смонтированная база
    попадает в него из деструктора монтирующего `Directory`, т.е. уже под замком.
    Репродуктора нет, и четыре попытки ASAN его не дали: окно требует
    `low_memory` + монтирование + обновление именно его, клиентские команды с
    таймером живут в одном треде (`Partition.cxx:38` вешает `ClientListener` на
    `instance.event_loop`), и обходы коротки (`listall` на 12000 треков = 17 мс при
    зерне таймера ~1 с, `build/walktiming.sh`). После правки — регрессия: 24000
    треков, 8 итераций, 5 выгрузок прошли через `UnloadLocked()`, отчётов
    санитайзера нет, чистый `SIGTERM`
- ✅ ~~**Три гонки рядом с V6, найдены и не исправлены**~~ — закрыты, причём
    одна при разборе гонкой не оказалась.  `LockUmountSteal()` возвращала
    `DatabasePtr`, чей деструктор дорабатывал уже после снятия `ScopeDatabaseLock`,
    т.е. последний `delete` дерева происходил без замка; в `51e01e25d` смонтированная
    база закрывается и уничтожается внутри `Unmount()` под `db_mutex`.
    `TouchAccess()` звал `CoarseTimerEvent::Schedule()` из того клиентского треда,
    где был последний доступ, что `CoarseTimerEvent.hxx` запрещает прямым текстом
    («all methods must be called from the thread that runs the #EventLoop»);
    в `8357e91b9` перепостановка таймера ушла в его собственный цикл через
    `InjectEvent`.  А `Directory::~Directory()` (`Directory.cxx:42`), гасящий
    `mounted_database` вне db_mutex, гонкой не является: к моменту деструктора
    экземпляр никому не доступен (монтирующий `Directory` сам умирает, а `Close()`
    утверждает `borrowed_song_count == 0`), и клиент, переходящий через точку
    монтирования, стоит в смонтированном дереве под db_mutex — `Directory::Walk()`
    отпускает замок ровно затем, чтобы `Visit()` на монтировании взял его снова, а
    `WalkMount()` (`Mount.cxx:51-88`) не блокируется вовсе.  Остаток темы, который
    действительно читает дерево вне замка: `db/update/Service.cxx:72,83` и `:195,199`
    берут `LookupDirectory()` под `ScopeDatabaseLock` (`:68`, `:191`), а
    `lr.directory` и `mounted_database` разыменовывают уже после блока; на практике
    недосязаемо, потому что `CancelMount()` присоединяет тред обновления.  Это
    ровно тот контракт, который записан в `db/DatabaseLock.hxx`: «Obtain the global
    database lock.  This is needed before dereferencing a #song or #directory»
- ✅ ~~**V2: `SimpleDatabase::LoadIfNeeded()`** — `assert(false)` на «не
    low_memory и загрузка в `Open()` не удалась»~~ — исправлено в `ea88125c7`:
    `loaded = true` в `catch` внутри `Open()` (дерево там и правда корректное
    пустое, `mtime` остаётся `min()`, т.е. первая же `update` перестроит БД —
    ровно как в upstream). Репро до: `assert 'false' failed` + `SIGABRT` на отсутствующем
    `db_file`; после: MPD стартует, `lsinfo`/`ls`/`stats`/`update` = ok, файл БД
    пересоздан (296 байт), чистый `SIGTERM`, перезапуск читает новую БД
    (`mpc find "*"` синтаксически неверен — `find` требует пары `<тег> <строка>`,
    так что этой проверки в списке нет)
- ✅ ~~**V3: он же в `low_memory`** — ленивая `Load()` бросала наружу и
    оставляла `loaded == false`~~ — исправлено рядом: `LoadIfNeeded()`
    перехватывает исключение, логирует, ставит пустое дерево и `loaded = true`.
    Без этого испорченный файл БД ронял **каждую** последующую команду
    (`Database corrupted` на каждом обращении, каждый раз с новым чтением файла).
    Репро: `build/dbfix2.sh` (4 КиБ `/dev/urandom` вместо БД, оба режима) —
    после правки `ls`/`stats`/`lsinfo` = ok, sanitizer чист
- ✅ ~~**V4: утечка корня БД на завершении**~~ — `e629ab0cc` заменил
    `delete root` в `Close()` на `Unload()`, а `Unload()` держит валидный пустой
    `root` (в `GetRoot()` ходят без загрузки), и последний корень стал ничейным:
    160 байт на объект БД (`LeakSanitizer`: `Instance::~Instance` → `Unload` →
    `NewRoot`). Лечится `~SimpleDatabase() { delete root; }`. Воспроизведено на
    **здоровой** БД при обычном `SIGTERM`, т.е. к V2/V3 отношения не имеет
- ✅ ~~**`Unload()` освобождает дерево без `db_mutex`**~~ — закрыто в
    `1da757d48` (детали в V6 выше): `OnIdleUnload()` зовёт `UnloadLocked()`
    (`ScopeDatabaseLock` + `Unload()`), а требование держать замок записано в
    декларации `Unload()` — «либо держите `db_mutex`, либо знайте, что внутри
    дерева никого нет».  Две ASAN-попытки (`build/unloadrace.sh`,
    `build/unloadrace2.sh`) не дали отчёта и до правки: окно было узким, но
    закрывает его замок, а не отсутствие репро
- ✅ ~~`std::list→ring buffer` (P1 из аудита) — httpd output, snapcast~~ —
    сделано в `0095b1fce`: обе очереди теперь на `std::deque`
    (`std::queue<PagePtr, std::deque<PagePtr>>`, `SnapcastChunkQueue`);
    кольцевой буфер не понадобился — он потребовал бы политики переполнения
    (дроп аудиоданных) там, где список просто рос

**Известные проблемы:**
- Android-сборка не проверена: условия были не те — пять `if(ANDROID)`
  переведены на `IS_ANDROID` в `78107a786` (переменной `ANDROID` в CMake не
  бывает), но NDK-тулчейна локально нет, так что этап закрыт только на уровне
  исходников
- Юнит-тесты (`test/`, 163 файла в git, из них 143 `.cxx`; мерка —
  `git ls-files test/`) переписываются **по решению**, а не переносятся как
  есть.  Дырка с конфигурацией закрыта: `test/CMakeLists.txt` есть,
  `-DBUILD_TESTING=ON` настраивается и прогоняется (сборка и прогон —
  вне `/home`, он примонтирован `noexec`).  В наборе 31 вызов `add_test`;
  зелёных 26 в конфигурации без опциональных зависимостей, 28 при
  `-DENABLE_ICU=ON -DENABLE_SQLITE=ON`, 27 при `-DENABLE_OPUS=ON` и 27 при
  `-DENABLE_BZIP2=ON`; числа сняты `ctest -N`, состав областей разобран в
  пункте этапа 3.
  `test/fuzzer/` закрыт: `CMakeLists.txt` есть, `-DBUILD_FUZZER=ON`
  конфигурируется и собирается (см. ✅ этапа 3)
- `src/memory/HugeArray.hxx`: три члена не компилируются при инстанцировании.
  `operator==`/`operator!=` сравнивают член-`std::span` с `nullptr`, а
  move-конструктор присваивает ему `nullptr`; ни сравнений `span` с `nullptr`
  (как и `span` с `span`), ни присваивания из `nullptr` в C++20 нет.  Меряется
  тремя изолированными пробами на gcc 16.2.0 `-std=c++23` и повторно сборкой
  `test-memory` — первая версия теста эти члены использовала и не собралась.
  Сборке дерева это не мешает: `mpd` ни одного из трёх не инстанцирует, а
  шаблонный член компилируется только в точке использования.  Правка не
  внесена — правка production-кода не согласована; тесты закреплены на том,
  что собирается (`size()` и конверсия в `span`), а причина написана в шапке
  `test/memory/TestHugeArray.cxx`
- Что в тестовый набор не вошло:
  * `test/alsa/TestVolumeMapping.cxx` и `test/alsa/TestPcmCard.cxx` — ни одна
    цель их не собирает: `alsa-lib` в dev-шелле нет (`pkg-config --exists alsa`
    отвечает отказом), а `VolumeMapping.hxx:5` тянет `<alsa/asoundlib.h>`, так
    что даже «чистая математика» шкалы громкости без этих заголовков не
    компилируется.  Перенос требует `alsa-lib` в `flake.nix`, а `TestPcmCard`
    требует ещё и живую звуковую карту
  * `test/upnp/TestUpnpCallback.cxx`, `TestUpnpDevice.cxx`,
    `TestUpnpDirectory.cxx` — `libupnp` в dev-шелле тоже отсутствует
  * два из трёх `test_archive_*.sh` meson-этлона в исходном виде не переносимы:
    они сжимают `meson.build` из корня репозитория (файл удалён в `174a842fc`)
    и зовут бинарник `test/run_input` — источник `test/run_input.cxx` жив, но
    нашим набором не строится.  `libcdio` и
    `zzip` в dev-шелле отсутствуют, поэтому `test_archive_iso9660.sh` и
    `test_archive_zzip.sh` не собрались бы и после починки скриптов.  Третий,
    `test_archive_bzip2.sh`, закрыт не переносом, а новым сьютом
    `test/archive/TestBzip2Archive.cxx` (16 кейсов, 1406 проверок, гейт
    `ENABLE_BZIP2`); сам скрипт удалён
  * ~~ветка записи `db_save_internal()` под тестом не была: нужен настоящий
    `DetachedSong`, а не заготовка~~ — закрыто `test/db/TestDatabaseSave.cxx`
    (7 кейсов, 69 проверок; весь `test-db` — 18 кейсов, 107 проверок, гейтов
    нет: simple-плагин собирается безусловно).  Пинит байты после `info_end`
    (атрибуты песни в порядке `song_save`, блок каталога, `playlist_begin`),
    обе формы `Range:` и то, что незаполненный атрибут в файл не попадает,
    список `tag:` в шапке и строгий round-trip: записанное читается с
    `ignore_config_mismatches=false`, так что шапка обязана совпасть с этой
    сборкой — иначе mpd выбросит собственный кэш при следующем старте.  Ловит
    и ловушку формата: у формата нет места для `Directory::directory_tags`,
    поэтому `Save()` обязан вызывать `RestoreCommonTagsRecursive()` до записи
    (`SimpleDatabasePlugin.cxx:550`) и `ExtractCommonTagsRecursive()` после
    (:596); без первого теряется общий тег каждого каталога — то есть
    Album/Artist у всех треков обычного «альбома в каталоге», — молча и без
    ошибки.  Красное-перед-зелёным: четыре из пяти мутаций (`Target:` в
    `song_save`, сторож `added`, цикл `IsTagEnabled` в шапке, `Time:` в
    `RestoreCommonTags`) уронили ровно ожидаемые кейсы; пятая — убрать
    `if (child.IsMount()) continue;` в `directory_save` — не уронила ничего, и
    это измерение, а не догадка: ни одна строка кэша не выставляет
    `mounted_database` (`DirectorySave.cxx:96-110` принимает до `begin:` только
    `mtime:` и `type:`), так что ветка в тесте задокументирована, а не покрыта.
- Дыры сборки, вскрытые переносом тестов.  Предсуществующие — тесты их только
  обнаружили:
  * ✅ ~~`undefined reference` при линковке тестовой цели, которая называет
    статические либы сама~~ — закрыто, чинилось отдельными коммитами до
    переноса тестов.  Пять дыр, все видны только в конфигурации
    `-DENABLE_BZIP2=ON` (она первая притягивает архивы в тестовую цель), четыре
    измерены на HEAD до правок `test/`, а пятая (`Tag::Clear()`) вскрыта уже
    новым `test-archive`: `tag` объявлен у `input_basic`, `util` объявлен у `log`
    и у `fmt_helpers`, `archive_glue` назвал `archive_api` и `archive_plugins`,
    `archive_api` назвал `config`, и наконец `archive_glue` ↔ `input_glue`
    объявлены взаимозависимыми — цикл настоящий (`Open.cxx` зовёт
    `OpenArchiveInputStream()`, а тот зовёт `OpenLocalInputStream()`), и CMake
    сам заворачивает его в группу.  `src/mpd` ни одной из них не видел:
    `src/CMakeLists.txt` оборачивает свои либы в `-Wl,--start-group`
  * `config.h.cmake:42` (`#cmakedefine HAVE_LIBAVUTIL`) мертва: переменную
    нигде не `set`, и в конфигурации с ffmpeg `config.h` отвечает
    `/* #undef HAVE_LIBAVUTIL */` (замерено в `/tmp/mpdff`).  Код
    (`src/lib/crypto/MD5.cxx`) получает символ из `add_compile_definitions`,
    так что сборку это не ломает — но судить о наличии libavutil по `config.h`
    нельзя
  * `src/lib/sqlite/CMakeLists.txt:1` заводит библиотеку по `ENABLE_SQLITE`,
    `src/CMakeLists.txt:148` заводит стикеры по `SQLITE_FOUND`, а
    `config.h.cmake:53` обещает `ENABLE_SQLITE` по одной только опции.  При
    `-DENABLE_SQLITE=ON` и отсутствующем sqlite3 код стикеров был бы обещан и
    не собран.  Локально невоспроизводимо: sqlite3 3.54.0 в dev-шелле есть, а
    подсунуть «не найдено» через кэш не вышло — `pkg_check_modules`
    перезаписывает `SQLITE_FOUND` (`SQLITE_FOUND:INTERNAL=1` даже при
    `-DSLITE_FOUND=0`).  Записано как чтение кода, а не как замер.  У
    `ENABLE_FFMPEG` такой дыры нет: корень снимает переменную, когда библиотеки
    не нашлись (`CMakeLists.txt:587`)
- Linux-сборка в CI отсутствует: из workflow'ов существует только
  `.github/workflows/release-windows.yml`
- Локальные коммиты не запушены в `origin/master` (счётчик здесь не указываем —
  он устаревает с каждым коммитом; актуальный: `git rev-list --count
  origin/master..HEAD`)

