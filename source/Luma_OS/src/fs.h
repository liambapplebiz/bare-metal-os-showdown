#pragma once
#include "base.h"

#define FS_COUNT 32
#define FS_NAME 31
#define FS_MAX (252u * 512u)

/* Call once with the PIT and interrupts live. fs_fresh() describes the
   mount, so deleting every starter file will not cause them to reappear. */
void fs_init(void);
bool fs_persistent(void);
bool fs_fresh(void);
int fs_find(const char *name);
const char *fs_name(int slot);
u32 fs_size(int slot);
u32 fs_generation(int slot);
/* The view lasts until the slot changes. An extra zero byte follows the data. */
const u8 *fs_data(int slot);
bool fs_write(const char *name, const void *data, u32 len);
bool fs_remove(const char *name);
bool fs_rename(const char *old_name, const char *new_name);
const char *fs_error(void);
