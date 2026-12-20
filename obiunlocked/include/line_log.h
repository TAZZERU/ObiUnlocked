// line_log.h -- the append-only history files (one CSV row per line), in plain stdio so the host tests can
// drive the very code the firmware runs. Nothing here ever holds a whole file in RAM, and no step leaves a
// state in which the only complete copy of the data is gone: a trim writes a sibling "<path>.t" first, and
// line_log_recover() finishes or discards it if the power went away in between.
#pragma once
#include <stdio.h>
#include <string.h>

static const size_t LINE_LOG_PATH_MAX = 64;

static inline bool line_log_exists(const char *path) {
  FILE *f = fopen(path, "rb");
  if (f) fclose(f);
  return f != nullptr;
}

static inline bool line_log_tmp(const char *path, char tmp[LINE_LOG_PATH_MAX]) {
  int n = snprintf(tmp, LINE_LOG_PATH_MAX, "%s.t", path);
  return n > 0 && n < (int)LINE_LOG_PATH_MAX;
}

// Call once after mounting. The original is only ever removed after the trimmed copy was closed without an
// error, so a copy WITHOUT an original is complete; one next to an original may be half written.
static inline void line_log_recover(const char *path) {
  char tmp[LINE_LOG_PATH_MAX];
  if (!line_log_tmp(path, tmp) || !line_log_exists(tmp)) return;
  if (line_log_exists(path)) remove(tmp);
  else rename(tmp, path);
}

// Append one line (with its '\n'), then keep the file bounded: past capBytes only the newest trimBytes stay,
// cut at a line boundary. Returns nullptr on success, else what failed. The old data is intact either way.
static inline const char *line_log_append(const char *path, const char *line, size_t capBytes, size_t trimBytes) {
  // A previous append that died halfway leaves the file without its closing newline, and the next row would
  // be glued onto that stump (issue #131). Start a new line instead.
  bool needNl = false;
  FILE *r = fopen(path, "rb");
  if (r) {
    if (fseek(r, -1, SEEK_END) == 0) { int c = fgetc(r); needNl = c != '\n' && c != EOF; }
    fclose(r);
  }
  FILE *f = fopen(path, "ab");
  if (!f) return "cannot open for append";
  bool ok = !needNl || fputc('\n', f) != EOF;
  if (ok && fputs(line, f) == EOF) ok = false;
  long sz = ftell(f);
  if (fclose(f) != 0) ok = false;        // LittleFS commits on close: a full or failing store shows up here
  if (!ok) return "write failed";
  if (sz <= (long)capBytes) return nullptr;

  char tmp[LINE_LOG_PATH_MAX];
  if (!line_log_tmp(path, tmp)) return "path too long";
  FILE *in = fopen(path, "rb");
  if (!in) return "cannot reopen for trimming";
  ok = fseek(in, sz - (long)trimBytes, SEEK_SET) == 0;
  if (ok) {                              // skip to the end of the partial line we landed in
    int c;
    while ((c = fgetc(in)) != EOF && c != '\n') {}
    ok = c == '\n';
  }
  FILE *out = ok ? fopen(tmp, "wb") : nullptr;
  if (!out) { fclose(in); return "cannot create the trim file"; }
  char buf[256];
  size_t n;
  while (ok && (n = fread(buf, 1, sizeof buf, in)) > 0) ok = fwrite(buf, 1, n, out) == n;
  if (ferror(in)) ok = false;
  fclose(in);
  if (fclose(out) != 0) ok = false;
  if (!ok) { remove(tmp); return "trim copy failed"; }
  if (rename(tmp, path) == 0) return nullptr;
  remove(path);                          // a file system whose rename() refuses an existing target
  return rename(tmp, path) == 0 ? nullptr : "trim rename failed";
}

// The last non-empty line, without its line end. Reads only the tail of the file. false = none.
static inline bool line_log_last(const char *path, char *out, size_t outMax) {
  FILE *f = fopen(path, "rb");
  if (!f) return false;
  char tail[161];
  size_t got = 0;
  if (fseek(f, 0, SEEK_END) == 0) {
    long sz = ftell(f), from = sz > 160 ? sz - 160 : 0;
    if (fseek(f, from, SEEK_SET) == 0) got = fread(tail, 1, 160, f);
  }
  fclose(f);
  while (got && (tail[got - 1] == '\n' || tail[got - 1] == '\r')) got--;
  if (!got) return false;
  tail[got] = 0;
  const char *nl = strrchr(tail, '\n');
  int n = snprintf(out, outMax, "%s", nl ? nl + 1 : tail);
  return n > 0 && n < (int)outMax;
}

// Byte budget per reader for `readers` files sharing `budget` bytes. A trim needs room for its copy
// (4/5 of one file) next to all the files, or it could never run once the store has filled up.
static inline size_t line_log_share(size_t budget, int readers) {
  return budget * 5 / (5 * (size_t)(readers > 0 ? readers : 1) + 4);
}
