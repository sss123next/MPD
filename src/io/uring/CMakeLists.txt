# io_uring support (Linux only)
# Always generate Features.h, even when io_uring is not available

# Generate Features.h
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/Features.h.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/Features.h
)

if(HAVE_URING)
  add_library(uring STATIC
    Ring.cxx
    Queue.cxx
    Operation.cxx
    Close.cxx
    ReadOperation.cxx
  )
  target_include_directories(uring PUBLIC ${INC_BASE} ${INC_BUILD} ${INC_BUILD_SRC})
  target_link_libraries(uring PUBLIC io)
  mpd_add_compile_flags(uring)
else()
  add_library(uring INTERFACE)
endif()
