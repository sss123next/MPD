# Zeroconf support (Avahi / Bonjour)
if(AVAHI_CLIENT_FOUND)
  add_compile_definitions(HAVE_AVAHI=1 HAVE_ZEROCONF=1)
  add_subdirectory(avahi)
endif()

if(HAVE_BONJOUR)
  add_compile_definitions(HAVE_BONJOUR=1 HAVE_ZEROCONF=1)
endif()
