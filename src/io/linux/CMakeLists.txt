# io/linux - Linux-specific I/O
add_library(io_linux STATIC
  ProcStatus.cxx
)
target_include_directories(io_linux PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(io_linux PUBLIC io)
mpd_add_compile_flags(io_linux)
