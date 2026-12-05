if(ENABLE_ZLIB AND ZLIB_FOUND)
  add_library(zlib STATIC
    GzipOutputStream.cxx
    GunzipReader.cxx
    AutoGunzipReader.cxx
    AutoGunzipFileLineReader.cxx
  )
  target_include_directories(zlib PUBLIC ${INC_BASE} ${INC_BUILD})
  target_include_directories(zlib SYSTEM PUBLIC ${ZLIB_INCLUDE_DIRS})
  target_link_libraries(zlib PUBLIC "-lz")
  mpd_add_compile_flags(zlib)
  add_compile_definitions(ENABLE_ZLIB=1)
else()
  add_library(zlib INTERFACE)
endif()
