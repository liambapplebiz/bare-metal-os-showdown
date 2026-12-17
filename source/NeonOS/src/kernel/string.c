#include "string.h"
#include "io.h"

void* memcpy(void* dst, const void* src, size_t n) {
    uint8_t* d = (uint8_t*)dst;
    const uint8_t* s = (const uint8_t*)src;
    size_t qwords = n >> 3;
    if (qwords > 0) {
        __asm__ volatile (
            "cld\n\t"
            "rep movsq"
            : "+D"(d), "+S"(s), "+c"(qwords)
            :
            : "memory"
        );
    }
    size_t rem = n & 7;
    while (rem--) {
        *d++ = *s++;
    }
    return dst;
}

void* memmove(void* dst, const void* src, size_t n) {
    uint8_t* d = (uint8_t*)dst;
    const uint8_t* s = (const uint8_t*)src;
    if (d == s || n == 0) return dst;
    if (d < s) {
        return memcpy(dst, src, n);
    }
    for (size_t i = n; i > 0; i--) {
        d[i - 1] = s[i - 1];
    }
    return dst;
}

void* memset(void* dst, int val, size_t n) {
    uint8_t* d = (uint8_t*)dst;
    uint8_t b = (uint8_t)val;
    uint64_t q = b;
    q |= q << 8;
    q |= q << 16;
    q |= q << 32;
    size_t qwords = n >> 3;
    if (qwords > 0) {
        __asm__ volatile (
            "cld\n\t"
            "rep stosq"
            : "+D"(d), "+c"(qwords)
            : "a"(q)
            : "memory"
        );
    }
    size_t rem = n & 7;
    while (rem--) {
        *d++ = b;
    }
    return dst;
}

int memcmp(const void* a, const void* b, size_t n) {
    const uint8_t* p1 = (const uint8_t*)a;
    const uint8_t* p2 = (const uint8_t*)b;
    for (size_t i = 0; i < n; i++) {
        if (p1[i] != p2[i]) return (int)p1[i] - (int)p2[i];
    }
    return 0;
}

size_t strlen(const char* s) {
    size_t len = 0;
    while (s[len]) len++;
    return len;
}

int strcmp(const char* a, const char* b) {
    while (*a && (*a == *b)) { a++; b++; }
    return (int)(uint8_t)*a - (int)(uint8_t)*b;
}

int strncmp(const char* a, const char* b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (a[i] != b[i] || a[i] == 0) {
            return (int)(uint8_t)a[i] - (int)(uint8_t)b[i];
        }
    }
    return 0;
}

char* strcpy(char* dst, const char* src) {
    char* out = dst;
    while ((*dst++ = *src++)) {}
    return out;
}

char* strncpy(char* dst, const char* src, size_t n) {
    size_t i = 0;
    for (; i < n && src[i]; i++) dst[i] = src[i];
    for (; i < n; i++) dst[i] = 0;
    return dst;
}

char* strcat(char* dst, const char* src) {
    char* p = dst;
    while (*p) p++;
    while ((*p++ = *src++)) {}
    return dst;
}

static void emit_char(char* buf, size_t size, size_t* pos, char c) {
    if (*pos + 1 < size) {
        buf[*pos] = c;
    }
    (*pos)++;
}

static void emit_uint(char* buf, size_t size, size_t* pos, uint64_t val,
                      int base, int width, char pad, bool upper) {
    const char* digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    char tmp[32];
    int len = 0;
    if (val == 0) {
        tmp[len++] = '0';
    } else {
        while (val > 0 && len < 31) {
            tmp[len++] = digits[val % (uint64_t)base];
            val /= (uint64_t)base;
        }
    }
    while (len < width) {
        emit_char(buf, size, pos, pad);
        width--;
    }
    while (len > 0) {
        emit_char(buf, size, pos, tmp[--len]);
    }
}

