#include "package.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    if (argc!=2) { fprintf(stderr,"Usage: %s file.unr\n",argv[0]); return 2; }
    FILE *f=fopen(argv[1],"rb");
    if (!f) { perror(argv[1]); return 1; }
    if (fseek(f,0,SEEK_END)) { fclose(f); return 1; }
    long length=ftell(f);
    if (length<0 || length>64*1024*1024) { fclose(f); return 1; }
    rewind(f);
    unsigned char *data=malloc((size_t)length);
    if (!data) { fclose(f); return 1; }
    size_t got=fread(data,1,(size_t)length,f); fclose(f);
    Package p;
    if (got!=(size_t)length || !package_open(&p,data,got)) {
        fprintf(stderr,"Invalid or unsupported package (versions 60/61 supported)\n"); free(data); return 1;
    }
    printf("Version %u: %u names, %u imports, %u exports\n",p.version,p.names,p.imports,p.exports);
    for (uint32_t i=0;i<p.exports;i++) {
        PackageExport e;
        if (!package_export(&p,i,&e)) { free(data); return 1; }
        printf("%3u %-24s class=%d bytes=%d offset=%d\n",i+1,package_name(&p,(uint32_t)e.name),e.class_index,e.serial_size,e.serial_offset);
    }
    free(data);
}
