# PS4 HDD Doctor

Read-only storage diagnostics for jailbroken PS4. GPL-3.0-or-later.
**Stage 1:** shows a notification, waits 5 s, exits. Not yet tested on a console.

## Build
Push to GitHub and download the `ps4-hdd-doctor` artifact. Locally (Linux/WSL):
set `OO_PS4_TOOLCHAIN` to OpenOrbis v0.5.4 and run `./build.sh`
(needs clang, ld.lld and OpenSSL 1.1 for PkgTool.Core).

## Architecture
`ui/` -> `storage/` (read-only, each value tagged measured / estimated / unavailable)
-> `ai/` (filtered report only, shown to the user before sending). Folders are added
when they have code. A single `build.sh` replaces CMake while the build is this small.

## Storage limits (from the v0.5.4 SDK; not yet confirmed on hardware)
| Item | Status |
|---|---|
| SMART, disk model | No SDK interface found: treat as unavailable |
| Disk temperature | Unavailable. `sceKernelGetCpuTemperature` is the CPU |
| Free space | `statfs` is declared in headers but not exported by `libkernel`. `AppContent` needs testing |
| Health percentage | Will not be shown |
