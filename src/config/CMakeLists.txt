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
  Registry.cxx
)
target_include_directories(config PUBLIC ${INC_BASE} ${INC_BUILD})
# fmt_helpers — цель с определениями VFmtRuntimeError и VFmtSystemError
# (src/lib/fmt).  Block.cxx, Parser.cxx и Path.cxx зовут их напрямую, но
# добавлял этот таргет в линковку только финальный mpd (src/CMakeLists.txt,
# список внутри -Wl,--start-group), поэтому любой другой потребитель config
# падал на undefined reference.
target_link_libraries(config PUBLIC log fmt::fmt fmt_helpers fs fs_glue io_fs)
mpd_add_compile_flags(config)
