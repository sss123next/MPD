if(ENABLE_EXPAT)
  add_library(expat STATIC
    ExpatParser.cxx
    ExpatErrors.cxx
  )
  target_include_directories(expat PUBLIC ${INC_BASE} ${INC_BUILD})
  target_link_libraries(expat PUBLIC ${EXPAT_LIBRARIES})
  target_include_directories(expat SYSTEM PUBLIC ${EXPAT_INCLUDE_DIRS})
  mpd_add_compile_flags(expat)
  add_compile_definitions(ENABLE_EXPAT=1)
else()
  add_library(expat INTERFACE)
endif()
