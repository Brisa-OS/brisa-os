# 32 — Build no servidor (SERVIDOR-CASA)

**Situação (22/12):** **virada validada** (equivalência medida, pendências resolvidas; ver "Medições" e "Virada").
Decisão do Alan (22/12): os builds passam para o servidor; o notebook fica só para publicar e falar com o tablet. As frentes
que estavam no meio de um `03` no notebook terminam o que estão fazendo e passam ao `03s` no próximo build. O `br-out-weston`
do notebook fica onde está até o Alan decidir.

## Servidor

- `ssh admin@192.168.21.22` (sudo NOPASSWD). Ubuntu 24.04.5, GCC 13.3 (o mesmo do notebook), 16 vCPU.
  RAM vista pelo sistema em 21/12: **8 GB** (`free -m`: 8157 MiB) + 3 GB de swap; o pedido era 16 GB.
- `/etc/systemd/logind.conf.d/brisa-build.conf`: **`RemoveIPC=no`**. Sem isso, o logind apaga os semáforos do
  `admin` a cada logout do SSH e o fakeroot do build quebra (`semop: Identifier removed`, `docs/30`).
- Disco dedicado **`/srv/build`** (sdb, 128 GB, ext4, LABEL `brisa-build`, `nofail`). **Tudo do build fica aqui**: o disco do
  sistema (61 GB, 20 GB livres) não recebe nada grande, para o disco poder ser desalocado no futuro.
- Pacotes instalados (apt): build-essential rsync bc cpio unzip python3 file wget git libncurses-dev perl patch gzip bzip2
  xz-utils tar tmux curl ca-certificates zstd util-linux cifs-utils
  **p7zip-full** (o `heretic-shareware` usa o `7z` do host; sem ele o 1º build parou aos 139 min) e
  **python3-gi gir1.2-gdkpixbuf-2.0 librsvg2-common** (o `loja.py` gera os ícones da loja com GdkPixbuf, inclusive SVG).
- Produção no mesmo host, **intocada**: contêineres `brisa-tela` (8095), `brisa-yt` (8097), `brisa-heroes` (8098) e
  seus firewalls. O build roda com `taskset -c 0-11` (12 CPUs), `nice -n 10`, `ionice -c3` e `BR2_JLEVEL=12`.

### Layout de `/srv/build`

| Caminho | O que é |
|---|---|
| `buildroot/` | Buildroot 2024.02.6 (cópia do notebook, rsync de só leitura lá), com `dl/` (4,1 GB) |
| `proj/` | Espelho do projeto: `buildroot-ext`, `projetos` (sem servidor/coletor/docs), `scripts`, `privado/overlay` (700), `loja` (catálogo + pacotes dele), `build/linux-<V>/rootfs.cpio.uboot` (guarda de tamanho) |
| `br-out-weston/` | Saída do Buildroot (`OUT`) |
| `buildroot-ext-k612/`, `projetos/`, `privado-overlay/` | Cópias feitas pelo próprio 03 (`WORK=/srv/build`), como no notebook |
| `ccache/` | ccache do Buildroot (`BR2_CCACHE_DIR`; no notebook ele fica em `~/.buildroot-ccache`) |
| `tmp/` | sem uso desde 22/12 (era o `TMPDIR` do build: o dbus gravava esse caminho na imagem; ver "Medições") |
| `logs/` | Log completo de cada build (`brisa-build-<data>.log`), código de saída (`.fim`) e `atual` (unidade mais recente) |
| `build.lock` | Trava de build do servidor (equivale ao `~/build/ainol-a13/build.lock` do notebook) |

## Como o servidor acessa o projeto: NAS montado no servidor (desde 21/12)

- Conta `admin` no OMV (criada pelo coordenador): lê todos os compartilhamentos e escreve só nos SMB `Embarcado`
  (= /Embarcados, onde fica o projeto) e `Projetos`, ambos com `hosts allow` = 192.168.21.22. A credencial fica em
  `/etc/brisa-build/nas.cred` (root 600) e **nunca é copiada**. A regra servidor → NAS TCP 445 foi liberada no FortiGate
  em 21/12 (antes dava mount error 115).
- Montagem permanente (fstab, automount):

  ```
  //192.168.10.30/Embarcado /mnt/nas/Embarcado cifs credentials=/etc/brisa-build/nas.cred,vers=3.0,uid=admin,gid=admin,file_mode=0777,dir_mode=0777,nofail,x-systemd.automount,x-systemd.mount-timeout=30,_netdev 0 0
  ```

  O projeto fica em `/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow`. A unidade `mnt-nas-Embarcado.automount` está em
  `remote-fs.target` e sobe no boot. O `nofail` evita que o boot pare se o NAS sumir.
