#include "memory.h"
#include "string.h"
#include "io.h"

extern uint8_t _kernel_end;

typedef struct HeapBlock {
    size_t size;
    bool   is_free;
    struct HeapBlock* next;
} HeapBlock;

static HeapBlock* g_heap_head = NULL;
static uint64_t   g_heap_base = 0;
static uint64_t   g_heap_size = 0;
static uint64_t   g_total_ram = 0;
static uint64_t   g_usable_ram = 0;
static uint32_t   g_e820_count = 0;

void memory_init(const BootInfo* info) {
    g_e820_count = info->e820_count;
    g_total_ram = 0;
    g_usable_ram = 0;

    uint64_t best_base = 0;
    uint64_t best_len = 0;
    uint64_t kernel_end = ((uint64_t)(uintptr_t)&_kernel_end + 0xFFFULL) & ~0xFFFULL;
    if (kernel_end < 0x00200000ULL) kernel_end = 0x00200000ULL;

    const E820Entry* entries = E820_ENTRIES_PTR;
    for (uint32_t i = 0; i < info->e820_count && i < 64; i++) {
        if (entries[i].type == 1) {
            g_usable_ram += entries[i].length;
            uint64_t start = entries[i].base;
            uint64_t end = start + entries[i].length;
            /* Clamp below 4 GiB identity map */
            if (end > 0xF0000000ULL) end = 0xF0000000ULL;
            if (start < kernel_end) start = kernel_end;
            if (end > start) {
                uint64_t avail = end - start;
                if (avail > best_len) {
                    best_base = start;
                    best_len = avail;
                }
            }
        }
        uint64_t top = entries[i].base + entries[i].length;
        if (entries[i].type == 1 && top > g_total_ram) {
            g_total_ram = top;
        }
    }

    if (best_len < 0x01000000ULL) {
        /* Fallback: place 32 MiB heap at 4 MiB */
        best_base = 0x00400000ULL;
        best_len = 0x02000000ULL;
    }

    /* Cap heap at 64 MiB for fast management */
    if (best_len > 0x04000000ULL) {
        best_len = 0x04000000ULL;
    }

    g_heap_base = (best_base + 15ULL) & ~15ULL;
    g_heap_size = best_len - (g_heap_base - best_base);

    g_heap_head = (HeapBlock*)(uintptr_t)g_heap_base;
    g_heap_head->size = g_heap_size - sizeof(HeapBlock);
    g_heap_head->is_free = true;
    g_heap_head->next = NULL;

    serial_printf("[MEM] E820 regions=%u usable=%lu MB heap=0x%lx (%lu MB)\n",
                  g_e820_count,
                  (unsigned long)(g_usable_ram / (1024 * 1024)),
                  (unsigned long)g_heap_base,
                  (unsigned long)(g_heap_size / (1024 * 1024)));
}

void* kmalloc(size_t size) {
    if (size == 0) return NULL;
    size = (size + 15ULL) & ~15ULL;

    HeapBlock* cur = g_heap_head;
    while (cur) {
        if (cur->is_free && cur->size >= size) {
            if (cur->size >= size + sizeof(HeapBlock) + 32) {
                HeapBlock* split = (HeapBlock*)((uint8_t*)cur + sizeof(HeapBlock) + size);
                split->size = cur->size - size - sizeof(HeapBlock);
                split->is_free = true;
                split->next = cur->next;
                cur->size = size;
                cur->next = split;
            }
            cur->is_free = false;
            return (void*)((uint8_t*)cur + sizeof(HeapBlock));
        }
        cur = cur->next;
    }
    return NULL;
}

void* kcalloc(size_t count, size_t size) {
    size_t total = count * size;
    void* ptr = kmalloc(total);
    if (ptr) memset(ptr, 0, total);
    return ptr;
}

void kfree(void* ptr) {
    if (!ptr) return;
    HeapBlock* blk = (HeapBlock*)((uint8_t*)ptr - sizeof(HeapBlock));
    blk->is_free = true;

    /* Coalesce adjacent free blocks */
    HeapBlock* cur = g_heap_head;
    while (cur && cur->next) {
        if (cur->is_free && cur->next->is_free) {
            cur->size += sizeof(HeapBlock) + cur->next->size;
            cur->next = cur->next->next;
        } else {
            cur = cur->next;
        }
    }
}

void memory_get_stats(MemoryStats* out) {
    out->total_ram_bytes = g_total_ram;
    out->usable_ram_bytes = g_usable_ram;
    out->heap_base = g_heap_base;
    out->heap_total = g_heap_size;
    out->heap_used = 0;
    out->heap_free = 0;
    out->alloc_count = 0;
    out->e820_count = g_e820_count;

    HeapBlock* cur = g_heap_head;
    while (cur) {
        if (cur->is_free) {
            out->heap_free += cur->size;
        } else {
            out->heap_used += cur->size + sizeof(HeapBlock);
            out->alloc_count++;
        }
        cur = cur->next;
    }
}
