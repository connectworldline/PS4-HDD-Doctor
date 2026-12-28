#!/usr/bin/env bash
# Needs: OO_PS4_TOOLCHAIN (v0.5.4), clang, ld.lld
set -euo pipefail
T="${OO_PS4_TOOLCHAIN:?set OO_PS4_TOOLCHAIN}"; B="$T/bin/linux"; S="$T/samples/hello_world"
if [ "${1:-app}" = probe ]; then
  SRC="tests/storage_probe/main.c src/ui/gfx.c"; OUT=out-probe; TID=HDDD00002; NAME="HDD Doctor Probe"; LABEL=PS4HDDPROBE00000
elif [ "${1:-app}" = modprobe ]; then
  SRC="tests/module_probe/main.c src/ui/gfx.c"; OUT=out-modprobe; TID=HDDD00004; NAME="HDD Doctor Module Probe"; LABEL=PS4HDDMODPROBE00
else
  SRC="src/main.c src/storage/storage.c src/ui/gfx.c"; OUT=out; TID=HDDD00001; NAME="PS4 HDD Doctor"; LABEL=PS4HDDDOCTOR0000
fi
ID=IV0000-${TID}_00-$LABEL
export DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1
ROOT="$(cd "$(dirname "$0")" && pwd)"
rm -rf "$ROOT/$OUT"; mkdir -p "$ROOT/$OUT/sce_sys/about" "$ROOT/$OUT/sce_module"; cd "$ROOT/$OUT"
# Runtime modules and icon come from the toolchain and are not committed.
cp "$S/sce_module/"*.prx sce_module/
cp "$S/sce_sys/about/right.sprx" sce_sys/about/
cp "$S/sce_sys/icon0.png" sce_sys/
OBJS=(); LIBS=(-lc -lkernel -lSceSystemService); EXTRA=""
  LIBS+=(-lSceVideoOut -lScePad -lSceUserService -lSceSysmodule -lSceFreeType)
  mkdir -p assets/fonts assets/misc
  cp "${FONT:-/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf}" assets/fonts/font.ttf
  cp /usr/share/doc/fonts-dejavu-core/copyright assets/misc/font-license.txt
  cp "$ROOT/languages/"*.txt assets/misc/
  for f in assets/misc/??.txt; do test "$(wc -l < $f)" = 23; done
  EXTRA="assets/fonts/font.ttf assets/misc/font-license.txt $(echo assets/misc/??.txt)"
for f in $SRC; do
  o=$(basename "${f%.c}").o; OBJS+=("$o")
  clang --target=x86_64-pc-freebsd12-elf -std=c11 -Wall -Wextra -O2 -fPIC -funwind-tables \
    -isysroot "$T" -isystem "$T/include" -isystem "$T/include/freetype2" -c "$ROOT/$f" -o "$o"
done
ld.lld -m elf_x86_64 -pie --script "$T/link.x" --eh-frame-hdr -L"$T/lib" \
  "${OBJS[@]}" "$T/lib/crt1.o" "${LIBS[@]}" -o app.elf
"$B/create-fself" -in=app.elf -out=app.oelf --eboot eboot.bin --paid 0x3800000000000011
P="$B/PkgTool.Core"; F=sce_sys/param.sfo
"$P" sfo_new $F
set_int() { "$P" sfo_setentry $F "$1" --type Integer --maxsize 4 --value "$2"; }
set_str() { "$P" sfo_setentry $F "$1" --type Utf8 --maxsize "$2" --value "$3"; }
set_int APP_TYPE 1; set_int ATTRIBUTE 0; set_int DOWNLOAD_DATA_SIZE 0; set_int SYSTEM_VER 0
set_str APP_VER 8 01.00; set_str VERSION 8 01.00; set_str CATEGORY 4 gd
set_str CONTENT_ID 48 $ID; set_str TITLE_ID 12 $TID; set_str TITLE 128 "$NAME"
"$B/create-gp4" -out pkg.gp4 --content-id=$ID --files \
  "eboot.bin sce_sys/about/right.sprx sce_sys/param.sfo sce_sys/icon0.png $(echo sce_module/*.prx) $EXTRA"
"$P" pkg_build pkg.gp4 .
test -s $ID.pkg
sha256sum eboot.bin app.elf $ID.pkg