int kvsnprintf(char* buf, size_t size, const char* fmt, va_list ap) {
    size_t pos = 0;
    if (size == 0) return 0;

    while (*fmt) {
        if (*fmt != '%') {
            emit_char(buf, size, &pos, *fmt++);
            continue;
        }
        fmt++;
        char pad = ' ';
        int width = 0;
        int precision = -1;
        bool is_long = false;

        if (*fmt == '0') {
            pad = '0';
            fmt++;
        }
        while (*fmt >= '0' && *fmt <= '9') {
            width = width * 10 + (*fmt - '0');
            fmt++;
        }
        if (*fmt == '.') {
            fmt++;
            precision = 0;
            while (*fmt >= '0' && *fmt <= '9') {
                precision = precision * 10 + (*fmt - '0');
                fmt++;
            }
        }
        if (*fmt == 'l') {
            is_long = true;
            fmt++;
            if (*fmt == 'l') fmt++;
        }

        switch (*fmt) {
            case 'c': {
                char c = (char)va_arg(ap, int);
                emit_char(buf, size, &pos, c);
                break;
            }
            case 's': {
                const char* s = va_arg(ap, const char*);
                if (!s) s = "(null)";
                size_t slen = strlen(s);
                if (precision >= 0 && (size_t)precision < slen) {
                    slen = (size_t)precision;
                }
                while ((int)slen < width) {
                    emit_char(buf, size, &pos, ' ');
                    width--;
                }
                for (size_t i = 0; i < slen; i++) {
                    emit_char(buf, size, &pos, s[i]);
                }
                break;
            }
            case 'd':
            case 'i': {
                int64_t v = is_long ? va_arg(ap, int64_t) : (int64_t)va_arg(ap, int);
                if (v < 0) {
                    emit_char(buf, size, &pos, '-');
                    if (width > 0) width--;
                    emit_uint(buf, size, &pos, (uint64_t)(-v), 10, width, pad, false);
                } else {
                    emit_uint(buf, size, &pos, (uint64_t)v, 10, width, pad, false);
                }
                break;
            }
            case 'u': {
                uint64_t v = is_long ? va_arg(ap, uint64_t) : (uint64_t)va_arg(ap, unsigned int);
                emit_uint(buf, size, &pos, v, 10, width, pad, false);
                break;
            }
            case 'x': {
                uint64_t v = is_long ? va_arg(ap, uint64_t) : (uint64_t)va_arg(ap, unsigned int);
                emit_uint(buf, size, &pos, v, 16, width, pad, false);
                break;
            }
            case 'X': {
                uint64_t v = is_long ? va_arg(ap, uint64_t) : (uint64_t)va_arg(ap, unsigned int);
                emit_uint(buf, size, &pos, v, 16, width, pad, true);
                break;
            }
            case '%': {
                emit_char(buf, size, &pos, '%');
                break;
            }
            default:
                emit_char(buf, size, &pos, '%');
                if (*fmt) emit_char(buf, size, &pos, *fmt);
                break;
        }
        if (*fmt) fmt++;
    }
    buf[pos < size ? pos : size - 1] = '\0';
    return (int)pos;
}

int ksnprintf(char* buf, size_t size, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = kvsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return r;
}

void serial_printf(const char* fmt, ...) {
    char tmp[256];
    va_list ap;
    va_start(ap, fmt);
    kvsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    serial_puts(tmp);
}

int64_t katoi(const char* s) {
    while (*s == ' ' || *s == '\t') s++;
    int64_t sign = 1;
    if (*s == '-') { sign = -1; s++; }
    else if (*s == '+') { s++; }
    int64_t val = 0;
    while (*s >= '0' && *s <= '9') {
        val = val * 10 + (*s - '0');
        s++;
    }
    return val * sign;
}

static uint32_t g_rng_state = 0x1337C0DE;

void ksrand(uint32_t seed) {
    g_rng_state = seed ? seed : 0x1337C0DE;
}

uint32_t krand(void) {
    uint32_t x = g_rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rng_state = x;
    return x;
}
