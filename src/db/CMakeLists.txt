# Database library

# Generate Features.hxx
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/Features.hxx.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/Features.hxx
)

# db_api
add_library(db_api STATIC
  DatabaseLock.cxx
  Selection.cxx
)
target_include_directories(db_api PUBLIC ${INC_BASE} ${INC_BUILD})
mpd_add_compile_flags(db_api)

if(NOT ENABLE_DATABASE)
  add_library(db_glue INTERFACE)
  target_link_libraries(db_glue INTERFACE db_api)
  return()
endif()

# Plugins
add_subdirectory(plugins)

# db_glue
set(DB_GLUE_SOURCES
  Count.cxx
  update/UpdateDomain.cxx
  update/Config.cxx
  update/Service.cxx
  update/Queue.cxx
  update/UpdateIO.cxx
  update/Editor.cxx
  update/Walk.cxx
  update/UpdateSong.cxx
  update/Container.cxx
  update/Playlist.cxx
  update/Remove.cxx
  update/ExcludeList.cxx
  update/VirtualDirectory.cxx
  update/SpecialDirectory.cxx
  DatabaseGlue.cxx
  Configured.cxx
  DatabaseSong.cxx
  DatabasePrint.cxx
  DatabaseQueue.cxx
  DatabasePlaylist.cxx
)

if(ENABLE_INOTIFY_ACTUAL)
  list(APPEND DB_GLUE_SOURCES
    update/InotifyDomain.cxx
    update/InotifyQueue.cxx
    update/InotifyUpdate.cxx
  )
endif()

add_library(db_glue STATIC ${DB_GLUE_SOURCES})
target_include_directories(db_glue PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(db_glue PUBLIC fmt::fmt log fs_glue uri db_api)
mpd_add_compile_flags(db_glue)
