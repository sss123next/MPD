# MPD - src/CMakeLists.txt
# This builds the mpd executable from all module static libraries

# ---- Source files for the main executable ----
# Sources collected from the ported CMake modules
set(MPD_SOURCES
  Main.cxx
  ${CMAKE_BINARY_DIR}/src/GitVersion.cxx
  protocol/ArgParser.cxx
  protocol/IdleFlags.cxx
  command/CommandError.cxx
  command/PositionArg.cxx
  command/AllCommands.cxx
  command/QueueCommands.cxx
  command/TagCommands.cxx
  command/PlayerCommands.cxx
  command/PlaylistCommands.cxx
  command/FileCommands.cxx
  command/OutputCommands.cxx
  command/MessageCommands.cxx
  command/ClientCommands.cxx
  command/PartitionCommands.cxx
  command/OtherCommands.cxx
  command/CommandListBuilder.cxx
  config/PartitionConfig.cxx
  config/PlayerConfig.cxx
  config/ReplayGainConfig.cxx
  Idle.cxx
  decoder/Thread.cxx
  decoder/Control.cxx
  decoder/Bridge.cxx
  decoder/DecoderPrint.cxx
  client/Listener.cxx
  client/Client.cxx
  client/Config.cxx
  client/Domain.cxx
  client/Event.cxx
  client/Expire.cxx
  client/Idle.cxx
  client/List.cxx
  client/New.cxx
  client/Process.cxx
  client/Read.cxx
  client/Write.cxx
  client/Message.cxx
  client/Subscribe.cxx
  client/File.cxx
  client/Response.cxx
  client/ThreadBackgroundCommand.cxx
  client/ProtocolFeature.cxx
  client/StringNormalization.cxx
  Listen.cxx
  LogInit.cxx
  ls.cxx
  Instance.cxx
  MusicBuffer.cxx
  MusicPipe.cxx
  MusicChunk.cxx
  MusicChunkPtr.cxx
  Mapper.cxx
  Partition.cxx
  Permission.cxx
  player/CrossFade.cxx
  player/Thread.cxx
  player/Control.cxx
  PlaylistError.cxx
  PlaylistPrint.cxx
  PlaylistSave.cxx
  playlist/Length.cxx
  playlist/PlaylistStream.cxx
  playlist/PlaylistMapper.cxx
  playlist/PlaylistAny.cxx
  playlist/PlaylistSong.cxx
  playlist/PlaylistQueue.cxx
  playlist/Print.cxx
  db/PlaylistVector.cxx
  queue/Queue.cxx
  queue/Print.cxx
  queue/Save.cxx
  queue/Selection.cxx
  queue/Playlist.cxx
  queue/PlaylistControl.cxx
  queue/PlaylistEdit.cxx
  queue/PlaylistTag.cxx
  queue/PlaylistState.cxx
  LocateUri.cxx
  SongUpdate.cxx
  SongLoader.cxx
  SongPrint.cxx
  SongSave.cxx
  StateFile.cxx
  StateFileConfig.cxx
  Stats.cxx
  TagPrint.cxx
  TagSave.cxx
  TagFile.cxx
  TagStream.cxx
  TagAny.cxx
  TimePrint.cxx
  mixer/Memento.cxx
  PlaylistDirectory.cxx
  PlaylistFile.cxx
)

# Platform-specific sources
if(WIN32)
  list(APPEND MPD_SOURCES win32/Win32Main.cxx win32/Daemon.cxx)
endif()

# IS_ANDROID, а не ANDROID: переменной ANDROID в CMake нет (CMake задаёт
# WIN32, APPLE, UNIX, BSD), а в этом дереве ANDROID — только препроцессорное
# определение из add_compile_definitions($<$<BOOL:${IS_ANDROID}>:ANDROID>) в
# корне.  Meson спрашивал host_machine.system() == 'android'; порт подставил
# имя макроса, поэтому условие не срабатывало никогда и android/*.cxx не
# попадали в сборку ни при какой конфигурации.
if(NOT IS_ANDROID)
  list(APPEND MPD_SOURCES
    CommandLine.cxx
    unix/SignalHandlers.cxx
  )
  if(NOT WIN32)
    list(APPEND MPD_SOURCES unix/Daemon.cxx)
  endif()
else()
  list(APPEND MPD_SOURCES
    android/Bridge.cxx
    android/Context.cxx
    android/AudioManager.cxx
    android/AudioFocus.cxx
    android/Environment.cxx
    android/LogListener.cxx
  )
