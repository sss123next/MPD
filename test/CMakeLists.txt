# Тестовый набор MPD.  Подключается из корня при -DBUILD_TESTING=ON
# (см. CMakeLists.txt); без этой опции каталога нет в конфигурации вовсе.
#
# Структура снята с meson-эталона: он строил ОДИН исполняемый на область, а
# список исходников внутри области гейтил теми же признаками, что и саму
# библиотеку (test/net/meson.build до 174a842f^: TestNet из пяти файлов,
# have_tcp / have_ipv6 / have_local_socket).  Так не приходится дублировать
# #ifdef в CMake и область остаётся одним таргетом.
#
# Правила, нарушение которых даёт не ошибку сборки, а молча неверный
# результат:
#   * общий main — один TU на бинарник (doctest_main.cxx), он компилируется
#     в каждый таргет отдельно; doctest::doctest в nixpkgs — INTERFACE-цель;
#   * число сьютов считаем по вызовам add_test, но якорь обязан допускать
#     отступ: grep -c '^[[:space:]]*add_test(NAME' test/CMakeLists.txt.  Без
#     якоря счётчик завышают собственные комментарии этого файла, где шаблон
#     процитирован (мерилось: 33 вместо 31); якорь «с нуля» теряет вызовы,
#     спрятанные в if (мерилось: 25 — то есть шесть).  Считается по add_test, а
#     не по числу файлов: часть исходников в конкретной конфигурации не
#     участвует и не должна числиться покрытой.  Зарегистрированных тестов
#     всегда меньше: сьют без своей зависимости не регистрируется вовсе.
#   * ctest запускаем только после успешной сборки: cmake продолжает
#     собирать остальные цели после упавшей, а ctest затем показывает
#     «100% tests passed» на устаревших бинарниках.
#
# Живые сьюты (тем, кому нужен запущенный mpd) читают окружение во время
# выполнения и молча пропускаются, если MPD_TEST_MPD не задана (путь к
# сокету или host:port).  MPD_TEST_MPD_MUTATE дополнительно разрешает кейсам
# менять состояние сервера — выставлять её можно только на одноразовом
# экземпляре.  Контракт объявлен заранее, чтобы ctest и запуск бинарника
# руками видели одно и то же окружение; сами кейсы появятся вместе с
# сьютом протокола.
if(NOT DEFINED ENV{MPD_TEST_MPD})
  message(STATUS "mpd tests: MPD_TEST_MPD не задана — живые сьюты будут пропущены")
endif()

# ---- net: адреса ----
#
# Границы повторяют src/net/CMakeLists.txt.  Там переменные называются
# HAVE_TCP/HAVE_UN, но это обычные переменные той директории — в test/ их не
# видно, поэтому гейтимся по кэшированным ENABLE_* (те же самые условия, что
# читает Features.hxx.cmake).  HAVE_IPV6 — исключение: его пишет
# check_symbol_exists() в CMakeCache, отсюда оно видно; вложенность в
# ENABLE_TCP обязательна, IPv6 в этом проекте проверяется только при
# включённом TCP.
set(MPD_TEST_NET_SOURCES "")

if(ENABLE_TCP)
  list(APPEND MPD_TEST_NET_SOURCES
    net/TestBareInetAddress.cxx
    net/TestIPv4Address.cxx
    net/TestMaskedInetAddress.cxx
  )
  if(HAVE_IPV6 AND ENABLE_TCP)
    list(APPEND MPD_TEST_NET_SOURCES net/TestIPv6Address.cxx)
  endif()
endif()

if(ENABLE_LOCAL_SOCKET AND NOT IS_WINDOWS)
  list(APPEND MPD_TEST_NET_SOURCES net/TestLocalSocketAddress.cxx)
endif()

if(MPD_TEST_NET_SOURCES)
  add_executable(test-net doctest_main.cxx ${MPD_TEST_NET_SOURCES})
  # fs/util — как в meson-эталоде (dependencies: net, fs, util); в нашей
  # конфигурации они почти пустые, но ToString/AllocatedSocketAddress
  # опираются на них транзитивно.
  target_link_libraries(test-net PRIVATE
    net fs util
    doctest::doctest trompeloeil::trompeloeil
  )
  add_test(NAME test-net COMMAND test-net)
endif()

# ---- uri ----
#
# Мезон-эталон (test/uri/meson.build до 174a842f^): один TestUri из четырёх
# файлов, зависимости — gtest и uri. Сетевых признаков область не касается,
# поэтому список плоский, без list(APPEND) и гейтов.
add_executable(test-uri doctest_main.cxx
  uri/TestUriExtract.cxx
  uri/TestUriQueryParser.cxx
  uri/TestUriRelative.cxx
  uri/TestUriUtil.cxx
)
# uri тянет util и fmt сама (в том числе для статической библиотеки CMake
# записывает приватные зависимости в секцию линковки), поэтому повторяем
# эталон и не перечисляем лишнего.
target_link_libraries(test-uri PRIVATE
  uri
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-uri COMMAND test-uri)

# ---- util ----
#
# Мезон-эталон (test/util/meson.build до 174a842f^): один TestUtil из
# шестнадцати файлов, зависимости — util и gtest. Гейтов нет.
add_executable(test-util doctest_main.cxx
  util/test_byte_reverse.cxx
  util/TestCircularBuffer.cxx
  util/TestException.cxx
  util/TestIntOverflow.cxx
  util/TestIntrusiveForwardList.cxx
  util/TestIntrusiveHashSet.cxx
  util/TestIntrusiveList.cxx
  util/TestIntrusiveTreeSet.cxx
  util/TestMimeType.cxx
  util/TestRingBuffer.cxx
  util/TestSplitString.cxx
  util/TestStaticVector.cxx
  util/TestStringStrip.cxx
  util/TestTemplateString.cxx
  util/TestTerminatedArray.cxx
  util/TestUTF8.cxx
)
target_link_libraries(test-util PRIVATE
  util
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-util COMMAND test-util)

# ---- time ----
#
# Мезон-эталон (test/time/meson.build до 174a842f^): один TestTime из
# TestConvert.cxx и TestISO8601.cxx, зависимость — time.  Третий файл
# области, TestFileTime.cxx, эталон добавлял только под is_windows
# (он тянет <tchar.h> и WIN32_FILE_ATTRIBUTE_DATA) — повторяем тот же
# гейт, иначе Linux-сборка просто не сконфигурируется.
set(MPD_TEST_TIME_SOURCES
  time/TestConvert.cxx
  time/TestISO8601.cxx
)

