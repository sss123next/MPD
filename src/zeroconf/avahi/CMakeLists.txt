add_library(avahi_client INTERFACE)
target_link_libraries(avahi_client INTERFACE ${AVAHI_CLIENT_LIBRARIES})
target_include_directories(avahi_client SYSTEM INTERFACE ${AVAHI_CLIENT_INCLUDE_DIRS})
target_link_directories(avahi_client INTERFACE ${AVAHI_CLIENT_LIBRARY_DIRS})
