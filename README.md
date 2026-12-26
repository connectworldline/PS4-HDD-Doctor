# PS4 HDD Doctor

Read-only storage diagnostics for jailbroken PS4. GPL-3.0-or-later.
**Stage 2:** dashboard with D-pad navigation, four languages, read-only free space from `/user` or `/data` (else "Unavailable"). Not yet tested on a console. Language files are one string per line, chosen over JSON to avoid a parser.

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
| Free space | Open a path read-only and call `fstatfs`. Do not use `statvfs`/`statfs` from v0.5.4 `libc.a` (broken wrappers). Which paths work in the sandbox is untested |
| Health percentage | Will not be shown |

## Storage probe
`bash build.sh probe` builds a separate read-only test app (HDDD00002).
