add_library(util STATIC
  Exception.cxx
  UTF8.cxx
  MimeType.cxx
  TruncateString.cxx
  StringStrip.cxx
  StringUtil.cxx
  StringCompare.cxx
  WStringCompare.cxx
  SplitString.cxx
  Tokenizer.cxx
  LazyRandomEngine.cxx
  PeakBuffer.cxx
  PrintException.cxx
  ByteReverse.cxx
  format.c
  BitReverse.cxx
  Serial.cxx
  UriPool.cxx
)
target_include_directories(util PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(util PUBLIC fmt::fmt)
mpd_add_compile_flags(util)
