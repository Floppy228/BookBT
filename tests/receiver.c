#define BOOKBT_FOLDER ""
#include "obex.h"
int main(void) {
#ifdef _WIN32
  _setmode(0, _O_BINARY);
#endif
  atexit(cleanup);
  unsigned char p[16384];
  while (fread(p, 1, 3, stdin) == 3) {
    unsigned n = be(p + 1);
    if (n < 3 || n > sizeof p || fread(p + 3, 1, n - 3, stdin) != n - 3)
      break;
    int r = request(p, n);
    if (r >= 192) {
      fprintf(stderr, "%s\n", reason);
      break;
    }
  }
  if (done)
    puts(target);
  return !done;
}
