# Database plugins
set(DB_PLUGIN_SOURCES
  ../../PlaylistDatabase.cxx
  ../Registry.cxx
  ../Helpers.cxx
  ../VHelper.cxx
  ../UniqueTags.cxx
  simple/DatabaseSave.cxx
  simple/DirectorySave.cxx
  simple/Directory.cxx
  simple/Song.cxx
  simple/SongSort.cxx
  simple/Mount.cxx
  simple/SimpleDatabasePlugin.cxx
)

if(ENABLE_UPNP_ACTUAL)
  list(APPEND DB_PLUGIN_SOURCES
    upnp/UpnpDatabasePlugin.cxx
    upnp/Tags.cxx
    upnp/ContentDirectoryService.cxx
    upnp/Directory.cxx
    upnp/Object.cxx
  )
endif()

if(ENABLE_LIBMPDCLIENT)
  list(APPEND DB_PLUGIN_SOURCES ProxyDatabasePlugin.cxx)
endif()

add_library(db_plugins STATIC ${DB_PLUGIN_SOURCES})
target_include_directories(db_plugins PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(db_plugins PUBLIC log protocol zlib)
if(ENABLE_PCRE)
  target_link_libraries(db_plugins PUBLIC pcre)
endif()
if(ENABLE_UPNP_ACTUAL)
  target_link_libraries(db_plugins PUBLIC upnp)
endif()
if(ENABLE_LIBMPDCLIENT)
  # Имя библиотеки — из pkg-config: ${LIBMPDCLIENT_LIBRARIES} = «mpdclient», а
  # литерал «libmpdclient» линкер превращает в -llibmpdclient и не находит его
  # (ошибка жила под мёртвым гейтом ENABLE_LIBMPDCLIENT, который никогда не
  # был ON).
  target_link_libraries(db_plugins PUBLIC ${LIBMPDCLIENT_LIBRARIES})
  target_include_directories(db_plugins SYSTEM PUBLIC ${LIBMPDCLIENT_INCLUDE_DIRS})
endif()
mpd_add_compile_flags(db_plugins)
