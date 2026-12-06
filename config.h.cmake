/* config.h.cmake — CMake build configuration */

#pragma once

/* Version (from Version.h) */
/* PACKAGE, PACKAGE_NAME, VERSION, PROTOCOL_VERSION are defined in Version.h */

/* Feature flags from cmake configure

   Every macro here has the body 1.  The same names are also passed on the
   command line, by add_compile_definitions in mpd_find_package and in the
   library directories below src/lib, where -DENABLE_X is equivalent to
   defining ENABLE_X to 1.  A valueless cmakedefine substitutes an empty
   body instead, and two definitions with different bodies mean one
   "redefined" warning per translation unit -- build-full printed 1111 of
   them.  One rule then: wherever a feature macro gets defined, its body is
   1, and a disabled feature is not defined at all, which is what
   cmakedefine arranges by emitting a comment in its place.
*/

/* Function checks */
#cmakedefine HAVE_GETPWNAM_R 1
#cmakedefine HAVE_FNMATCH 1
#cmakedefine HAVE_STRNDUP 1
#cmakedefine HAVE_STRCASESTR 1
#cmakedefine HAVE_PRCTL 1
#cmakedefine HAVE_SYSLOG 1
#cmakedefine HAVE_PTHREAD_SETNAME_NP 1

/* Core features */
#cmakedefine ENABLE_INOTIFY 1
#cmakedefine ENABLE_DATABASE 1
#cmakedefine ENABLE_NEIGHBOR_PLUGINS 1

/* Library features (from src/lib/...) */
#cmakedefine ENABLE_ALSA 1
#cmakedefine ENABLE_CHROMAPRINT 1
#cmakedefine ENABLE_CURL 1
#cmakedefine ENABLE_DBUS 1
#cmakedefine ENABLE_EXPAT 1
#cmakedefine ENABLE_FFMPEG 1
#cmakedefine HAVE_LIBAVUTIL 1
#cmakedefine HAVE_LIBAVFILTER 1
#cmakedefine ENABLE_FLAC 1
#cmakedefine ENABLE_ID3TAG 1
#cmakedefine ENABLE_NFS 1
#cmakedefine HAVE_OSS 1
#cmakedefine HAVE_PCRE 1
#cmakedefine ENABLE_PIPEWIRE 1
#cmakedefine ENABLE_PULSE 1
#cmakedefine ENABLE_SMBCLIENT 1
#cmakedefine ENABLE_SNDIO 1
#cmakedefine ENABLE_SQLITE 1
#cmakedefine ENABLE_SYSTEMD_DAEMON 1
#cmakedefine ENABLE_TINYALSA 1
#cmakedefine USING_PUPNP 1
#cmakedefine ENABLE_UDISKS 1
#cmakedefine ENABLE_WEBDAV 1
#cmakedefine ENABLE_ZLIB 1
#cmakedefine ENABLE_LIBMPDCLIENT 1
#cmakedefine HAVE_ZEROCONF 1
#cmakedefine HAVE_AVAHI 1
#cmakedefine HAVE_BONJOUR 1
#cmakedefine HAVE_ICU 1
#cmakedefine HAVE_ICONV 1
#cmakedefine HAVE_MD5 1
#cmakedefine HAVE_BASE64 1
#cmakedefine HAVE_NLOHMANN_JSON 1

/* Protocol version (compile-time constant) */
