add_library(cmdline STATIC
  OptionParser.cxx
)
target_include_directories(cmdline PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(cmdline PUBLIC fmt::fmt)
mpd_add_compile_flags(cmdline)
