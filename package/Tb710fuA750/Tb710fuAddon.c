/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Bounds-checked NGPUADD2 parser and libkern zlib inflater for TB710FU A750
 * firmware blobs. Compiled with the BSD C compile record so <libkern/zlib.h>
 * stays isolated from IOKit headers. */
#include "Tb710fuAddon.h"
#ifndef TB710FU_ADDON_HOST_TEST
#include <kern/kalloc.h>
#include <libkern/zlib.h>
#include <mach/vm_types.h>
#endif
#include <string.h>

#ifndef TB710FU_ADDON_HOST_TEST
extern int native_ram_block_gpu_addon(const uint8_t **data, uint64_t *bytes) __attribute__((weak_import));

#define TB710FU_ZALLOC_PREFIX 16u
#endif

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t le64(const uint8_t *p)
{
    return (uint64_t)le32(p) | ((uint64_t)le32(p + 4) << 32);
}

static uint64_t pad8(uint64_t n)
{
    return (n + 7u) & ~(uint64_t)7u;
}

static int same_bytes(const void *a, const void *b, size_t n)
{
    const uint8_t *x = (const uint8_t *)a;
    const uint8_t *y = (const uint8_t *)b;
    uint8_t d = 0;
    for (size_t i = 0; i < n; ++i) {
        d |= (uint8_t)(x[i] ^ y[i]);
    }
    return d == 0;
}

int tb710fu_addon_find(const uint8_t *addon, uint64_t bytes, const char *path, Tb710fuAddonEntry *entry)
{
    if (!addon || !path || !entry || bytes < TB710FU_ADDON_HEADER ||
        bytes > TB710FU_ADDON_MAX_BYTES ||
        !same_bytes(addon, TB710FU_ADDON_MAGIC, 8) ||
        le32(addon + 12) != 0 || le64(addon + 16) != bytes) {
        return TB710FU_ADDON_DAMAGED;
    }
    const uint32_t count = le32(addon + 8);
    if (count > TB710FU_ADDON_MAX_ENTRIES) {
        return TB710FU_ADDON_DAMAGED;
    }
    int found = 0;
    uint64_t at = TB710FU_ADDON_HEADER;
    for (uint32_t i = 0; i < count; ++i) {
        if (bytes - at < TB710FU_ADDON_ENTRY) {
            return TB710FU_ADDON_DAMAGED;
        }
        const uint8_t *e = addon + at;
        const uint32_t name_bytes = le32(e);
        const uint64_t size = le64(e + 8);
        const uint64_t packed = le64(e + 16);
        if (name_bytes < 2 || name_bytes > TB710FU_ADDON_PATH_MAX || packed > bytes) {
            return TB710FU_ADDON_DAMAGED;
        }
        const uint64_t name_at = at + TB710FU_ADDON_ENTRY;
        const uint64_t data_at = name_at + pad8(name_bytes);
        if (data_at > bytes || pad8(packed) > bytes - data_at) {
            return TB710FU_ADDON_DAMAGED;
        }
        const char *name = (const char *)(addon + name_at);
        for (uint32_t k = 0; k + 1 < name_bytes; ++k) {
            if (!name[k]) {
                return TB710FU_ADDON_DAMAGED;
            }
        }
        if (name[name_bytes - 1] != '\0') {
            return TB710FU_ADDON_DAMAGED;
        }
        if (!found) {
            uint32_t k = 0;
            while (k + 1 < name_bytes && path[k] && path[k] == name[k]) {
                ++k;
            }
            if (k + 1 == name_bytes && !path[k]) {
                found = 1;
                entry->path = name;
                entry->mode = le32(e + 4);
                entry->size = size;
                entry->packed = addon + data_at;
                entry->packed_bytes = packed;
            }
        }
        at = data_at + pad8(packed);
    }
    if (at != bytes) {
        return TB710FU_ADDON_DAMAGED;
    }
    return found ? TB710FU_ADDON_OK : TB710FU_ADDON_NOT_FOUND;
}

