#ifndef LAVANDER_STE_H
#define LAVANDER_STE_H

#include "fs.h"

#define STE_MAX_LINES FS_MAX_EDIT_LINES  /* 16 lines (4096 B buffer) */
#define STE_MAX_LINE  FS_MAX_EDIT_LINE   /* 248 chars + NUL */

/* Opens the Simple Text Editor for the given file path. Returns 1. */
int ste_open(const char *arg);

#endif /* LAVANDER_STE_H */

