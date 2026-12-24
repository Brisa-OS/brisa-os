#!/bin/sh
# Sessão da estação. Desde 22/12 (docs/34-interfaces.md) o WM e a tela inicial vêm do brisa-sessao, conforme a
# interface escolhida (chave interface= do estacao.conf): Clássica, Completa (padrão: lancador + Matchbox),
# Sob Medida ou Retrô (IceWM). O lançador vigiado de 08/12 virou o laço da casca do brisa-sessao (mesmo log).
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
# área de transferência única: selecionar = copiar; colar com a tecla "Colar" do teclado (Shift+Insert)
# Copiar/Colar/Selecionar 2.0 (19/12): área de transferência única + gesto de toque longo, um daemon só
brisa-texto > /tmp/brisa-texto.log 2>&1 &
# botões físicos (volume, Home → alternador) direto do hardware, acima de qualquer app
teclas > /tmp/teclas.log 2>&1 &
# serviços dos apps da loja (23/12, ex.: agenda do Brisa Backup): cada um vai sozinho para o fundo, é instância única
# e sai se não tiver o que fazer; nada herda a sessão (fds fechados)
for s in /usr/lib/estacao/servicos/*; do [ -x "$s" ] && "$s" < /dev/null > /dev/null 2>&1; done
# WM + tela inicial da interface escolhida, vigiados; troca ao vivo por SIGHUP (brisa-interface trocar)
command -v brisa-sessao > /dev/null && exec brisa-sessao
# reserva (imagem sem o brisa-interfaces): o de antes
( while :; do lancador > /tmp/lancador.log 2>&1; grep -q "sem DISPLAY" /tmp/lancador.log && break; sleep 2; done ) &
exec matchbox-window-manager -theme $TEMA -use_titlebar yes -use_cursor no -use_dialog_mode static
