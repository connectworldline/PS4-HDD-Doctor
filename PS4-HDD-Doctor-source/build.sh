#!/usr/bin/env bash
# Needs: OO_PS4_TOOLCHAIN (v0.5.4), clang, ld.lld
set -euo pipefail
T="${OO_PS4_TOOLCHAIN:?set OO_PS4_TOOLCHAIN}"; B="$T/bin/linux"; S="$T/samples/hello_world"
ID=IV0000-HDDD00001_00-PS4HDDDOCTOR0000
export DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1
ROOT="$(cd "$(dirname "$0")" && pwd)"
rm -rf "$ROOT/out"; mkdir -p "$ROOT/out/sce_sys/about" "$ROOT/out/sce_module"; cd "$ROOT/out"
# Runtime modules and icon come from the toolchain and are not committed.
cp "$S/sce_module/"*.prx sce_module/
cp "$S/sce_sys/about/right.sprx" sce_sys/about/
cp "$S/sce_sys/icon0.png" sce_sys/
clang --target=x86_64-pc-freebsd12-elf -std=c11 -Wall -Wextra -O2 -fPIC -funwind-tables \
  -isysroot "$T" -isystem "$T/include" -c "$ROOT/src/main.c" -o main.o
ld.lld -m elf_x86_64 -pie --script "$T/link.x" --eh-frame-hdr -L"$T/lib" \
  main.o "$T/lib/crt1.o" -lc -lkernel -lSceSystemService -o app.elf
"$B/create-fself" -in=app.elf -out=app.oelf --eboot eboot.bin --paid 0x3800000000000011
P="$B/PkgTool.Core"; F=sce_sys/param.sfo
"$P" sfo_new $F
set_int() { "$P" sfo_setentry $F "$1" --type Integer --maxsize 4 --value "$2"; }
set_str() { "$P" sfo_setentry $F "$1" --type Utf8 --maxsize "$2" --value "$3"; }
set_int APP_TYPE 1; set_int ATTRIBUTE 0; set_int DOWNLOAD_DATA_SIZE 0; set_int SYSTEM_VER 0
set_str APP_VER 8 01.00; set_str VERSION 8 01.00; set_str CATEGORY 4 gd
set_str CONTENT_ID 48 $ID; set_str TITLE_ID 12 HDDD00001; set_str TITLE 128 "PS4 HDD Doctor"
"$B/create-gp4" -out pkg.gp4 --content-id=$ID --files \
  "eboot.bin sce_sys/about/right.sprx sce_sys/param.sfo sce_sys/icon0.png $(echo sce_module/*.prx)"
"$P" pkg_build pkg.gp4 .
test -s $ID.pkg
sha256sum eboot.bin app.elf $ID.pkg
