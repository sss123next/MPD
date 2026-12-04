/* config.h.cmake — generated from meson build configuration */

#pragma once

/* Version (from Version.h) */
/* PACKAGE, PACKAGE_NAME, VERSION, PROTOCOL_VERSION are defined in Version.h */

/* Feature flags from conf.set() calls in meson.build */

/* Function checks */
#cmakedefine HAVE_GETPWNAM_R
#cmakedefine HAVE_FNMATCH
#cmakedefine HAVE_STRNDUP
#cmakedefine HAVE_STRCASESTR
#cmakedefine HAVE_PRCTL
#cmakedefine HAVE_SYSLOG
#cmakedefine HAVE_PTHREAD_SETNAME_NP

/* Core features */
#cmakedefine ENABLE_INOTIFY
#cmakedefine ENABLE_DATABASE
#cmakedefine ENABLE_NEIGHBOR_PLUGINS

/* Library features (from src/lib/*) */
#cmakedefine ENABLE_ALSA
#cmakedefine ENABLE_CHROMAPRINT
#cmakedefine ENABLE_CURL
#cmakedefine ENABLE_DBUS
#cmakedefine ENABLE_EXPAT
#cmakedefine ENABLE_FFMPEG
#cmakedefine HAVE_LIBAVUTIL
#cmakedefine HAVE_LIBAVFILTER
#cmakedefine ENABLE_FLAC
#cmakedefine ENABLE_ID3TAG
#cmakedefine ENABLE_NFS
#cmakedefine HAVE_OSS
#cmakedefine HAVE_PCRE
#cmakedefine ENABLE_PIPEWIRE
#cmakedefine ENABLE_PULSE
#cmakedefine ENABLE_SMBCLIENT
#cmakedefine ENABLE_SNDIO
#cmakedefine ENABLE_SQLITE
#cmakedefine ENABLE_SYSTEMD_DAEMON
#cmakedefine ENABLE_TINYALSA
#cmakedefine ENABLE_UPNP
#cmakedefine USING_PUPNP
#cmakedefine ENABLE_UDISKS
#cmakedefine ENABLE_WEBDAV
#cmakedefine ENABLE_ZLIB
#cmakedefine ENABLE_LIBMPDCLIENT
#cmakedefine HAVE_ZEROCONF
#cmakedefine HAVE_AVAHI
#cmakedefine HAVE_BONJOUR
#cmakedefine HAVE_ICU
#cmakedefine HAVE_ICONV
#cmakedefine HAVE_MD5
#cmakedefine HAVE_BASE64
#cmakedefine HAVE_URING
#cmakedefine HAVE_NLOHMANN_JSON

/* Protocol version (compile-time constant) */
