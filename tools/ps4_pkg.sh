#!/usr/bin/env bash
# Packs a PS4 build's eboot.bin into a fake-signed .pkg a jailbroken PS4
# installs (Debug Settings > Package Installer, or GoldHEN's).
#
#   tools/ps4_pkg.sh <build dir with eboot.bin> <OpenOrbis' PS4Toolchain> [python with Pillow]
#
# The package holds the game's program only: the player's disc image goes in
# /data/GHClassic/PUT_DISC_HERE on the PS4, as it goes beside the game on a PC.
# The program is recompiled from that disc, so a package is for its owner,
# never to share.
set -euo pipefail

BUILD="$(cd "$1" && pwd)"
OO="$2"
PYTHON="${3:-python3}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

TITLE="GH Classic"
TITLE_ID="GHCL00001"
CONTENT_ID="IV0000-${TITLE_ID}_00-GHCLASSIC0000000"
VERSION="1.00"

case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) BIN="$OO/bin/windows"; EXE=".exe" ;;
    Darwin) BIN="$OO/bin/macos"; EXE="" ;;
    *) BIN="$OO/bin/linux"; EXE="" ;;
esac
PKGTOOL="$BIN/PkgTool.Core$EXE"
# PkgTool is built for .NET Core 3.0; any newer runtime runs it.
export DOTNET_ROLL_FORWARD=Major
export OO_PS4_TOOLCHAIN="$OO"

STAGE="$BUILD/pkg"
rm -rf "$STAGE"
mkdir -p "$STAGE/sce_sys/about" "$STAGE/sce_module"
cp "$BUILD/eboot.bin" "$STAGE/"
# OpenOrbis' libc and Fios2 modules, which every homebrew it builds loads.
cp "$OO/samples/hello_world/sce_module/"*.prx "$STAGE/sce_module/"
cp "$OO/samples/hello_world/sce_sys/about/right.sprx" "$STAGE/sce_sys/about/"
# The home screen's icon: 512x512.
"$PYTHON" -c "import sys; from PIL import Image; Image.open(sys.argv[1]).convert('RGB').resize((512, 512), Image.LANCZOS).save(sys.argv[2])" \
    "$ROOT/assets/icon.png" "$STAGE/sce_sys/icon0.png"

cd "$STAGE"
SFO=sce_sys/param.sfo
"$PKGTOOL" sfo_new "$SFO"
"$PKGTOOL" sfo_setentry "$SFO" APP_TYPE --type Integer --maxsize 4 --value 1
"$PKGTOOL" sfo_setentry "$SFO" APP_VER --type Utf8 --maxsize 8 --value "$VERSION"
# 0x2: Cross confirms whatever the console's region (ps4-kit's make-pkg.sh).
"$PKGTOOL" sfo_setentry "$SFO" ATTRIBUTE --type Integer --maxsize 4 --value 2
"$PKGTOOL" sfo_setentry "$SFO" CATEGORY --type Utf8 --maxsize 4 --value gd
"$PKGTOOL" sfo_setentry "$SFO" CONTENT_ID --type Utf8 --maxsize 48 --value "$CONTENT_ID"
"$PKGTOOL" sfo_setentry "$SFO" DOWNLOAD_DATA_SIZE --type Integer --maxsize 4 --value 0
"$PKGTOOL" sfo_setentry "$SFO" SYSTEM_VER --type Integer --maxsize 4 --value 0
"$PKGTOOL" sfo_setentry "$SFO" TITLE --type Utf8 --maxsize 128 --value "$TITLE"
"$PKGTOOL" sfo_setentry "$SFO" TITLE_ID --type Utf8 --maxsize 12 --value "$TITLE_ID"
"$PKGTOOL" sfo_setentry "$SFO" VERSION --type Utf8 --maxsize 8 --value "$VERSION"

FILES="eboot.bin sce_sys/about/right.sprx sce_sys/param.sfo sce_sys/icon0.png $(cd "$STAGE" && ls sce_module/*.prx | tr '\n' ' ')"
"$BIN/create-gp4$EXE" -out pkg.gp4 --content-id="$CONTENT_ID" --files "$FILES"
"$PKGTOOL" pkg_build pkg.gp4 "$BUILD"
echo "made $BUILD/$CONTENT_ID.pkg"
