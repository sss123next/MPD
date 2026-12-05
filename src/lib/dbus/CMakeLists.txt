if(ENABLE_DBUS)
  add_library(dbus STATIC
    Connection.cxx
    Error.cxx
    FilterHelper.cxx
    Message.cxx
    UDisks2.cxx
    ScopeMatch.cxx
    Glue.cxx
    Watch.cxx
  )
  target_include_directories(dbus PUBLIC ${INC_BASE} ${INC_BUILD})
  target_link_libraries(dbus PUBLIC ${DBUS_LIBRARIES} event fmt::fmt)
  target_include_directories(dbus SYSTEM PUBLIC ${DBUS_INCLUDE_DIRS})
  mpd_add_compile_flags(dbus)
  add_compile_definitions(ENABLE_DBUS=1)
else()
  add_library(dbus INTERFACE)
endif()
