#include "unimplemented.h"

// !!! WIP !!!

char *strcat(char *dest, const char *src) {
    char *ptr = dest;
    while (*ptr != '\0') { ptr++; }
    while ((*ptr++ = *src++) != '\0') { ; }
    return dest;
}