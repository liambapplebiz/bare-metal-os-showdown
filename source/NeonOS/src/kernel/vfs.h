#ifndef NEON_VFS_H
#define NEON_VFS_H

#include "types.h"

#define VFS_MAX_FILES 16
#define VFS_MAX_NAME  32
#define VFS_MAX_DATA  1024

typedef struct {
    char     name[VFS_MAX_NAME];
    char     data[VFS_MAX_DATA];
    uint32_t size;
    bool     used;
} VfsFile;

void           vfs_init(void);
uint32_t       vfs_count(void);
const VfsFile* vfs_get(uint32_t idx);
const VfsFile* vfs_find(const char* name);
bool           vfs_write(const char* name, const char* content);

#endif
