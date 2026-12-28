// SPDX-License-Identifier: GPL-3.0-or-later
// Read-only probe: which paths can this process open, and what does fstatfs say?
// Opens with O_RDONLY only. Writes no files.
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/statfs.h>
#include <orbis/libkernel.h>
#include <orbis/SystemService.h>
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include "../../src/ui/gfx.h"

// Do not use libc.a statvfs()/statfs() in v0.5.4: statvfs never fills its
// output and statfs returns the descriptor. fstatfs() jumps to _fstatfs.
int *__error(void); // libkernel errno, not declared by the SDK headers

static char lines[8][256];
static int count;

static void show(void) {
    gfx_rect(0, 0, 1920, 1080, 0x0D1117);
    gfx_text(80, 110, 48, 0x58A6FF, "HDD Doctor Probe");
    for (int i = 0; i < count; i++) gfx_text(80, 220 + i * 90, 30, 0xF0F6FC, lines[i]);
    gfx_text(80, 1010, 30, 0x8B949E, "Circle: exit");
    gfx_present();
}

static void report(const char *text) {
    sceKernelDebugOutText(0, "[probe] %s\n", text);
    if (count < 8) snprintf(lines[count++], sizeof lines[0], "%s", text);
    show();
}

static void probe(const char *path) {
    static struct statfs s; // header layout is larger than older FreeBSD's
    char msg[256];
    int fd = sceKernelOpen(path, O_RDONLY, 0);
    if (fd < 0) {
        snprintf(msg, sizeof msg, "%s: cannot open (0x%08X)", path, (unsigned)fd);
        report(msg);
        return;
    }
    memset(&s, 0, sizeof s);
    int rc = fstatfs(fd, &s);
    int err = rc ? *__error() : 0;
    sceKernelClose(fd);
    if (rc != 0) {
        snprintf(msg, sizeof msg, "%s: fstatfs failed, errno %d", path, err);
    } else if (!s.f_bsize || !s.f_blocks || s.f_blocks > UINT64_MAX / s.f_bsize ||
               s.f_bavail < 0 || (uint64_t)s.f_bavail > s.f_blocks) {
        snprintf(msg, sizeof msg, "%s: implausible data, ignored (version 0x%08X)",
                 path, (unsigned)s.f_version);
    } else {
        // f_mntonname is skipped: its offset depends on the kernel's struct version.
        snprintf(msg, sizeof msg, "%s: %llu MiB free of %llu MiB [%.15s %.40s] v%08X",
                 path,
                 (unsigned long long)((uint64_t)s.f_bavail * s.f_bsize >> 20),
                 (unsigned long long)(s.f_blocks * s.f_bsize >> 20),
                 s.f_fstypename, s.f_mntfromname, (unsigned)s.f_version);
    }
    report(msg);
}

int main(void) {
    static const char *const paths[] = {"/app0", "/download0", "/data", "/user", "/"};
    int32_t user = 0;
    int pad = -1;
    if (gfx_init()) {
        // The splash screen must be hidden on every path, or it never
        // disappears and the app looks like a frozen gray screen.
        sceSystemServiceHideSplashScreen();
        sceKernelSleep(3);
        goto done;
    }
    show();
    sceSystemServiceHideSplashScreen();
    for (size_t i = 0; i < sizeof paths / sizeof *paths; i++) probe(paths[i]);
    report("Finished. Take a photo of this screen.");
    sceUserServiceInitialize(NULL);
    if (scePadInit() == 0 && sceUserServiceGetInitialUser(&user) == 0)
        pad = scePadOpen(user, 0, 0, NULL);
    for (;;) {
        OrbisPadData d;
        if (pad >= 0 && scePadReadState(pad, &d) == 0 && (d.buttons & ORBIS_PAD_BUTTON_CIRCLE)) break;
        sceKernelUsleep(16000);
    }
done:
    sceSystemServiceLoadExec("exit", NULL);
    for (;;) sceKernelSleep(1);
}
