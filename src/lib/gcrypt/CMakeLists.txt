# libgcrypt is used by Qobuz
#
# Условие — факт находки библиотеки, а не ENABLE_QOBUZ: MD5.cxx включает
# <gcrypt.h>, и по ENABLE_QOBUZ цель собиралась бы и без заголовков (например
# когда MD5 берётся из libavutil и libgcrypt нарочно не искался).  Источник —
# MD5.cxx, как в meson-первоисточнике: Gcrypt::Init() объявлен inline в
# Init.hxx, файла Init.cxx в дереве не было никогда.
if(LIBGCRYPT_FOUND)
  add_library(gcrypt STATIC
    MD5.cxx
  )
  target_include_directories(gcrypt PUBLIC ${INC_BASE} ${INC_BUILD})
  # PkgConfig::LIBGCRYPT, а не ${LIBGCRYPT_LIBRARIES}: список библиотек
  # pkg-config отдаёт именами, и «gcrypt» среди них — это наша же цель.
  target_link_libraries(gcrypt PUBLIC PkgConfig::LIBGCRYPT)
  mpd_add_compile_flags(gcrypt)
else()
  add_library(gcrypt INTERFACE)
endif()
