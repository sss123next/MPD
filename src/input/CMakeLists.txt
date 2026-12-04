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
target_link_libraries(input_basic PUBLIC input_api thread event memory)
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
target_link_libraries(input_glue PUBLIC input_api input_basic log input_plugins)
mpd_add_compile_flags(input_glue)

# Generate Features.h
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/Features.h.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/Features.h
)
