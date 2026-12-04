# Documentation (stub for now)
# TODO: port from doc/meson.build

if(DOXYGEN)
  find_package(Doxygen QUIET)
  if(Doxygen_FOUND)
    # TODO: configure doxygen
  endif()
endif()
