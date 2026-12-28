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
       OK, FAIL, LOW, NOTE, REFRESH, LANG, CHANGE, QUIT, AUTO, USED, NSTR };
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
    gfx_card(580, y, 1260, 100, 18, 0x1C2330);
    gfx_text(620, y + 63, 34, 0x8B949E, text[label]);
    gfx_text(1240, y + 63, 36, 0xF0F6FC, value);
}

static void size_text(char *out, size_t n, uint64_t mib) {
    if (!info.ok) snprintf(out, n, "%s", text[NA]);
    else snprintf(out, n, "%llu.%llu GiB", (unsigned long long)(mib / 1024),
                  (unsigned long long)(mib % 1024 * 10 / 1024));
}

static void stat_card(int x, int label, uint64_t mib, uint32_t color) {
    char v[64];
    size_text(v, sizeof v, mib);
    gfx_card(x, 300, 400, 200, 24, 0x1C2330);
    gfx_card(x + 32, 332, 56, 8, 4, color);
    gfx_text(x + 32, 390, 30, 0x8B949E, text[label]);
    gfx_text(x + 32, 462, info.ok ? 54 : 40, 0xF0F6FC, v);
}

static void draw(int sel, int choice) {
    uint64_t used = info.ok ? info.total_mib - info.free_mib : 0;
    for (int y = 0; y < 1080; y += 8)
        gfx_rect(0, y, 1920, 8, 0x0B0F17 + (uint32_t)(y / 90) * 0x000102);
    gfx_card(80, 56, 72, 72, 20, 0x2F81F7);
    gfx_rect(106, 74, 20, 36, 0xFFFFFF);
    gfx_rect(98, 82, 36, 20, 0xFFFFFF);
    gfx_text(176, 108, 46, 0xF0F6FC, "PS4 HDD Doctor");
    gfx_card(80, 180, 440, 780, 28, 0x141A24);
    for (int i = DASH; i <= EXIT; i++) {
        int y = 210 + i * 96;
        if (i == sel) gfx_card(100, y, 400, 76, 18, 0x2F81F7);
        gfx_card(128, y + 30, 16, 16, 8, i == sel ? 0xFFFFFF : 0x485468);
        gfx_text(170, y + 50, 34, i == sel ? 0xFFFFFF : 0xAAB4C3, text[i]);
    }
    gfx_text(580, 250, 52, 0xF0F6FC, text[sel]);
    if (sel == DASH || sel == STOR) {
        stat_card(580, FREE, info.free_mib, 0x3FB950);
        stat_card(1010, USED, used, 0x2F81F7);
        stat_card(1440, TOTAL, info.total_mib, 0x8B949E);
        gfx_card(580, 540, 1260, 36, 18, 0x273043);
        if (info.ok) {
            int w = (int)(1260 * used / info.total_mib);
            if (w >= 36) gfx_card(580, 540, w, 36, 18,
                                  info.free_mib < info.total_mib / 10 ? 0xF0B429 : 0x2F81F7);
            gfx_text(580, 630, 28, 0x8B949E, text[NOTE]);
        }
    }
    if (sel == DASH) {
        row(680, HEALTH, text[NA]);
        if (info.ok && info.free_mib < info.total_mib / 10)
            gfx_text(580, 850, 32, 0xF0B429, text[LOW]);
    } else if (sel == STOR) {
        row(680, SRC, info.ok ? info.path : text[NA]);
    } else if (sel == DIAG) {
        char st[200];
        if (info.ok) snprintf(st, sizeof st, "%s", text[OK]);
        else snprintf(st, sizeof st, "%s (0x%08X)", text[FAIL], (unsigned)info.code);
        row(300, STATUS, st);
        row(420, SMART, text[NA]);
        row(540, TEMP, text[NA]);
    } else if (sel == SETT) {
        static const char *const names[] = {"English", "Русский", "Polski", "Українська"};
        row(300, LANG, choice < 0 ? text[AUTO] : names[choice]);
    } else {
        gfx_text(580, 340, 36, 0xAAB4C3, text[QUIT]);
    }
    if (sel == STOR || sel == DIAG) gfx_text(580, 930, 30, 0x58A6FF, text[REFRESH]);
    if (sel == SETT) gfx_text(580, 930, 30, 0x58A6FF, text[CHANGE]);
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
