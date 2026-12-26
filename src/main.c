// SPDX-License-Identifier: GPL-3.0-or-later
#include <stdio.h>
#include <string.h>
#include <orbis/libkernel.h>
#include <orbis/Pad.h>
#include <orbis/SystemService.h>
#include <orbis/UserService.h>
#include "storage/storage.h"
#include "ui/gfx.h"

enum { DASH, STOR, DIAG, SETT, EXIT, FREE, TOTAL, NA, SRC, HEALTH, SMART, TEMP, STATUS,
       OK, FAIL, LOW, NOTE, REFRESH, LANG, CHANGE, QUIT, AUTO, NSTR };
static const char *const codes[] = {"en", "ru", "pl", "uk"};
static char text[NSTR][160];
static storage_info info;

static void notify(const char *m) {
    OrbisNotificationRequest r;
    memset(&r, 0, sizeof r);
    r.type = NotificationRequest;
    r.targetId = -1;
    snprintf(r.message, sizeof r.message, "%s", m);
    sceKernelSendNotificationRequest(0, &r, sizeof r, 0);
}

static void quit(void) {
    if (sceSystemServiceLoadExec("exit", NULL) < 0) notify("Close the app with the PS button.");
    for (;;) sceKernelSleep(1);
}

static int load_lang(int l) {
    char path[64];
    snprintf(path, sizeof path, "/app0/assets/misc/%s.txt", codes[l]);
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    int n = 0;
    while (n < NSTR && fgets(text[n], sizeof text[n], f)) {
        text[n][strcspn(text[n], "\r\n")] = 0;
        n++;
    }
    fclose(f);
    return n == NSTR ? 0 : -1;
}

static int system_lang(void) { // the SDK has no Ukrainian code: choose it in Settings
    int32_t v = 0;
    if (sceSystemServiceParamGetInt(ORBIS_SYSTEM_SERVICE_PARAM_ID_LANG, &v) < 0) return 0;
    return v == ORBIS_SYSTEM_PARAM_LANG_RUSSIAN ? 1 : v == ORBIS_SYSTEM_PARAM_LANG_POLISH ? 2 : 0;
}

static void row(int y, int label, const char *value) {
    gfx_text(560, y, 0x8B949E, text[label]);
    gfx_text(1100, y, 0xE6EDF3, value);
}

static void draw(int sel, int choice) {
    char free_s[64], total_s[64];
    snprintf(free_s, sizeof free_s, "%s", text[NA]);
    snprintf(total_s, sizeof total_s, "%s", text[NA]);
    if (info.ok) {
        snprintf(free_s, sizeof free_s, "%llu MiB", (unsigned long long)info.free_mib);
        snprintf(total_s, sizeof total_s, "%llu MiB", (unsigned long long)info.total_mib);
    }
    gfx_rect(0, 0, 1920, 1080, 0x0D1117);
    gfx_rect(80, 160, 400, 760, 0x161B22);
    gfx_text(80, 100, 0x58A6FF, "PS4 HDD Doctor");
    for (int i = DASH; i <= EXIT; i++) {
        if (i == sel) gfx_rect(96, 190 + i * 90, 368, 68, 0x1F6FEB);
        gfx_text(120, 236 + i * 90, 0xE6EDF3, text[i]);
    }
    gfx_text(560, 220, 0xE6EDF3, text[sel]);
    if (sel == DASH || sel == STOR) {
        row(320, FREE, free_s);
        row(390, TOTAL, total_s);
        if (info.ok) gfx_text(560, 560, 0x8B949E, text[NOTE]);
    }
    if (sel == DASH) {
        row(460, HEALTH, text[NA]);
        if (info.ok && info.free_mib < info.total_mib / 10) gfx_text(560, 640, 0xF0B429, text[LOW]);
    } else if (sel == STOR) {
        row(460, SRC, info.ok ? info.path : text[NA]);
        gfx_text(560, 800, 0x58A6FF, text[REFRESH]);
    } else if (sel == DIAG) {
        char st[200];
        if (info.ok) snprintf(st, sizeof st, "%s", text[OK]);
        else snprintf(st, sizeof st, "%s (0x%08X)", text[FAIL], (unsigned)info.code);
        row(320, STATUS, st);
        row(390, SMART, text[NA]);
        row(460, TEMP, text[NA]);
        gfx_text(560, 800, 0x58A6FF, text[REFRESH]);
    } else if (sel == SETT) {
        static const char *const names[] = {"English", "Русский", "Polski", "Українська"};
        row(320, LANG, choice < 0 ? text[AUTO] : names[choice]);
        gfx_text(560, 800, 0x58A6FF, text[CHANGE]);
    } else {
        gfx_text(560, 320, 0xE6EDF3, text[QUIT]);
    }
    gfx_present();
}

int main(void) {
    int32_t user = 0;
    int sel = DASH, choice = -1, dirty = 1; // the language choice is not saved: no writes
    uint32_t old = 0;
    if ((load_lang(system_lang()) && load_lang(0)) || gfx_init()) {
        sceSystemServiceHideSplashScreen();
        notify("PS4 HDD Doctor: could not load the interface.");
        sceKernelSleep(5);
        quit();
    }
    sceUserServiceInitialize(NULL);
    int pad = -1;
    if (scePadInit() == 0 && sceUserServiceGetInitialUser(&user) == 0)
        pad = scePadOpen(user, 0, 0, NULL);
    if (pad < 0) {
        sceSystemServiceHideSplashScreen();
        notify("PS4 HDD Doctor: controller unavailable.");
        sceKernelSleep(5);
        quit();
    }
    storage_read(&info);
    draw(sel, choice);
    sceSystemServiceHideSplashScreen();
    dirty = 0;
    for (;;) {
        OrbisPadData d;
        if (scePadReadState(pad, &d) == 0 && d.connected) {
            uint32_t hit = d.buttons & ~old;
            old = d.buttons;
            if (hit & ORBIS_PAD_BUTTON_UP) { sel = (sel + EXIT) % (EXIT + 1); dirty = 1; }
            if (hit & ORBIS_PAD_BUTTON_DOWN) { sel = (sel + 1) % (EXIT + 1); dirty = 1; }
            if (hit & ORBIS_PAD_BUTTON_CROSS) {
                if (sel == EXIT) quit();
                if (sel == STOR || sel == DIAG) storage_read(&info);
                if (sel == SETT) {
                    choice = choice == 3 ? -1 : choice + 1;
                    int l = choice < 0 ? system_lang() : choice;
                    if (load_lang(l)) load_lang(0);
                }
                dirty = 1;
            }
        }
        if (dirty) { draw(sel, choice); dirty = 0; }
        sceKernelUsleep(16000);
    }
}
