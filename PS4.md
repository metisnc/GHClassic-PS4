# GH Classic on a jailbroken PS4

Work in progress: the game runs on the PS4 but draws nothing yet and plays
no sound. The log says it runs (`[ps4] 60 frames/s`).

## Building

Needs the PC build's generated code first (`tools/ghc.py build <your disc>`),
then [OpenOrbis' PS4 toolchain](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain)
(v0.5.4, `toolchain-llvm-18`). Any clang with ld.lld builds it, llvm-mingw's
from `build/toolchain` included:

```sh
cmake -S . -B build/ps4 -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=cmake/ps4.toolchain.cmake \
  -DOO_PS4_TOOLCHAIN=<PS4Toolchain> -DGHC_PS4_LLVM=<folder with clang and ld.lld> \
  -DGHC_GENERATED_DIR=build/recomp/output -DGHC_ENABLE_LTO=OFF -DGHC_DEV_TOOLS=OFF
cmake --build build/ps4
tools/ps4_pkg.sh build/ps4 <PS4Toolchain> build/venv/Scripts/python
```

The package is recompiled from your disc: it is for you, never to share.

## Installing and playing

1. Install `IV0000-GHCL00001_00-GHCLASSIC0000000.pkg` with your jailbreak's
   package installer.
2. Put your disc image in `/data/GHClassic/PUT_DISC_HERE/` (FTP).
3. Start GH Classic. Settings, saves, `input.ini` and `GHClassic.log` are in
   `/data/GHClassic`.

## Controllers

- **Guitar Hero PS3 guitars** through their USB dongle (`12ba:0100`): the PS4
  turns the dongle away itself, so the game reads it off USB (libSceUsbd)
  and hands it on as the PS3 guitar the PC build already knows. Tilt is
  learnt from the first moments the guitar is held. Another guitar's bytes go
  in `/data/GHClassic/guitar.ini`, the same keys as
  [Clone Hero PS4's GH PS3 fork](https://github.com/metisnc/Clone-Hero-PS4-GHPS3),
  where the guitar's report was first read:
  `device=12ba:0100`, `green=0:02` ... `orange=0:10`, `select=1:01`,
  `start=1:02`, `ps=1:10`, `hat_byte=2`, `whammy_byte=5`, `tilt_byte=19`,
  `tilt_rest=470`, `tilt_threshold=80`, `tilt_direction=-1`.
- **DualShock 4** through scePad, in GH2's joypad layout: frets L2 L1 R1 R2
  Cross, star power on the touchpad's click.
