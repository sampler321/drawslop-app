/* What the C++ library that goes inside asks of a C library newer than Red Hat 9 and Ubuntu 22.04 have. Only in the program that is handed out, see PORTABLE in build.sh. */
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/random.h>

__attribute__((visibility("hidden"))) uint32_t arc4random(void) {
    uint32_t v = 0;
    while (getrandom(&v, sizeof v, 0) != (ssize_t)sizeof v)
        if (errno != EINTR) abort();
    return v;
}
