#ifndef NEON_MEMORY_H
#define NEON_MEMORY_H

#include "types.h"

typedef struct {
    uint64_t total_ram_bytes;
    uint64_t usable_ram_bytes;
    uint64_t heap_base;
    uint64_t heap_total;
    uint64_t heap_used;
    uint64_t heap_free;
    uint32_t alloc_count;
    uint32_t e820_count;
} MemoryStats;

void  memory_init(const BootInfo* info);
void* kmalloc(size_t size);
void* kcalloc(size_t count, size_t size);
void  kfree(void* ptr);
void  memory_get_stats(MemoryStats* out);

#endif
