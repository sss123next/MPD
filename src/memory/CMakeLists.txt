add_library(memory STATIC
  HugeAllocator.cxx
  SparseBuffer.cxx
)
target_include_directories(memory PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(memory PUBLIC util system)
mpd_add_compile_flags(memory)