if(IS_WINDOWS)
  list(APPEND MPD_TEST_TIME_SOURCES time/TestFileTime.cxx)
endif()

add_executable(test-time doctest_main.cxx ${MPD_TEST_TIME_SOURCES})
target_link_libraries(test-time PRIVATE
  time
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-time COMMAND test-time)

# ---- fs: пути ----
#
# Мезон-эталон (test/fs/meson.build до 174a842f^): TestFs из TestGlob.cxx,
# TestPath.cxx, TestTraits.cxx, TestReservedName.cxx и исходника
# ../../src/fs/ReservedName.cxx; зависимости — fs и gtest.  Двух файлов
# эталона здесь нет намеренно:
#   * TestLookupFile.cxx — переписан: он дёргал LookupFile("config.h") и
#     "src/foo/bar" относительно CWD и создавал ./dummy без удаления, т. е.
#     результат зависел от того, откуда запущен ctest;
#   * TestParsePath.cxx — переехал в test/config/ (ParsePath живёт в
#     src/config/) и переписан: эталон подменял GetHomeDir(), GetUserConfigDir()
#     и даже ConfigData::GetString() своими заглушками, то есть проверял не
#     тот код, который собирается в mpd.
#
# ReservedName.cxx добавлен в исходники таргета, а не берётся из `fs`:
# та цель компилирует его только под IS_WINDOWS (см. src/fs/CMakeLists.txt),
# поэтому на Linux проверка Windows-логики линковалась бы с undefined
# reference.  Мезон-эталон делал ровно так же.
add_executable(test-fs doctest_main.cxx
  fs/TestGlob.cxx
  fs/TestPath.cxx
  fs/TestTraits.cxx
  fs/TestReservedName.cxx
  fs/TestLookupFile.cxx
  ${CMAKE_SOURCE_DIR}/src/fs/ReservedName.cxx
)
target_link_libraries(test-fs PRIVATE
  fs
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-fs COMMAND test-fs)

# ---- config ----
#
# Мезон-эталон (test/config/meson.build до 174a842f^): TestConfig из
# TestParser.cxx и .../src/config/Parser.cxx, зависимости fmt и util.
# Parser.cxx компилировался прямо в тест, потому что отдельной
# библиотеки config тогда не было.  У неё есть своя цель (src/config),
# поэтому здесь линкуется она: зависимости fmt/fs/log тянутся сами по
# PUBLIC-линковке, а дублировать исходники в тест — только плодить
# разные версии одного файла.
add_executable(test-config doctest_main.cxx
  config/TestParser.cxx
  # TestBlock.cxx — новый: эталон проверял только разбор значений, а
  # Block.cxx (сообщение «в настройке X на строке N») не покрывал ничем.
  config/TestBlock.cxx
  # TestParsePath.cxx — новый: в эталоне этот сьют жил в test/fs/ и
  # подменял GetHomeDir()/GetUserConfigDir()/ConfigData::GetString()
  # заглушками.  Здесь линкуются настоящие src/config/Path.cxx и
  # fs_glue, а окружение (HOME) подставляется настоящее — временный
  # каталог, созданным самим тестом.
  config/TestParsePath.cxx
)
target_link_libraries(test-config PRIVATE
  # fmt_helpers сюда приходит по PUBLIC-линковке от config/fs/io_fs — все три
  # зовут VFmtRuntimeError/VFmtSystemError напрямую, а объявлены они в
  # src/lib/fmt.  Раньше их определения добавлял только финальный mpd, и
  # тестовый бинарник (первый потребитель не-mpd) падал на undefined
  # reference; порядок в линковке при этом решает всё — статические архивы
  # ld сканирует слева направо, поэтому зависимость обязана быть у самой
  # библиотеки, а не перечислена в таргете теста.
  config
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-config COMMAND test-config)

# ---- tag: микшрейпы и построитель тегов ----
#
# Мезон-эталон (test/tag/meson.build до 174a842f^) собирал два исполняемых:
# TestMixRamp (TestMixRampParser.cxx + TestMixRampInterpolate.cxx) и
# TestTagBuilder.  Здесь на область один бинарник: разъединять их заставляло
# только то, что эталон компилировал src/tag/MixRampParser.cxx внутрь теста,
# а библиотека tag владеет этим файлом и теперь (src/tag/CMakeLists.txt) —
# добавить его и туда, и сюда значит определить каждую функцию дважды.
#
# TestMixRampInterpolate.cxx включает src/player/CrossFade.cxx целиком:
# mixramp_interpolate() там static, другого способа её проверить нет (эталон
# делал так же).  Из-за этого в линковке НЕ должно быть цели `player` — иначе
# вторая копия тех же определений встанет рядом с нашей; вместо неё
# перечислены log и util, которые CrossFade.cxx действительно зовёт
# (FmtDebug/LogWarning, Domain).
add_executable(test-tag doctest_main.cxx
  tag/TestMixRampParser.cxx
  tag/TestMixRampInterpolate.cxx
  tag/TestTagBuilder.cxx
)
target_link_libraries(test-tag PRIVATE
  tag log util
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-tag COMMAND test-tag)

# ---- protocol: разбор аргументов команды ----
#
# Мезон-эталон (test/protocol/meson.build до 174a842f^) назывался TestProtocol
# и компилировал src/protocol/ArgParser.cxx прямо в тест: библиотека protocol
# этого файла не содержит (src/protocol/CMakeLists.txt — только Verify.cxx и
# FixString.cxx), поэтому он и здесь в списке исходников.
#
# Имя сьюта — по файлу, а не по области: test-protocol свободен (живой сьют
# ниже называется test-live) и отдан второму сьюту этой области, рядом.
add_executable(test-argparser doctest_main.cxx
  protocol/TestArgParser.cxx
  protocol/TestArgErrorTexts.cxx
  ${CMAKE_SOURCE_DIR}/src/protocol/ArgParser.cxx
)
target_link_libraries(test-argparser PRIVATE
  protocol util fmt::fmt
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-argparser COMMAND test-argparser)

