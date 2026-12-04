# Neighbor plugins
set(NEIGHBOR_PLUGIN_SOURCES)
set(ENABLE_NEIGHBOR_PLUGINS FALSE)

if(ENABLE_SMBCLIENT)
  list(APPEND NEIGHBOR_PLUGIN_SOURCES SmbclientNeighborPlugin.cxx)
  set(ENABLE_NEIGHBOR_PLUGINS TRUE)
endif()

if(ENABLE_UDISKS)
  list(APPEND NEIGHBOR_PLUGIN_SOURCES UdisksNeighborPlugin.cxx)
  set(ENABLE_NEIGHBOR_PLUGINS TRUE)
endif()

if(ENABLE_UPNP_ACTUAL)
  list(APPEND NEIGHBOR_PLUGIN_SOURCES UpnpNeighborPlugin.cxx)
  set(ENABLE_NEIGHBOR_PLUGINS TRUE)
endif()

if(NOT ENABLE_NEIGHBOR_PLUGINS)
  return()
endif()

add_library(neighbor_plugins STATIC ${NEIGHBOR_PLUGIN_SOURCES})
target_include_directories(neighbor_plugins PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(neighbor_plugins PUBLIC
  log fmt::fmt protocol event
)
if(ENABLE_SMBCLIENT)
  target_link_libraries(neighbor_plugins PUBLIC smbclient)
endif()
if(ENABLE_UDISKS)
  target_link_libraries(neighbor_plugins PUBLIC dbus)
endif()
if(ENABLE_UPNP_ACTUAL)
  target_link_libraries(neighbor_plugins PUBLIC upnp)
endif()
mpd_add_compile_flags(neighbor_plugins)
