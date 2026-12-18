#include "package.h"
#include <limits.h>

static uint32_t u32(const uint8_t *d) {
    return (uint32_t)d[0] | (uint32_t)d[1]<<8 | (uint32_t)d[2]<<16 | (uint32_t)d[3]<<24;
}
int package_compact(const uint8_t *d, size_t size, size_t *pos, int32_t *out) {
    size_t at=*pos;
    if (at>=size) return 0;
    uint8_t b=d[at++];
    int negative=!!(b&128), more=!!(b&64), shift=6;
    uint32_t value=b&63;
    for (int i=1;more;i++,shift+=7) {
        if (at>=size || i>4) return 0;
        b=d[at++];
        if (i==4 && (b&0xe0)) return 0;
        value |= (uint32_t)(b & (i==4 ? 31 : 127))<<shift;
        more=i<4 && (b&128);
    }
    if (value>(negative ? UINT32_C(2147483648) : INT32_MAX)) return 0;
    *out=negative ? (value==UINT32_C(2147483648) ? INT32_MIN : -(int32_t)value) : (int32_t)value;
    *pos=at;
    return 1;
}
static int name_next(const Package *p, size_t *at, const char **name) {
    size_t start=*at;
    /* FNameEntry strings have NAME_SIZE=64 including the terminator. */
    for (unsigned i=0;i<64;i++) {
        if (*at>=p->size) return 0;
        if (!p->data[(*at)++]) {
            if (p->size-*at<4) return 0;
            *at+=4;
            *name=(const char *)p->data+start;
            return 1;
        }
    }
    return 0;
}
const char *package_name(const Package *p, uint32_t index) {
    if (index>=p->names) return NULL;
    size_t at=p->name_offset;
    const char *name=NULL;
    for (uint32_t i=0;i<=index;i++) if (!name_next(p,&at,&name)) return NULL;
    return name;
}
static int valid_ref(const Package *p, int32_t r) {
    return r>=0 ? (uint32_t)r<=p->exports : -(int64_t)r<=p->imports;
}
static int export_next(const Package *p, size_t *at, PackageExport *e) {
    if (!package_compact(p->data,p->size,at,&e->class_index) ||
        !package_compact(p->data,p->size,at,&e->parent_index)) return 0;
    if (*at>p->size || p->size-*at<4) return 0;
    e->package_index=(int32_t)u32(p->data+*at); *at+=4;
    if (!package_compact(p->data,p->size,at,&e->name)) return 0;
    if (*at>p->size || p->size-*at<4) return 0;
    e->flags=u32(p->data+*at); *at+=4;
    e->serial_offset=0;
    if (!package_compact(p->data,p->size,at,&e->serial_size) || e->serial_size<0) return 0;
    if (e->serial_size && !package_compact(p->data,p->size,at,&e->serial_offset)) return 0;
    return e->name>=0 && (uint32_t)e->name<p->names && e->serial_offset>=0 &&
           (size_t)e->serial_offset<=p->size && (size_t)e->serial_size<=p->size-(size_t)e->serial_offset &&
           valid_ref(p,e->class_index) && valid_ref(p,e->parent_index) && valid_ref(p,e->package_index);
}
int package_export(const Package *p, uint32_t index, PackageExport *e) {
    if (index>=p->exports) return 0;
    size_t at=p->export_offset;
    for (uint32_t i=0;i<=index;i++) if (!export_next(p,&at,e)) return 0;
    return 1;
}
int package_open(Package *p, const void *data, size_t size) {
    *p=(Package){0};
    const uint8_t *d=data;
    if (!d || size<44 || u32(d)!=UINT32_C(0x9e2a83c1) || (u32(d+4)!=60 && u32(d+4)!=61)) return 0;
    Package t={.data=d,.size=size,.version=u32(d+4),.names=u32(d+12),.name_offset=u32(d+16),
        .exports=u32(d+20),.export_offset=u32(d+24),.imports=u32(d+28),.import_offset=u32(d+32)};
    /* Minimum table entry lengths also bound iteration on untrusted counts. */
    if (t.name_offset>size || t.export_offset>size || t.import_offset>size ||
        t.names>(size-t.name_offset)/5 || t.exports>(size-t.export_offset)/12 ||
        t.imports>(size-t.import_offset)/7) return 0;
    uint32_t heritage=u32(d+36), heritage_offset=u32(d+40);
    if (heritage_offset>size || heritage>(size-heritage_offset)/16) return 0;
    size_t at=t.name_offset;
    const char *name;
    for (uint32_t i=0;i<t.names;i++) if (!name_next(&t,&at,&name)) return 0;
    at=t.export_offset;
    PackageExport e;
    for (uint32_t i=0;i<t.exports;i++) if (!export_next(&t,&at,&e)) return 0;
    at=t.import_offset;
    for (uint32_t i=0;i<t.imports;i++) {
        int32_t cp,cn,n,ref;
        if (!package_compact(d,size,&at,&cp) || !package_compact(d,size,&at,&cn) || size-at<4) return 0;
        ref=(int32_t)u32(d+at); at+=4;
        if (!package_compact(d,size,&at,&n) || cp<0 || cn<0 || n<0 ||
            (uint32_t)cp>=t.names || (uint32_t)cn>=t.names || (uint32_t)n>=t.names || !valid_ref(&t,ref)) return 0;
    }
    *p=t;
    return 1;
}