# ---- protocol: RangeArg, проверка и починка строк, idle-флаги ----
#
# Мезон-эталон из этой области не накрывал ничего: TestProtocol знал единственный
# файл, TestArgParser.cxx (см. выше).  Поэтому здесь всё написано заново —
# арифметика RangeArg.hxx, Verify.cxx, FixString.cxx и IdleFlags.cxx.  Сам
# ArgParser.cxx сюда не просится: его закрывает test-argparser выше.
#
# IdleFlags.cxx, как и ArgParser.cxx, лежит в MPD_SOURCES (src/CMakeLists.txt),
# а не в библиотеке protocol (та — только Verify.cxx и FixString.cxx), поэтому
# он в списке исходников, а не в линковке.
add_executable(test-protocol doctest_main.cxx
  protocol/TestRangeArg.cxx
  protocol/TestFixString.cxx
  protocol/TestVerify.cxx
  protocol/TestIdleFlags.cxx
  ${CMAKE_SOURCE_DIR}/src/protocol/IdleFlags.cxx
)
target_link_libraries(test-protocol PRIVATE
  protocol fs_path util fmt::fmt
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-protocol COMMAND test-protocol)

# ---- memory: страничный аллокатор, пул срезов, разреженный кэш ----
#
# Мезон-эталон этой области не накрывал: каталога test/memory в нём не было
# (git ls-tree -r --name-only 174a842f^ -- test/memory пустой).  Всё написано
# заново по исходникам src/memory.
#
# Таргет `memory` (src/memory/CMakeLists.txt) — единственный способ получить
# определения HugeAllocator.cxx и SparseBuffer.cxx: в MPD_SOURCES их нет, а
# продублировать их списком исходников значило бы определить дважды рядом с
# архивом.  system нужен потому, что assert'ы HugeAllocator.cxx зовут
# PageAllocator (в этой сборке NDEBUG нет, они живые), util — ради
# RoundUpToPowerOfTwo и Error, fmt — ради определений VFmt*, которые иначе
# тянет только финальный mpd (см. комментарий у test-config выше).
add_executable(test-memory doctest_main.cxx
  memory/TestSparseMap.cxx
  memory/TestHugeAllocator.cxx
  memory/TestHugeArray.cxx
  memory/TestSliceBuffer.cxx
  memory/TestSparseBuffer.cxx
)
target_link_libraries(test-memory PRIVATE
  memory system util fmt::fmt
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-memory COMMAND test-memory)

# ---- io: буферизованное чтение ----
#
# Мезон-эталон (test/io/meson.build до 174a842f^): TestIo из
# TestBufferedReader.cxx, зависимости io и gtest.  Плоский список, гейтов нет.
add_executable(test-io doctest_main.cxx
  io/TestBufferedReader.cxx
)
target_link_libraries(test-io PRIVATE
  io
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-io COMMAND test-io)

# ---- input: буферизованное перематываемое чтение ----
#
# Мезон-эталон собирал для этой области по исполняемому на файл:
# TestRewindInputStream, TestBufferingInputStream, TestThreadInputStream — с
# зависимостью input_glue_dep, TestAsyncInputStream — input_glue_dep +
# event_dep (test/meson.build до 174a842fc:31-85).  Здесь на область один
# бинарник, как в остальных: разделять их заставлял только gtest со своим
# main на файл, а doctest_main.cxx компилируется в таргет ровно один.
add_executable(test-input doctest_main.cxx
  input/TestRewindInputStream.cxx
  input/TestBufferingInputStream.cxx
  input/TestThreadInputStream.cxx
  input/TestAsyncInputStream.cxx
)
# event — как в эталоне у TestAsyncInputStream; формально его даёт и
# публичная линковка input_basic (src/input/CMakeLists.txt:25), но
# AsyncInputStream.cxx зовёт EventLoop напрямую.  tag — ради TestAsyncInputStream:
# ~Tag()/Tag::Clear() объявлены в Tag.hxx инлайном, а определение Clear() живёт
# в libtag.  Мезон-эталон получал её через input_glue_dep транзитивно
# (src/input/meson.build до 174a842fc:85 — tag_dep в dependencies), публичная
# линковка цели input_glue сюда её не приносит.
target_link_libraries(test-input PRIVATE
  input_glue event tag
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-input COMMAND test-input)

# ---- tag: ICY-заголовки ----
#
# Мезон-эталон (test/meson.build до 174a842fc) строил test_icy_parser внутри
# if curl_dep.found() — случайность: зависимости записи — icu_dep и tag_dep,
# к curl ICY-разбор не обращается.  Гейта здесь нет именно поэтому: в этой
# конфигурации ENABLE_CURL=OFF, а сьют рабочий и ничего не пропускает.
#
# Таргет отдельный, а не третий файл в test-input: тест включает
# tag/IcyMetaDataParser.cxx целиком (icy_parse_tag там static, другого способа
# проверить разбор нет — эталон делал так же), а при ENABLE_CURL=ON этот же
# файл компилируется в input_plugins (src/input/plugins/CMakeLists.txt) и
# попал бы в линковку через input_glue — две копии IcyMetaDataParser::Meta().
add_executable(test-icy doctest_main.cxx
  input/TestIcyParser.cxx
)
target_link_libraries(test-icy PRIVATE
  tag icu
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-icy COMMAND test-icy)

# ---- co: генератор-корутина ----
#
# Мезон-эталон (test/co/meson.build до 174a842f^) линковал только gtest:
# co/Generator.hxx — библиотека заголовков, своего CMakeLists у src/co нет, а
# путь до инклюда даёт глобальный include_directories() (CMakeLists.txt:308).
add_executable(test-co doctest_main.cxx
  co/TestGenerator.cxx
)
target_link_libraries(test-co PRIVATE
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-co COMMAND test-co)

