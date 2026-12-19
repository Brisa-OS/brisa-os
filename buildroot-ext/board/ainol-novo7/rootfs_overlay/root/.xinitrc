#!/bin/sh
# Sessão da estação (Matchbox). Barra de status, painel rápido e tela inicial: lancador.
# Teclado virtual: svkbd (tecla ⌨ da barra, painel rápido ou automático nos campos de texto).
# Diálogos fixos (dialog_mode static): arrastar janela com touch prendia o X/travava (24/11).
xset s off -dpms
# sem autorrepetição do X: o teclado virtual tem a sua (só ⌫, Del e setas); com ela, um "soltar" perdido
# virava "iiii..." sem parar (28/11)
xset r off
# modo escuro (Configurações): tema do Matchbox, terminal e apps GTK (Navegador, Editor)
TEMA=Estacao; GTKRC=/etc/gtk-2.0/gtkrc
if grep -qs '^tema=escuro' /mnt/sd/estacao.conf; then
  TEMA=EstacaoEscuro; GTKRC=/etc/gtk-2.0/gtkrc-escuro
fi
# o último arquivo vale: /tmp/gtkrc-fonte tem o tamanho do texto (gerado pelo aplicar-tema)
export GTK2_RC_FILES=$GTKRC:/tmp/gtkrc-fonte
# idioma (15/12, docs/19-idiomas.md, decisão D4): a imagem só gera o locale C.UTF-8 (BR2_GENERATE_LOCALE). Com ele
# xterm, htop, mc e sc-im mostram acentos certos; os programas de terceiros seguem em inglês nos dois idiomas (os
# números continuam com ponto: o LC_NUMERIC do C.UTF-8 é igual ao do C). Os apps da Brisa leem a chave "idioma".
export LANG=C.UTF-8
# SDL2 tem GLES2 e OpenGL (08/12, pelo XMoto): os jogos que usam o renderizador do SDL continuam no GLES2 (o testado)
export SDL_RENDER_DRIVER=opengles2
aplicar-tema --so-xrdb
# orientação salva (Configurações → Tela → Orientação; gira-tela, 19/12): antes do lançador, que já nasce na largura certa
gira-tela aplicar
sleep 1
# lançador vigiado (08/12): em 08/12 ele sumiu no boot sem deixar log (tela preta sem ícones, X e Matchbox vivos).
# Se sair, sobe de novo em 2 s e anota o código de saída em /mnt/sd/logs/lancador-saidas.log (139 = SIGSEGV,
# 137 = SIGKILL/OOM, 1 = sem DISPLAY). 5 saídas em menos de 30 s cada = desiste. Morre junto com a sessão.
( L=/mnt/sd/logs/lancador-saidas.log; [ -d /mnt/sd/logs ] || L=/tmp/lancador-saidas.log; rapidas=0
  while :; do
    ini=$(date +%s); lancador > /tmp/lancador.log 2>&1; rc=$?; dur=$(( $(date +%s) - ini ))
    { echo "$(date '+%F %T') lancador saiu rc=$rc após ${dur} s"; tail -5 /tmp/lancador.log; } >> $L
    grep -q "sem DISPLAY" /tmp/lancador.log && break
    if [ $dur -lt 30 ]; then rapidas=$((rapidas + 1)); else rapidas=0; fi
    [ $rapidas -ge 5 ] && { echo "$(date '+%F %T') desisto (5 saídas rápidas)" >> $L; break; }
    sleep 2
  done ) &
# área de transferência única: selecionar = copiar; colar com a tecla "Colar" do teclado (Shift+Insert)
# Copiar/Colar/Selecionar 2.0 (19/12): área de transferência única + gesto de toque longo, um daemon só
brisa-texto > /tmp/brisa-texto.log 2>&1 &
# botões físicos (volume, Home → alternador) direto do hardware, acima de qualquer app
teclas > /tmp/teclas.log 2>&1 &
exec matchbox-window-manager -theme $TEMA -use_titlebar yes -use_cursor no -use_dialog_mode static
