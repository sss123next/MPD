# Linux-specific system features (generates Features.h)
if(IS_LINUX)
  include(CheckSymbolExists)
  include(CheckIncludeFile)
  include(CheckCSourceCompiles)

  set(HAVE_NATIVE_OPENAT2 FALSE)
  set(HAVE_OPENAT2 FALSE)

  # Check if glibc provides openat2() (as inline function, available since glibc 2.39)
  message(STATUS "Checking for native openat2 support via glibc version check")
  check_c_source_compiles("
    #include <features.h>
    #if defined(__GLIBC_PREREQ) && __GLIBC_PREREQ(2, 39)
    int main() { return 0; }
    #else
    #error glibc too old
    #endif
  " HAVE_NATIVE_OPENAT2)
  message(STATUS "HAVE_NATIVE_OPENAT2=${HAVE_NATIVE_OPENAT2}")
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
