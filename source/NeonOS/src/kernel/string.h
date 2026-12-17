#ifndef NEON_STRING_H
#define NEON_STRING_H

#include "types.h"
#include <stdarg.h>

void* memcpy(void* dst, const void* src, size_t n);
void* memmove(void* dst, const void* src, size_t n);
void* memset(void* dst, int val, size_t n);
int   memcmp(const void* a, const void* b, size_t n);

size_t strlen(const char* s);
int    strcmp(const char* a, const char* b);
int    strncmp(const char* a, const char* b, size_t n);
char*  strcpy(char* dst, const char* src);
char*  strncpy(char* dst, const char* src, size_t n);
char*  strcat(char* dst, const char* src);

int    kvsnprintf(char* buf, size_t size, const char* fmt, va_list ap);
int    ksnprintf(char* buf, size_t size, const char* fmt, ...);

int64_t katoi(const char* s);
uint32_t krand(void);
void     ksrand(uint32_t seed);

#endif
