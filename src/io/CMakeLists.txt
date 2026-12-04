add_library(io STATIC
  FileDescriptor.cxx
  Open.cxx
  Reader.cxx
  PeekReader.cxx
  BufferedReader.cxx
  BufferedOutputStream.cxx
)
target_include_directories(io PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(io PUBLIC fmt::fmt)
mpd_add_compile_flags(io)
