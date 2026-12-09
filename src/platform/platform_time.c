#include "../platform/platform_time.h"

#ifdef _WIN32
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

uint64_t platform_time_us(void)
{
    LARGE_INTEGER frequency;
    LARGE_INTEGER counter;

    if (!QueryPerformanceFrequency(&frequency) ||
        !QueryPerformanceCounter(&counter) ||
        frequency.QuadPart <= 0)
    {
        fputs("Unable to read the Windows performance counter.\n", stderr);
        abort();
    }

    return ((uint64_t)(counter.QuadPart / frequency.QuadPart) * 1000000ULL) +
           ((uint64_t)(counter.QuadPart % frequency.QuadPart) * 1000000ULL /
            (uint64_t)frequency.QuadPart);
}
#else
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
#endif
