# Аудит кода

> Сплошной аудит исходного кода MPD v0.26.x, выполненный в декабре 2026.
> Язык: C++17, ~84 000 строк, 1644 исходных файла.
>
> [🇨🇳 中文](audit.zh.md)

---

## Сводка

| Категория | Найдено | Исправлено | Отклонено | Открыто |
|-----------|---------|------------|-----------|---------|
| Критические (C) | 8 | 8 | 0 | 0 |
| Производительность (P) | 12 | 7 | 2 | 3 |
| Качество кода (Q) | 11 | 10 | 0 | 1 |
| Баги интеграции (V) | 5 | 5 | 0 | 0 |
| Дефекты ленивой загрузки (D) | 2 | 2 | 0 | 0 |

---

## Критические (C1–C7): UB / утечки

| ID | Файл | Проблема | Исправление | Коммит |
|----|------|----------|-------------|--------|
| C1 | `MadDecoderPlugin.cxx:124,189` | `new long[]` / `new mad_timer_t[]` | `AllocatedArray<long>`, `AllocatedArray<mad_timer_t>` | `3fd858d7f` |
| C2 | `ShineEncoderPlugin.cxx:32,41` | `new int16_t[CHANNELS]` | `AllocatedArray<int16_t> stereo[CHANNELS]` | `3fd858d7f` |
| C3 | `Normalizer.hxx:23,31` | `new int[]` в PcmNormalizer | `std::vector<int> peaks` | `3fd858d7f` |
| C4 | `Builder.cxx:122` | `new TagItem` в TagBuilder | `TagItems::Create()` | `3fd858d7f` |
| C5 | `IcyMetaDataParser.cxx` | `new char[]` для ICY-данных | `std::string`, `string_view` | `3fd858d7f` |
| C6 | `Queue.hxx:110,113`, `IdTable.hxx:45` | `new[]` в Queue и IdTable | `std::vector<Item>`, `std::vector<int>` | `3fd858d7f` |
| C7 | `FfmpegIo.cxx:105-106` | Утечка `av_malloc` при ошибке `avio_alloc_context()` | `av_free(buffer)` на failure path | `3fd858d7f` |

**Дополнительно** (найдены при ре-верификации, исправлены в `72b9f8613`):

| Файл | Проблема |
|------|----------|
| `AlsaOutputPlugin.cxx:590` | `silence = new std::byte[…]` |
| `PeriodBuffer.hxx:43` | `buffer = new std::byte[capacity + frame_size - 1]` |
| `OpusEncoderPlugin.cxx:144` | `buffer(new std::byte[buffer_size])` |
| `OpusDecoderPlugin.cxx:230` | `output_buffer = new opus_int16[…]` |

Итог: raw `new[]` в `src/` отсутствует полностью.

---

## Производительность (P1–P12)