- `file_mode=0777,dir_mode=0777` **de propósito**: é como o notebook monta o NAS, e o `rsync -a` do 03 leva esses modos
  ao overlay e à imagem. Com o padrão do CIFS (0755) a imagem sairia com permissões diferentes das do notebook.
- **O build nunca roda sobre o CIFS** (symlinks e mtime): o `03s sobe` espelha do NAS para `/srv/build/proj` (rsync local
  no servidor, **29 s** com a loja inteira) e o 03 roda em `/srv/build`. O espelho do NAS saiu igual ao feito do notebook
  (`diff -r`: só as edições das outras frentes no intervalo).
- `FONTE=notebook` mantém a alternativa antiga (rsync do notebook), caso o NAS ou a 445 caiam. O padrão é automático:
  `nas` se `CLAUDE.md` estiver legível na montagem; senão, `notebook`.
- O notebook continua orquestrando, porque é ele que alcança o tablet (o servidor não chega no 22 do 192.168.23.69) e tem
  o `gh` do GitHub.

A loja é espelhada **pelo catálogo** (`loja.json` → `pacotes/<arquivo>`, mais os metadados e os ícones), nunca pela
listagem da pasta. O pacote órfão preso no CIFS (`openttd-15.3-3.tar.gz`, EBUSY, `docs/30`) derrubou o primeiro rsync.

## `scripts/03s-build-servidor.sh` (roda no notebook)

```
scripts/03s-build-servidor.sh                 # sobe + build + espera + busca (log em logs/03s-build-servidor-*.log)
scripts/03s-build-servidor.sh sobe            # só espelha o projeto
scripts/03s-build-servidor.sh build [args]    # só lança (args vão ao make, como no 03)
scripts/03s-build-servidor.sh estado [n]      # unidade, trava, últimas n linhas do log
scripts/03s-build-servidor.sh espera          # acompanha até o fim (Ctrl-C não para o build)
scripts/03s-build-servidor.sh busca           # traz log + imagens para ~/build/servidor-retorno
PUBLICAR=1 scripts/03s-build-servidor.sh busca   # + imagens em build/linux-<V> e loja/ no NAS (direto do servidor)  [só depois da virada]
scripts/03s-build-servidor.sh publica         # scripts/16 com TARGET/KBUILD do retorno
scripts/03s-build-servidor.sh dirclean <pkg>  # scripts/dirclean.sh no servidor (WORK=/srv/build)
```

- O build roda em `sudo systemd-run --unit=brisa-build-<data> --uid=admin`, ou seja, numa unidade transitória do
  systemd que não depende do SSH. Dentro dela: `taskset -c 0-11 nice -n 10 ionice -c3 flock /srv/build/build.lock bash
  scripts/03-build-linux.sh BR2_JLEVEL=12`, com `WORK=/srv/build` e `BR2_CCACHE_DIR=/srv/build/ccache`. O `nproc` do 03 vê
  12 CPUs por causa do `taskset`.
- As variáveis `VERTENTE LOJA TAMANHO_OK PUBLICO KVER FRAG BR_TAG` são repassadas ao 03. Um `FRAG` com caminho do
  projeto é traduzido para o espelho.
- `busca` traz para `~/build/servidor-retorno/` (fora de `~/build/ainol-a13`) só o que o 16 precisa:
  `linux-<V>/` (imagens), `target/etc/estacao-*` e `kbuild/vmlinux` + `kbuild/arch/arm/boot/zImage`.
- `scripts/dirclean.sh` aceita `WORK` (padrão `~/build/ainol-a13`, sem mudança no notebook).
- **Sem `TMPDIR`** na unidade (22/12): o build usa o `/tmp` do servidor, como o notebook.
- `PUBLICAR=1 … busca` e `publica` usam a **trava de publicação** `~/build/ainol-a13/publica.lock` (a mesma que o `16`
  pega sozinho desde 22/12): nunca duas publicações ao mesmo tempo, sem esperar build nenhum.
- `legal-info`: `make legal-info` numa unidade transitória (`brisa-legal-<data>`), na trava do servidor; depois
  `LEGAL_INFO=admin@192.168.21.22:/srv/build/br-out-weston/legal-info scripts/17-publica-github.sh fontes` (o 17 aceita
  `host:caminho` e traz o tar pelo ssh direto para o `split`: no notebook fica só uma cópia, as partes).

