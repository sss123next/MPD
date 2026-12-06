# Input plugins
set(INPUT_PLUGIN_SOURCES
  FileInputPlugin.cxx
)

if(HAVE_URING)
  list(APPEND INPUT_PLUGIN_SOURCES UringInputPlugin.cxx)
endif()

if(ENABLE_ALSA)
  list(APPEND INPUT_PLUGIN_SOURCES AlsaInputPlugin.cxx)
endif()

if(ENABLE_CDIO_PARANOIA)
  list(APPEND INPUT_PLUGIN_SOURCES CdioParanoiaInputPlugin.cxx)
endif()

if(ENABLE_CURL)
  list(APPEND INPUT_PLUGIN_SOURCES
    CurlInputPlugin.cxx
    ../IcyInputStream.cxx
    ../../tag/IcyMetaDataParser.cxx
  )
endif()

if(ENABLE_FFMPEG)
  list(APPEND INPUT_PLUGIN_SOURCES FfmpegInputPlugin.cxx)
endif()

if(ENABLE_NFS)
  list(APPEND INPUT_PLUGIN_SOURCES NfsInputPlugin.cxx)
endif()

if(ENABLE_SMBCLIENT)
  list(APPEND INPUT_PLUGIN_SOURCES SmbclientInputPlugin.cxx)
endif()

if(ENABLE_QOBUZ)
  list(APPEND INPUT_PLUGIN_SOURCES
    QobuzClient.cxx
    QobuzErrorParser.cxx
    QobuzLoginRequest.cxx
    QobuzTrackRequest.cxx
    QobuzTagScanner.cxx
    QobuzInputPlugin.cxx
  )
endif()

add_library(input_plugins STATIC ${INPUT_PLUGIN_SOURCES})
target_include_directories(input_plugins PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(input_plugins PUBLIC
  input_api input_basic log
)
if(ENABLE_CURL)
  target_link_libraries(input_plugins PUBLIC curl)
endif()
if(ENABLE_ALSA)
  target_link_libraries(input_plugins PUBLIC alsa)
endif()
if(ENABLE_FFMPEG)
  target_link_libraries(input_plugins PUBLIC ffmpeg)
endif()
if(ENABLE_CDIO_PARANOIA)
  target_link_libraries(input_plugins PUBLIC ${CDIO_PARANOIA_LIBRARIES})
endif()
if(ENABLE_NFS)
  target_link_libraries(input_plugins PUBLIC nfs)
endif()
if(ENABLE_SMBCLIENT)
  target_link_libraries(input_plugins PUBLIC smbclient)
endif()
if(ENABLE_QOBUZ)
  target_link_libraries(input_plugins PUBLIC nlohmann_json crypto)
endif()
target_link_libraries(input_plugins PUBLIC uri pcm)
mpd_add_compile_flags(input_plugins)
