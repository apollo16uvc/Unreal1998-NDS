#include "package.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static size_t encode(int32_t v, uint8_t *d) {
    uint32_t n=v<0 ? (uint32_t)(-(int64_t)v) : (uint32_t)v;
    d[0]=(v<0 ? 128 : 0)|(n&63); n>>=6;
    if (n) d[0]|=64;
    size_t i=1;
    while (n) { d[i++]=(n&127)|(n>=128 ? 128 : 0); n>>=7; }
    return i;
}
int main(void) {
    const int32_t values[]={0,1,-1,63,64,-64,8191,8192,-8192,INT32_MAX,INT32_MIN};
    for (unsigned i=0;i<sizeof(values)/sizeof(*values);i++) {
        uint8_t d[5]; size_t size=encode(values[i],d),at=0; int32_t out;
        assert(package_compact(d,size,&at,&out) && out==values[i] && at==size);
        for (size_t j=0;j<size;j++) { at=0; assert(!package_compact(d,j,&at,&out)); }
    }
    uint8_t bad[]={0x40,0x80,0x80,0x80,0xff}; size_t at=0; int32_t out;
    assert(!package_compact(bad,sizeof(bad),&at,&out));
    Package p;
    assert(!package_open(&p,NULL,0));
    /* A real version-61 package is an optional integration fixture. */
    FILE *f=fopen("../unreal-engine-reference/Engine/Maps/Entry.unr","rb");
    if (f) {
        assert(!fseek(f,0,SEEK_END)); long n=ftell(f); assert(n>0); rewind(f);
        uint8_t *data=malloc((size_t)n); assert(data);
        assert(fread(data,1,(size_t)n,f)==(size_t)n); fclose(f);
        assert(package_open(&p,data,(size_t)n));
        assert(p.names==76 && p.exports==31 && p.imports==14);
        PackageExport e;
        assert(package_export(&p,29,&e));
        assert(!strcmp(package_name(&p,(uint32_t)e.name),"PlayerStart0"));
        for (long i=0;i<n;i++) assert(!package_open(&p,data,(size_t)i));
        /* Mutations exercise bounds and index validation under sanitizers. */
        for (long i=0;i<n;i++) {
            uint8_t original=data[i]; data[i]^=255;
            if (package_open(&p,data,(size_t)n)) {
                for (uint32_t j=0;j<p.exports;j++) {
                    assert(package_export(&p,j,&e));
                    assert(package_name(&p,(uint32_t)e.name));
                }
            }
            data[i]=original;
        }
        free(data);
        puts("PASS: real Entry.unr tables, all truncations, byte mutations");
    } else puts("SKIP: optional Entry.unr integration fixture unavailable");
    puts("PASS: compact integer limits and malformed encodings");
}
