# UPnP support
if(ENABLE_UPNP_ACTUAL)
  add_library(upnp STATIC
    Init.cxx
    Callback.cxx
    ClientInit.cxx
    Device.cxx
    ContentDirectoryService.cxx
    Discovery.cxx
    Util.cxx
    Action.cxx
  )
  target_include_directories(upnp PUBLIC ${INC_BASE} ${INC_BUILD})
  if(USING_PUPNP)
    target_link_libraries(upnp PUBLIC ${PUPNP_LIBRARIES})
    target_include_directories(upnp SYSTEM PUBLIC ${PUPNP_INCLUDE_DIRS})
  else()
    target_link_libraries(upnp PUBLIC ${NPUPNP_LIBRARIES})
    target_include_directories(upnp SYSTEM PUBLIC ${NPUPNP_INCLUDE_DIRS})
  endif()
  target_link_libraries(upnp PUBLIC curl expat event protocol)
  mpd_add_compile_flags(upnp)
else()
  add_library(upnp INTERFACE)
endif()
