if(ENABLE_NFS)
  add_library(nfs STATIC
    NfsConnection.cxx
    NfsFileReader.cxx
    NfsLease.cxx
    NfsStorage.cxx
    Glue.cxx
    Error.cxx
  )
  target_include_directories(nfs PUBLIC ${INC_BASE} ${INC_BUILD})
  target_link_libraries(nfs PUBLIC ${NFS_LIBRARIES})
  target_include_directories(nfs SYSTEM PUBLIC ${NFS_INCLUDE_DIRS})
  mpd_add_compile_flags(nfs)
  add_compile_definitions(ENABLE_NFS=1)
else()
  add_library(nfs INTERFACE)
endif()