## Vigia (`scripts/vigia-frentes.sh`): parte do servidor (aplicada em 22/12)

O vigia olha o `build.lock` do notebook (`pgrep -f "flock .*build.lock"` + `logs/build-*.log`) **e** o servidor, pelo
`03s vigia-estado` (`dono assinatura log`: `dono` é o PID da unidade ativa e `assinatura` é o mtime:tamanho do log no
servidor). Regra mantida dos dois lados: **só conta build parado com um `make` rodando** (no servidor, `pgrep -x make`;
sem make, a unidade está na fila da trava e o `dono` sai 0). Aplicada como estava proposta (trecho abaixo), religado às
15:55 de 22/12 (1ª linha do log: `vigia-frentes (com servidor)`):

```bash
estado_build_srv() { timeout 40 scripts/03s-build-servidor.sh vigia-estado 2>/dev/null || echo "0 - -"; }
# no laço, depois do bloco "--- build ---":
  read sdono sass slog <<<"$(estado_build_srv)"
  if [ "$sdono" != 0 ] && [ -n "$sdono" ]; then
    if [ "$sass" = "${ultimo[s_ass]}" ]; then
      : "${desde[s]:=$t}"; min=$(( (t - ${desde[s]}) / 60 ))
      if [ $min -ge $REINICIA ]; then
        dir=logs/travamentos/$(date +%Y%m%d-%H%M)-build-servidor; mkdir -p "$dir"
        scripts/03s-build-servidor.sh estado 80 > "$dir/estado.txt" 2>&1
        timeout 60 ssh admin@192.168.21.22 'sudo systemctl stop "$(cat /srv/build/logs/atual)"' >> "$dir/estado.txt" 2>&1
        evento "REINICIO build-servidor: log sem crescer há ${min} min — unidade parada, logs em $dir (relançar o 03s)"
        unset 'desde[s]' 'avisado[s]'
      elif [ $min -ge $AVISO ] && [ -z "${avisado[s]}" ]; then
        evento "ALERTA build-servidor: $slog sem crescer há ${min} min"; avisado[s]=1
      fi
    else
      [ -n "${avisado[s]}" ] && evento "OK build-servidor: voltou a andar"; unset 'desde[s]' 'avisado[s]'
    fi
    ultimo[s_ass]=$sass
  fi
# e, na ociosidade, contar o build do servidor como atividade:  ... && { [ -z "$sdono" ] || [ "$sdono" = 0 ]; }
```

Para trocar o vigia sem quebrar a instância em execução: gravar o arquivo novo ao lado e fazer `mv` (o bash em execução
continua com o inode antigo). Depois, relançar o vigia e conferir pela 1ª linha do log (regra do `docs/30`).

## Medições (equivalência, 22/12)

Builds pela árvore atual (FONTE=nas, incrementais sobre o `/srv/build` de 21/12) comparados com o último build do notebook
(`20261222-1551`, guardado em `/tmp/equiv-nb2` antes de o notebook gerar outro). Ferramentas: `/tmp/compara-builds.sh`
(lista de arquivos), extração dos dois cpio + `diff -r`, `readelf -d` (NEEDED de cada ELF e libs ausentes), `loja.json`
campo a campo, pacotes da loja (`tar -t`), `verifica-loja` no servidor.

| | notebook 1551 | servidor 1600 (1º) | servidor 1628 (final) |
|---|---|---|---|
| tempo (sobe + build + busca) | — | 14 s + 11 min + 10 s | 13 s + 10 min + 9 s |
| `rootfs.cpio.uboot` | 35 781 812 B, 4043 entradas | 34 965 029 B, 4001 | **34 861 650 B, 3970** |
| ELF com lib ausente na imagem | 1 (`config-wifi`: GTK) | 0 | **0** |
| kernel: config / patches / módulos / DTB | — | iguais | **iguais** (`.config` sem diferença, DTB byte a byte) |
| loja | 146 apps | 146, versões iguais | **146, versões iguais; `verifica-loja` 0 ruins de 146** |

