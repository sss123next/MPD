# Crypto library
#
# Состав библиотеки задают те же макросы, по которым код проверяет наличие
# криптографии, а не file(GLOB): Base64.cxx требует libavutil, MD5.cxx —
# libavutil или libgcrypt (meson: libavutil_dep / gcrypt_dep).  GLOB собирал
# оба всегда: без ffmpeg Base64.cxx держался на чужих заголовках из окружения
# сборки, а HAVE_BASE64 при этом не определялся никогда — ScanVorbisPicture()
# молча выбрасывал вложенные обложки в любой конфигурации.
set(CRYPTO_SOURCES)
if(HAVE_BASE64)
  list(APPEND CRYPTO_SOURCES Base64.cxx)
endif()
if(HAVE_MD5)
  list(APPEND CRYPTO_SOURCES MD5.cxx)
endif()

if(CRYPTO_SOURCES)
  add_library(crypto STATIC ${CRYPTO_SOURCES})
  target_include_directories(crypto PUBLIC ${INC_BASE} ${INC_BUILD})
  target_link_libraries(crypto PUBLIC util fmt::fmt ffmpeg gcrypt)
  mpd_add_compile_flags(crypto)
else()
  add_library(crypto INTERFACE)
endif()
