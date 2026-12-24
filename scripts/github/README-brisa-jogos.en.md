🇺🇸 English · [🇧🇷 Português](README.md)

# Brisa Games (Brisa Jogos)

Classic PC games on a 2012 tablet (Allwinner A13, single core at 1 GHz, 512 MB of RAM) through **free engines**,
packaged for **[Brisa OS](https://github.com/@DONO@/brisa-os)** with touch controls.

| Folder | Game | Engine | Data |
|---|---|---|---|
| `corsixth/` | Theme Hospital | CorsixTH | from the original game |
| `devilutionx/` | Diablo + Hellfire | DevilutionX | from the original game |
| `vcmi/` | Heroes of Might and Magic III | VCMI | from the original game |
| `opendune/` | Dune II | OpenDUNE | from the original game |
| `starcraft/` | StarCraft | Stratagus + Stargus | from the original game |
| `seven-kingdoms/` | Seven Kingdoms | 7kaa | free, bundled |
| `freeciv/` | Freeciv | Freeciv | free, bundled |

Each folder has the Buildroot package (`buildroot/`), the store recipe and launcher (`loja/`), our touch patches and
a step-by-step guide (`LEIA-ME.md`, in Portuguese) saying exactly which files to copy from **your own copy** of the
game (CD, GOG or Steam), plus performance notes on the A13.

**The original game data is NOT in this repository, in the store or in the system image**, and never will be.

@HARDWARE@

@AUTORES@

## License

Our recipes, launchers, tests and guides: GPL-2.0 or later. Each engine keeps its own license, and the patches in each
folder follow the license of the engine they change (DevilutionX is source-available under the *Sustainable Use
License*, not free software). Origin and license of the engines and icons: [`CREDITOS.md`](CREDITOS.md).

Game names are trademarks of their owners; this project is not affiliated with them.