# ---- sqlite: итератор строк поверх Co::Generator ----
#
# Мезон-эталон (test/sqlite/meson.build до 174a842fc) начинался с
# `if not sqlite_dep.found() subdir_done()`, то есть сьют исчезал вместе с
# фичей — здесь то же самое, только условие переехало в CMake и пустой
# бинарник не регистрируется.
#
# Гейт по ENABLE_SQLITE И SQLITE_FOUND, а не по одному ENABLE_SQLITE:
# src/lib/sqlite/CMakeLists.txt:1 смотрит только на ENABLE_SQLITE, поэтому
# при включённой опции и ненайденном sqlite3 там собралась бы цель без
# ${SQLITE_LIBRARIES} (это отдельный давний дефект, не здесь).  Тесту нужен
# заголовок <sqlite3.h>, так что проверить наличие библиотеки здесь и
# правильно, и полезнее.
if(ENABLE_SQLITE AND SQLITE_FOUND)
  add_executable(test-sqlite doctest_main.cxx
    sqlite/TestGenerator.cxx
  )
  target_link_libraries(test-sqlite PRIVATE
    sqlite
    doctest::doctest trompeloeil::trompeloeil
  )
  add_test(NAME test-sqlite COMMAND test-sqlite)
endif()

# ---- sticker: whitelist тегов и разбор sticker-фильтров ----
#
# Мезон-эталон этого не собирал вовсе.  Продакшн-исходники области лежат в
# MPD_SOURCES (src/CMakeLists.txt:149-157) и попадают только в исполняемый mpd
# (ibid.:290,292), ни в одну статическую библиотеку — поэтому AllowedTags.cxx и
# TagSticker.cxx компилируются в цель теста напрямую, по той же причине, по
# которой так же сделан test-db.
#
# Гейт нужен только второй половине.  AllowedTags.cxx зависит исключительно на
# заголовки (tag/Mask.hxx — все методы inline), а TagSticker.cxx:5 тянет
# sticker/Database.hxx, который включает <sqlite3.h>
# (src/sticker/Database.hxx:9) — то есть ровно то условие, при котором
# продакшен вообще собирает эти файлы (ibid.:148).  Делить область
# на две цели не стали: иначе проверка «stickertypes»-поверхности пропала бы из
# конфигурации без SQLite, где она дешевле всего и запускается чаще.  Список
# растёт list(APPEND), как в test-net выше.
set(MPD_TEST_STICKER_SOURCES
  sticker/TestAllowedTags.cxx
  ../src/sticker/AllowedTags.cxx
)
if(ENABLE_SQLITE AND SQLITE_FOUND)
  list(APPEND MPD_TEST_STICKER_SOURCES
    sticker/TestTagSticker.cxx
    ../src/sticker/TagSticker.cxx
  )
endif()

