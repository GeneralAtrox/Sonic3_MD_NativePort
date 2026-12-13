/* One active gameplay provider per process. Budget retained checkpoint
 * payload (including texture estimates) separately from the visual ring.
 * DP_REWIND_MB may reduce the default on memory-constrained hosts. */
#ifndef PORT_REWIND_LIMITS_H
#define PORT_REWIND_LIMITS_H
#include <stdlib.h>
#include <windows.h>
enum { REWIND_SECONDS = 60, REWIND_SLOTS = REWIND_SECONDS + 1 };
static inline size_t rewind_budget(void)
{
    char value[16], *end;
    DWORD n = GetEnvironmentVariableA("DP_REWIND_MB", value, sizeof value);
    if (n && n < sizeof value) {
        unsigned long mb = strtoul(value, &end, 10);
        if (!*end && mb >= 64 && mb <= 384) return (size_t)mb << 20;
    }
    return (size_t)384 << 20;
}
#endif
