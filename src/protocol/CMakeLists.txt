add_library(protocol STATIC
  Verify.cxx
  FixString.cxx
)
target_include_directories(protocol PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(protocol PUBLIC util)
mpd_add_compile_flags(protocol)
