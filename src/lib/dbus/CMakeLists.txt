if(ENABLE_DBUS)
  add_library(dbus STATIC
    Connection.cxx
    Error.cxx
    Filter.cxx
    Resolver.cxx
    Glue.cxx
    LogBridge.cxx
  )
  target_include_directories(dbus PUBLIC ${INC_BASE} ${INC_BUILD})
  target_link_libraries(dbus PUBLIC ${DBUS_LIBRARIES} event)
  target_include_directories(dbus SYSTEM PUBLIC ${DBUS_INCLUDE_DIRS})
  mpd_add_compile_flags(dbus)
  add_compile_definitions(ENABLE_DBUS=1)
else()
  add_library(dbus INTERFACE)
endif()
