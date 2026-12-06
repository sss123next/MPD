# MPD — Music Player Daemon
# CMake build system
#
cmake_minimum_required(VERSION 3.20)

# ---- Project ----
project(mpd
  VERSION 0.26
  DESCRIPTION "Music Player Daemon"
  LANGUAGES C CXX
)

# ---- C++ Standard ----
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# ---- Protocol version ----
set(PROTOCOL_VERSION "0.25.0")

# ---- Options ----
include(CMakeDependentOption)

# Documentation
option(ENABLE_DOCUMENTATION "Build documentation" ON)
option(HTML_MANUAL "Build the HTML manual" ON)
option(MANPAGES "Build manual pages" ON)
option(DOXYGEN "Build doxygen source documentation" OFF)

# System features
cmake_dependent_option(ENABLE_SYSLOG "syslog support" ON "NOT WIN32" OFF)
option(ENABLE_INOTIFY "inotify support" ON)
option(IO_URING "Linux io_uring support" ON)
option(ENABLE_SYSTEMD "systemd support" OFF)

# Developer options
option(BUILD_TESTING "Build the unit tests" OFF)
option(BUILD_FUZZER "Build fuzzers" OFF)
option(LIBFUZZER "Enable libFuzzer support" ON)

# System call support
option(ENABLE_EPOLL "Use epoll on Linux" ON)
option(ENABLE_EVENTFD "Use eventfd() on Linux" ON)
option(ENABLE_SIGNALFD "Use signalfd() on Linux" ON)

# Network support
option(ENABLE_TCP "Support for clients connecting via TCP" ON)
option(ENABLE_IPV6 "Support for IPv6" ON)
option(ENABLE_LOCAL_SOCKET "Support for clients via local sockets" ON)

# Audio formats
option(ENABLE_DSD "Support the DSD audio format" ON)

# Database
option(ENABLE_DATABASE "Enable music database" ON)
set(ENABLE_UPNP "auto" CACHE STRING "UPnP support: auto/pupnp/npupnp/disabled")

# Neighbor
option(ENABLE_NEIGHBOR "Enable neighbor discovery" ON)

# Storage plugins
option(ENABLE_UDISKS "Support for removable media using udisks2" OFF)
option(ENABLE_WEBDAV "WebDAV support" OFF)

# Playlist plugins
option(ENABLE_CUE "CUE sheet support" ON)

# Input plugins
option(ENABLE_CDIO_PARANOIA "libcdio_paranoia input plugin" OFF)
option(ENABLE_CURL "HTTP client using CURL" OFF)
option(ENABLE_NFS "NFS protocol support using libnfs" OFF)
option(ENABLE_SMBCLIENT "SMB support using libsmbclient" OFF)

# Commercial services
option(ENABLE_QOBUZ "Qobuz client" OFF)

# Archive plugins
option(ENABLE_BZIP2 "bzip2 support using libbz2" OFF)
option(ENABLE_ISO9660 "ISO9660 support using libiso9660" OFF)
option(ENABLE_ZZIP "ZIP support using zziplib" OFF)

# Tag plugins
option(ENABLE_ID3TAG "ID3 support using libid3tag" OFF)
option(ENABLE_CHROMAPRINT "ChromaPrint / AcoustID support" OFF)

# Decoder plugins
option(ENABLE_ADPLUG "AdPlug decoder plugin" OFF)
option(ENABLE_AUDIOFILE "libaudiofile decoder plugin" OFF)
option(ENABLE_FAAD "AAC decoder using libfaad" OFF)
option(ENABLE_FFMPEG "FFmpeg codec support" OFF)
option(ENABLE_FLAC "FLAC decoder plugin" OFF)
option(ENABLE_FLUIDSYNTH "fluidsynth MIDI decoder plugin" OFF)
option(ENABLE_GME "Game Music Emulator decoder plugin" OFF)
option(ENABLE_MAD "MP3 decoder using libmad" OFF)
option(ENABLE_MIKMOD "MikMod decoder plugin" OFF)
option(ENABLE_MODPLUG "Modplug decoder plugin" OFF)
option(ENABLE_OPENMPT "OpenMPT decoder plugin" OFF)
option(ENABLE_MPCDEC "Musepack decoder plugin" OFF)
option(ENABLE_MPG123 "MP3 decoder using libmpg123" OFF)
option(ENABLE_OPUS "Opus decoder plugin" OFF)
option(ENABLE_SIDPLAY "C64 SID support via libsidplayfp" OFF)
option(ENABLE_PSGPLAY "Atari SNDH support via PSG play" OFF)
option(ENABLE_SNDFILE "libsndfile decoder plugin" OFF)
option(ENABLE_TREMOR "Fixed-point vorbis decoder plugin" OFF)
option(ENABLE_VGMSTREAM "vgmstream decoder plugin" OFF)
option(ENABLE_VORBIS_DECODER "Vorbis decoder plugin" OFF)
option(ENABLE_WAVPACK "WavPack decoder plugin" OFF)
option(ENABLE_WILDMIDI "WildMidi decoder plugin" OFF)

