# Crypto library
file(GLOB CRYPTO_SOURCES *.cxx)
list(FILTER CRYPTO_SOURCES EXCLUDE REGEX ".*Test\\.cxx$")

add_library(crypto STATIC ${CRYPTO_SOURCES})
target_include_directories(crypto PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(crypto PUBLIC util fmt::fmt ffmpeg)
mpd_add_compile_flags(crypto)
