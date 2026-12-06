# Фаззеры.  Подключаются из корня при -DBUILD_FUZZER=ON (см. CMakeLists.txt).
#
# Meson-эталон (test/fuzzer/meson.build до 174a842f^) строил одну цель —
# FuzzCueParser из FuzzCueParser.cxx и src/playlist/cue/CueParser.cxx с
# tag_dep, а флаги -fsanitize=fuzzer,address,undefined вешал ГЛОБАЛЬНО на все
# цели разом и на всякий случай выключал сборку самого mpd
# (build_by_default: false).
#
# Глобально расклеивать эти флаги в CMake нельзя: -fsanitize=fuzzer
# притаскивает чужой main, а свой main есть у mpd.  Поэтому флаги достаются
# только цели фаззера, а TU парсера — как в эталоне — компилируется внутрь
# неё и инструментирование получает вместе с ней.  Побочный плюс: mpd при
# -DBUILD_FUZZER=ON остаётся рабочим, затыкать его не пришлось.
#
# Второй момент, решающий всё: libFuzzer — это runtime clang.  В dev-шелле
# этого дерева GCC, и он отвечает на -fsanitize=fuzzer «unrecognized argument
# to -fsanitize= option» (проверено на g++ 16.2.0).  Чтобы -DBUILD_FUZZER=ON
# собирался при любом из двух компиляторов, режим выбирается ПРОВЕРКОЙ флага,
# а не верой в то, чем конфигурируют:
#
#   флаг есть   → цель линкуется драйвером libFuzzer, полноценный фаззинг;
#   флага нет   → цель собирается StandaloneDriver.cxx, который прогоняет
#                 corpus/ регрессией.  sanitizers остаются на месте
#                 (address + undefined, оба GCC умеет, проверено), то есть
#                 падение на корпусе видно и здесь; теряется только генерация
#                 новых входов.
#
# Проверяется ровно та строка флагов, которая потом идёт в цель, и проверяется
# со линковкой — это не мелочь, а два отдельных замера:
#
#   * для проверки -fsanitize=fuzzer-no-link не годится: он инструментирует
#     coverage, но runtime не притаскивает, и линковка проверочного сниппета
#     CMake падает на «undefined reference to
#     __sanitizer_cov_8bit_counters_init» (мерилось на clang 21.1.8);
#   * то же падение здесь даёт и plain -fsanitize=fuzzer, когда обвязка
#     clang → compiler-rt не связана: -print-runtime-dir указывает в каталог,
#     где fuzzer-архивов нет.  Проверка со линковкой отвечает на таком
#     инструменте честно «нет», и цель собирается автономным драйвером, а не
#     собирается и падает при запуске.
#
# Что сам режим libFuzzer рабочий проверено отдельно (тот же TU, clang
# 21.1.8, архивы compiler-rt подлинкованы вручную): libFuzzer взял corpus/ как
# стартовый корпус (4 файла), загрузил 400 счётчиков coverage и сделал 322791
# прогон за 21 секунду без единого падения.
#
# Про corpus/: он НЕ зарегистрирован в ctest.  Фаззер — не тест; прогон
# пустого каталога выглядел бы как «Passed», а это ровно тот ложный сигнал,
# против которого здесь всё.  Прогон вручную:
#
#   build/test/fuzzer/FuzzCueParser test/fuzzer/corpus/*.cue
#
# (со статусом != 0 на упавшем входе).  Под libFuzzer этот же каталог —
# стартовый корпус, но запускать надо на КОПИИ:
#
#   cp -r test/fuzzer/corpus /tmp/corpus
#   build/test/fuzzer/FuzzCueParser /tmp/corpus -max_total_time=60
#
# libFuzzer дописывает найденные входы в тот каталог, который ему показали:
# прогон на 60 секунд оставил 305 файлов рядом с четырьмя сидами, то есть
# запуск прямо по test/fuzzer/corpus превращает рабочее дерево в 305
# мусорных файлов в git status.
include(CheckCXXCompilerFlag)

if(NOT ENABLE_CUE)
  # Парсера CUE в этой конфигурации нет — фаззеру нечего проверять, а
  # собирать в фаззер второй копии парсера нечем.
  message(STATUS "fuzzer: ENABLE_CUE=OFF, парсера CUE нет — фаззер не строится")
  return()
endif()

check_cxx_compiler_flag("-fsanitize=fuzzer,address,undefined"
                        MPD_HAVE_LIBFUZZER)

if(LIBFUZZER AND MPD_HAVE_LIBFUZZER)
  set(MPD_FUZZ_MODE libfuzzer)
elseif(LIBFUZZER)
  set(MPD_FUZZ_MODE standalone)
  message(STATUS
    "fuzzer: -fsanitize=fuzzer,address,undefined на ${CMAKE_CXX_COMPILER_ID} "
    "не линкуется — FuzzCueParser строится автономным драйвером (прогон "
    "corpus/, без генерации входов); чтобы убрать это сообщение, "
    "-DLIBFUZZER=OFF")
else()
  set(MPD_FUZZ_MODE standalone)
endif()

# Зависимости — те же, что у meson-эталона (tag_dep), плюс song: CueParser
# держит DetachedSong, а отдельной цели «cue» в дереве нет (парсер
# компилируется внутрь playlist_plugins, и тащит оттуда половину
# плагинного графа, который фаззеру не нужен).
add_executable(FuzzCueParser
  FuzzCueParser.cxx
  ${CMAKE_SOURCE_DIR}/src/playlist/cue/CueParser.cxx
)
target_include_directories(FuzzCueParser PRIVATE ${INC_BASE} ${INC_BUILD})
target_link_libraries(FuzzCueParser PRIVATE tag song)

if(MPD_FUZZ_MODE STREQUAL libfuzzer)
  target_compile_options(FuzzCueParser PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-fsanitize=fuzzer,address,undefined>)
  target_link_options(FuzzCueParser PRIVATE
    -fsanitize=fuzzer,address,undefined)
else()
  target_sources(FuzzCueParser PRIVATE StandaloneDriver.cxx)
  target_compile_options(FuzzCueParser PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-fsanitize=address,undefined>)
  target_link_options(FuzzCueParser PRIVATE -fsanitize=address,undefined)
endif()
