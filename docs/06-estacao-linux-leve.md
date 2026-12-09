# Novo objetivo (24/11/2026): estação Linux leve para tarefas básicas

> Atualizado em 27/11: premissas (leveza, toque, duas alternativas) e estado atual em `CLAUDE.md`; lista de trabalho em `docs/08-pendencias-weston.md`.

O projeto da central multimídia da moto (Android Auto) **sai deste tablet** e vai para outro. Este vira um "PDA moderno": Linux mínimo, interface touch simples, apps nativos leves e serviços pesados processados no homelab (Proxmox), quando preciso. Base: documento de requisitos do autor (conversa com outro agente), filtrado para o hardware real.

## Hardware real (comprovado nos testes, não estimado)
| Item | Valor |
|---|---|
| SoC | Allwinner A13, Cortex-A8 **ARMv7-A, NEON + VFPv3**, armhf |
| CPU | single-core, **240–1008 MHz dinâmico** (schedutil; 1008@1,40 V após corrigir AXI/AHB no U-Boot, 24/11) |
| RAM | 512 MB DDR3 H5TQ2G83EFR-PBC a **384 MHz** (463 MB visíveis) + swap 512 MB no SD |
| Tela | 800×480, **DRM/KMS ok** (sun4i-drm) |
| GPU | Mali-400 MP1, **lima ativo** (Weston: "GL renderer Mali400"; glamor no Xorg em teste, 27/11) |
| Vídeo HW | VPU Cedar: driver mainline `cedrus` (H.264/MPEG-2) — **não testado** |
| Touch | GSL1680, ok, multitoque até 5 |
| Wi-Fi | MT7601U 2,4 GHz, ok |
| Armazenamento | microSD 2 GB (slot consertado: GND mal soldado) com swap + /root + logs + apps da loja / NAND 4 GB MLC (sem suporte bom; estudar no futuro) / boot via FEL |
| Kernel | mainline **6.12.119** LTS (desde a BETA 0.2; 6.1 arquivado) |

## Stack escolhida (Arquitetura A, dentro do Buildroot que já temos)
Todos os itens marcados com ✅ existem prontos no Buildroot 2024.02 (conferido).
- **Gráfico:** Xorg ✅ (modesetting/fbdev) + **Matchbox WM** ✅ + **matchbox-keyboard** ✅ + matchbox-panel/desktop ✅ (lançador). Sem compositor.
- **Navegação:** **NetSurf** ✅ (principal), **Dillo** ✅, **Links** ✅, **Lynx** ✅.
- **Arquivos/terminal:** PCManFM ✅, Midnight Commander ✅, xterm ✅, nano/vim ✅, htop ✅.
- **Documentos/mídia:** MuPDF ✅, feh ✅, mpv ✅, MPD + ncmpc/mpc ✅, alsa-utils ✅.
- **Rede/remoto:** OpenSSH ou Dropbear ✅, FreeRDP ✅ (thin client do homelab), x11vnc ✅, rsync ✅, WireGuard ✅, chrony ✅ (hora certa para o TLS), ca-certificates ✅.
- **E-mail:** mutt ✅ (claws-mail **não** existe no Buildroot).
- **Fora do Buildroot (pacote próprio, se valer):** LVGL (launcher próprio), newsboat, claws-mail, tigervnc viewer, rclone.
- **Toolkits para apps próprios:** FLTK ✅, SDL2 ✅, GTK2 ✅.

## Descartado/adiado para este hardware
Phosh, Plasma Mobile, GNOME Mobile, Lomiri (pesados); Firefox/Chromium locais; Hildon/Maemo Leste (exige trocar a base para Devuan, avaliar depois); Sxmo/Sway (Wayland; testar só depois do X11).

## Backend no homelab (fase posterior)
SearXNG, WRP/WebOne (navegação simplificada), FreshRSS/Miniflux, Kiwix, servidor RDP/VNC com navegador moderno, FFmpeg para transcodificação. Segurança: só via WireGuard, sem expor VNC/RDP, proxy autenticado e sem open-proxy.

## Plano
1. **Etapa 1:** Xorg + Matchbox + teclado virtual + NetSurf + xterm; medir RAM, boot e toque.
2. **Etapa 2:** apps do dia a dia (MuPDF, mpv, PCManFM, mutt, ssh, FreeRDP).
3. **Etapa 3:** launcher com ícones grandes (matchbox-desktop ou FLTK/LVGL próprio), bateria/Wi-Fi/relógio.
4. **Etapa 4:** backend no homelab.
5. Paralelo: consertar o slot microSD (boot sem PC) e retestar CPU > 624 MHz.

## Interfaces — avaliação para este hardware (24/11/2026)
| Interface | No Buildroot? | Situação |
|---|---|---|
| Matchbox (atual) | ✅ | ALFA 0.1; painel antigo com bugs (applets e desktop) → lançador e botões próprios |
| **Fluxbox** | ✅ | compilado; `sessao=fluxbox` (barra própria, menu no fundo, janelas móveis) |
| **Openbox** | ✅ | compilado; `sessao=openbox` |
| Enlightenment | ✅ (E moderno, sem Illume) | testar depois; est. 60–120 MB, software rendering |
| dwm + dmenu + **svkbd** (+ lisgd) | ❌ (pacotes próprios, pequenos) | SXMO-X11 descontinuado; svkbd = teclado touch, candidato a resolver o teclado |
| Weston / Cage / Sway (Wayland) | ✅ (+ mesa3d lima, seatd) | depende do DRM estável; weston-keyboard nativo |
| Compositor X: xcompmgr | ✅ | só opção de teste (sem GL no X = CPU) |
| GPE | ❌ | abandonado (~2010); referência |
| Hildon / Maemo Leste | ❌ (base Devuan) | bloqueado: não cabe na RAM via FEL; exige microSD/NAND |

Ordem proposta (após resolver a estabilidade): svkbd/dwm → Enlightenment → Weston+lima → Hildon (com armazenamento).