#ifndef TB710FU_ADDON_HOST_TEST
static voidpf zblock_alloc(voidpf opaque, uInt items, uInt size)
{
    (void)opaque;
    const uint64_t bytes = (uint64_t)items * size;
    if (!bytes || bytes > TB710FU_ADDON_MAX_BYTES) {
        return Z_NULL;
    }
    const size_t total = (size_t)bytes + TB710FU_ZALLOC_PREFIX;
    uint8_t *p = (uint8_t *)kalloc_data(total, Z_WAITOK | Z_ZERO);
    if (!p) {
        return Z_NULL;
    }
    memcpy(p, &total, sizeof(total));
    return p + TB710FU_ZALLOC_PREFIX;
}

static void zblock_free(voidpf opaque, voidpf address)
{
    (void)opaque;
    if (!address) {
        return;
    }
    uint8_t *p = (uint8_t *)address - TB710FU_ZALLOC_PREFIX;
    size_t total = 0;
    memcpy(&total, p, sizeof(total));
    kfree_data(p, total);
}

static int inflate_stream(uint8_t *to, uint64_t to_bytes, const uint8_t *from, uint64_t from_bytes)
{
    if (!to || !from || !to_bytes || !from_bytes ||
        to_bytes > TB710FU_ADDON_MAX_BYTES || from_bytes > TB710FU_ADDON_MAX_BYTES) {
        return TB710FU_ADDON_INFLATE;
    }
    z_stream s;
    memset(&s, 0, sizeof(s));
    s.next_in = (Bytef *)(uintptr_t)from;
    s.avail_in = (uInt)from_bytes;
    s.next_out = to;
    s.avail_out = (uInt)to_bytes;
    s.zalloc = zblock_alloc;
    s.zfree = zblock_free;
    s.opaque = NULL;
    if (inflateInit(&s) != Z_OK) {
        return TB710FU_ADDON_INFLATE;
    }
    const int rc = inflate(&s, Z_FINISH);
    const int ok = (rc == Z_STREAM_END && s.total_out == to_bytes && s.avail_in == 0);
    inflateEnd(&s);
    return ok ? TB710FU_ADDON_OK : TB710FU_ADDON_INFLATE;
}

int tb710fu_a750_addon_extract(const char *path, uint64_t expected_bytes, uint8_t **out_data)
{
    if (!path || !out_data || !expected_bytes || expected_bytes > TB710FU_ADDON_MAX_BYTES) {
        return TB710FU_ADDON_BAD_SIZE;
    }
    *out_data = NULL;
    if (!native_ram_block_gpu_addon) {
        return TB710FU_ADDON_NO_ADDON;
    }
    const uint8_t *addon = NULL;
    uint64_t addon_bytes = 0;
    if (!native_ram_block_gpu_addon(&addon, &addon_bytes) || !addon || addon_bytes < TB710FU_ADDON_HEADER) {
        return TB710FU_ADDON_NO_ADDON;
    }
    Tb710fuAddonEntry entry;
    memset(&entry, 0, sizeof(entry));
    const int found = tb710fu_addon_find(addon, addon_bytes, path, &entry);
    if (found != TB710FU_ADDON_OK) {
        return found;
    }
    if (entry.size != expected_bytes) {
        return TB710FU_ADDON_BAD_SIZE;
    }
    uint8_t *buf = (uint8_t *)kalloc_data((size_t)expected_bytes, Z_WAITOK);
    if (!buf) {
        return TB710FU_ADDON_NO_MEM;
    }
    const int inf = inflate_stream(buf, expected_bytes, entry.packed, entry.packed_bytes);
    if (inf != TB710FU_ADDON_OK) {
        kfree_data(buf, (size_t)expected_bytes);
        return inf;
    }
    *out_data = buf;
    return TB710FU_ADDON_OK;
}

void tb710fu_a750_addon_free(uint8_t *data, uint64_t bytes)
{
    if (data && bytes) {
        kfree_data(data, (size_t)bytes);
    }
}
#endif
