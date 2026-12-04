add_library(config STATIC
  Path.cxx
  Check.cxx
  Data.cxx
  Block.cxx
  Param.cxx
  Parser.cxx
  File.cxx
  Migrate.cxx
  Templates.cxx
  Domain.cxx
  Net.cxx
)
target_include_directories(config PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(config PUBLIC log fmt::fmt fs fs_glue io_fs)
mpd_add_compile_flags(config)
