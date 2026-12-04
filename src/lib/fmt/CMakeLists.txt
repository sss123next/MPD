# fmt helper library - contains RuntimeError.cxx, SystemError.cxx,
# and custom formatters

add_library(fmt_helpers STATIC
  RuntimeError.cxx
  SystemError.cxx
  SocketAddressFormatter.cxx
  ExceptionFormatter.cxx
)
target_include_directories(fmt_helpers PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(fmt_helpers PUBLIC fmt::fmt)
mpd_add_compile_flags(fmt_helpers)
