// Host test for include/line_log.h (see tests/test_line_log.py). argv[1] = an empty work directory.
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string>
#include "line_log.h"

#define CHECK(c) do { if (!(c)) { printf("FAILED line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static std::string slurp(const std::string &p) {
  std::string s; FILE *f = fopen(p.c_str(), "rb"); if (!f) return "<missing>";
  int c; while ((c = fgetc(f)) != EOF) s += (char)c;
  fclose(f); return s;
}
static void put(const std::string &p, const std::string &s) { FILE *f = fopen(p.c_str(), "wb"); fwrite(s.data(), 1, s.size(), f); fclose(f); }

int main(int, char **argv) {
  CHECK(chdir(argv[1]) == 0);                                         // device paths are short, pytest's are not
  std::string p = "dabcdef", t = p + ".t";
  const char *path = p.c_str();
  char row[112];

  CHECK(!line_log_last(path, row, sizeof row));                       // no file yet
  CHECK(!line_log_append(path, "1,10\n", 1000, 800));
  CHECK(!line_log_append(path, "2,20\n", 1000, 800));
  CHECK(slurp(p) == "1,10\n2,20\n");
  CHECK(line_log_last(path, row, sizeof row) && !strcmp(row, "2,20"));

  put(p, "1,10\n2,2");                                                // torn by a power loss
  CHECK(!line_log_append(path, "3,30\n", 1000, 800));
  CHECK(slurp(p) == "1,10\n2,2\n3,30\n");

  remove(path);                                                       // trimming keeps whole, newest rows
  for (int i = 0; i < 500; i++) {
    char l[32]; snprintf(l, sizeof l, "%d,%d\n", 100000 + i, i);
    CHECK(!line_log_append(path, l, 1000, 800));
    CHECK(slurp(p).size() <= 1000);
    CHECK(line_log_last(path, row, sizeof row) && atoi(row) == 100000 + i);
  }
  std::string s = slurp(p);
  CHECK(s.size() >= 780);
  int first = atoi(s.c_str()), n = 0;
  for (size_t i = 0; i < s.size(); i = s.find('\n', i) + 1) CHECK(atoi(s.c_str() + i) == first + n++);
  CHECK(first + n == 100500);
  CHECK(!line_log_exists(t.c_str()));

  put(t, "half");                                                     // power loss while copying: original wins
  line_log_recover(path);
  CHECK(slurp(p) == s && !line_log_exists(t.c_str()));
  remove(path); put(t, s);                                            // power loss between remove and rename
  line_log_recover(path);
  CHECK(slurp(p) == s && !line_log_exists(t.c_str()));
  line_log_recover(path);                                             // nothing to do
  CHECK(slurp(p) == s);

  for (int r = 1; r <= 16; r++) {                                     // all files plus one trim copy always fit
    size_t c = line_log_share(114688, r);
    CHECK(c > 0 && c * (size_t)r + c / 5 * 4 <= 114688);
  }
  printf("all invariants hold\n");
  return 0;
}
