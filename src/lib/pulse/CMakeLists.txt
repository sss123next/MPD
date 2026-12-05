if(ENABLE_PULSE)
  add_library(pulse STATIC
    Domain.cxx
    Error.cxx
    LogError.cxx
  )
  target_include_directories(pulse PUBLIC ${INC_BASE} ${INC_BUILD})
  target_include_directories(pulse SYSTEM PUBLIC ${PULSE_INCLUDE_DIRS})
  target_link_libraries(pulse PUBLIC "-lpulse")
  mpd_add_compile_flags(pulse)
  add_compile_definitions(ENABLE_PULSE=1)
else()
  add_library(pulse INTERFACE)
endif()
