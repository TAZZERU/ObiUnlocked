// web_util.h -- small helpers shared by everything that talks JSON/HTTP.
#pragma once
#include <Arduino.h>

// A JSON string literal, quotes included. Escapes control characters too: a raw newline in a name or SSID
// makes the whole document invalid.
inline String jstr(const char *s) {
  String o = "\"";
  for (; *s; s++) {
    uint8_t c = (uint8_t)*s;
    if (c == '"' || c == '\\') { o += '\\'; o += (char)c; }
    else if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; }
    else o += (char)c;
  }
  return o + "\"";
}

// A reader id as used in URLs, topics and file names: exactly 6 hex digits.
inline bool parseHandle(const String &id, uint8_t h[3]) {
  if (id.length() != 6) return false;
  for (int i = 0; i < 6; i++) if (!isxdigit((unsigned char)id[i])) return false;
  uint32_t v = strtoul(id.c_str(), nullptr, 16);
  h[0] = v >> 16; h[1] = v >> 8; h[2] = v;
  return true;
}
