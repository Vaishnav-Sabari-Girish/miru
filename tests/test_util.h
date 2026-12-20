#ifndef MIRU_TEST_UTIL_H
#define MIRU_TEST_UTIL_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Creates a temp file holding `content`. `path` must have room for 64 bytes.
 * Returns 0 on success; the caller unlinks the file. */
static inline int write_temp_file(const char *content, char *path)
{
    strcpy(path, "/tmp/miru-test-XXXXXX");
    int fd = mkstemp(path);
    if (fd < 0)
        return -1;

    FILE *f = fdopen(fd, "w");
    if (!f) {
        close(fd);
        return -1;
    }

    int rc = fputs(content, f) == EOF ? -1 : 0;
    if (fclose(f) != 0)
        rc = -1;
    return rc;
}

#endif // !MIRU_TEST_UTIL_H
