# io_fs lives in a subdirectory to break circular dependency
# libio_fs.a -> libfs.a -> libio.a
add_library(io_fs STATIC
  ../FileReader.cxx
  ../FileOutputStream.cxx
)
target_include_directories(io_fs PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(io_fs PUBLIC io fs fmt_helpers)
mpd_add_compile_flags(io_fs)
