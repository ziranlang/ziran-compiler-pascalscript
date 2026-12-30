#ifndef ZIRAN_PS_INPUT_H
#define ZIRAN_PS_INPUT_H
#include "../../core/source.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

/* Additional sources use the same byte service as the portable module loader.
 * A missing file is recoverable while resolving a name or optional descriptor. */
static Source *ps_input(Source *from, size_t at, const char *path, const char *kind) {
  size_t n;
#ifdef ZIRAN_COMPILER_ZX
  char *data = compiler_read_bytes(path, &n);
  if (!data) {
    errno = ENOENT;
    return NULL;
  }
  char *text = source_text(from->arena, data, n);
  free(data);
#else
  FILE *file = fopen(path, "rb");
  if (!file) {
    return NULL;
  }
  long length;
  if (fseek(file, 0, SEEK_END) || (length = ftell(file)) < 0 ||
      (uintmax_t)length >= SIZE_MAX || fseek(file, 0, SEEK_SET)) {
    fclose(file);
    source_error(from, at, "cannot size %s '%s'", kind, path);
  }
  char *text = source_alloc(from->arena, (size_t)length + 1);
  n = fread(text, 1, (size_t)length, file);
  if (fclose(file) || n != (size_t)length) {
    source_error(from, at, "cannot read %s '%s'", kind, path);
  }
  text[n] = 0;
#endif
  Source *s = source_alloc(from->arena, sizeof *s);
  *s = (Source){.path = path, .text = text, .length = n, .arena = from->arena};
  return s;
}
#endif
