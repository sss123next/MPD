add_library(song STATIC
  DetachedSong.cxx
  Escape.cxx
  SongArena.cxx
  StringFilter.cxx
  UriSongFilter.cxx
  BaseSongFilter.cxx
  TagSongFilter.cxx
  ModifiedSinceSongFilter.cxx
  AddedSinceSongFilter.cxx
  PrioritySongFilter.cxx
  AudioFormatSongFilter.cxx
  AndSongFilter.cxx
  OptimizeFilter.cxx
  Filter.cxx
  LightSong.cxx
)
target_include_directories(song PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(song PUBLIC uri fs_path pcm_basic pcre fmt::fmt)
mpd_add_compile_flags(song)