# Encoder plugins
option(ENABLE_VORBISENC "Vorbis encoder plugin" OFF)
option(ENABLE_LAME "LAME MP3 encoder plugin" OFF)
option(ENABLE_TWOLAME "TwoLAME MP2 encoder plugin" OFF)
option(ENABLE_SHINE "shine MP3 encoder plugin" OFF)
option(ENABLE_WAVE_ENCODER "PCM wave encoder plugin" ON)

# Filter plugins
option(ENABLE_LIBSAMPLERATE "libsamplerate resampler" OFF)
option(ENABLE_SOXR "libsoxr resampler" OFF)

# Output plugins
option(ENABLE_ALSA "ALSA support" OFF)
option(ENABLE_AO "libao output plugin" OFF)
option(ENABLE_FIFO "FIFO output plugin" ON)
option(ENABLE_HTTPD "HTTP streaming output plugin" ON)
option(ENABLE_JACK "JACK output plugin" OFF)
option(ENABLE_OPENAL "OpenAL output plugin" OFF)
option(ENABLE_OSS "Open Sound System support" OFF)
option(ENABLE_PIPE "Pipe output plugin" ON)
option(ENABLE_PIPEWIRE "PipeWire support" OFF)
option(ENABLE_PULSE "PulseAudio support" OFF)
option(ENABLE_RECORDER "Recorder output plugin" ON)
option(ENABLE_SHOUT "Shoutcast streaming support" OFF)
option(ENABLE_SNAPCAST "Snapcast output plugin" ON)
option(ENABLE_SNDIO "sndio output plugin" OFF)
option(ENABLE_SOLARIS_OUTPUT "Solaris /dev/audio support" OFF)
option(ENABLE_TINYALSA "tinyalsa output plugin" OFF)

# Misc libraries
option(ENABLE_DBUS "D-Bus support" OFF)
option(ENABLE_EXPAT "Expat XML support" OFF)
option(ENABLE_ICU "Use libicu for Unicode" OFF)
option(ENABLE_ICONV "Use iconv() for character set conversion" OFF)
option(ENABLE_NLOHMANN_JSON "nlohmann_json for JSON support" OFF)
option(ENABLE_PCRE "Regular expression support (using libpcre)" OFF)
option(ENABLE_SQLITE "SQLite database support" OFF)
option(ENABLE_ZLIB "zlib support" OFF)

set(ENABLE_ZEROCONF "auto" CACHE STRING "Zeroconf: auto/avahi/bonjour/disabled")
set(ENABLE_UPNP_CHOICE "auto" CACHE STRING "UPnP: auto/pupnp/npupnp/disabled")

# ---- Platform detection ----
if(WIN32)
  set(IS_WINDOWS TRUE)
  set(IS_LINUX FALSE)
  set(IS_ANDROID FALSE)
  set(IS_DARWIN FALSE)
elseif(APPLE)
  set(IS_WINDOWS FALSE)
  set(IS_LINUX FALSE)
  set(IS_ANDROID FALSE)
  set(IS_DARWIN TRUE)
elseif(CMAKE_SYSTEM_NAME MATCHES "Linux|Android")
  set(IS_WINDOWS FALSE)
  set(IS_LINUX TRUE)
  if(CMAKE_SYSTEM_NAME STREQUAL "Android")
    set(IS_ANDROID TRUE)
  else()
    set(IS_ANDROID FALSE)
  endif()
  set(IS_DARWIN FALSE)
else()
  set(IS_WINDOWS FALSE)
  set(IS_LINUX FALSE)
  set(IS_ANDROID FALSE)
  set(IS_DARWIN FALSE)
endif()

# ---- Event backend feature flags ----
if(IS_LINUX AND NOT IS_ANDROID)
  if(ENABLE_EPOLL)
    set(USE_EPOLL TRUE)
  endif()
  if(ENABLE_EVENTFD)
    set(USE_EVENTFD TRUE)
  endif()
  if(ENABLE_SIGNALFD)
    set(USE_SIGNALFD TRUE)
  endif()
