# Input library

# input_api
add_library(input_api STATIC
  Error.cxx
  InputPlugin.cxx
  InputStream.cxx
)
target_include_directories(input_api PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(input_api PUBLIC thread nfs)
mpd_add_compile_flags(input_api)

# input_basic
add_library(input_basic STATIC
  AsyncInputStream.cxx
  LastInputStream.cxx
  LimitedInputStream.cxx
  MemoryInputStream.cxx
  ProxyInputStream.cxx
  RewindInputStream.cxx
  TextInputStream.cxx
  ThreadInputStream.cxx
)
target_include_directories(input_basic PUBLIC ${INC_BASE} ${INC_BUILD})
# tag is a real dependency, not decoration: AsyncInputStream.cxx calls
# Tag::Clear(), whose definition lives in libtag.a (Tag.hxx only declares it).
# The meson reference did not name it either -- src/input/meson.build listed
# tag_dep on input_glue_dep, the interface consumers use, and meson resolves a
# whole closure anyway -- but CMake emits a static library's PUBLIC deps after
# the archive itself, so a consumer which does not reference Tag::Clear()
# itself (the archive test) gets libtag.a scanned before libinput_basic.a ever
# pulls AsyncInputStream.cxx.o and links with "undefined reference to
# Tag::Clear()".  src/mpd never noticed because its libraries are wrapped in
# --start-group.
target_link_libraries(input_basic PUBLIC input_api thread event memory tag)
mpd_add_compile_flags(input_basic)

# Plugins
add_subdirectory(plugins)

# input_glue
add_library(input_glue STATIC
  Init.cxx
  Registry.cxx
  WaitReady.cxx
  Open.cxx
  LocalOpen.cxx
  ScanTags.cxx
  Reader.cxx
  BufferingInputStream.cxx
  BufferedInputStream.cxx
  MaybeBufferedInputStream.cxx
  cache/Config.cxx
  cache/Manager.cxx
  cache/Item.cxx
  cache/Stream.cxx
)
target_include_directories(input_glue PUBLIC ${INC_BASE} ${INC_BUILD})
# archive_glue: Open.cxx and LocalOpen.cxx fall back to
# OpenArchiveInputStream() when a plain open fails, and that function is
# defined in src/input/plugins/ArchiveInputPlugin.cxx -- which the archive
# library compiles (src/archive/CMakeLists.txt:38), not this one.  The edge
# points both ways (archive_glue names input_glue back for
# OpenLocalInputStream), and CMake wraps a static cycle in a link group; the
# archive library declares the reason there.  With no archive plugin enabled
# archive_glue is an INTERFACE target with no dependencies of its own, so the
# edge adds nothing to the link line.
target_link_libraries(input_glue PUBLIC
  input_api input_basic log input_plugins archive_glue)
mpd_add_compile_flags(input_glue)

# Generate Features.h
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/Features.h.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/Features.h
)
