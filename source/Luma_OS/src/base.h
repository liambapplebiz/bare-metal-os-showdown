#ifndef LUMA_BASE_H
#define LUMA_BASE_H
typedef unsigned char u8;
typedef signed char i8;
typedef unsigned short u16;
typedef signed short i16;
typedef unsigned int u32;
typedef signed int i32;
typedef unsigned long long u64;
typedef signed long long i64;
typedef _Bool bool;
#define true 1
#define false 0
#define NULL ((void *)0)
#define ARRAY_LEN(a) ((int)(sizeof(a)/sizeof((a)[0])))
static inline int min(int a,int b){return a<b?a:b;}
static inline int max(int a,int b){return a>b?a:b;}
static inline int clamp(int a,int l,int h){return a<l?l:a>h?h:a;}
static inline int abs(int a){return a<0?-a:a;}
static inline int iround(float a){return (int)(a+(a<0?-0.5f:0.5f));}
static inline float fsqrt(float a){__asm__("fsqrt":"=t"(a):"0"(a));return a;}
static inline float fsin(float a){__asm__("fsin":"=t"(a):"0"(a));return a;}
static inline float fcos(float a){__asm__("fcos":"=t"(a):"0"(a));return a;}
#define PI 3.14159265358979323846f
void *memcpy(void *dst, const void *src,u32 n);
void *memmove(void *dst, const void *src,u32 n);
void *memset(void *dst,int c,u32 n);
int memcmp(const void *a,const void *b,u32 n);
u32 strlen(const char *s);
int strcmp(const char *a,const char *b);
int strncmp(const char *a,const char *b,u32 n);
char *strcpy(char *dst,const char *src);
int stricmp(const char *a,const char *b);
void copystr(char *dst,const char *s,int cap);
int strfmt(char *dst,int cap,const char *fmt,...);  // %d, %u, %x, %s, %c, %02d etc.
void debug(const char *s);
#endif