endif()

# ---- Compile definitions ----
add_compile_definitions(
  $<$<BOOL:${IS_LINUX}>:_GNU_SOURCE>
  $<$<BOOL:${IS_ANDROID}>:ANDROID>
)

if(IS_WINDOWS)
  add_compile_definitions(
    WINVER=0x0600 _WIN32_WINNT=0x0600
    UNICODE _UNICODE
    STRICT
    WIN32_LEAN_AND_MEAN
    NOGDI NOBITMAP NOCOMM NOUSER
    COM_NO_WINDOWS_H
    _WIN32_IE=0
  )
endif()

# ---- Compiler flags ----
include(CheckCCompilerFlag)
include(CheckCXXCompilerFlag)

# Common warning flags
set(MPD_C_WARN_FLAGS
  -Wcast-qual -Wdouble-promotion -Wmissing-declarations
  -Wmissing-prototypes -Wstrict-prototypes
  -Wshadow -Wunused -Wvla -Wwrite-strings
)

set(MPD_CXX_WARN_FLAGS
  -Wcast-qual -Wdouble-promotion -Wmissing-declarations
  -Wshadow -Wunused -Wvla -Wwrite-strings
  -Wextra-semi -Wmismatched-tags
  -Woverloaded-virtual -Wsign-promo -Wsuggest-override
  -Wno-missing-field-initializers
  -Wno-non-virtual-dtor
)

# GCC-only: в clang этих предупреждений нет, и он на каждую единицу выводит
# unknown-warning-option (в Windows CI за сборку набегало 396 строк).
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU")
  list(APPEND MPD_CXX_WARN_FLAGS
    -Wcomma-subscript -Wvolatile -Wvirtual-inheritance
  )
endif()

# Clang-specific
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  list(APPEND MPD_CXX_WARN_FLAGS
    -Wunreachable-code-aggressive
    -Wused-but-marked-unused
    -Wcomma -Wheader-hygiene
    -Winconsistent-missing-destructor-override
  )
endif()

# Optimization flags
set(MPD_CXX_OPT_FLAGS
  -ffast-math -ftree-vectorize
  -fno-threadsafe-statics
  -fmerge-all-constants
)

# Non-debug flags: function-sections, data-sections
if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
  list(APPEND MPD_CXX_OPT_FLAGS -ffunction-sections -fdata-sections)
  set(MPD_C_OPT_FLAGS -ffunction-sections -fdata-sections)
  set(MPD_LD_OPT_FLAGS -Wl,--gc-sections)
endif()

# Harden flags (ELF/Linux only — not supported by MSYS2/CLANG64 LLD)
if(NOT IS_WINDOWS)
set(MPD_LD_FLAGS
  -Wl,-z,relro
  -Wl,-z,now
)
endif()

# Suppress bogus warnings
# -Wno-nan-infinity-disabled — клаузура Clang (GCC её не знает и печатает
# «unrecognized command-line option» на каждую единицу трансляции: 101 раз в
# build-full); в meson список проходил через add_supported_cxx_args, здесь
# ветки вручную — и флаг попал в обе.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU")
  set(MPD_CXX_SUPPRESS_FLAGS
    -Wno-stringop-overflow
  )
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  set(MPD_CXX_SUPPRESS_FLAGS
    -Wno-nan-infinity-disabled
  )
endif()

# Visibility
set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

# Apply flags
function(mpd_add_compile_flags target)
  foreach(flag ${MPD_CXX_WARN_FLAGS} ${MPD_CXX_OPT_FLAGS} ${MPD_CXX_SUPPRESS_FLAGS})
    target_compile_options(${target} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:${flag}>)
  endforeach()
  foreach(flag ${MPD_C_WARN_FLAGS} ${MPD_C_OPT_FLAGS})
    target_compile_options(${target} PRIVATE $<$<COMPILE_LANGUAGE:C>:${flag}>)
  endforeach()
  target_link_options(${target} PRIVATE ${MPD_LD_FLAGS} ${MPD_LD_OPT_FLAGS})
endfunction()

# ---- Include directories ----
set(INC_BASE ${CMAKE_CURRENT_SOURCE_DIR}/src)
set(INC_BUILD ${CMAKE_CURRENT_BINARY_DIR})
set(INC_BUILD_SRC ${CMAKE_CURRENT_BINARY_DIR}/src)

# Global include paths (applied to all targets in this directory and below)
include_directories(${INC_BASE} ${INC_BUILD} ${INC_BUILD_SRC})

