# GH Classic on PS4

[Français](#français) · [English](#english)

Adding discs and songs, controls and settings: [README.md](README.md). / Ajouter des disques et des chansons, commandes et réglages : [README.md](README.md).

---

## Français

Portage de GH Classic (Guitar Hero II PS2 recompilé) sur PS4 jailbreakée. Le jeu
tourne à **60 images par seconde**, avec le rendu Vulkan de la version PC sur le GPU
de la PS4, le son, les sauvegardes, la **guitare Guitar Hero PS3** (dongle USB) et
la manette DualShock 4.

Testé sur PS4 Pro, firmware 13.52, GoldHEN, avec Guitar Hero II (USA).

Le paquet ne contient **aucun fichier du jeu** : comme la version PC de GH Classic,
c'est le programme seul. Le jeu lit tout le reste dans **ton** image disque, posée
sur la PS4.

### Installation

Il faut une PS4 jailbreakée avec GoldHEN, et ton image disque de Guitar Hero II PS2
(USA SLUS-21447 ou Europe SLES-54442) en `.iso`, `.chd` ou `.bin`.

1. Télécharge `GHClassic-PS4-*.pkg` dans la [dernière release](https://github.com/metisnc/GHClassic-PS4/releases/latest).
2. Active le serveur FTP de GoldHEN, envoie le `.pkg` sur la console (par exemple
   dans `/data/pkg/`) et installe-le avec l'installateur de paquets de GoldHEN.
3. Envoie ton image disque dans `/data/GHClassic/PUT_DISC_HERE/` (crée les dossiers
   s'ils n'existent pas, ou lance une fois le jeu pour qu'il les crée).
4. Lance **GH Classic** depuis l'écran d'accueil.

Réglages, sauvegardes, `input.ini` et le journal `GHClassic.log` sont dans
`/data/GHClassic`.

### Compiler soi-même

Pour construire le paquet à partir des sources : un PC sous Windows (procédure
testée avec Git Bash ; Linux et macOS devraient marcher sans avoir été testés),
Git, Python 3.11+ et le runtime .NET (pour l'outil de paquet d'OpenOrbis).

#### 1. Construire la version PC

Elle prépare le code recompilé, les shaders et le compilateur dont la version PS4 se
sert.

```sh
git clone --recurse-submodules https://github.com/metisnc/GHClassic-PS4.git
cd GHClassic-PS4
scripts/play.cmd "C:/chemin/vers/Guitar Hero II (USA).iso"   # scripts/play.sh hors Windows
```

Le jeu se lance sur le PC à la fin : il peut être refermé. Sous Windows, place le
dépôt près de la racine du disque (par exemple `C:\GHC`) : certains chemins sont
longs.

#### 2. Télécharger les outils PS4

| Outil | Où | Quoi |
| --- | --- | --- |
| OpenOrbis PS4 Toolchain **v0.5.4** | [releases](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/releases/tag/v0.5.4) | `toolchain-llvm-18.tar.gz`, à extraire |
| SDK PS4 de SMW (iHaiDeeZ) | [sdk-1](https://github.com/iHaiDeeZ/SMW/releases/tag/sdk-1) | `SMW-PS4-SDK-1.tar.xz` : libc++ 21 et le pilote Vulkan RADV pour le GPU de la PS4 |
| ps4-kit (iHaiDeeZ) | [dépôt](https://github.com/iHaiDeeZ/ps4-kit) | `git clone`, testé au commit `c5a430f` |

#### 3. Compiler la version PS4

```sh
tools/ps4_build.sh <OpenOrbis>/PS4Toolchain <dossier du SDK> <ps4-kit>
```

Le paquet sort dans `build/ps4/IV0000-GHCL00001_00-GHCLASSIC0000000.pkg`. La
première compilation est longue (le code recompilé est volumineux). Il s'installe
ensuite comme celui de la release.

### Manettes

- **Guitare Guitar Hero PS3**, par son dongle USB (`12ba:0100`) : la PS4 refuse ce
  dongle, le jeu le lit donc directement en USB et le présente comme la guitare PS3
  que la version PC connaît déjà. Pour une autre guitare, ses octets se règlent dans
  `/data/GHClassic/guitar.ini`, avec les mêmes clés que
  [le fork Clone Hero PS4](https://github.com/metisnc/Clone-Hero-PS4-GHPS3).
- **DualShock 4**, avec la disposition manette de GH2.

### En cas de souci

- **Image figée ou fausse après une mise à jour du pilote** : supprime
  `/data/GHClassic/pipelines.bin` (les shaders déjà compilés y sont gardés).
- **Plantage au lancement (CE-34878-0)** : récupère par FTP `/data/GHClassic/GHClassic.log`,
  `/data/GHClassic/boot.log` et `/data/ps4-kit/crash.log`.
- **Options de diagnostic sans recompiler** : un fichier `/data/GHClassic/env.txt`
  avec des lignes `CLÉ=valeur` est lu au démarrage :
  - `GHC_PROFILE=1` : profileur, dans `/data/GHClassic/profile.log` ;
  - `GHC_ARGS=--timing` : arguments de ligne de commande (ici, mesures du rendu) ;
  - `RADV_DEBUG=...`, `ACO_DEBUG=...` : options du pilote Vulkan ;
  - `GHC_STDERR=/data/GHClassic/stderr.log` : messages du pilote dans un fichier.
- `settings.ini` : `perf_overlay = graph` affiche les temps d'image, `frame_log = true`
  écrit `frametimes.csv` (une ligne par image).

---

## English

GH Classic (the Guitar Hero II PS2 recompilation) on a jailbroken PS4. It runs at
**60 frames per second**, with the PC build's Vulkan renderer on the PS4's GPU,
sound, saves, the **Guitar Hero PS3 guitar** (USB dongle) and the DualShock 4.

Tested on a PS4 Pro, firmware 13.52, GoldHEN, with Guitar Hero II (USA).

The package holds **no game files**: like GH Classic's PC version, it is the
program alone. The game reads everything else from **your** disc image, put on the
PS4.

### Installing

You need a jailbroken PS4 with GoldHEN, and your Guitar Hero II PS2 disc image (USA
SLUS-21447 or Europe SLES-54442) as `.iso`, `.chd` or `.bin`.

1. Download `GHClassic-PS4-*.pkg` from the [latest release](https://github.com/metisnc/GHClassic-PS4/releases/latest).
2. Turn on GoldHEN's FTP server, send the `.pkg` to the console (`/data/pkg/`, say)
   and install it with GoldHEN's package installer.
3. Send your disc image to `/data/GHClassic/PUT_DISC_HERE/` (make the folders if
   they are not there, or start the game once to make them).
4. Start **GH Classic** from the home screen.

Settings, saves, `input.ini` and the `GHClassic.log` log are in `/data/GHClassic`.

### Building it yourself

To build the package from source: a Windows PC (the procedure is tested with Git
Bash; Linux and macOS should work but are untested), Git, Python 3.11+ and the .NET
runtime (for OpenOrbis' package tool).

#### 1. Build the PC version

It makes the recompiled code, the shaders and the compiler the PS4 build uses.

```sh
git clone --recurse-submodules https://github.com/metisnc/GHClassic-PS4.git
cd GHClassic-PS4
scripts/play.cmd "C:/path/to/Guitar Hero II (USA).iso"   # scripts/play.sh off Windows
```

The game starts on the PC at the end: you can close it. On Windows, keep the
repository close to the drive's root (`C:\GHC`, say): some paths are long.

#### 2. Get the PS4 tools

| Tool | Where | What |
| --- | --- | --- |
| OpenOrbis PS4 Toolchain **v0.5.4** | [releases](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/releases/tag/v0.5.4) | `toolchain-llvm-18.tar.gz`, extracted |
| SMW's PS4 SDK (iHaiDeeZ) | [sdk-1](https://github.com/iHaiDeeZ/SMW/releases/tag/sdk-1) | `SMW-PS4-SDK-1.tar.xz`: libc++ 21 and the RADV Vulkan driver for the PS4's GPU |
| ps4-kit (iHaiDeeZ) | [repository](https://github.com/iHaiDeeZ/ps4-kit) | `git clone`, tested at commit `c5a430f` |

#### 3. Build the PS4 version

```sh
tools/ps4_build.sh <OpenOrbis>/PS4Toolchain <SDK folder> <ps4-kit>
```

The package comes out as `build/ps4/IV0000-GHCL00001_00-GHCLASSIC0000000.pkg`. The
first build takes a while (the recompiled code is large). It installs as the
release's does.

### Controllers

- **Guitar Hero PS3 guitar**, through its USB dongle (`12ba:0100`): the PS4 turns the
  dongle away, so the game reads it off USB itself and hands it on as the PS3 guitar
  the PC build already knows. Another guitar's bytes go in
  `/data/GHClassic/guitar.ini`, with the keys of
  [the Clone Hero PS4 fork](https://github.com/metisnc/Clone-Hero-PS4-GHPS3).
- **DualShock 4**, in GH2's joypad layout.

### Troubleshooting

- **Wrong or frozen picture after a driver update**: delete
  `/data/GHClassic/pipelines.bin` (it keeps the shaders compiled before).
- **Crash at launch (CE-34878-0)**: fetch `/data/GHClassic/GHClassic.log`,
  `/data/GHClassic/boot.log` and `/data/ps4-kit/crash.log` over FTP.
- **Diagnostics without rebuilding**: `/data/GHClassic/env.txt`, `KEY=value` lines
  read at start:
  - `GHC_PROFILE=1`: sampling profiler, into `/data/GHClassic/profile.log`;
  - `GHC_ARGS=--timing`: command-line arguments (here, the renderer's timings);
  - `RADV_DEBUG=...`, `ACO_DEBUG=...`: the Vulkan driver's options;
  - `GHC_STDERR=/data/GHClassic/stderr.log`: the driver's messages into a file.
- `settings.ini`: `perf_overlay = graph` shows frame times, `frame_log = true` writes
  `frametimes.csv` (a row a frame).

### How it works

- **Picture**: the PC build's VulkanFrontend and SceneRenderer, on Mesa's RADV driver
  ported to the PS4's GPU by iHaiDeeZ (from [Crema](https://github.com/iHaiDeeZ/Crema),
  built into SMW's SDK), presented on VideoOut by
  [ps4-kit](https://github.com/iHaiDeeZ/ps4-kit). SDL 3.4.18 has the PS4 patch of the
  [Wind Waker HD PS4 port](https://github.com/Nabiscan58/WWHD-Recomp-PS4-Port).
- **Wide characters**: OpenOrbis 0.5.4's libc has `wmemchr` and friends at the PS4
  SDK's 2-byte `wchar_t`, while libc++ calls them at 4 bytes, for any 4-byte integer
  too (`std::find` over `uint32_t`). That broke RADV's shader compiler and every
  shader with a branch drew white; `src/host/ps4_platform.cpp` brings 4-byte ones.
- **Frame rate**: the PS2 timers and the IOP move on 1024 EE cycles at a time on the
  PS4 (`lib/PS2Recomp`, from [metisnc/PS2Recomp](https://github.com/metisnc/PS2Recomp/tree/ps4-port)): at every block they took a third of the
  game thread.
- **Guitar**: read off USB with libSceUsbd (`src/host/ps4_input.cpp`), handed to SDL
  as a virtual gamepad with the dongle's IDs.
