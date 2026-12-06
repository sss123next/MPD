# Tag library
# Generate ParseName2.cxx at build time
add_executable(GenParseName GenParseName.cxx Names.cxx)
target_include_directories(GenParseName PRIVATE ${INC_BASE})

set(PARSE_NAME2_OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/ParseName2.cxx)

if(WIN32)
  # Копия в /tmp нужна только NixOS с её noexec /home; здесь cmd.exe не
  # запустил бы её и без того — исполняемый файл без .exe для него не программа.
  set(PARSE_NAME2_COMMAND
    COMMAND $<TARGET_FILE:GenParseName> "${PARSE_NAME2_OUTPUT}")
else()
  # On NixOS, /home is mounted noexec so we copy the binary to /tmp
  # before running it.
  set(PARSE_NAME2_COMMAND
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:GenParseName> /tmp/GenParseName
    COMMAND /tmp/GenParseName "${PARSE_NAME2_OUTPUT}")
endif()

add_custom_command(
  OUTPUT ${PARSE_NAME2_OUTPUT}
  ${PARSE_NAME2_COMMAND}
  DEPENDS GenParseName
  COMMENT "Generating ParseName2.cxx"
)

set(TAG_SOURCES
  Tag.cxx
  Builder.cxx
  Handler.cxx
  Settings.cxx
  Sort.cxx
  Config.cxx
  ParseName.cxx
  ${CMAKE_CURRENT_BINARY_DIR}/ParseName2.cxx
  Names.cxx
  Pool.cxx
  Table.cxx
  Format.cxx
  VorbisComment.cxx
  ReplayGainInfo.cxx
  ReplayGainParser.cxx
  MixRampParser.cxx
  Generic.cxx
  Id3MusicBrainz.cxx
  Id3Picture.cxx
  ApeLoader.cxx
  ApeReplayGain.cxx
  ApeTag.cxx
)

if(ENABLE_ID3TAG)
  list(APPEND TAG_SOURCES
    Id3Load.cxx
    Id3Scan.cxx
    Id3MixRamp.cxx
    Id3ReplayGain.cxx
    Rva2.cxx
    RiffId3.cxx
    Aiff.cxx
  )
endif()

add_library(tag STATIC ${TAG_SOURCES})
target_include_directories(tag PUBLIC ${INC_BASE} ${INC_BASE}/tag ${INC_BUILD})
target_link_libraries(tag PUBLIC fmt::fmt protocol)
if(ENABLE_ID3TAG)
  target_link_libraries(tag PUBLIC ${ID3TAG_LIBRARIES})
  target_include_directories(tag SYSTEM PUBLIC ${ID3TAG_INCLUDE_DIRS})
endif()
mpd_add_compile_flags(tag)