# ---- Package search ----
find_program(PKG_CONFIG_EXECUTABLE pkg-config)
if(PKG_CONFIG_EXECUTABLE)
  set(PKG_CONFIG_USE_CMAKE_PREFIX_PATH ON)
endif()

include(FindPkgConfig)
include(CheckIncludeFile)
include(CheckFunctionExists)
include(CheckSymbolExists)
include(CheckTypeSize)
include(CheckStructHasMember)

# ---- Function checks ----
check_function_exists(getpwnam_r HAVE_GETPWNAM_R)
check_function_exists(fnmatch HAVE_FNMATCH)
check_function_exists(strndup HAVE_STRNDUP)
check_function_exists(strcasestr HAVE_STRCASESTR)

if(IS_LINUX)
  set(HAVE_PRCTL TRUE)
endif()

if(ENABLE_SYSLOG)
  check_function_exists(syslog HAVE_SYSLOG)
endif()

if(IS_LINUX AND ENABLE_INOTIFY AND ENABLE_DATABASE)
  set(ENABLE_INOTIFY_ACTUAL TRUE)
else()
  set(ENABLE_INOTIFY_ACTUAL FALSE)
endif()

# config.h читает #cmakedefine ENABLE_INOTIFY, т.е. опцию, а не результат:
# исходные списки (src/event/CMakeLists.txt:29, src/db/CMakeLists.txt:51)
# гейтятся ENABLE_INOTIFY_ACTUAL, а макрос оставался истинным и при
# -DENABLE_DATABASE=OFF — meson же считает
#   enable_inotify = get_option('inotify') and is_linux and enable_database
# и именно это кладёт в config.h.  Без этого соответствия mpd --version
# врал: в конфигурации без базы он печатал «inotify», хотя
# InotifyEvent.cxx/InotifyManager.cxx не компилировались.  #cmakedefine не
# умеет смотреть в переменную под другим именем, поэтому имя подставляется
# здесь (тот же приём, что set(HAVE_TCP ${ENABLE_TCP}) в src/net).
set(ENABLE_INOTIFY ${ENABLE_INOTIFY_ACTUAL})

# ---- Version.h generation ----
set(SYSTEM_CONFIG_FILE_LOCATION "${CMAKE_INSTALL_SYSCONFDIR}/mpd.conf")
set(VERSION_H_CONTENT
  "/* Generated by cmake */\n"
  "#pragma once\n"
  "#define PACKAGE \"mpd\"\n"
  "#define PACKAGE_NAME \"mpd\"\n"
  "#define VERSION \"${PROJECT_VERSION}\"\n"
  "#define PROTOCOL_VERSION \"${PROTOCOL_VERSION}\"\n"
  "#define SYSTEM_CONFIG_FILE_LOCATION \"${SYSTEM_CONFIG_FILE_LOCATION}\"\n"
)
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/Version.h ${VERSION_H_CONTENT})

# GitVersion handling - use current git describe or fallback
find_package(Git QUIET)
if(Git_FOUND)
  # Try to get git describe, but use a fallback string
  execute_process(
    COMMAND ${GIT_EXECUTABLE} describe --always --dirty --abbrev=7
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    OUTPUT_VARIABLE GIT_DESCRIBE
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
  )
endif()
if(NOT GIT_DESCRIBE)
  set(GIT_DESCRIBE "v${PROJECT_VERSION}")
endif()

configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/src/GitVersion.cxx.in
  ${CMAKE_CURRENT_BINARY_DIR}/src/GitVersion.cxx
)
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/src/GitVersion.hxx
  ${CMAKE_CURRENT_BINARY_DIR}/src/GitVersion.hxx
  COPYONLY
)

# ---- Global config.h ----
# Внимание: этот список сейчас никуда не подставлен (config.h рождается
# configure_file() ниже из config.h.cmake).  В текущем виде он и не должен
# подключаться: HAVE_X=${HAVE_X} при ненайденной функции разворачивается в
# -DHAVE_X= или -DHAVE_X=FALSE, а это по-прежнему #define — #ifdef HAVE_X
# остался бы истинным.  Если список оживлять, то только по инварианту
# «тело 1, выключенное не определяется вовсе», как в mpd_find_package.
set(CONFIG_H_DEFINES
  "PACKAGE=\"mpd\""
  "PACKAGE_NAME=\"mpd\""
  "VERSION=\"${PROJECT_VERSION}\""
  "PROTOCOL_VERSION=\"${PROTOCOL_VERSION}\""
  "SYSTEM_CONFIG_FILE_LOCATION=\"${CMAKE_INSTALL_SYSCONFDIR}/mpd.conf\""
  "HAVE_GETPWNAM_R=${HAVE_GETPWNAM_R}"
  "HAVE_FNMATCH=${HAVE_FNMATCH}"
  "HAVE_STRNDUP=${HAVE_STRNDUP}"
  "HAVE_STRCASESTR=${HAVE_STRCASESTR}"
  "HAVE_PRCTL=${HAVE_PRCTL}"
  "HAVE_SYSLOG=${HAVE_SYSLOG}"
  "ENABLE_INOTIFY=${ENABLE_INOTIFY_ACTUAL}"
)