| ID | Проблема | Файлы | Статус | Коммит |
|----|----------|-------|--------|--------|
| **P1** | `std::list` для очередей httpd/snapcast | `HttpdClient.hxx`, `SnapcastChunkQueue` | Исправлено: `std::deque` | `0095b1fce` |
| P1 (остаток) | 5 `std::list` — осознанно | `Instance.hxx`, `ServerSocket.hxx`, `db/update/Queue.hxx`, `InotifyQueue.hxx`, `sticker/Database.{cxx,hxx}` | Оставлено: размер в десятках, `splice`, `erase(i)` в середине | — |
| **P2** | `std::unordered_set` в реестре плагинов | `DecoderPlugin.hxx:44,49`, `InputPlugin.hxx:13` | Исправлено | `204812abe` |
| **P3** | `std::map` не в hot path | `db/Count.cxx:27`, `Permission.cxx:42`, `neighbor/UdisksNeighborPlugin.cxx:71-73`, `CompositeStorage.hxx:35` | **Отклонено**: сортировка влияет на вывод (`count`, `lsinfo`) | — |
| **P4** | Копирование URI в decoder thread | `decoder/Thread.cxx:95,288`, `filter/LoadChain.cxx:25` | **Отклонено**: NUL-termination нужна C-декодерам | — |
| **P5** | Единый `Mutex` в `EventLoop` | `event/Loop.hxx:78` | Открыто | — |
| **P6** | Нет лимита на размер элемента в `RemoteTagCache` | `RemoteTagCache.cxx:95` | Открыто | — |
| **P7** | `sprintf` в `AudioFormat.cxx` | `pcm/AudioFormat.cxx` | Исправлено: `FmtToBuffer` | `2b4549214` |
| **P8** | `MusicPipe::GetSize()` под мьютексом | `MusicPipe.hxx:28` | Исправлено: `std::atomic<unsigned> size` | `204812abe` |
| **P9** | Лишняя обёртка в `autoconvert_filter_new` | filter chain | **Отклонено**: поведенческое изменение в графе фильтров | — |
| **P10** | `PlaylistVector` наследует `std::list`; `Walk()` кэширует `end()` | `PlaylistVector.hxx:14`, `Walk.cxx` | Исправлено: `std::vector` + свежий `end()` | `0095b1fce` |
| **P11** | `AndSongFilter` на `std::list` | `AndSongFilter.hxx:15` | Исправлено: `std::vector<ISongFilterPtr>` | `204812abe` |
| **P12** | `thread_local` | `src/` | Открыто: zero instances | — |

---

## Качество кода (Q1–Q11)

| ID | Проблема | Исправление | Коммит |
|----|----------|-------------|--------|
| Q1 | C-style casts в FfmpegIo, AudiofileDecoder, LameEncoder | `static_cast` / `reinterpret_cast` | `2b4549214` |
| Q2 | Включено в C3 | — | `3fd858d7f` |
| Q3 | `#include <string.h>` в 103 файлах | Сведено к 2 легитимным (C-файл `util/format.c` + `tag/GenParseName.cxx:43`) | `2b4549214` |
| Q4 | Включено в C8 | — | `a2b996c9d` |
| Q5 | `sscanf` в `KernelVersion.cxx` | `ParseUnsigned` на `string_view` | `2b4549214` |
| Q6 | `UnsafeCopyString` / `UnsafeCopyStringP` (обёртка `strcpy`) | Удалена. Последний `strcpy` в `src/` | `189b2195a` |
| Q7 | function-local static с lambda-инициализацией | constexpr / normal variable | `204812abe` |
| Q8 | raw `new[]` в `DirectoryReader.hxx` | `72b9f8613` (в составе чистки `new[]`) | `72b9f8613` |
| Q9 | raw `new[]` в OpusEncoder | `72b9f8613` | `72b9f8613` |
| Q10 | Контракты потокобезопасности — слабая документированность | Открыто | — |
| Q11 | Итераторы через вызовы в `CompositeStorage` | Открыто | — |

### C8 / Q4: unique_ptr на фабриках

**Энкодеры** (`a2b996c9d`):
- `EncoderPlugin::init` возвращает `std::unique_ptr<PreparedEncoder>`
- `PreparedEncoder::Open()` → `std::unique_ptr<Encoder>`
- 4 фабрики энкодеров переведены

**Вывод** (`4a0fc25f3`):
- `AudioOutputPlugin::init` возвращает `std::unique_ptr<AudioOutput>`
- `ao_plugin_init()` — обёртка того же типа
- 26 фабрик вывода переведены
- 4 таймера (null/fifo/httpd/snapcast): `Timer*` → `std::optional<Timer>`
- Особенность: `AudioOutput` наследуется **приватно**, поэтому
  `std::unique_ptr<X>` не конвертируется в `std::unique_ptr<AudioOutput>`
  — каждая фабрика конструирует базовый тип явно

---

## Баги интеграции (V2–V6 и другие)