**Diferenças e causas:**
1. **Só no notebook (vazamento do target velho do notebook, não do servidor):** 75 entradas sem dono no `packages-file-list.txt` do notebook (o Buildroot perdeu a autoria; arquivos de 25/11): **OpenSSH servidor**
   (`sshd`, `S50sshd`, `ssh-keygen`, `moduli`: está no tablet hoje; não roda porque a porta é do dropbear),
   `Muttrc`/`mime.types` (mutt), `openfortivpn/config`, `config-wifi` (binário velho sem as libs GTK), temas do
   fluxbox/openbox/feh, `xvkbd`, ícones do htop e `arquivos-novo.png`. No servidor esses arquivos vão para os pacotes certos da
   loja (`bib-openssh` +610 KB com `moduli`/`ssh_config`, `mutt` com `Muttrc`, `flare` com o `.svg`).
2. **Libs diferentes (pacotes base do notebook são de 25/11, antes de a config ganhar mesa-GL, gnutls, nettle, xz e
   bzip2; o Buildroot não recompila quem depende quando a config muda).** O build do zero do servidor seguia a config:
   - `libcairo` com **GL** (o `.mk` escolhe GL quando há libGL; cada app carregaria a libGL: +4 libs, +0,5 MB mapeados) →
     **corrigido:** `CAIRO_CONF_OPTS += --disable-gl --enable-glesv2` no `external.mk` (igual ao notebook);
   - `chronyd` com **gnutls + nettle** (NTS; +5,6 MB mapeados só para o relógio) → **corrigido:**
     `CHRONY_CONF_OPTS += --without-gnutls --without-nettle`;
   - `libbz2`/`liblzma` em freetype, fontconfig, imlib2 (+ `loaders/bz2.so`, 5 KB), udev, kmod e libxml2: **ficou** (as
     duas libs já estão nas duas imagens; nada novo entra; é o que a config pede).
3. **`/srv/build/tmp` dentro da imagem:** o configure do **dbus** grava o `$TMPDIR` no `session.conf`
   (`unix:tmpdir=/srv/build/tmp`, que não existe no tablet: o barramento de sessão não subiria) → **corrigido:** o `03s` não
   passa mais `TMPDIR`. Conferido: as únicas referências a `/srv/build` na imagem final são as mesmas que a do notebook tem
   para a pasta pessoal do notebook (`~`; libinput e o `-gdb.py` da libstdc++, só texto de depuração).
4. **`xcbgen` (Python do xcb-proto, 440 KB) em `usr/lib/python3.11`** sem Python na imagem → **corrigido** no
   `post-fakeroot.sh` (apaga `usr/lib/python3.*` quando não há `usr/bin/python3`).
5. **Loja — campo "site" errado** (59 apps): o `loja.py` procurava o Buildroot só em `~/build/ainol-a13/buildroot` e caía no
   servidor de download → **corrigido:** procura também em `$WORK/buildroot`. No build final: 0 diferenças de "site".
6. **Explicadas e esperadas:** `compilado`/`empacotado` (datas), ~200 ELF com o mesmo tamanho e bytes diferentes (caminhos
   de compilação), `brisa-sessao`/`interface-teste`/`icones.png` do Impérios (código que mudou entre os dois builds, frentes
   Interfaces e Impérios), tamanhos um pouco diferentes em ffmpeg/mpv/htop/links/vcmi/openttd (mesmas listas de arquivos;
   recompilados em outra ordem), `bib-gst1-plugins-base` sem o `libgstclosedcaption.so` e `bib-libevent` sem o
   `event_rpcgen.py` (sobras do target do notebook).
7. **Kernel:** mesma fonte, config, patches e módulos, mas **outro carimbo** (`#1 SMP Mon Dec 21 18:48:34` no servidor ×
   `#2 SMP Sat Dec 19 08:41:55` no tablet). **A 1ª publicação feita pelo servidor leva "kernel novo"**: o tablet aceita pela rede
   (kexec, `kexec-ok`, T1 de 19/12) e passa a dar kexec no boot até o kernel da NAND ser regravado pelo cabo (14/15, decisão
   do Alan). Enquanto o servidor não recompilar o `linux`, o carimbo não muda mais.

`legal-info` no servidor: 2 min (`03s legal-info`), 2,4 GB sem os fontes do host; `ENSAIO=1 … 17 fontes` trouxe pelo ssh as
2 partes (1,9 GB + 0,5 GB) em 27 s e apagou a pasta temporária. `18-imagem-publica.py` sobre a imagem do servidor: passou
(sem padrão proibido; 0 trocas, contra 10 na do notebook, que eram todas a pasta pessoal do notebook em caminhos de depuração; nenhum
`SERVIDOR-CASA`, `admin` ou `192.168.21.` na imagem), cabeçalho lido pelo `mkimage -l`.

