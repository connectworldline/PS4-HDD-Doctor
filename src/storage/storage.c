// SPDX-License-Identifier: GPL-3.0-or-later
// Read-only. /app0 and /download0 are not used: they would not describe the drive.
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/statfs.h>
#include <orbis/libkernel.h>
#include "storage.h"

int *__error(void);

void storage_read(storage_info *out) {
    static const char *const paths[] = {"/user", "/data"};
    static struct statfs s;
    memset(out, 0, sizeof *out);
    for (int i = 0; i < 2 && !out->ok; i++) {
        int fd = sceKernelOpen(paths[i], O_RDONLY, 0);
        if (fd < 0) { out->code = fd; continue; }
        memset(&s, 0, sizeof s);
        if (fstatfs(fd, &s) != 0) {
            out->code = *__error();
        } else if (s.f_bsize && s.f_blocks && s.f_blocks <= UINT64_MAX / s.f_bsize &&
                   (s.f_bavail < 0 || (uint64_t)s.f_bavail <= s.f_blocks)) {
            // Negative means only the reserve is left: report 0, so the warning shows.
            uint64_t avail = s.f_bavail < 0 ? 0 : (uint64_t)s.f_bavail;
            out->ok = 1;
            out->path = paths[i];
            out->free_mib = avail * s.f_bsize >> 20;
            out->total_mib = s.f_blocks * s.f_bsize >> 20;
        } else {
            out->code = EINVAL; // the call worked but the numbers are unusable
        }
        sceKernelClose(fd);
    }
}
