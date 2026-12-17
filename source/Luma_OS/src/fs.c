#include "fs.h"
#include "hw.h"

/* The first sector of the last 8 MiB is an immutable builder signature.
   Each slot has two banks of [header, 252 payload sectors]. New writes go
   to the OTHER bank, with the checksummed header committed last. */
enum { FIRST = 49152, END = 65536, BANK = 1 + FS_MAX / 512 };
static const char signature[512] = "LUMA-FS-1/32M/24M/8M";
static const char magic[8] = "LUMAFS1";
typedef struct {
    char magic[8];
    u32 slot, bank, generation, present, length, crc;
    char name[FS_NAME + 1];
    u8 reserved[448];
} Header;
_Static_assert(sizeof(Header) == 512, "one header sector");
_Static_assert(FIRST + 1 + 2 * BANK * FS_COUNT <= END, "volume bounds");

typedef struct {
    char name[FS_NAME + 1];
    u32 length, generation, bank;
    u8 data[FS_MAX + 1];
} File;
static File files[FS_COUNT];
static u8 payload[FS_MAX];
static bool persistent, fresh;
static const char *error = "";

static bool fail(const char *why) { error = why; return false; }
const char *fs_error(void) { return error; }
bool fs_persistent(void) { return persistent; }
bool fs_fresh(void) { return fresh; }

/* Polled, 28-bit ATA PIO on the primary master. Never touch the secondary
   channel or probe another drive. The PIT and input IRQs remain enabled. */
enum {
    DATA = 0x1f0, COUNT = 0x1f2, LOW = 0x1f3, MID = 0x1f4, HIGH = 0x1f5,
    HEAD = 0x1f6, COMMAND = 0x1f7, CONTROL = 0x3f6,
    BSY = 0x80, DF = 0x20, DRQ = 8, ERR = 1
};
static bool verified;

static void ata_out(u16 port, u8 value) {
    __asm__ volatile("outb %0,%1" :: "a"(value), "d"(port) : "memory");
}
static u8 status(void) {
    u8 s;
    __asm__ volatile("inb %1,%0" : "=a"(s) : "d"((u16)CONTROL) : "memory");
    return s;
}
static bool ready(bool need_data) {
    /* Allow status to settle, then bound the wait even if the PIT stops. */
    for (int i = 0; i < 4; ++i) (void)status();
    u32 start = millis();
    for (u32 spins = 0; spins < 500000 && millis() - start < 300; ++spins) {
        u8 s = status();
        if (!s || s == 0xff) return false;
        if (s & BSY) continue;
        if (s & (ERR | DF)) return false;
        if (((s & DRQ) != 0) == need_data) return true;
    }
    return false;
}
static void transfer_sector(void *p, bool write) {
    u32 count = 256;
    if (write)
        __asm__ volatile("cld; rep outsw" : "+S"(p), "+c"(count) : "d"((u16)DATA) : "memory");
    else
        __asm__ volatile("cld; rep insw" : "+D"(p), "+c"(count) : "d"((u16)DATA) : "memory");
}
static bool sectors(u32 lba, u32 n, void *buf, bool write) {
    if (lba < FIRST || lba >= END || n == 0 || n > 255 || n > END - lba)
        return false;
    if (write && (!verified || lba == FIRST)) return false;
    /* All permitted LBAs fit in 16 bits. HEAD stays at master/LBA/0. */
    ata_out(COUNT, (u8)n);
    ata_out(LOW, (u8)lba);
    ata_out(MID, (u8)(lba >> 8));
    ata_out(HIGH, 0);
    ata_out(COMMAND, write ? 0x30 : 0x20);
    for (u32 i = 0; i < n; ++i) {
        if (!ready(true)) return false;
        transfer_sector((u8 *)buf + i * 512, write);
    }
    if (!ready(false)) return false;
    if (write) {
        ata_out(COMMAND, 0xe7); /* FLUSH CACHE before advancing the commit */
        if (!ready(false)) return false;
    }
    return true;
}
static bool identify(void) {
    u16 id[256];
    verified = false;
    ata_out(CONTROL, 2); /* nIEN */
    ata_out(HEAD, 0xa0);
    if (!ready(false)) return false;
    ata_out(COUNT, 0);
    ata_out(LOW, 0);
    ata_out(MID, 0);
    ata_out(HIGH, 0);
    ata_out(COMMAND, 0xec); /* IDENTIFY DEVICE */
    if (!ready(true)) return false;
    transfer_sector(id, false);
    if (!ready(false)) return false;
    if ((id[0] & 0x8000) || !(id[49] & 0x200)) return false;
    if ((id[60] | ((u32)id[61] << 16)) != END) return false;
    if ((id[83] & 0x400) && (id[100] || id[101] != 1 || id[102] || id[103]))
        return false;
    if ((id[106] & 0xd000) == 0x5000 && (id[117] != 256 || id[118]))
        return false;
    ata_out(HEAD, 0xe0);
    if (!ready(false) || !sectors(FIRST, 1, id, false)) return false;
    verified = memcmp(id, signature, 512) == 0;
    return verified;
}