endif()

# Database-dependent sources
if(ENABLE_DATABASE)
  list(APPEND MPD_SOURCES
    storage/StorageState.cxx
    queue/PlaylistUpdate.cxx
    command/StorageCommands.cxx
    command/DatabaseCommands.cxx
  )
endif()

# CURL-dependent
if(CURL_FOUND)
  list(APPEND MPD_SOURCES RemoteTagCache.cxx)
endif()

# SQLite-dependent
if(SQLITE_FOUND)
  list(APPEND MPD_SOURCES
    command/StickerCommands.cxx
    sticker/Database.cxx
    sticker/Print.cxx
    sticker/SongSticker.cxx
    sticker/TagSticker.cxx
    sticker/AllowedTags.cxx
    sticker/CleanupService.cxx
  )
endif()

# Chromaprint-dependent
if(CHROMAPRINT_FOUND)
  list(APPEND MPD_SOURCES
    command/FingerprintCommands.cxx
    lib/chromaprint/DecoderClient.cxx
  )
endif()

# Subdirectories (order matters for dependency resolution)
add_subdirectory(util)
add_subdirectory(uri)
add_subdirectory(protocol)
add_subdirectory(cmdline)
add_subdirectory(time)
add_subdirectory(lib/fmt)
add_subdirectory(lib/icu)
add_subdirectory(io)
add_subdirectory(io/linux)
add_subdirectory(fs)
add_subdirectory(io/fs)
add_subdirectory(io/uring)
add_subdirectory(system)
add_subdirectory(system/linux)
add_subdirectory(system/windows)
add_subdirectory(thread)
add_subdirectory(net)
add_subdirectory(memory)
add_subdirectory(event)
add_subdirectory(win32)
add_subdirectory(apple)
add_subdirectory(fs/glue)
add_subdirectory(config)
add_subdirectory(pcm)
add_subdirectory(lib/dbus)
add_subdirectory(lib/smbclient)
add_subdirectory(lib/zlib)
add_subdirectory(lib/alsa)
add_subdirectory(lib/chromaprint)
add_subdirectory(lib/curl)
add_subdirectory(lib/expat)
add_subdirectory(lib/ffmpeg)
add_subdirectory(lib/gcrypt)
add_subdirectory(lib/nfs)
add_subdirectory(lib/nlohmann_json)
add_subdirectory(lib/pcre)
add_subdirectory(lib/pipewire)
add_subdirectory(lib/pulse)
add_subdirectory(lib/sndio)
add_subdirectory(lib/sqlite)
add_subdirectory(lib/systemd)
add_subdirectory(lib/tinyalsa)
add_subdirectory(lib/upnp)
add_subdirectory(lib/crypto)
add_subdirectory(zeroconf)
add_subdirectory(tag)
add_subdirectory(neighbor)
add_subdirectory(input)
add_subdirectory(archive)
add_subdirectory(filter)
add_subdirectory(mixer)
add_subdirectory(output)
add_subdirectory(lib/xiph)
add_subdirectory(decoder)
add_subdirectory(encoder)
add_subdirectory(song)
add_subdirectory(playlist)

# Database (conditional)
if(ENABLE_DATABASE)
  add_subdirectory(storage)
endif()
add_subdirectory(db)

# ---- Basic support library ----
add_library(basic STATIC
  ReplayGainMode.cxx
  SingleMode.cxx
  ConsumeMode.cxx
)
target_include_directories(basic PUBLIC ${INC_BASE} ${INC_BUILD})
mpd_add_compile_flags(basic)

# ---- Neighbor commands ----
if(ENABLE_NEIGHBOR_PLUGINS)
  list(APPEND MPD_SOURCES command/NeighborCommands.cxx)
endif()

# ---- Archive sources ----
if(ENABLE_ARCHIVE)
  list(APPEND MPD_SOURCES TagArchive.cxx)
  if(ENABLE_DATABASE)
    list(APPEND MPD_SOURCES db/update/Archive.cxx)
  endif()
endif()

# ---- Windows resource file ----
if(WIN32)
  # Will be handled in win32/
endif()

