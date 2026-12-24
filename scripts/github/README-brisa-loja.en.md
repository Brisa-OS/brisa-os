🇺🇸 English · [🇧🇷 Português](README.md)

# Brisa Loja — and how to create your own app store

The **[Brisa OS](https://github.com/@DONO@/brisa-os)** store ("loja" in Portuguese) installs apps on the tablet
**without building a new system image** and without using RAM (the system runs entirely from memory). This
repository has:

- the tablet **client** (`raiz/usr/bin/lojactl`) and the **store app** (`pacote/`, in C + cairo);
- the **packager** (`ferramentas/loja.py`), which turns Buildroot packages into store packages;
- the **recipes** for all our apps (`receitas/`);
- the **prebuilt apps**, on the [Releases](https://github.com/@DONO@/brisa-loja/releases) page (`pacotes` release).

@HARDWARE@

## How it works

```
PC (Buildroot)                          HTTP server (read-only)                 Tablet
 receitas/<id>.receita                   loja.lista  (catalog)                   "Loja" app  →  lojactl
   └─ 03-build-linux.sh + loja.py ──►    loja.json   (same, readable)              downloads, checks SHA256,
      (same build as the system)         pacotes/<id>-<version>.tar.gz             extracts to /mnt/sd/loja/raiz
                                         icones/<id>.png                            and links into /usr/...
```

1. **Same build as the system.** Each recipe enables a Buildroot package in the image build. Toolchain and
   libraries are the same, so the app always matches the system.
2. **The app leaves the image.** Everything only the apps use is removed from the copy that becomes the image and
   packaged separately.
3. **Shared libraries.** A package used by 2 or more apps becomes a `bib-*` package (e.g. `bib-sdl2`), installed
   once and removed when no app needs it anymore.
4. **On the tablet,** `lojactl` installs to the card (`/mnt/sd/loja/raiz`) and creates links in `/usr/...` (they
   use almost no RAM). A system file is never overwritten. Links are recreated on every boot.
5. **Automatic updates:** the catalog carries a *signature* of each package's contents; if the contents change
   (even a library's), the app shows up under "Atualizações" (Updates).

## Step 1 — write a recipe

One recipe per app: `receitas/<id>.receita`, in `KEY="value"` format (keys are in Portuguese).

```sh
PACOTE="calculadora"            # Buildroot package (from Buildroot or your BR2_EXTERNAL)
NOME="Calculadora"              # name
DESCRICAO="Calculadora com botões grandes para toque."   # description
CATEGORIA="Utilitários"         # category: Internet, Escritório, Multimídia, Jogos, Utilitários...
EXEC="calculadora"              # launcher command (up to 190 bytes; long commands go into a script)
ICONE="calculadora/icone.png"   # path inside the recipes folder, or alvo:<path in the target>
REV="1"                         # bump it when something changes without a new package version
```

| Key | Purpose |
|---|---|
| `PACOTE` | Buildroot packages, space-separated (the 1st one gives the version) |
| `CONFIG` | extra defconfig options (e.g. `BR2_PACKAGE_SDL2_OPENGLES=y`) |
| `NOME`, `DESCRICAO`, `CATEGORIA`, `EXEC`, `ICONE`, `REV` | what the store shows, and the launcher |
| `JANELA` | window name, for single instance (tapping again brings the app to the front) |
| `UNICO="0"` | allows opening the app more than once (terminals, editors) |
| `SEM_DESKTOP="1"` | the package already ships its own launcher |

Extra app files (scripts, settings, data) go in `receitas/<id>/raiz/...` and enter the package at the same path.
Real example: `receitas/etr/raiz/usr/bin/jogo-etr` prepares the game settings before launching it.

**Pitfalls we have already hit:**
- **Implicit dependency:** a package's `configure` finds a library in the build that its `.mk` does not declare,
  and the app won't start on the tablet. `loja.py verificar` stops the build; the fix is to declare the dependency
  or turn the option off (and run `<package>-dirclean`).
- **Missing build option:** a library built without a feature the app needs (e.g. SDL_image without PNG: the game
  crashes on the first texture). Make the package's `Config.in` `select` the option.
- **Command from another package:** a script calling another app's command needs it in `PACOTE`.
- **Changed a package option?** `make <package>-dirclean` before building again.

## Step 2 — build and package

In `brisa-os`, `scripts/03-build-linux.sh` does it all. Under the hood it calls:

```bash
loja.py fragmento RECEITAS                    # defconfig options from the recipes
loja.py excluir BASE.json NOVO.json RECEITAS  # what leaves the image (used only by apps)
loja.py empacotar OUT RECEITAS LOJA           # LOJA/pacotes/*.tar.gz, loja.lista, loja.json, icones/
loja.py verificar OUT RECEITAS                # checks app and image libraries (error = build stops)
```

The result is a `loja/` folder ready to serve.

## Step 3 — serve the store

Any static HTTP server works. Example with nginx (read-only):

```nginx
server {
    listen 8088;
    root /path/to/loja;
    autoindex off;
    limit_except GET HEAD { deny all; }
}
```

This repository's Releases page itself works as a store (it is Brisa's default mirror): `lojactl` downloads from
`https://` mirrors with `curl` and understands the Releases layout, where everything sits in a single folder
(`pacotes/X` → `X`, `icones/ID.png` → `icone-ID.png`). To serve your store on GitHub, publish the same files in a
Release and use `https://github.com/<you>/<repo>/releases/download/<tag>`.

## Step 4 — point the tablet to your store

**On screen, no rebuild:** in the Store, tap ⚙ (or Settings → System → Store address), type the address, tap
**Testar** (Test) and **Salvar** (Save). It is kept in `/mnt/sd/loja.conf`, which overrides the image's and survives
system updates. **Padrão** (Default) goes back to the image's address.

In the image, `/etc/loja.conf` lists the default mirrors; the first one that answers wins:

```sh
ESPELHOS="http://192.168.0.10:8088 https://github.com/@DONO@/brisa-loja/releases/download/pacotes"
```

Client commands:

```bash
lojactl atualizar          # download the catalog
lojactl instalar <id>      # install (with missing libraries)
lojactl remover <id>       # remove (and orphaned libraries)
lojactl pendentes          # apps with a new version
lojactl atualizar-todos    # update every app with a new version
lojactl auto               # unattended update (the system runs it 5 min after boot and every 6 h)
```

To test without touching the system: `LOJA_BASE`, `LOJA_SISTEMA` and `LOJA_TRAVA` point to a folder in `/tmp`.

## Retiring an app

Move the recipe to `receitas-fora/` in the project: the build generates `retirados.lista` and `lojactl` removes the
app from tablets on the next update.

## The prebuilt apps

The [`pacotes`](https://github.com/@DONO@/brisa-loja/releases/tag/pacotes) release has the catalog (`loja.lista`,
`loja.json`), the icons (`icones.tar`) and the `<id>-<version>.tar.gz` packages, built for Brisa OS (ARMv7,
Cortex-A8, glibc). They only work on a system of the same version.

Third-party programs keep their own licenses; each one's source code and license (generated by Buildroot,
`make legal-info`) are in the [`fontes`](https://github.com/@DONO@/brisa-os/releases/tag/fontes) release of
`brisa-os`. The game data included are freely distributable versions (shareware or released by their authors).

@AUTORES@

## License

GPL-3.0 (client, app and packager). Architecture details (in Portuguese): `docs/arquitetura.md`.
