# libgcrypt is used by Qobuz
if(ENABLE_QOBUZ)
  add_library(gcrypt STATIC
    Init.cxx
  )
  target_include_directories(gcrypt PUBLIC ${INC_BASE} ${INC_BUILD})
  target_link_libraries(gcrypt PUBLIC ${LIBGCRYPT_LIBRARIES})
  target_include_directories(gcrypt SYSTEM PUBLIC ${LIBGCRYPT_INCLUDE_DIRS})
  mpd_add_compile_flags(gcrypt)
else()
  add_library(gcrypt INTERFACE)
endif()
