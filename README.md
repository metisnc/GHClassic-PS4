# GH Classic PS4

[Français](#français) · [English](#english)

**Guitar Hero II, Guitar Hero, Rocks the 80s and nearly 2,000 more songs on a jailbroken PS4, at 60 fps, with the Guitar Hero PS3 guitar.**

GH Classic PS4 is the PS4 port of [GH Classic](https://github.com/noahbaxter/GHClassic) by noahbaxter, a native recompilation of Guitar Hero II (PS2).

---

## Français

### Le produit

GH Classic PS4 fait tourner **Guitar Hero II** (PS2) nativement sur une PS4 jailbreakée. Ce n'est pas un émulateur : le code du jeu a été recompilé pour le processeur de la PS4, et l'image est dessinée par le moteur Vulkan de GH Classic sur le GPU de la console.

- **60 images par seconde** en partie, avec l'antialiasing MSAA 4x et le flou de profondeur
- **Guitare Guitar Hero PS3** par son dongle USB, que la PS4 refuse d'habitude, et **DualShock 4**
- **Plusieurs jeux en un** : mets les disques côte à côte et tout est jouable
  - **Guitar Hero II** (PS2) : obligatoire, c'est le jeu de base
  - **Guitar Hero** et **Rocks the 80s** (PS2) : leurs carrières, leurs chansons et leurs décors
- **Chansons custom au format Clone Hero** : les setlists de GH3, World Tour, GH5, Warriors of Rock, GH Live, Rock Band et des milliers de charts communautaires. Le dossier peut être **partagé avec Clone Hero PS4**, pour ne garder qu'une copie.
- Tout ce qu'apporte GH Classic : partie rapide mélangeant toutes les chansons, tous les personnages, guitares et salles, profils, sauvegardes, entraînement, chansons accélérées, réglages modernes (vitesse des notes, longueur de la piste, synchro audio/vidéo…)

### Installation

Il faut une PS4 jailbreakée avec **GoldHEN** (installateur de paquets et serveur FTP), et **ton** image disque de Guitar Hero II PS2 : USA (SLUS-21447) ou Europe (SLES-54442), en `.iso`, `.chd` ou `.bin`.

1. Télécharge `GHClassic-PS4-*.pkg` dans la [dernière release](https://github.com/metisnc/GHClassic-PS4/releases/latest).
2. Active le serveur FTP de GoldHEN, envoie le `.pkg` sur la PS4 (par exemple dans `/data/pkg/`) et installe-le avec l'installateur de paquets de GoldHEN.
3. Envoie ton image disque dans `/data/GHClassic/PUT_DISC_HERE/`.
4. Lance **GH Classic** depuis l'écran d'accueil.

Le paquet ne contient **aucun fichier du jeu** : tout est lu dans ton image disque.

### Ajouter des jeux et des chansons

**D'autres disques** : ajoute leurs images dans le même dossier, `/data/GHClassic/PUT_DISC_HERE/`. Le jeu les reconnaît à leur numéro de série, quel que soit le nom du fichier, et les monte tous au démarrage.

| Disque | Ce qu'il apporte |
| --- | --- |
| Guitar Hero II (PS2) | le jeu de base, obligatoire |
| Guitar Hero (PS2) | carrière et chansons de GH1 |
| Guitar Hero Encore: Rocks the 80s (PS2) | carrière et chansons des 80s |

> **Pas de disque Xbox 360 sur PS4.** GH Classic sait aussi lire le disque Xbox 360 de GH2 (salles, personnages et guitares HD), mais ce rendu HD est trop lourd pour le GPU de la PS4 : 20 ms par image au lieu de 3,5 ms en SD, soit environ 40 images par seconde dans les salles des chansons custom. Garde le rendu PS2 (`venues`, `characters` et `guitars` = `sd`, `lighting = last_gen` dans `settings.ini`).

**Des chansons custom** (format Clone Hero : un dossier par chanson avec `notes.mid` ou `notes.chart`, `song.ini` et l'audio en `.ogg`, `.opus`, `.mp3`, `.wav` ou `.aiff`) :

- dans `/data/GHClassic/songs/` ;
- ou dans un dossier existant, par exemple celui de **Clone Hero PS4** : règle `folders = /data/GH` dans `/data/GHClassic/settings.ini` (plusieurs dossiers séparés par `;`). Les deux jeux partagent alors les mêmes chansons, sans double copie.

Les chansons sont cherchées à chaque démarrage. Un chart présent plusieurs fois, ou déjà sur un de tes disques, n'est affiché qu'une fois (`show_duplicates = false`), et `songs/badsongs.txt` liste ceux qui n'ont pas pu être lus.

**Tout débloquer** : `unlock_all = true` dans `settings.ini` ouvre toutes les chansons, salles, guitaristes et guitares en partie rapide. Ta progression en carrière n'est pas touchée.

### Jouer

| | Guitare PS3 | DualShock 4 |
| --- | --- | --- |
| Frettes | vert, rouge, jaune, bleu, orange | L2, L1, R1, R2, Croix |
| Gratter | médiator | croix directionnelle haut/bas |
| Star Power | lever la guitare, ou Select | pavé tactile |
| Whammy | levier | stick gauche |
| Pause | Start | Options |

Dans les menus : Croix valide, Rond revient, **Triangle = jaune**.

- **Choisir le jeu des menus** : l'écran de changement de thème habille les menus en GH1, GH2 ou 80s.
- **Choisir la setlist** : dans la liste des chansons de la partie rapide, **maintiens jaune** (Triangle) pour choisir entre GH1, GH2, 80s et « custom ».
- **Dans la setlist custom** : les chansons sont rangées par dossier, donc par jeu. **SORT** trie par artiste, titre, genre, durée, etc., et **SECTION** saute directement à un jeu.

Réglages, sauvegardes, `input.ini` et le journal `GHClassic.log` sont dans `/data/GHClassic`. Les options sont dans le jeu, et `settings.ini` en contient quelques autres.

### En cas de souci

- **Image figée ou fausse après une mise à jour** : supprime `/data/GHClassic/pipelines.bin`.
- **Plantage au lancement (CE-34878-0)** : récupère par FTP `/data/GHClassic/GHClassic.log`, `/data/GHClassic/boot.log` et `/data/ps4-kit/crash.log`, et ouvre une issue.
- **Le jeu ne trouve pas le disque** : vérifie qu'il est bien dans `/data/GHClassic/PUT_DISC_HERE/` et que c'est un disque pris en charge (le journal le dit).

### Compiler soi-même

Procédure complète, outils et options de diagnostic : [PS4.md](PS4.md).

---

## English

### What it is

GH Classic PS4 runs **Guitar Hero II** (PS2) natively on a jailbroken PS4. It is not an emulator: the game's code is recompiled for the PS4's CPU, and the picture is drawn by GH Classic's Vulkan engine on the console's GPU.

- **60 frames per second** in songs, with 4x MSAA and depth of field
- **Guitar Hero PS3 guitar** through its USB dongle, which the PS4 normally turns away, and the **DualShock 4**
- **Several games in one**: put the discs side by side and everything plays
  - **Guitar Hero II** (PS2): required, the base game
  - **Guitar Hero** and **Rocks the 80s** (PS2): their careers, songs and venues
- **Custom songs in Clone Hero's format**: the GH3, World Tour, GH5, Warriors of Rock, GH Live and Rock Band setlists, and thousands of community charts. The folder can be **shared with Clone Hero PS4**, so there is one copy.
- Everything GH Classic brings: quickplay mixing every song with every character, guitar and venue, profiles, saves, practice, song speedups, modern options (note speed, highway length, audio/video sync…)

### Installing

You need a jailbroken PS4 with **GoldHEN** (package installer and FTP server), and **your** Guitar Hero II PS2 disc image: USA (SLUS-21447) or Europe (SLES-54442), as `.iso`, `.chd` or `.bin`.

1. Download `GHClassic-PS4-*.pkg` from the [latest release](https://github.com/metisnc/GHClassic-PS4/releases/latest).
2. Turn on GoldHEN's FTP server, send the `.pkg` to the PS4 (`/data/pkg/`, say) and install it with GoldHEN's package installer.
3. Send your disc image to `/data/GHClassic/PUT_DISC_HERE/`.
4. Start **GH Classic** from the home screen.

The package holds **no game files**: everything is read from your disc image.

### Adding games and songs

**More discs**: put their images in the same folder, `/data/GHClassic/PUT_DISC_HERE/`. The game knows each by its serial, whatever the file is called, and mounts them all at start.

| Disc | What it adds |
| --- | --- |
| Guitar Hero II (PS2) | the base game, required |
| Guitar Hero (PS2) | GH1's career and songs |
| Guitar Hero Encore: Rocks the 80s (PS2) | the 80s career and songs |

> **No Xbox 360 disc on the PS4.** GH Classic can also read GH2's Xbox 360 disc (HD venues, characters and guitars), but that HD look is too heavy for the PS4's GPU: 20 ms a frame against 3.5 ms in SD, about 40 frames per second in the custom songs' venues. Keep the PS2 look (`venues`, `characters` and `guitars` = `sd`, `lighting = last_gen` in `settings.ini`).

**Custom songs** (Clone Hero's format: a folder a song with `notes.mid` or `notes.chart`, `song.ini` and audio as `.ogg`, `.opus`, `.mp3`, `.wav` or `.aiff`):

- in `/data/GHClassic/songs/`;
- or in a folder already there, **Clone Hero PS4**'s for one: set `folders = /data/GH` in `/data/GHClassic/settings.ini` (several folders split by `;`). Both games then share the same songs, with no second copy.

Songs are looked for at every start. A chart found more than once, or already on one of your discs, is listed once (`show_duplicates = false`), and `songs/badsongs.txt` names those that could not be read.

**Unlock everything**: `unlock_all = true` in `settings.ini` opens every song, venue, guitarist and guitar in quickplay. Your career progress is left as it is.

### Playing

| | PS3 guitar | DualShock 4 |
| --- | --- | --- |
| Frets | green, red, yellow, blue, orange | L2, L1, R1, R2, Cross |
| Strum | strum bar | D-pad up/down |
| Star Power | tilt, or Select | touchpad |
| Whammy | whammy bar | left stick |
| Pause | Start | Options |

In menus: Cross selects, Circle goes back, **Triangle is yellow**.

- **Pick the menus' game**: the theme switch screen dresses the menus as GH1, GH2 or the 80s.
- **Pick the setlist**: in quickplay's song list, **hold yellow** (Triangle) to choose GH1, GH2, 80s or "custom".
- **In the custom setlist**: songs are grouped by folder, so by game. **SORT** orders them by artist, title, genre, length and more; **SECTION** jumps straight to a game.

Settings, saves, `input.ini` and the `GHClassic.log` log are in `/data/GHClassic`. Options are in the game; `settings.ini` has a few more.

### Troubleshooting

- **Frozen or wrong picture after an update**: delete `/data/GHClassic/pipelines.bin`.
- **Crash at launch (CE-34878-0)**: fetch `/data/GHClassic/GHClassic.log`, `/data/GHClassic/boot.log` and `/data/ps4-kit/crash.log` over FTP and open an issue.
- **The game finds no disc**: check it is in `/data/GHClassic/PUT_DISC_HERE/` and is a supported release (the log says).

### Building it yourself

Full procedure, tools and diagnostics: [PS4.md](PS4.md).

---

## Credits

- [GH Classic](https://github.com/noahbaxter/GHClassic) by noahbaxter: the recompiled game, its renderer, audio, input, saves and everything around them. Its own README, credits included, is in [README.original.md](README.original.md).
- [PS2Recomp](https://github.com/ran-j/PS2Recomp) ([noahbaxter's fork](https://github.com/noahbaxter/PS2Recomp/tree/ghrecomp), [this port's](https://github.com/metisnc/PS2Recomp/tree/ps4-port))
- iHaiDeeZ: [ps4-kit](https://github.com/iHaiDeeZ/ps4-kit), and Mesa's RADV Vulkan driver ported to the PS4's GPU ([Crema](https://github.com/iHaiDeeZ/Crema), built into [SMW](https://github.com/iHaiDeeZ/SMW)'s PS4 SDK)
- [OpenOrbis PS4 Toolchain](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain)
- [Wind Waker HD PS4 port](https://github.com/Nabiscan58/WWHD-Recomp-PS4-Port): SDL3's PS4 patch
- [Clone Hero PS4, GH PS3 fork](https://github.com/metisnc/Clone-Hero-PS4-GHPS3): where the PS3 guitar's dongle was first read on the PS4
- PS4 port: [metisnc](https://github.com/metisnc), developed with Claude Code

## License

GPL-3.0, see [LICENSE](LICENSE).

This is an unofficial fan project, not affiliated with or endorsed by Activision, Harmonix, RedOctane, Sony or Microsoft. Guitar Hero and all related names, marks and games belong to their owners. This repository and its packages include no game files: you need your own copy of the games.
