# GH Classic on a jailbroken PS4

Work in progress. GH2 runs on the PS4 with its picture, drawn on the PS4's
GPU through the PC build's Vulkan renderer, and its sound. The PS3 Guitar
Hero guitar and the DualShock 4 play. Tested on a PS4 Pro, firmware 13.52,
GoldHEN.

## How it draws

The PC build's VulkanFrontend and SceneRenderer, on Mesa's RADV Vulkan
driver ported to the PS4's GPU by iHaiDeeZ (the static libraries of
[SMW](https://github.com/iHaiDeeZ/SMW)'s PS4 SDK, from
[Crema](https://github.com/iHaiDeeZ/Crema)), presented on VideoOut by
[ps4-kit](https://github.com/iHaiDeeZ/ps4-kit). SDL 3.4.18 has the PS4 patch
of the [Wind Waker HD PS4 port](https://github.com/Nabiscan58/WWHD-Recomp-PS4-Port).

OpenOrbis 0.5.4's libc has its wide-character functions at the PS4 SDK's
2-byte `wchar_t`, while libc++ calls them at its own 4 bytes, for any 4-byte
integer too (`std::find` over `uint32_t` is `wmemchr`). That broke RADV's
shader compiler, and every shader with a branch drew white: the game brings
its own 4-byte versions (`src/host/ps4_platform.cpp`).

## Building

Needs the PC build's generated code and compiled shaders first
(`tools/ghc.py build <your disc>`), then:

- [OpenOrbis' PS4 toolchain](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain) v0.5.4
- SMW's PS4 SDK (`sdk-1`: libc++ 21, the libc overlay, RADV's static libraries)
- [ps4-kit](https://github.com/iHaiDeeZ/ps4-kit)
- any clang with ld.lld, llvm-mingw's from `build/toolchain` included

```sh
cmake -S . -B build/ps4 -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=cmake/ps4.toolchain.cmake \
  -DOPENORBIS=<PS4Toolchain> -DGHC_PS4_SDK=<smw-ps4-sdk> -DGHC_PS4_KIT=<ps4-kit> \
  -DGHC_PS4_LLVM=<folder with clang and ld.lld> \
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

After installing a build with a different driver, delete
`/data/GHClassic/pipelines.bin`: the compiled pipelines kept there are the
old driver's.

## Controllers

- **Guitar Hero PS3 guitars** through their USB dongle (`12ba:0100`): the PS4
  turns the dongle away itself, so the game reads it off USB (libSceUsbd)
  and hands it on as the PS3 guitar the PC build already knows. Another
  guitar's bytes go in `/data/GHClassic/guitar.ini`, the same keys as
  [Clone Hero PS4's GH PS3 fork](https://github.com/metisnc/Clone-Hero-PS4-GHPS3),
  where the guitar's report was first read:
  `device=12ba:0100`, `green=0:02` ... `orange=0:10`, `select=1:01`,
  `start=1:02`, `ps=1:10`, `hat_byte=2`, `whammy_byte=5`, `tilt_byte=19`,
  `tilt_rest=470`, `tilt_threshold=80`, `tilt_direction=-1`.
- **DualShock 4** through SDL's PS4 joystick driver, in GH2's joypad layout.

## The driver's debug options

`/data/GHClassic/env.txt`, when there is one, sets its `KEY=VALUE` lines
before Vulkan starts, so the driver's options change over FTP without a new
package (`#` comments a line out):

- `RADV_DEBUG=...`, `ACO_DEBUG=...`: Mesa's own.
- `GHC_STDERR=/data/GHClassic/stderr.log`: the driver's messages, and
  `RADV_DEBUG=shaders`' dumps, into that file.
