// SPDX-License-Identifier: GPL-3.0-or-later
// HDDD00004: does loading an internal system module change fstatfs's errno?
// Read-only. No writes, no privilege change, no sandbox escape, no authinfo.
//
// Five independent runs, chosen with the D-pad, so each test is isolated:
//   0: no extra module (control)
//   1: ORBIS_SYSMODULE_INTERNAL_SYSCORE only
//   2: ORBIS_SYSMODULE_INTERNAL_SYSTEM_SERVICE only
//   3: ORBIS_SYSMODULE_INTERNAL_USER_SERVICE only
//   4: all three together (run only if 1-3 suggest it; still gated by the pad)
// The module loaded by a run is unloaded again before the result is kept,
// so one run cannot leave state that colors the next.
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/statfs.h>
#include <orbis/libkernel.h>
#include <orbis/Pad.h>
#include <orbis/SystemService.h>
#include <orbis/Sysmodule.h>
#include <orbis/UserService.h>
#include "../../src/ui/gfx.h"

int *__error(void);

typedef struct { enum OrbisSysModuleInternal id; const char *name; } mod_t;
static const mod_t MODS[3] = {
    {ORBIS_SYSMODULE_INTERNAL_SYSCORE, "SYSCORE"},
    {ORBIS_SYSMODULE_INTERNAL_SYSTEM_SERVICE, "SYSTEM_SERVICE"},
    {ORBIS_SYSMODULE_INTERNAL_USER_SERVICE, "USER_SERVICE"},
};

#define NRUNS 5
static char lines[NRUNS][4][200]; // 4 report lines per run: load, /data, /user, unload
static int nlines[NRUNS];
static int done[NRUNS];
static const char *const RUN_NAME[NRUNS] = {
    "0: control (no module)", "1: SYSCORE", "2: SYSTEM_SERVICE", "3: USER_SERVICE",
    "4: all three together",
};

static void add(int run, const char *fmt, ...) {
    if (nlines[run] >= 4) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(lines[run][nlines[run]++], 200, fmt, ap);
    va_end(ap);
}

static void probe_path(int run, const char *path) {
    static struct statfs s;
    int fd = sceKernelOpen(path, O_RDONLY, 0);
    if (fd < 0) {
        add(run, "%s: open failed (0x%08X)", path, (unsigned)fd);
        return;
    }
    memset(&s, 0, sizeof s);
    int rc = fstatfs(fd, &s);
    int err = rc ? *__error() : 0;
    sceKernelClose(fd); // always close what we opened, pass or fail
    if (rc != 0) {
        add(run, "%s: fstatfs failed, errno %d", path, err);
    } else if (!s.f_bsize || !s.f_blocks || s.f_blocks > UINT64_MAX / s.f_bsize ||
               (s.f_bavail >= 0 && (uint64_t)s.f_bavail > s.f_blocks)) {
        // Negative f_bavail just means only the reserve is left, which is valid;
        // anything else out of range is treated as unusable, as in src/storage/storage.c.
        add(run, "%s: implausible data, ignored", path);
    } else {
        uint64_t avail = s.f_bavail < 0 ? 0 : (uint64_t)s.f_bavail;
        add(run, "%s: OK, %llu/%llu MiB free/total", path,
            (unsigned long long)(avail * s.f_bsize >> 20),
            (unsigned long long)(s.f_blocks * s.f_bsize >> 20));
    }
}

static void run_test(int run) {
    nlines[run] = 0;
    uint32_t loaded[3] = {0, 0, 0};
    int to_load[3], n = 0;
    if (run == 1) to_load[n++] = 0;
    else if (run == 2) to_load[n++] = 1;
    else if (run == 3) to_load[n++] = 2;
    else if (run == 4) { to_load[0] = 0; to_load[1] = 1; to_load[2] = 2; n = 3; }

    for (int i = 0; i < n; i++) {
        uint32_t rc = sceSysmoduleLoadModuleInternal(MODS[to_load[i]].id);
        loaded[i] = rc;
        add(run, "load %s: 0x%08X", MODS[to_load[i]].name, rc);
    }
    if (n == 0) add(run, "(no module requested)");

    probe_path(run, "/data");
    probe_path(run, "/user");

    for (int i = n - 1; i >= 0; i--) {
        if (loaded[i] != 0) continue; // only unload what actually loaded
        int32_t rc = sceSysmoduleUnloadModuleInternal(MODS[to_load[i]].id);
        add(run, "unload %s: 0x%08X", MODS[to_load[i]].name, (unsigned)rc);
    }
    done[run] = 1;
}

static void show(int sel) {
    gfx_rect(0, 0, 1920, 1080, 0x0D1117);
    gfx_text(80, 100, 44, 0x58A6FF, "Module Probe (HDDD00004)");
    for (int i = 0; i < NRUNS; i++) {
        uint32_t c = i == sel ? 0x2F81F7 : done[i] ? 0x3FB950 : 0x8B949E;
        gfx_text(80, 170 + i * 34, 26, c, RUN_NAME[i]);
    }
    int y = 380;
    gfx_text(80, y - 40, 30, 0xF0F6FC, RUN_NAME[sel]);
    if (!done[sel]) {
        gfx_text(80, y, 26, 0x8B949E, "Cross: run this test. Up/Down: choose. Circle: exit.");
    } else {
        for (int i = 0; i < nlines[sel]; i++) gfx_text(80, y + i * 60, 28, 0xE6EDF3, lines[sel][i]);
        gfx_text(80, y + 4 * 60 + 20, 26, 0x58A6FF, "Cross: run again. Up/Down: choose. Circle: exit.");
    }
    gfx_present();
}

int main(void) {
    int32_t user = 0;
    int sel = 0, pad = -1;
    uint32_t old = 0;
    if (gfx_init()) {
        sceSystemServiceHideSplashScreen();
        sceKernelSleep(3);
        goto quit;
    }
    show(sel);
    sceSystemServiceHideSplashScreen();
    sceUserServiceInitialize(NULL);
    if (scePadInit() == 0 && sceUserServiceGetInitialUser(&user) == 0)
        pad = scePadOpen(user, 0, 0, NULL);
    for (;;) {
        OrbisPadData d;
        int dirty = 0;
        if (pad >= 0 && scePadReadState(pad, &d) == 0 && d.connected) {
            uint32_t hit = d.buttons & ~old;
            old = d.buttons;
            if (hit & ORBIS_PAD_BUTTON_UP) { sel = (sel + NRUNS - 1) % NRUNS; dirty = 1; }
            if (hit & ORBIS_PAD_BUTTON_DOWN) { sel = (sel + 1) % NRUNS; dirty = 1; }
            if (hit & ORBIS_PAD_BUTTON_CROSS) { run_test(sel); dirty = 1; }
            if (hit & ORBIS_PAD_BUTTON_CIRCLE) break;
        }
        if (dirty) show(sel);
        sceKernelUsleep(16000);
    }
quit:
    sceSystemServiceLoadExec("exit", NULL);
    for (;;) sceKernelSleep(1);
}