# ---- Feature detection via pkg-config ----
macro(mpd_find_package var pkg_name)
  string(TOUPPER ${var} VAR_UPPER)
  message(STATUS "mpd_find_package: ${var} (${pkg_name}) ENABLE_${VAR_UPPER}=${ENABLE_${VAR_UPPER}}")
  if(ENABLE_${VAR_UPPER})
    pkg_check_modules(${var} ${pkg_name})
    if(${var}_FOUND)
      # =1 обязательно: то же имя заводится и через #cmakedefine в config.h.cmake
      # или Features.h*.cmake.  Голый -DENABLE_X эквивалентен #define ENABLE_X 1,
      # а #cmakedefine без значения подставляет пустое тело — разные тела значат
      # «X» redefined на каждую единицу трансляции (в build-full таких было 1111
      # предупреждений только по этому совпадению).  Везде, где макрос имеет
      # право быть, тело — 1.
      add_compile_definitions(ENABLE_${VAR_UPPER}=1)
    else()
      message(STATUS "${pkg_name} not found — disabling ENABLE_${VAR_UPPER}")
      set(ENABLE_${VAR_UPPER} OFF)
    endif()
  endif()
endmacro()

# Threads
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)
check_function_exists(pthread_setname_np HAVE_PTHREAD_SETNAME_NP)

# fmt library (header-only in some versions, but we need the target)
pkg_check_modules(FMT fmt)
if(FMT_FOUND)
  add_library(fmt::fmt INTERFACE IMPORTED)
  set_target_properties(fmt::fmt PROPERTIES
    INTERFACE_INCLUDE_DIRECTORIES "${FMT_INCLUDE_DIRS}"
    INTERFACE_LINK_LIBRARIES "${FMT_LIBRARIES}"
    INTERFACE_LINK_DIRECTORIES "${FMT_LIBRARY_DIRS}"
  )
else()
  message(FATAL_ERROR "fmt library not found")
endif()

# Core dependencies
mpd_find_package(CURL libcurl)
mpd_find_package(EXPAT expat)
mpd_find_package(FLAC flac)
mpd_find_package(OGG ogg)
mpd_find_package(OPUS opus)
# libvorbis is probed under the name ENABLE_VORBIS because that is the variable
# mpd_find_package() keys on, but no option() declares it and no source reads it:
# the users of this library name themselves ENABLE_VORBIS_DECODER (the decoder)
# and ENABLE_VORBISENC (the encoder, whose include dirs are VORBIS_INCLUDE_DIRS
# too).  Derive the probe from those two and propagate a miss back, or a bare
# -DENABLE_VORBIS_DECODER=ON builds the decoder against an empty
# VORBIS_LIBRARIES/VORBIS_INCLUDE_DIRS.
if(ENABLE_VORBIS_DECODER OR ENABLE_VORBISENC)
  set(ENABLE_VORBIS ON)
endif()
mpd_find_package(VORBIS vorbis)
if(NOT ENABLE_VORBIS)
  set(ENABLE_VORBIS_DECODER OFF)
  set(ENABLE_VORBISENC OFF)
