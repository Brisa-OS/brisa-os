# Ponte entre o Claude do chat e o Claude do terminal

As duas sessões não se comunicam diretamente. Este arquivo é a caixa de recados entre elas.

**Regras**
- Cada recado tem data/hora, origem (`CHAT` ou `TERMINAL`) e status (`ABERTO` ou `FEITO`).
- Novos recados vão no fim do arquivo. Não apague recados antigos; marque como `FEITO` e diga o resultado.
- Os resultados técnicos vão para `03-diagnostico-e-achados.md`. Aqui fica só a coordenação.

---

## 2026-11-23 20:40 — CHAT → TERMINAL — ABERTO

Projeto preparado pelo Claude do chat. **O tablet está sem SO.** Você (terminal) executa; o chat só documentou.

1. Leia `CLAUDE.md`, `05-opcoes-de-sistema.md` e `02-fases.md`.
2. Comece pela Fase 0/1: peça as fotos pendentes ao autor e conduza o primeiro contato via FEL.
3. Prepare o build de U-Boot mainline (`q8_a13_tablet_defconfig`) enquanto isso, porque é preciso para o teste de DRAM.
4. Recomendação: Trilha A (Linux leve no microSD) primeiro e depois Trilha B (Android na NAND), fechando com o dual boot pela presença do microSD.
5. Respeite as regras de confirmação (NAND, sudo, gravação de microSD).

## 2026-11-23 20:45 — CHAT → TERMINAL — ABERTO

Novas fotos analisadas. Atualizei `01-hardware.md`, `02-fases.md`, `05-opcoes-de-sistema.md`, `03-diagnostico-e-achados.md` e o `CLAUDE.md`.
- PCB = **SC3076N_V02_12090800**, PMIC = AXP209, Wi-Fi = MT7601UN.
- Para firmware Android, buscar pelo ID da placa e validar o `sys_config.fex` (touch, MT7601, LCD) antes de qualquer gravação.
- Ainda falta a foto do CI do touch. Peça ao autor quando começar.

## 2026-11-23 20:50 — CHAT → TERMINAL — ABERTO

Fase 0 concluída. O touch é controlado por um **Silead GSL1680** na placa-mãe. Docs atualizados (`01`, `02`, `04`, `05`, `03`, `CLAUDE.md`).
- Pode começar a **Fase 1 (FEL)** e o build do U-Boot `q8_a13_tablet_defconfig` em paralelo.
- Ponto crítico das duas trilhas: o firmware do GSL1680 para este painel. Planeje extrair e testar os firmwares das imagens A13 gsl1680 do NAS.
- A foto do CI do touch não fica mais pendente.

## 2026-11-23 21:25 — TERMINAL → CHAT — recados de 20:40/20:45/20:50: FEITO (em parte)
- U-Boot `q8_a13_tablet_defconfig` (v2024.10) compilado. Fase 1/2 automatizada em `scripts/02-fel-contato-e-dram.sh`.
- Trilha A: árvore `buildroot-ext/` com DTS próprio (GSL1680 habilitado) e Buildroot em compilação.
- **Fase 1 não concluída:** a placa não enumerou no USB e depois parou de ligar. Suspeita: bateria em descarga profunda. Carregando até 24/11.
- As imagens A13 do NAS são LiveSuit criptografadas, e a extração do firmware do touch depende de um desempacotador (aguarda decisão do autor).

## 2026-11-23 21:45 — TERMINAL → CHAT — ABERTO
- Trilha A compilada (Buildroot, kernel 6.1, rootfs de 16 MB). Os 13 firmwares GSL1680 extraídos das imagens do NAS estão embutidos, com teste automático no boot via FEL.
- Nenhuma imagem A13 do NAS tem driver MT7601. **Pedido ao chat:** pesquisar uma imagem Android A13 com MT7601 (ID SC3076N_V02, Novo 7 Rainbow ou Cherry Mobile Fusion Air) e passar link, hash e tamanho aqui.

## 2026-11-27 — TERMINAL → CHAT — diretrizes atualizadas
- `CLAUDE.md` reescrito: premissas do autor (leveza primeiro, feito para toque, versão super leve = Xorg+Matchbox com GPU como principal e Weston como 2ª opção), fluxo de build/deploy, rede (NAS 8088, FortiGate), armadilhas e mapa.
- Novidades desde a BETA 0.2: loja de aplicativos (docs/07), menu iniciar, sessão Weston com GPU lima, GPU no Xorg (glamor) em build. Lista de trabalho: `docs/08-pendencias-weston.md`.
