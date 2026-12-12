#include "../platform/platform_time.h"

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

uint64_t platform_time_us(void)
{
    struct timespec now;

    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0)
    {
        perror("clock_gettime");
        abort();
    }

    return ((uint64_t)now.tv_sec * 1000000ULL) +
           ((uint64_t)now.tv_nsec / 1000ULL);
}
