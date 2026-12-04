# Storage plugins
set(STORAGE_PLUGIN_SOURCES
  LocalStorage.cxx
)

set(ENABLE_WEBDAV FALSE)
if(ENABLE_WEBDAV)
  if(NOT ENABLE_CURL)
    message(FATAL_ERROR "WebDAV requires CURL")
  endif()
  if(NOT ENABLE_EXPAT)
    message(FATAL_ERROR "WebDAV requires Expat")
  endif()
  list(APPEND STORAGE_PLUGIN_SOURCES CurlStorage.cxx)
  set(ENABLE_WEBDAV TRUE)
endif()

if(ENABLE_NFS)
  list(APPEND STORAGE_PLUGIN_SOURCES NfsStorage.cxx)
endif()

if(ENABLE_SMBCLIENT)
  list(APPEND STORAGE_PLUGIN_SOURCES SmbclientStorage.cxx)
endif()

if(ENABLE_UDISKS)
  list(APPEND STORAGE_PLUGIN_SOURCES UdisksStorage.cxx)
endif()

add_library(storage_plugins STATIC ${STORAGE_PLUGIN_SOURCES})
target_include_directories(storage_plugins PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(storage_plugins PUBLIC
  uri log input_glue
)
if(ENABLE_CURL)
  target_link_libraries(storage_plugins PUBLIC curl)
endif()
if(ENABLE_DBUS)
  target_link_libraries(storage_plugins PUBLIC dbus)
endif()
if(ENABLE_EXPAT)
  target_link_libraries(storage_plugins PUBLIC expat)
endif()
if(ENABLE_NFS)
  target_link_libraries(storage_plugins PUBLIC nfs)
endif()
if(ENABLE_SMBCLIENT)
  target_link_libraries(storage_plugins PUBLIC smbclient)
endif()
mpd_add_compile_flags(storage_plugins)
