if(ENABLE_SQLITE)
  add_library(sqlite STATIC
    Database.cxx
    Error.cxx
    Generator.cxx
  )
  target_include_directories(sqlite PUBLIC ${INC_BASE} ${INC_BUILD})
  target_link_libraries(sqlite PUBLIC ${SQLITE_LIBRARIES} log)
  target_include_directories(sqlite SYSTEM PUBLIC ${SQLITE_INCLUDE_DIRS})
  mpd_add_compile_flags(sqlite)
  add_compile_definitions(ENABLE_SQLITE=1)
else()
  add_library(sqlite INTERFACE)
endif()