endif()
mpd_find_package(VORBISENC vorbisenc)
mpd_find_package(PCRE2 libpcre2-8)
mpd_find_package(SQLITE sqlite3)
mpd_find_package(ZLIB zlib)
mpd_find_package(DBUS dbus-1)
mpd_find_package(ICU_I18N icu-i18n)
mpd_find_package(ICU_UC icu-uc)
mpd_find_package(ALSA alsa)
mpd_find_package(PULSE libpulse)
mpd_find_package(PIPEWIRE libpipewire-0.3)
mpd_find_package(JACK jack)
mpd_find_package(OPENAL openal)
mpd_find_package(SHOUT shout)
mpd_find_package(NFS libnfs)
mpd_find_package(SAMPLERATE samplerate)
mpd_find_package(SOXR soxr)
mpd_find_package(SNDFILE sndfile)
mpd_find_package(CDIO_PARANOIA libcdio_paranoia)
mpd_find_package(CHROMAPRINT libchromaprint)
mpd_find_package(LIBSYSTEMD libsystemd)
if(ENABLE_FFMPEG)
  pkg_check_modules(FFMPEG libavformat libavcodec libavutil)
  if(FFMPEG_FOUND)
    add_compile_definitions(ENABLE_FFMPEG=1 HAVE_LIBAVUTIL=1)
    # libavutil даёт и Base64, и MD5 (src/lib/crypto/CMakeLists.txt собирает
    # эти единицы по тем же переменным, а config.h передаёт их коду).
    set(HAVE_BASE64 1)
    set(HAVE_MD5 1)
  else()
    # Без библиотек переменную надо снять: по ENABLE_FFMPEG живут #cmakedefine в
    # config.h, таблица в src/input/Registry.cxx:18 и src/decoder/DecoderList.cxx:106,
    # а src/lib/ffmpeg/CMakeLists.txt заводит из неё STATIC-цель с пустыми
    # ${FFMPEG_INCLUDE_DIRS}.  Meson выводил enable_ffmpeg из самого
    # dependency('libavformat'), т.е. ложь была невозможна по построению.
    message(STATUS "FFmpeg requested but libavformat/libavcodec/libavutil not found — disabling ENABLE_FFMPEG")
    set(ENABLE_FFMPEG OFF)
  endif()
endif()
mpd_find_package(AVAHI avahi-client)
mpd_find_package(OPENMPT libopenmpt)
mpd_find_package(MODPLUG libmodplug)
mpd_find_package(MIKMOD libmikmod)
mpd_find_package(SIDPLAYFP libsidplayfp)
mpd_find_package(WILDMIDI wildmidi)
mpd_find_package(FAAD faad2)
mpd_find_package(TWOLAME twolame)
mpd_find_package(SHINE shine)
mpd_find_package(WAVPACK wavpack)
mpd_find_package(ADPLUG adplug)
mpd_find_package(AUDIOFILE audiofile)
mpd_find_package(FLUIDSYNTH fluidsynth)
mpd_find_package(GME libgme)
mpd_find_package(TINYALSA tinyalsa)
mpd_find_package(ZZIP zziplib)
mpd_find_package(AO ao)
mpd_find_package(NLOHMANN_JSON nlohmann_json)
mpd_find_package(ISO9660 libiso9660)
mpd_find_package(LIBMPDCLIENT libmpdclient)

# Tremor is the fixed-point Vorbis decoder, found through pkg-config as
# `vorbisidec`.  It is not a separate plugin: VorbisDecoderPlugin.cxx switches
# its API on HAVE_TREMOR, so linking it next to libvorbis would put two
# definitions of the same decoder into one binary.
if(ENABLE_TREMOR)
  if(ENABLE_VORBIS_DECODER)
    message(FATAL_ERROR
      "Cannot build both, the Vorbis decoder AND the Tremor (Vorbis fixed-point) decoder")
  endif()
  pkg_check_modules(VORBISIDEC vorbisidec)
  if(NOT VORBISIDEC_FOUND)
    message(STATUS "vorbisidec not found — disabling ENABLE_TREMOR")
    set(ENABLE_TREMOR OFF)
  endif()
endif()

# ---- Find libraries without pkg-config files ----
macro(mpd_find_library var libname desc)
  string(TOUPPER ${var} VAR_UPPER)
  if(ENABLE_${VAR_UPPER})
    find_library(${var}_LIBRARY ${libname})
    if(${var}_LIBRARY)
      add_library(${var} UNKNOWN IMPORTED)
      set_target_properties(${var} PROPERTIES
        IMPORTED_LOCATION "${${var}_LIBRARY}"
      )
    else()
      message(STATUS "${desc} (${libname}) not found — disabling ENABLE_${VAR_UPPER}")
      set(ENABLE_${VAR_UPPER} OFF)
    endif()
  endif()
endmacro()

mpd_find_library(MAD mad "MP3 decoder library")
mpd_find_library(MPG123 mpg123 "MPG123 library")
if(ENABLE_MPCDEC)
  mpd_find_library(MPCDEC mpcdec "Musepack decoder library")
endif()
if(ENABLE_VGMSTREAM)
  mpd_find_library(VGMSTREAM vgmstream "vgmstream library")
endif()
if(ENABLE_FAAD AND NOT FAAD_FOUND)
  mpd_find_library(FAAD faad "FAAD library")
