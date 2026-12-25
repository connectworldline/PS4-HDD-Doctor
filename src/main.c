// SPDX-License-Identifier: GPL-3.0-or-later
// Stage 1: prove that the package installs, starts and exits cleanly.
#include <stdio.h>
#include <string.h>
#include <orbis/libkernel.h>
#include <orbis/SystemService.h>

static void notify(const char *text) {
    OrbisNotificationRequest req;
    memset(&req, 0, sizeof req);
    req.type = NotificationRequest;
    req.targetId = -1;
    snprintf(req.message, sizeof req.message, "%s", text);
    sceKernelSendNotificationRequest(0, &req, sizeof req, 0);
}

int main(void) {
    sceSystemServiceHideSplashScreen();
    notify("PS4 HDD Doctor 0.1: foundation build. No disk data is read yet.");
    sceKernelSleep(5);
    sceSystemServiceLoadExec("exit", NULL);
    for (;;) sceKernelSleep(1); // wait for the system to close the app
}
