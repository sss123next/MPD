if(ENABLE_SQLITE)
  add_library(sqlite STATIC
    Domain.cxx
    Database.cxx
    Error.cxx
    Init.cxx
    Statement.cxx
    Row.cxx
  )
  target_include_directories(sqlite PUBLIC ${INC_BASE} ${INC_BUILD})
  target_link_libraries(sqlite PUBLIC ${SQLITE3_LIBRARIES} log)
  target_include_directories(sqlite SYSTEM PUBLIC ${SQLITE3_INCLUDE_DIRS})
  mpd_add_compile_flags(sqlite)
  add_compile_definitions(ENABLE_SQLITE=1)
else()
  add_library(sqlite INTERFACE)
endif()
