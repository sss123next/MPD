add_library(fs_glue STATIC
  StandardDirectory.cxx
  CheckFile.cxx
)
target_include_directories(fs_glue PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(fs_glue PUBLIC fs io fmt::fmt log util)
mpd_add_compile_flags(fs_glue)
