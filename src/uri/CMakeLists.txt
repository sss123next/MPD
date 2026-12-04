add_library(uri STATIC
  Extract.cxx
  QueryParser.cxx
  Relative.cxx
  Util.cxx
)
target_include_directories(uri PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(uri PUBLIC util fmt::fmt)
mpd_add_compile_flags(uri)
