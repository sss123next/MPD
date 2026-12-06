# Xiph libraries (FLAC, Ogg, Vorbis, Opus)

# xiph common library
set(XIPH_SOURCES
  ScanVorbisComment.cxx
  VorbisPicture.cxx
  XiphTags.cxx
)

if(ENABLE_VORBIS_DECODER OR ENABLE_TREMOR)
  list(APPEND XIPH_SOURCES VorbisComments.cxx)
endif()

add_library(xiph STATIC ${XIPH_SOURCES})
target_include_directories(xiph PUBLIC ${INC_BASE} ${INC_BUILD})
if(ENABLE_VORBIS_DECODER)
  target_link_libraries(xiph PUBLIC ${VORBIS_LIBRARIES})
  target_include_directories(xiph SYSTEM PUBLIC ${VORBIS_INCLUDE_DIRS})
elseif(ENABLE_TREMOR)
  # VorbisComments.cxx takes its <tremor/ivorbiscodec.h> branch in this target
  # too, so the include dirs are needed here and not only in `vorbis` below
  target_link_libraries(xiph PUBLIC ${VORBISIDEC_LIBRARIES})
  target_include_directories(xiph SYSTEM PUBLIC ${VORBISIDEC_INCLUDE_DIRS})
endif()
mpd_add_compile_flags(xiph)

# ogg library
if(OGG_FOUND)
  add_library(ogg STATIC
    OggVisitor.cxx
    OggSyncState.cxx
    OggFind.cxx
    OggPacket.cxx
  )
  target_include_directories(ogg PUBLIC ${INC_BASE} ${INC_BUILD})
  target_link_libraries(ogg PUBLIC xiph "-logg")
  target_include_directories(ogg SYSTEM PUBLIC ${OGG_INCLUDE_DIRS})
  mpd_add_compile_flags(ogg)
else()
  add_library(ogg INTERFACE)
endif()

# vorbis decoder library
if(ENABLE_VORBIS_DECODER OR ENABLE_TREMOR)
  add_library(vorbis STATIC VorbisComments.cxx)
  target_include_directories(vorbis PUBLIC ${INC_BASE} ${INC_BUILD})
  if(ENABLE_VORBIS_DECODER)
    target_link_libraries(vorbis PUBLIC ogg "-lvorbis")
  endif()
  if(ENABLE_TREMOR)
    target_link_libraries(vorbis PUBLIC ogg ${VORBISIDEC_LIBRARIES})
    target_include_directories(vorbis SYSTEM PUBLIC ${VORBISIDEC_INCLUDE_DIRS})
  endif()
  mpd_add_compile_flags(vorbis)
else()
  add_library(vorbis INTERFACE)
endif()

# flac library
if(ENABLE_FLAC)
  add_library(flac STATIC
    FlacIOHandle.cxx
    FlacMetadataChain.cxx
    FlacStreamMetadata.cxx
  )
  target_include_directories(flac PUBLIC ${INC_BASE} ${INC_BUILD})
  target_link_libraries(flac PUBLIC xiph ${FLAC_LIBRARIES} log tag)
  target_include_directories(flac SYSTEM PUBLIC ${FLAC_INCLUDE_DIRS})
  if(IS_WINDOWS)
    target_compile_definitions(flac PUBLIC -DFLAC__NO_DLL)
  endif()
  mpd_add_compile_flags(flac)
else()
  add_library(flac INTERFACE)
endif()
