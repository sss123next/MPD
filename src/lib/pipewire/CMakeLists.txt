if(ENABLE_PIPEWIRE)
  add_library(pipewire STATIC
    Error.cxx
  )
  target_include_directories(pipewire PUBLIC ${INC_BASE} ${INC_BUILD})
  target_include_directories(pipewire SYSTEM PUBLIC ${PIPEWIRE_INCLUDE_DIRS})
  target_link_libraries(pipewire PUBLIC "-lpipewire-0.3")
  mpd_add_compile_flags(pipewire)
  add_compile_definitions(ENABLE_PIPEWIRE=1)
else()
  add_library(pipewire INTERFACE)
endif()
