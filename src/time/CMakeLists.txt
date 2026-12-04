add_library(time STATIC
  Convert.cxx
  ISO8601.cxx
  Math.cxx
  Zone.cxx
)
target_include_directories(time PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(time PUBLIC)
mpd_add_compile_flags(time)