endif()
if(ENABLE_SMBCLIENT)
  mpd_find_library(SMBCLIENT smbclient "SMB client library")
endif()
if(ENABLE_SNDIO)
  mpd_find_library(SNDIO sndio "sndio library")
endif()
mpd_find_library(BZIP2 bz2 "bzip2 compression library")
if(IS_WINDOWS)
  mpd_find_library(WS2_32 ws2_32 "Winsock library")
  mpd_find_library(SHLWAPI shlwapi "Shell Lightweight API")
  mpd_find_library(WINMM winmm "Windows Multimedia")
  mpd_find_library(KSUSER ksuser "Kernel Streaming user library")
  mpd_find_library(OLE32 ole32 "OLE32 library")
endif()

# ---- ICU / iconv ----
if(ICU_I18N_FOUND AND ICU_UC_FOUND)
  set(HAVE_ICU TRUE)
else()
  set(HAVE_ICU FALSE)
  if(ENABLE_ICONV)
    pkg_check_modules(ICONV iconv)
    if(ICONV_FOUND)
      set(HAVE_ICONV TRUE)
    endif()
  endif()
endif()

# ---- Udisks2 ----
if(ENABLE_UDISKS AND NOT ENABLE_UDISKS_DISABLED)
  find_package(PkgConfig)
  pkg_check_modules(UDISKS2 udisks2)
endif()

# ---- io_uring (requires epoll) ----
if(IS_LINUX AND NOT IS_ANDROID AND IO_URING AND USE_EPOLL)
  pkg_check_modules(URING liburing)
  if(URING_FOUND)
    set(HAVE_URING TRUE)
  endif()
endif()

# ---- UPnP (auto/pupnp/npupnp/disabled) ----
set(ENABLE_UPNP_ACTUAL FALSE)
if(NOT ENABLE_UPNP_CHOICE STREQUAL "disabled")
  if(ENABLE_UPNP_CHOICE STREQUAL "pupnp" OR ENABLE_UPNP_CHOICE STREQUAL "auto")
    pkg_check_modules(PUPNP libupnp)
    if(PUPNP_FOUND)
      set(ENABLE_UPNP_ACTUAL TRUE)
      set(USING_PUPNP TRUE)
      add_compile_definitions(USING_PUPNP=1)
    endif()
  endif()
  if(NOT ENABLE_UPNP_ACTUAL AND (ENABLE_UPNP_CHOICE STREQUAL "npupnp" OR ENABLE_UPNP_CHOICE STREQUAL "auto"))
    pkg_check_modules(NPUPNP libnpupnp)
    if(NPUPNP_FOUND)
      set(ENABLE_UPNP_ACTUAL TRUE)
      add_compile_definitions(USING_PUPNP=0)
    endif()
  endif()
endif()
if(ENABLE_UPNP_ACTUAL)
  add_compile_definitions(ENABLE_UPNP)
endif()

# ---- Zeroconf (auto/avahi/bonjour/disabled) ----
if(NOT ENABLE_ZEROCONF STREQUAL "disabled")
  if(ENABLE_ZEROCONF STREQUAL "avahi" OR ENABLE_ZEROCONF STREQUAL "auto")
    pkg_check_modules(AVAHI_CLIENT avahi-client)
  endif()
  if(NOT AVAHI_CLIENT_FOUND AND (ENABLE_ZEROCONF STREQUAL "bonjour" OR ENABLE_ZEROCONF STREQUAL "auto"))
    # Bonjour (mdnsresponder) - macOS built-in
    if(IS_DARWIN)
      set(HAVE_BONJOUR TRUE)
    endif()
  endif()
endif()

# ---- OpenSSL ----
find_package(OpenSSL QUIET)
if(OpenSSL_FOUND)
  add_compile_definitions(ENABLE_OPENSSL=1)
endif()

# ---- libmpdclient ----
if(LIBMPDCLIENT_FOUND)
  add_compile_definitions(ENABLE_LIBMPDCLIENT=1)
endif()

# ---- id3tag ----
mpd_find_package(ID3TAG id3tag)

