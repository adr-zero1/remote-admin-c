#include "helper.h"
#include <stdio.h>

void print_progress(uint32_t current, uint32_t total) {
    if (total == 0) return;

    int percent = (int)(((uint64_t)current * 100) / total) ;

    printf("\r%d%%", percent);
    fflush(stdout);
}