Ensaio do `16` com o retorno do servidor numa cópia isolada (`/tmp/ensaio16`, `GITHUB=0`): imagem, build, vmlinux e zImage
conferem; a trava de publicação segura um 2º `16` até o 1º soltar (8 s com a trava presa 6 s).

## Virada (22/12: validada)

**Fluxo novo** (roda tudo no notebook; o build acontece no servidor):

```
scripts/03s-build-servidor.sh                       # build (sobe + build + espera + busca), no lugar do 03
PUBLICAR=1 scripts/03s-build-servidor.sh busca      # imagens para build/linux-<V> e a loja para loja/ no NAS
python3 scripts/verifica-loja.py                    # continua antes de publicar (loja/ do NAS: "0 ruins")
scripts/03s-build-servidor.sh publica               # no lugar do 16 (chama o 16 com o target/kbuild do retorno)
scripts/18-atualiza-tablet-rede.sh                  # sem mudança
```

- O `verifica-loja` pode rodar também no espelho do servidor, logo depois do build:
  `ssh admin@192.168.21.22 'cd /srv/build/proj && python3 scripts/verifica-loja.py'` (22/12: 0 ruins de 146).
- **Trava de publicação** `~/build/ainol-a13/publica.lock`: o `16` (do notebook ou chamado pelo `03s publica`) e a cópia do
  `PUBLICAR=1 … busca` a pegam só enquanto publicam. Não é a trava do build: um build longo no notebook não segura a
  publicação do servidor. O 16 ainda confere build/vmlinux/zImage, então uma imagem trocada no meio é recusada.
- **Não misturar na mesma rodada** `03` do notebook e `03s`: os dois escrevem `build/linux-leve` e `loja/` no NAS.
- Atenção à **1ª publicação** pelo servidor: leva "kernel novo" (mesma fonte, outro carimbo; Medições, item 7).
- Vigia: já olha o servidor (seção "Vigia"). Fila do tablet: `scripts/fila-tablet.sh` (dono, quem espera, há quanto tempo).

**Pendências da virada (todas resolvidas em 22/12):**
- `scripts/18-imagem-publica.py` (chamado pelo `17 instavel`) não usa mais o `mkimage` do `br-out-weston`: o cabeçalho
  legado do U-Boot (64 bytes) é escrito em Python (`uimage_ramdisk`), conferido byte a byte com o `mkimage` (mesmo
  `SOURCE_DATE_EPOCH`) e lido de volta pelo `mkimage -l`. Sem dependência de build nenhum.
- `17 fontes` (legal-info): `scripts/03s-build-servidor.sh legal-info` gera no servidor; o 17 lê de lá (`LEGAL_INFO=host:caminho`).
  `ENSAIO=1` só monta as partes e mostra o tamanho, sem enviar.
- Vigia com a parte do servidor: aplicada e religada.
- A loja do NAS só recebe o catálogo e os pacotes dele; versões antigas não são apagadas (igual ao fluxo do notebook).

O build do notebook (`br-out-weston`, ~19 GB) **fica** até o Alan decidir (`.tar.zst` em `backups/build-cache/` ou apagar).
Atenção se ele voltar a ser usado: o target dele tem os 75 arquivos vazados da Medição 1 (OpenSSH servidor etc.).

## 22/12 — limpeza do build do notebook (autorizada pelo Alan)
- Apagados `build/` (16 GB), `target/` (1,2 GB) e `per-package/` de `~/build/ainol-a13/br-out-weston`; disco do notebook 86% → 64% (27 GB livres).
- Mantidos: `host/` (toolchain `arm-linux-gcc` + sysroot para iterar ao vivo, `mkimage` do 04, `arm-linux-gdb`) e `images/`.
- Guardado no NAS: `backups/build-cache/br-out-weston-notebook-20261222-1645-essencial.tar.zst` (.config do Buildroot e do kernel,
  vmlinux, System.map, estacao-*, loja-info.json). Imagens do último build já estavam em `build/linux-leve/`; a loja em `loja/`.
- Antes de apagar: conferido que o NAS tem o código mais novo (a cópia `buildroot-ext-k612` do notebook só tinha versões mais velhas e o
  `sed` automático do DTS feito pelo 03).
- Consequência: core de app de imagem feita no notebook (até 20261222-1645) perdeu o binário não despojado de `build/<pkg>`; para os
  builds do servidor, usar `/srv/build/br-out-weston/build/<pkg>` lá. `scripts/icones-loja.py` aceita `ICONES_BUILD=` (fontes baixados).
