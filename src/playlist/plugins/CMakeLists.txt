# Playlist plugins
set(PLAYLIST_PLUGIN_SOURCES
  ExtM3uPlaylistPlugin.cxx
  M3uPlaylistPlugin.cxx
  PlsPlaylistPlugin.cxx
)

set(PLAYLIST_PLUGIN_DEPS
  log
  input_basic
  config
  protocol
)

if(ENABLE_CUE)
  list(APPEND PLAYLIST_PLUGIN_SOURCES
    ../cue/CueParser.cxx
    CuePlaylistPlugin.cxx
    EmbeddedCuePlaylistPlugin.cxx
  )
endif()

if(ENABLE_EXPAT)
  list(APPEND PLAYLIST_PLUGIN_SOURCES
    XspfPlaylistPlugin.cxx
    AsxPlaylistPlugin.cxx
    RssPlaylistPlugin.cxx
  )
  list(APPEND PLAYLIST_PLUGIN_DEPS expat)
endif()

if(ENABLE_FLAC)
  list(APPEND PLAYLIST_PLUGIN_SOURCES FlacPlaylistPlugin.cxx)
  list(APPEND PLAYLIST_PLUGIN_DEPS flac)
endif()

add_library(playlist_plugins STATIC ${PLAYLIST_PLUGIN_SOURCES})
target_include_directories(playlist_plugins PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(playlist_plugins PUBLIC ${PLAYLIST_PLUGIN_DEPS} playlist_api)
mpd_add_compile_flags(playlist_plugins)