static bool valid_name(const char *name) {
    if (!name || !*name) return false;
    for (int i = 0; i <= FS_NAME; ++i) {
        if (!name[i]) return true;
        if (name[i] < ' ' || name[i] > '~') return false;
    }
    return false;
}
static char fold(char c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static bool equal(const char *a, const char *b) {
    while (*a && fold(*a) == fold(*b)) { ++a; ++b; }
    return *a == *b;
}
int fs_find(const char *name) {
    if (valid_name(name))
        for (int i = 0; i < FS_COUNT; ++i)
            if (equal(files[i].name, name)) return i;
    return -1;
}
const char *fs_name(int i) {
    return (u32)i < FS_COUNT && files[i].name[0] ? files[i].name : NULL;
}
u32 fs_size(int i) { return fs_name(i) ? files[i].length : 0; }
u32 fs_generation(int i) { return fs_name(i) ? files[i].generation : 0; }
const u8 *fs_data(int i) { return fs_name(i) ? files[i].data : NULL; }

static u32 crc_update(u32 crc, const u8 *p, u32 n) {
    while (n--) {
        crc ^= *p++;
        for (int i = 0; i < 8; ++i)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
    }
    return crc;
}
static u32 checksum(Header *h) {
    h->crc = 0;
    return ~crc_update(crc_update(~0u, (const u8 *)h, 512), payload, h->length);
}
static u32 address(u32 slot, u32 bank) {
    return FIRST + 1 + BANK * (2 * slot + bank);
}
static void install(const Header *h) {
    File *f = &files[h->slot];
    f->bank = h->bank;
    f->generation = h->generation;
    f->length = h->length;
    strcpy(f->name, h->name);
    memcpy(f->data, payload, h->length);
    f->data[h->length] = 0;
}
static bool plausible(const Header *h, u32 slot, u32 bank) {
    if (memcmp(h->magic, magic, 8) || h->slot != slot || h->bank != bank)
        return false;
    if (!h->present) return !h->name[0] && !h->length;
    return h->present == 1 && h->length <= FS_MAX && valid_name(h->name);
}

/* Try the newer bank first, falling back to its predecessor if the
   checksum fails. Generation numbers wrap modulo 2^32. */
static bool load_slot(u32 slot, bool *damaged) {
    static const Header blank = {0};
    Header h[2];
    bool valid[2];
    for (u32 b = 0; b < 2; ++b) {
        if (!sectors(address(slot, b), 1, &h[b], false)) return false;
        valid[b] = plausible(&h[b], slot, b);
    }
    u32 first = valid[1] && (!valid[0] || (i32)(h[1].generation - h[0].generation) > 0);
    for (u32 i = 0; i < 2; ++i) {
        u32 b = first ^ i;
        Header *v = &h[b];
        if (!valid[b]) continue;
        u32 n = (v->length + 511) / 512;
        if (n && !sectors(address(slot, b) + 1, n, payload, false)) return false;
        u32 stored_crc = v->crc;
        if (checksum(v) != stored_crc) continue;
        if (v->present && fs_find(v->name) >= 0) {
            *damaged = true;
            return true;
        }
        install(v);
        fresh = false; /* A tombstone counts as an initialized volume. */
        return true;
    }
    if (memcmp(&h[0], &blank, 512) || memcmp(&h[1], &blank, 512)) *damaged = true;
    return true;
}
void fs_init(void) {
    persistent = false;
    fresh = true;
    error = "";
    memset(files, 0, sizeof(files));
    if (!identify()) { fail("No matching disk. Using RAM."); return; }
    bool damaged = false;
    for (u32 i = 0; i < FS_COUNT; ++i) {
        if (!load_slot(i, &damaged)) { fail("Disk read failed. Using RAM."); return; }
    }
    if (damaged) { fail("Volume damaged. Using RAM."); return; }
    persistent = true;
}

/* A null name encodes deletion. Stage before changing the RAM view so
   callers may safely use pointers returned by fs_data and fs_name. */
static bool commit(int slot, const char *name, const void *data, u32 len) {
    Header h;
    memset(&h, 0, sizeof(h));
    memcpy(h.magic, magic, 8);
    h.slot = slot;
    h.bank = files[slot].bank ^ 1;
    h.generation = files[slot].generation + 1;
    h.present = name != NULL;
    if (name) strcpy(h.name, name);
    h.length = len;
    u32 n = (len + 511) / 512;
    if (len) memcpy(payload, data, len);
    if (persistent) {
        memset(payload + len, 0, n * 512 - len);
        h.crc = checksum(&h);
        u32 lba = address(slot, h.bank);
        if (!identify() || (n && !sectors(lba + 1, n, payload, true)) ||
            !sectors(lba, 1, &h, true)) {
            persistent = verified = false;
            return fail("Disk failure. Retry in RAM.");
        }
    }
    install(&h);
    error = "";
    return true;
}
bool fs_write(const char *name, const void *data, u32 len) {
    if (!valid_name(name)) return fail("Use 1-31 printable characters.");
    if (len > FS_MAX) return fail("File too large.");
    if (len && !data) return fail("Missing file data.");
    int i = fs_find(name);
    if (i >= 0) return commit(i, files[i].name, data, len);
    for (i = 0; i < FS_COUNT; ++i)
        if (!fs_name(i)) return commit(i, name, data, len);
    return fail("All 32 file slots are in use.");
}
bool fs_remove(const char *name) {
    int i = fs_find(name);
    if (i < 0) return fail("File not found.");
    return commit(i, NULL, NULL, 0);
}
bool fs_rename(const char *old_name, const char *new_name) {
    int i = fs_find(old_name);
    if (i < 0) return fail("File not found.");
    if (!valid_name(new_name)) return fail("Use 1-31 printable characters.");
    int j = fs_find(new_name);
    if (j >= 0 && j != i) return fail("Name already in use.");
    return commit(i, new_name, files[i].data, files[i].length);
}
