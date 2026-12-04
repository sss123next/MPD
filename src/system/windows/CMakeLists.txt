# Windows-specific system features
if(IS_WINDOWS)
  add_library(system_windows STATIC
    Event.cxx
    Clock.cxx
  )
  target_include_directories(system_windows PUBLIC ${INC_BASE} ${INC_BUILD})
  target_link_libraries(system_windows PUBLIC system)
  mpd_add_compile_flags(system_windows)
else()
  add_library(system_windows INTERFACE)
endif()