add_executable(test-sticker doctest_main.cxx ${MPD_TEST_STICKER_SOURCES})
# MakeTag.hxx лежит в корне test/ и подключается по имени — см. такую же
# строку у test-song ниже.
target_include_directories(test-sticker PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# song тянет time (ParseTimeStamp в src/song/Filter.cxx:110 зовёт
# ParseISO8601, а ToExpression у modified-since/added-since — FormatISO8601),
# tag — icu.  Те же две зависимости и по той же причине добавлены к test-db.
target_link_libraries(test-sticker PRIVATE
  song tag db_api icu time util fmt::fmt
  doctest::doctest trompeloeil::trompeloeil
)
if(ENABLE_SQLITE AND SQLITE_FOUND)
  # цель sqlite нужна путём к <sqlite3.h>; в конфигурации без SQLite её нет
  # (src/lib/sqlite/CMakeLists.txt:1 смотрит только на ENABLE_SQLITE)
  target_link_libraries(test-sticker PRIVATE sqlite)
endif()
add_test(NAME test-sticker COMMAND test-sticker)

# ---- storage: виртуальное дерево монтирований ----
#
# Мезон-эталон этого не собирал вовсе.  CompositeStorage — опора команд
# "mount"/"unmount"/"listmounts" (src/command/StorageCommands.cxx) и всего,
# что открывает путь внутри музыки (src/db/update/Service.cxx), а тестов у
# него не было ни в какой конфигурации.
#
# Гейт не нужен: область собирается целиком и без опциональных зависимостей
# (src/storage/CMakeLists.txt, а из плагинов один LocalStorage —
# src/storage/plugins/CMakeLists.txt:2-4), и сами кейсы не трогают ни
# файловую систему, ни сеть: все хранилища подставные, они лишь сообщают,
# что их попросили сделать.  Пара кейсов в конце про реестр плагинов
# (src/storage/Registry.cxx), которым тоже не нужна конфигурация; там
# проверяются только те имена и префиксы, что есть в любой сборке.
add_executable(test-storage doctest_main.cxx
  storage/TestCompositeStorage.cxx
)
# storage_glue несёт storage_api и storage_plugins (LocalStorage), а через
# них input_glue; вход отдельной строкой нужен input_api — в нём
# InputStream.cxx, деструктор которого требует unique_ptr<InputStream>,
# возвращаемый Storage::OpenFile().
target_link_libraries(test-storage PRIVATE
  storage_glue storage_api input_api
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-storage COMMAND test-storage)

# ---- db: разбор и запись сохранённой simple-БД ----
#
# Ветка записи (db_save_internal → directory_save → song_save/tag_save)
# отдельных зависимостей не потребовала: db_save_internal и directory_save
# сидят в db_plugins (src/db/plugins/CMakeLists.txt:9-11), а song_save и
# tag_save уже перечислены ниже ради разбора.  Отсюда и симметрия двух
# файлов: у формата две половины, и до TestDatabaseSave.cxx тестировалась
# только одна.
#
# Мезон-эталон (test/meson.build до 174a842fc:307-323) собирал TestDatabaseLoad
# из самого файла плюс PlaylistVector.cxx / SongSave.cxx / TagSave.cxx, с
# fmt/pcm_basic/song/db_plugins.  Те же три файла перечислены и здесь, и по
# той же причине: nm по /tmp/mpdt/src/**/*.a показывает, что
# PlaylistVector::UpdateOrInsert, song_save и TagSave::Save не определены ни в
# одной статической библиотеке — все три файла входят только в исполняемый mpd
# (src/CMakeLists.txt:76,90,95).  Разбивать цель демона ради теста не стали.
#
# Поверх эталонных зависимостей добавлены fs, time и icu: db_plugins зовёт
# GetFSCharset() (libfs.a), song — ParseISO8601/FormatISO8601 (libtime.a) и
# IcuCollate/IcuCompare (libicu.a); в эталоне они приходили транзитивно через
# db_plugins_dep и song_dep, здесь публично не объявлены (см. комментарий у
# test-song ниже: при HAVE_ICU=OFF вызовы выключены препроцессором, но архив в
# линковке обязан быть).
#
# Гейта нет: simple-плагин собирается безусловно
# (src/db/plugins/CMakeLists.txt:3-13), db_load_internal есть и при всех
# ENABLE_*=OFF.
add_executable(test-db doctest_main.cxx
  db/TestDatabaseLoad.cxx
  db/TestDatabaseSave.cxx
  ../src/db/PlaylistVector.cxx
  ../src/SongSave.cxx
  ../src/TagSave.cxx
)
target_link_libraries(test-db PRIVATE
  db_plugins db_api song tag io fs time icu pcm_basic util fmt::fmt
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-db COMMAND test-db)

# ---- encoder: Ogg-страницы через маленький буфер чтения ----
#
# Meson-эталон (test/meson.build до 174a842fc:672-687) регистрировал
# TestOggEncoder внутри двух вложенных условий: кодировщик вообще собран +
# libogg найден, а отсутствие самого Opus-энкодера отстреливал рантаймовым
# GTEST_SKIP().  В doctest 2.5.3 пропуска нет, поэтому решено гейтить совсем:
# бинарник появляется только когда Opus в него войдёт, а REQUIRE(plugin)
# ловит случай, когда гейт и список плагинов разошлись.
#
# Первое условие повторяет src/encoder/CMakeLists.txt:2-15: без кодирующего
# output (httpd/recorder/shout, либо snapcast ради wave) тот файл выходит
# досрочно и encoder_glue — INTERFACE-цель без EncoderList.cxx, то есть
# encoder_plugin_get() не определена.  NEED_ENCODER/NEED_WAVE_ENCODER —
# обычные переменные той директории и в test/ не видны, поэтому перечислены
# те же самые опции; если список в src/encoder/CMakeLists.txt поедет, этот
# поедет за ним.
if((ENABLE_HTTPD OR ENABLE_RECORDER OR ENABLE_SHOUT OR ENABLE_SNAPCAST)
   AND ENABLE_OPUS AND OPUS_FOUND AND OGG_FOUND)
  add_executable(test-encoder doctest_main.cxx
    encoder/TestOggEncoder.cxx
  )
  # encoder_glue закрывает всю кодировочную часть: он публично тянет
  # encoder_plugins (src/encoder/CMakeLists.txt:45), а те — config/tag/
  # pcm_basic/log (src/encoder/plugins/CMakeLists.txt:40, см. 95be5a03b) и
  # ogg (:48).  config и tag названы и здесь, файлу тестирования они нужны
  # напрямую (ConfigBlock, Tag/TagBuilder).
  target_link_libraries(test-encoder PRIVATE
    encoder_glue config tag
    doctest::doctest trompeloeil::trompeloeil
  )
  add_test(NAME test-encoder COMMAND test-encoder)
endif()

# ---- decoder: декодер через подменённый DecoderClient ----
#
# Мезон-эталон (test/decoder/meson.build до 174a842fc) собирал один бинарник
# TestDecoderPlugins из DecoderUtil.cxx + TestPcmDecoder.cxx (+ пара
# ffmpeg-файлов, если находил ffmpeg) и линковал log/decoder_glue/
# input_glue/archive_glue.  Повторяем тот же набор зависимостей.
#
# Гейта нет: PCM-декодер — единственный плагин в src/decoder/plugins/,
# который собирается безусловно (src/decoder/plugins/CMakeLists.txt:3), так
# что сьют жив и в дефолтной конфигурации со всеми ENABLE_*=OFF.
#
# DecoderUtil.cxx/hxx (CaptureDecoderClient на весь интерфейс DecoderClient)
# gtest-макросов не содержал и не содержит — он компилируется сюда как есть,
# переезд коснулся только ассертов в TestPcmDecoder.cxx.
add_executable(test-decoder doctest_main.cxx
  decoder/DecoderUtil.cxx
  decoder/TestPcmDecoder.cxx
)
# Вторая половинка эталонного TestDecoderPlugins: meson добавлял
# FfmpegFixture.cxx + TestFfmpegDecoder.cxx в тот же бинарник при
# ffmpeg_dep.found() — здесь то же условие, но проверенное по-нашему
# (опция И факт нахождения).  Без них бинарник всё равно не пустой: PCM-часть
# собирается всегда, поэтому отдельный add_test для ffmpeg не нужен.
if(ENABLE_FFMPEG AND FFMPEG_FOUND)
  target_sources(test-decoder PRIVATE
    decoder/FfmpegFixture.cxx
    decoder/TestFfmpegDecoder.cxx
  )
endif()
target_link_libraries(test-decoder PRIVATE
  decoder_glue input_glue archive_glue log
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-decoder COMMAND test-decoder)

# ---- archive: распаковка внутри пути ----
#
# Meson-эталон (test/meson.build до 174a842fc) регистрировал здесь shell-скрипт
# test_archive_bzip2.sh: он паковал meson.build собственного репозитория утилитой
# bzip2 и сравнивал вывод ./test/run_input с оригиналом.  Ни одна из трёх опор не
# пережила переезд: meson.build удалён вместе с meson, run_input — ручной
# отладочный инструмент (event-поток, свой парсер командной строки, автозагрузка
# конфига), эту цель наш набор не строит, а meson подключал скрипт только после
# успешного find_program('bzip2').  Поэтому сьют написан заново, а не перенесён:
# сжатые байты лежат фикстурой в самом файле, а чтение идёт через тот же
# InputStream, через который сервер читает пользователя.
#
# Гейт один и он достаточен: mpd_find_library() (CMakeLists.txt:633-647) гасит
# ENABLE_BZIP2, если libbz2 не найдена, то есть ON означает «плагин собран».  Он
# же влечёт ENABLE_ARCHIVE (src/archive/CMakeLists.txt:14), а значит archive_glue
# — настоящая STATIC-цель с ArchiveInputPlugin.cxx (:38), а не INTERFACE-пустышка
# (:33); с пустой archive_glue бинарник собрался бы, но проверять было бы нечего,
# поэтому при выключенном bzip2 сьют не регистрируется вовсе.
if(ENABLE_BZIP2)
  add_executable(test-archive doctest_main.cxx
    archive/TestBzip2Archive.cxx
  )
  # Порядок архивов здесь важнее состава: archive_glue и input_glue зовут друг
  # друга (ArchiveInputPlugin.cxx открывает файл через OpenLocalInputStream, а
  # реестр input_glue держит ссылку на archive_input_plugin) — mpd от этого
  # спасает --start-group (src/CMakeLists.txt:305), здесь же архивы названы так,
  # чтобы каждая отсылка стояла левее определяющего её архива: archive_glue,
  # затем archive_api с реестром (ArchiveList.cxx), затем archive_plugins с
  # bz2_archive_plugin, и только потом input_glue со всем своим PUBLIC-замыканием
  # (src/input/CMakeLists.txt:59).  config и event названы напрямую: фикстура
  # держит ConfigData и EventThread.  tag сюда приходит публично с input_basic
  # (src/input/CMakeLists.txt:35) — правкой той строки этот сьют и заставил её
  # сделать: AsyncInputStream.cxx зовёт Tag::Clear(), а тест, который сам тег
  # не трогает, иначе линкуется против уже просмотренного libtag.a.
  target_link_libraries(test-archive PRIVATE
    archive_glue archive_api archive_plugins
    input_glue config event thread fs util log
    doctest::doctest trompeloeil::trompeloeil
  )
  add_test(NAME test-archive COMMAND test-archive)
endif()

# ---- pcm: формат и обработка PCM ----
#
# Мезон-эталон (test/meson.build до 174a842fc, запись test_pcm) собирал все
# десять файлов в один TestPcm с зависимостями pcm и gtest; здесь то же
# самое, только файлы переехали из test/ в test/pcm/ и переименованы по
# конвенции области (test_pcm_mix.cxx -> TestMix.cxx), потому что в корневом
# каталоге test/ они лежали ровно из-за отсутствия подкаталогов в meson.
#
# Файлы до этой пачки НЕ собирались вообще: CMake их не перечислял, и за
# время переезда с meson их API-вызовы могли разъехаться с production —
# поэтому первый прогон здесь и есть проверка, что они ещё живые.
add_executable(test-pcm doctest_main.cxx
  pcm/TestAudioFormat.cxx
  pcm/TestChannels.cxx
  pcm/TestDither.cxx
  pcm/TestExport.cxx
  pcm/TestFormat.cxx
  pcm/TestInterleave.cxx
  pcm/TestMix.cxx
  pcm/TestPack.cxx
  pcm/TestResampler.cxx
  pcm/TestVolume.cxx
)
# одного pcm хватает: он публично линкует util, pcm_basic, log и config, а
# DSD-кейсы TestExport.cxx гейтятся pcm/Features.h (ENABLE_DSD), который
# генерируется в INC_BUILD и виден отовсюду.
target_link_libraries(test-pcm PRIVATE
  pcm
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-pcm COMMAND test-pcm)

# ---- filter: цепочки фильтров и плагины поверх PCM ----
#
# До этой пачки область не покрывал ничего: grep -rl "filter/" test/ давал
# read_mixer.cxx и run_filter.cxx, а их ни один target не перечисляет
# (run_filter.cxx — адхок-обёртка, доставшаяся от мезона как инструмент).
#
# filter_glue (Registry/Factory/LoadOne/LoadChain, src/filter/CMakeLists.txt)
# и filter_plugins (src/filter/plugins/CMakeLists.txt) публично тянут fmt, log,
# pcm и config; опциональной зависимости гейтятся только ffmpeg и hdcd
# (HAVE_LIBAVFILTER), а сьюту они не нужны — в реестре всегда есть
# null/route/normalize, а convert/volume/normalize/two/autodetect собираются
# безусловно.  Поэтому ENABLE_*-гейта нет и сьют живёт во всех конфигурациях.
add_executable(test-filter doctest_main.cxx
  filter/TestFilterChain.cxx
  filter/TestFilterRegistry.cxx
  filter/TestRouteFilter.cxx
  filter/TestPcmFilters.cxx
)
target_link_libraries(test-filter PRIVATE
  filter_glue filter_plugins pcm config
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-filter COMMAND test-filter)

# ---- buffer: пул чанков аудио-тракта ----
#
# MusicBuffer.cxx (src/CMakeLists.txt:56), MusicChunk.cxx (:58) и
# MusicChunkPtr.cxx (:59) — часть MPD_SOURCES, отдельной библиотеки под них
# нет, поэтому они компилируются в target напрямую, как уже делают test-sticker
# (../src/sticker/...) и test-db (../src/SongSave.cxx).  Память чанков даёт
# memory (HugeAllocator.cxx), разметку страниц — system (PageAllocator.cxx),
# деструктор MusicChunkInfo тянет Tag, AudioFormat — pcm.
add_executable(test-buffer doctest_main.cxx
  ../src/MusicBuffer.cxx
  ../src/MusicChunk.cxx
  ../src/MusicChunkPtr.cxx
  buffer/TestMusicBuffer.cxx
)
target_link_libraries(test-buffer PRIVATE
  memory system tag pcm
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-buffer COMMAND test-buffer)

# ---- song: строковые фильтры и фильтры по тегам ----
#
# Мезон-эталон (test/meson.build до 174a842fc, запись TestSongFilter) собирал
# TestSongFilter из TestStringFilter.cxx и TestTagSongFilter.cxx с
# зависимостью song_dep; здесь та же пара файлов, переехавшая в test/song/,
# на одном бинарнике области.  До этой пачки они не собирались (CMake их не
# перечислял), поэтому первый прогон — проверка, что вызовы не разъехались.
#
# ParseSongFilter.cxx эталон строил отдельным executable() и НЕ регистрировал
# его через test(): это консольная обёртка над SongFilter::Parse(), а не
# сьют.  Пусть лежит рядом как инструмент, не будучи тестом.
add_executable(test-song doctest_main.cxx
  song/TestStringFilter.cxx
  song/TestTagSongFilter.cxx
)
# MakeTag.hxx лежит в корне test/, потому что он нужен не только этой
# области (его же зовёт playlist-сьют TestTranslateSong.cxx); путь выше
# добавлен именно ради него — перетаскивать общий заголовок в чужую область
# дороже, чем одна строка include_directories.
target_include_directories(test-song PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# icu сюда явно: song его не публично линкует (src/song/CMakeLists.txt — только
# uri/fs_path/pcm_basic/pcre/fmt), а StringFilter.cxx зовёт IcuFoldCase/
# IcuCompare; при HAVE_ICU=OFF эти вызовы выключены препроцессором, но архив
# всё равно должен быть в линковке.  tag — ради MakeTag.hxx (TagBuilder).
target_link_libraries(test-song PRIVATE
  song tag icu
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-song COMMAND test-song)

# ---- queue: порядок и приоритеты в очереди ----
#
# Мезон-эталон (test/meson.build до 174a842fc, запись test_queue) собирал
# один исполняемый из test_queue_priority.cxx, TestIdTable.cxx и
# ../src/queue/Queue.cxx с зависимостями util и gtest.  Queue.cxx компилился
# в тест потому, что библиотеки queue нет ни там, ни здесь (src/queue/*.cxx
# перечислены прямо в src/CMakeLists.txt) — повторяем эталон.
#
# Отличия от эталона, оба сознательные:
#   * эталон подменял Tag::Tag(const Tag &)/Tag::Clear()/DetachedSong::operator
#     LightSong() своими заглушками, потому что не линковал ни song, ни tag.
#     Здесь линкуются настоящие библиотеки: подменный Tag означал, что
#     переполнение строки или порча тегов в Queue::Item этот сьют бы не
#     заметили;
#   * Queue.cxx зовёт DatabaseDetachSong() в Queue::LoadLazy.  Эта ссылка
#     реальна: ENABLE_DATABASE — option() со значением ON по умолчанию, так
#     что #ifdef вокруг LoadLazy открыт (мерялось: без библиотеки линковка
#     даёт undefined reference к DatabaseDetachSong).  Поэтому здесь
#     прилинкован db_glue — тот таргет, которому принадлежит
#     src/db/DatabaseSong.cxx (таргета `db` нет: есть db_api и db_glue, а при
#     ENABLE_DATABASE=OFF db_glue — INTERFACE-заглушка).  Мезон-эталон этой
#     ссылки не знал: в src/queue/Queue.cxx ревизии 174a842fc^ нет ни
#     LoadLazy, ни uri_pool (мерялось grep'ом: 0 против 5 в текущем) —
#     ленивая загрузка и интернинг URI появились уже в этом форке, а опция
#     database в мезоне и тогда была включена по умолчанию.
add_executable(test-queue doctest_main.cxx
  queue/TestQueuePriority.cxx
  queue/TestIdTable.cxx
  ${CMAKE_SOURCE_DIR}/src/queue/Queue.cxx
)
target_link_libraries(test-queue PRIVATE
  song tag log util db_glue
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-queue COMMAND test-queue)

# ---- playlist: перенос URI из плейлиста в песню ----
#
# Мезон-эталон (test/meson.build до 174a842fc, запись test_translate_song,
# вся внутри if enable_database) собирал один исполняемый из
# test_translate_song.cxx плюс три исходника: playlist/PlaylistSong.cxx,
# SongLoader.cxx, LocateUri.cxx.  Те же три компилируются в тест и здесь:
# ни один не входит ни в одну библиотеку — все три перечислены прямо в
# списке исходников mpd (src/CMakeLists.txt:73/86/88).
#
# Тест определяет четыре production-символа сам (uri_supported_scheme,
# GetStoragePluginByUri, DatabaseDetachSong, DetachedSong::LoadFile).  Это
# границы, а не проверяемая логика, и каждая подмена безконфликтна: первый и
# последний живут в файлах из списка mpd (ls.cxx — строка 54, SongUpdate.cxx
# — 87), то есть ни одна библиотека их не определяет вообще;
# DatabaseDetachSong принадлежит db_glue, а GetStoragePluginByUri —
# storage_glue, и обе сюда НЕ линкуются (заглушка базы нужна ровно затем,
# чтобы сьют мог сказать «в базе одна песня»).  Остальное — Tag,
# DetachedSong, LightSong, uri-хелперы — настоящее: эталон не линковал ни
# song, ни tag и потому не заметил бы порчу ни там, ни где.
add_executable(test-playlist doctest_main.cxx
  playlist/TestTranslateSong.cxx
  ${CMAKE_SOURCE_DIR}/src/playlist/PlaylistSong.cxx
  ${CMAKE_SOURCE_DIR}/src/SongLoader.cxx
  ${CMAKE_SOURCE_DIR}/src/LocateUri.cxx
)
# MakeTag.hxx — общий заголовок в корне test/ (см. комментарий у test-song).
target_include_directories(test-playlist PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# storage_api — не транзитивно: storage_plugins его не публично линкует
# (src/storage/plugins/CMakeLists.txt — только uri/log/input_glue), а
# LocalStorage.cxx наследуется от Storage и потому ссылается на
# «typeinfo for Storage» из StorageInterface.cxx.
target_link_libraries(test-playlist PRIVATE
  song tag storage_plugins storage_api uri fs log util event fmt_helpers
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-playlist COMMAND test-playlist)

# ---- playlist: плагины плейлистов ----
#
# Мезон-эталон (test/playlist/meson.build до 174a842fc) собирал
# TestPlaylistPlugins из PlaylistUtil.cxx + TestPlsPlaylistPlugin.cxx (+
# TestXspfPlaylistPlugin.cxx только if expat_dep.found()) плюс SongSave.cxx,
# TagSave.cxx, TagFile.cxx; зависимости — playlist_glue, archive_glue,
# input_glue, decoder_glue.  Те же три исходника компилируются в тест и
# здесь: все три в списке исходников mpd (src/CMakeLists.txt:90/95/96),
# библиотеки им не владеет.
#
# Гейт XSPF повторяет эталон дословно (ENABLE_EXPAT включает и сам плагин —
# src/playlist/plugins/CMakeLists.txt), поэтому в конфигурации без expat
# здесь ровно один кейс, и это не пустой сьют: PLS-плагин собран всегда.
set(MPD_TEST_PLAYLIST_PLUGIN_SOURCES
  playlist/PlaylistUtil.cxx
  playlist/TestPlsPlaylistPlugin.cxx
)

if(ENABLE_EXPAT)
  list(APPEND MPD_TEST_PLAYLIST_PLUGIN_SOURCES
    playlist/TestXspfPlaylistPlugin.cxx
  )
endif()

add_executable(test-playlist-plugins doctest_main.cxx
  ${MPD_TEST_PLAYLIST_PLUGIN_SOURCES}
  ${CMAKE_SOURCE_DIR}/src/SongSave.cxx
  ${CMAKE_SOURCE_DIR}/src/TagSave.cxx
  ${CMAKE_SOURCE_DIR}/src/TagFile.cxx
)
target_link_libraries(test-playlist-plugins PRIVATE
  playlist_glue archive_glue input_glue decoder_glue
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-playlist-plugins COMMAND test-playlist-plugins)

# ---- icu: конвертер и канонический вид строк ----
#
# Мезон-эталон (test/meson.build до 174a842fc, запись TestIcu) собирал
# TestIcu.cxx на util_dep + icu_dep вообще без гейта: файл прятался под
# #ifdef HAVE_ICU_CONVERTER сам, поэтому без ICU получался пустой объект и
# зарегистрированный сьют с нулём кейсов.  Условие перенесено в CMake —
# пустой бинарник не регистрируется вообще.
#
# Гейт по HAVE_ICU/HAVE_ICONV, а не по ENABLE_*: обе переменные заданы в
# корневом CMakeLists.txt (строки 688-698) ДО add_subdirectory(test) (851),
# поэтому здесь они видны — в отличие от HAVE_TCP/HAVE_UN из
# src/net/CMakeLists.txt, которые живут в чужой directory-области (см. шапку
# файла).  HAVE_ICU_CONVERTER это HAVE_ICU ИЛИ HAVE_ICONV
# (src/lib/icu/Converter.hxx), а каноникализация — только HAVE_ICU
# (src/lib/icu/Canonicalize.hxx), отсюда раздельные условия в списке.
set(MPD_TEST_ICU_SOURCES "")

if(HAVE_ICU)
  list(APPEND MPD_TEST_ICU_SOURCES icu/TestIcuCanonicalize.cxx)
endif()

if(HAVE_ICU OR HAVE_ICONV)
  list(APPEND MPD_TEST_ICU_SOURCES icu/TestIcuConverter.cxx)
endif()

if(MPD_TEST_ICU_SOURCES)
  add_executable(test-icu doctest_main.cxx ${MPD_TEST_ICU_SOURCES})
  # у meson-эталона зависимости были util + icu, повторяем: Util.cxx
  # (UCharFromUTF8/UCharToUTF8) и AllocatedString сюда попадают именно так
  target_link_libraries(test-icu PRIVATE
    icu util
    doctest::doctest trompeloeil::trompeloeil
  )
  add_test(NAME test-icu COMMAND test-icu)
endif()

# ---- protocol: живой протокол ----
#
# Область новая: в meson-этлоне живых сьютов не было (он проверял только
# разборы и контейнеры).  Бинарник линкует только doctest: ни одна
# библиотека MPD сюда не подключена намеренно — переиспользовать наш же
# парсер означало бы, что ошибка в нём прячет ошибку сервера, а сравнить
# «что мы отправляем» с «что сервер ответил» можно только снаружи.
#
# add_test здесь условный, и это не случайность: без MPD_TEST_MPD сьют
# пропускает каждый кейс, а ctest показал бы «Passed» на пустом прогоне.
# Незарегистрированный тест так не соврёт.  Счётчик по этой мере честный:
# grep -c '^[[:space:]]*add_test(NAME' даёт 31 вызов, а в конфигурации по
# умолчанию регистрируется 26 из них (мерялось: «100% tests passed out of
# 26»).  Остальные пять ждут своей зависимости: test-icu и test-sqlite —
# ICU вместе с SQLite (тогда 28), test-encoder — Opus (27), test-archive —
# libbz2 (тоже 27), test-live — MPD_TEST_MPD, выставленная ещё до запуска cmake.
# Флаг может менять покрытие, не добавляя сьюта: с -DENABLE_FFMPEG=ON
# регистрируются те же 26, его кейсы приходят в исходники test-decoder.
#
# Значение окружения читается на этапе конфигурации, поэтому в ctest сьют
# попадает только если MPD_TEST_MPD была задана ещё до cmake.  Запускать его
# положено через test/live/with-mpd.sh — тот поднимает одноразовый mpd, сам
# выставляет MPD_TEST_MPD и MPD_TEST_MPD_MUTATE и гасит сервер.
add_executable(test-live doctest_main.cxx
  protocol/TestProtocolLive.cxx
)
target_link_libraries(test-live PRIVATE
  doctest::doctest
)

if(DEFINED ENV{MPD_TEST_MPD})
  add_test(NAME test-live COMMAND test-live)
endif()

# ---- output ----
#
# Мезон-эталон (test/output/meson.build до 174a842f^) строил TestOutput из
# TestFilterChain c зависимостью output_glue.  Мы тестируем другой слой —
# согласование формата и конфигурацию выхода, — и output_glue для этого не
# годится: это одна статическая библиотека, где рядом с Filtered.cxx и
# Init.cxx лежат Thread.cxx, Source.cxx, Control.cxx и MultipleOutputs.cxx,
# то есть весь плеер с его потоком и decoder-замыканием.  Поэтому нужные
# файлы компилируются напрямую, а остальное закрывается явными целями.
#
# Закрытие линковки снято измерением: порядок библиотек внутри --start-group
# не важен, но fmt_helpers и log обязаны быть внутри группы — CMake дописывает
# свои LIBRARIES после --end-group, и вне группы они не перекрываются.
#
# Область не зависит от опций: реестр плагинов, null-выход, программный
# микшер и конвертирующие фильтры собираются всегда, поэтому сьют
# регистрируется без гейта.
add_executable(test-output doctest_main.cxx
  ../src/output/Domain.cxx
  ../src/ReplayGainMode.cxx
  ../src/config/ReplayGainConfig.cxx
  ../src/output/Filtered.cxx
  ../src/output/Init.cxx
  output/TestFilteredOutput.cxx
  output/TestOutputConfig.cxx
)
target_link_libraries(test-output PRIVATE
  -Wl,--start-group
  output_registry output_plugins output_api
  encoder_glue encoder_plugins
  mixer_glue mixer_api mixer_plugins
  filter_glue filter_api filter_plugins
  net io io_fs io_linux fs fs_glue fs_path system uring event thread protocol
  pcm pcm_basic config tag time song uri icu util fmt_helpers log
  -Wl,--end-group
  fmt::fmt
  doctest::doctest trompeloeil::trompeloeil
)
add_test(NAME test-output COMMAND test-output)
