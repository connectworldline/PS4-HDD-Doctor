#include <stdint.h>
typedef struct {
    int ok;                 // 1: the values below came from fstatfs
    const char *path;       // path that answered
    uint64_t free_mib, total_mib;
    int code;               // last open error or errno
} storage_info;
void storage_read(storage_info *out);
