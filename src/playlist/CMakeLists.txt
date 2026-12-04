# Playlist library

# playlist_api
add_library(playlist_api STATIC
  PlaylistPlugin.cxx
  MemorySongEnumerator.cxx
)
target_include_directories(playlist_api PUBLIC ${INC_BASE} ${INC_BUILD})
mpd_add_compile_flags(playlist_api)

# Plugins
add_subdirectory(plugins)

# playlist_glue
add_library(playlist_glue STATIC
  PlaylistRegistry.cxx
)
target_include_directories(playlist_glue PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(playlist_glue PUBLIC input_api uri playlist_api playlist_plugins)
mpd_add_compile_flags(playlist_glue)

# Generate Features.h
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/Features.h.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/Features.h
)
