# fmt helper library - contains RuntimeError.cxx, SystemError.cxx,
# and custom formatters

add_library(fmt_helpers STATIC
  RuntimeError.cxx
  SystemError.cxx
  SocketAddressFormatter.cxx
  ExceptionFormatter.cxx
)
target_include_directories(fmt_helpers PUBLIC ${INC_BASE} ${INC_BUILD})
# util: ExceptionFormatter.cxx calls GetFullMessage(), defined in
# src/util/Exception.cxx.  A consumer cannot be trusted to name util early
# enough -- with -DENABLE_BZIP2=ON this archive lands at the right end of the
# test-decoder link line, behind libutil.a -- see the note above the log
# library in src/CMakeLists.txt.
target_link_libraries(fmt_helpers PUBLIC fmt::fmt util)
mpd_add_compile_flags(fmt_helpers)