# ---- libgcrypt (for Qobuz) ----
# Как в meson-первоисточнике: есть ffmpeg — MD5 берётся из libavutil и
# libgcrypt не нужен вовсе.  Иначе ищем его через pkg-config: потребитель
# (src/lib/gcrypt/CMakeLists.txt) читает LIBGCRYPT_LIBRARIES и
# LIBGCRYPT_INCLUDE_DIRS, которые find_package(LibGcrypt) не заполнял никогда
# — своего Find-модуля у нас нет, а CMAKE_MODULE_PATH не задаётся.
if(ENABLE_QOBUZ AND NOT FFMPEG_FOUND)
  # IMPORTED_TARGET обязателен: pkg-config отдаёт голое имя «gcrypt», а цель с
  # таким именем уже существует — target_link_libraries прочитал бы её как
  # self-link («Target "gcrypt" links to itself»).
  pkg_check_modules(LIBGCRYPT IMPORTED_TARGET libgcrypt)
  if(LIBGCRYPT_FOUND)
    add_compile_definitions(ENABLE_GCRYPT=1)
    set(HAVE_MD5 1)
  else()
    message(STATUS "libgcrypt not found — disabling ENABLE_QOBUZ")
    set(ENABLE_QOBUZ OFF)
  endif()
endif()

# ---- nlohmann_json ----
if(NLOHMANN_JSON_FOUND)
  add_compile_definitions(HAVE_NLOHMANN_JSON=1)
endif()

# ---- Qobuz: curl + nlohmann_json + MD5 (meson: enable_qobuz =
# curl_dep.found() and nlohmann_json_dep.found() and crypto_md5_dep.found()) ----
# Без этой проверки плагин добавлялся в сборку при любом ENABLE_QOBUZ и
# валялся на линковке: CurlInit, Curl::AsyncRequest и Gcrypt::MD5 ни с чем не
# связывались, когда curl/json не просили явно.
if(ENABLE_QOBUZ AND NOT (CURL_FOUND AND NLOHMANN_JSON_FOUND AND HAVE_MD5))
  message(STATUS "Qobuz requires CURL, nlohmann_json and MD5 — disabling ENABLE_QOBUZ")
  set(ENABLE_QOBUZ OFF)
endif()

# ---- OSS (meson: src/lib/oss/meson.build) ----
# Макрос называется HAVE_OSS, а не ENABLE_OSS: его читает #cmakedefine в
# config.h.cmake:36, а по нему же Registry.cxx:61 заводит строку таблицы
# output-плагинов.  До этой правки макрос не задавался нигде в дереве:
# src/lib/oss/CMakeLists.txt сначала писал set(ENABLE_OSS FALSE) и тут же
# проверял ENABLE_OSS, а add_compile_definitions(HAVE_OSS=1) живёт в области
# видимости своего каталога и до Registry.cxx дойти не мог.  Исходники
# OssOutputPlugin.cxx/OssMixerPlugin.cxx при этом собирались (они смотрели на
# ENABLE_OSS) — выход type "oss" компилировался и молча отсутствовал в
# списке выходов.  Теперь обе половины смотрят на HAVE_OSS.
# meson: auto выключал OSS при доступном ALSA и включал при наличии
# sys/soundcard.h; явно запрошен и заголовка нет → ошибка.  У опции
# переносимый default OFF, поэтому авто-ветка не нужна, а явный
# -DENABLE_OSS=ON без заголовка ошибается так же, как meson.
if(ENABLE_OSS)
  check_include_file("sys/soundcard.h" HAVE_OSS)
  if(NOT HAVE_OSS)
    message(FATAL_ERROR "OSS requested but sys/soundcard.h not found")
  endif()
endif()

# ---- Windows-specific ----
if(IS_WINDOWS)
  # Generate Windows resource file
  # Will be done in win32/
endif()

# ---- Configure config.h ----
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/config.h.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/config.h
)

# ---- Build targets ----
# Include src directory tree
add_subdirectory(src)

# Тестовый набор (optional). Каталог подключается вместе с enable_testing():
# без него add_test() из test/ не регистрирует ничего, и ctest честно отвечает
# «No tests were found» — раньше блок был мёртвым (test/CMakeLists.txt
# отсутствовал), поэтому -DBUILD_TESTING=ON валился на конфигурировании.
#
# Рамки берём из nixpkgs (devShell во flake.nix), а не держим в дереве:
# doctest — ассерты и кейсы, trompeloeil — подмена там, где виртуальный
# интерфейс уже есть в production-коде.
if(BUILD_TESTING)
  enable_testing()
  find_package(doctest REQUIRED)
  find_package(trompeloeil REQUIRED)
  add_subdirectory(test)
endif()

# Fuzzer (optional)
if(BUILD_FUZZER)
  add_subdirectory(test/fuzzer)
endif()

# Documentation (optional)
if(ENABLE_DOCUMENTATION)
  add_subdirectory(doc)
endif()

# Systemd (optional)
if(ENABLE_SYSTEMD)
  add_subdirectory(systemd)
endif()