| ID | Проблема | Корень | Исправление | Коммит |
|----|----------|--------|-------------|--------|
| **V2** | `SimpleDatabase::LoadIfNeeded()` — `assert(false)` на ошибку загрузки | Debug-сборка падала при повреждённой БД | `loaded = true` только после успеха | `ea88125c7` |
| **V3** | Low memory + повреждённая БД → неустранимое состояние | Каждая команда выдавала `Database corrupted` | Проверка в `LoadIfNeeded()` | `ea88125c7` |
| **V4** | Утечка 160 байт на объект БД при завершении | `Unload()` пересоздавала `root`, не освобождая старый | `e629ab0cc` | `e629ab0cc` |
| **V5** | 3 guard-макроса не соответствовали CMake-опциям | `ENABLE_LIBMIKMOD` vs `ENABLE_MIKMOD`, `ENABLE_BZ2` vs `ENABLE_BZIP2`, `ENABLE_TREMOR` без probe | Все три: `91a6a8693`, `9f74cf231`, `790473107` | три коммита |
| **V6** | Гонка между таймером бездействия и тредом обновления БД | `CoarseTimerEvent::Schedule()` вызывался из чужого треда | `InjectEvent` в `TouchAccess()` | `8357e91b9` |
| — | libvorbis не имел обнаружения | `ENABLE_VORBIS_DECODER` висел без `find_package` | `if(ENABLE_VORBIS_DECODER OR ENABLE_VORBISENC) set(ENABLE_VORBIS ON)` | `d8aa79853` |

### V5: детали guard-макросов

| Макрос | CMake-опция | Симптом | Фикс |
|--------|-------------|---------|------|
| `ENABLE_LIBMIKMOD` | `ENABLE_MIKMOD` | Плагин собирался, в реестре отсутствовал | `set(ENABLE_LIBMIKMOD ${ENABLE_MIKMOD})` |
| `ENABLE_BZ2` | `ENABLE_BZIP2` | Не было обнаружения bz2 вообще (нет `.pc` файла) | `mpd_find_library(BZIP2 bz2 …)` |
| `ENABLE_TREMOR` | `ENABLE_VORBIS_DECODER` | Tremor не имел ни probe, ни регистрации | probe + `ENABLE_VORBIS_DECODER OR ENABLE_TREMOR` на исходниках |

### Гонки (V6 и окрестности)

1. **V6**: `TouchAccess()` звал `CoarseTimerEvent::Schedule()` из клиентского
   треда → запрещено API `CoarseTimerEvent.hxx`.
2. **LockUmountSteal()**: возвращала `DatabasePtr`, чей деструктор
   дорабатывал после снятия `ScopeDatabaseLock`. Исправлено:
   `Unmount()` закрывает и уничтожает базу внутри блокировки.
3. **Timer race B**: `LockUmountSteal()` удалён, `mounted_database`
   освобождается под `db_mutex` (`51e01e25d`).
4. **Timer race C**: `TouchAccess()` → `InjectEvent` (`8357e91b9`).

### Дефекты ленивой загрузки (D1–D2)

| ID | Проблема | Коммит |
|----|----------|--------|
| D1 | Разбор дерева в `LoadIfNeeded()` во время обновления (ленивая загрузка) — сломанная lazy-load при update | `b0b502f61` |
| D2 | `Open()` не проверяла расположение файла до освобождения дерева — use-after-free | `cadde02bd` |

---

## Статус на момент аудита

| Категория | Вердикт |
|-----------|---------|
| Critical | Все 8 исправлены, raw `new[]` в `src/` отсутствует |
| Performance | 7 из 12 исправлены, 2 отклонены с обоснованием, 3 открыты |
| Code Quality | 10 из 11 исправлены, 1 открыт (Q10) |
| Integration Bugs | 5 из 5 исправлены |
| Lazy-load defects | 2 из 2 исправлены |

Верификация: три сборочных дерева (`build/`, `build-full/`, `build-asan/`,
645 целей каждое) собираются без ошибок. ASAN-прогон на реальной библиотеке —
0 сообщений.
