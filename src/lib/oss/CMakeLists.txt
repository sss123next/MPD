# OSS support
set(ENABLE_OSS FALSE)
if(ENABLE_OSS)
  add_compile_definitions(HAVE_OSS=1)
endif()
