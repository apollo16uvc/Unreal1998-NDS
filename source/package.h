#ifndef PACKAGE_H
#define PACKAGE_H
#include <stddef.h>
#include <stdint.h>

/* Version 61 layout, verified against UE200 UnLinker.h / UnObj.cpp.
 * This reads package tables; it does not instantiate engine objects. */
typedef struct {
    const uint8_t *data;
    size_t size;
    uint32_t version, names, name_offset, exports, export_offset;
    uint32_t imports, import_offset;
} Package;
typedef struct {
    int32_t class_index, parent_index, package_index, name;
    uint32_t flags;
    int32_t serial_size, serial_offset;
} PackageExport;
int package_compact(const uint8_t *data, size_t size, size_t *pos, int32_t *value);
int package_open(Package *p, const void *data, size_t size);
const char *package_name(const Package *p, uint32_t index);
int package_export(const Package *p, uint32_t index, PackageExport *out);
#endif
