# Linux-specific system features (generates Features.h)
if(IS_LINUX)
  include(CheckSymbolExists)
  include(CheckIncludeFile)

  set(HAVE_NATIVE_OPENAT2 FALSE)
  set(HAVE_OPENAT2 FALSE)

  check_symbol_exists(openat2 fcntl.h HAVE_NATIVE_OPENAT2)
  if(HAVE_NATIVE_OPENAT2)
    set(HAVE_OPENAT2 TRUE)
  else()
    check_include_file("linux/openat2.h" HAVE_OPENAT2_HEADER)
    if(HAVE_OPENAT2_HEADER)
      set(HAVE_OPENAT2 TRUE)
    endif()
  endif()

  configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/Features.h.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/Features.h
  )
endif()