# ---- Log library ----
add_library(log STATIC
  Log.cxx
  LogBackend.cxx
)
target_include_directories(log PUBLIC ${INC_BASE} ${INC_BUILD})
# fmt_helpers — определения вневстраиваемых форматтеров fmt
# (src/lib/fmt/ExceptionFormatter.cxx).  Log.cxx форматирует
# std::exception_ptr, объявление которого в fmt/std.h не определяет format();
# в либу fmt этот символ не попадает (мерялось: в libfmt.so 12.2.0 нет ни
# одного символа formatter).  Раньше его добавлял только финальный mpd, где
# fmt_helpers стоит в линковке перед liblog.a, поэтому любой другой
# потребитель log падал на undefined reference — как уже было с config.
#
# util — то же правило, но для другого символа: GetFullMessage() определена в
# src/util/Exception.cxx, а зовут её и Log.cxx, и fmt_helpers
# (ExceptionFormatter.cxx).  Пока libutil.a случайно стоял в линковке левее, дыра
# не показывала себя; в конфигурации с -DENABLE_BZIP2=ON у test-decoder liblog.a и
# libfmt_helpers.a оказываются в самом хвосте строки (их приносит закрытием xiph),
# libutil.a — на несколько позиций левее, и линковка падает на undefined
# reference (мерялось на HEAD: в этой конфигурации test-decoder не собирался ещё
# до правок test/).  Объявлен util и у самого fmt_helpers — см.
# src/lib/fmt/CMakeLists.txt.
target_link_libraries(log PUBLIC fmt::fmt fmt_helpers util)
mpd_add_compile_flags(log)

# ---- The MPD executable ----
# Determine target type
if(IS_ANDROID)
  # Android builds as shared library
  add_library(mpd SHARED ${MPD_SOURCES})
else()
  add_executable(mpd ${MPD_SOURCES})
endif()

target_include_directories(mpd PRIVATE ${INC_BASE} ${INC_BUILD})
mpd_add_compile_flags(mpd)

# Link all module libraries
# Use --start-group/--end-group around all static libs to handle
# circular references between output_plugins and encoder libs.
#
# db_plugins/storage_* собраны в MPD_DATABASE_LIBS и подставляются в группу
# ниже только при ENABLE_DATABASE, потому что meson при enable_database: false
# эти цели не заводит вовсе (src/storage/meson.build вызывается из-под
# if enable_database, в src/db/meson.build стоит subdir_done() сразу после
# db_api), а CMake не знает имён несозданных целей и превращает их в
# -ldb_plugins — линковка падает.  db_glue и db_api остаются безусловно: db_api
# meson строит всегда, а db_glue при выключенной базе это INTERFACE-цель,
# ссылающаяся на db_api (наш src/db/CMakeLists.txt делает ровно так же).
if(ENABLE_DATABASE)
  set(MPD_DATABASE_LIBS db_plugins storage_glue storage_api storage_plugins)
endif()

target_link_libraries(mpd PRIVATE
  -Wl,--start-group
  cmdline
  basic
  config
  dbus
  fs
  net
  util
  io_linux
  event
  thread
  neighbor_glue
  input_glue
  input_basic
  input_api
  input_plugins
  archive_glue
  archive_api
  archive_plugins
  encoder_glue
  encoder_plugins
  output_glue
  output_registry
  output_plugins
  output_api
  mixer_glue
  mixer_api
  mixer_plugins
  decoder_glue
  decoder_api
  decoder_plugins
  playlist_glue
  playlist_api
  playlist_plugins
  db_glue
  db_api
  ${MPD_DATABASE_LIBS}
  song
  tag
  time
  pcm
  pcm_basic
  icu
  systemd
  sqlite
  zeroconf
  chromaprint
  zlib
  filter_glue
  filter_api
  filter_plugins
  flac
  xiph
  ogg
  vorbis
  crypto
  fs_glue
  io_fs
  fs_path
  system
  uring
  -Wl,--end-group
  memory
  fmt_helpers
  fmt::fmt
  protocol
  uri
  log
)

# Neighbor plugins (conditionally built)
if(ENABLE_NEIGHBOR_PLUGINS)
  target_link_libraries(mpd PRIVATE neighbor_plugins)
endif()

# Threads
target_link_libraries(mpd PRIVATE Threads::Threads)

# Android-specific
if(IS_ANDROID)
  target_link_options(mpd PRIVATE
    -Wl,--no-undefined,-shared,-Bsymbolic
    -llog -lz
  )
endif()

# Install
if(NOT IS_ANDROID)
  install(TARGETS mpd RUNTIME DESTINATION bin)
endif()
