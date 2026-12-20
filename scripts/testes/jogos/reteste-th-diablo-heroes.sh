#!/bin/bash
cd "/media/intel-nas-dados/Embarcados/Tablets/Ainol Novo 7 Rainbow"
for t in 1 2 3; do
  until timeout 30 scripts/ssh-tablet.sh 'pidof Xorg >/dev/null' 2>/dev/null; do sleep 30; done
  timeout 30 scripts/ssh-tablet.sh 'p=$(cat /tmp/jogos-teste.pid 2>/dev/null); [ -n "$p" ] && kill $p 2>/dev/null; rm -f /tmp/jogos-teste.pid'
  echo "TENTATIVA $t $(date +%H:%M)"
  timeout 5400 scripts/jogos-teste.sh corsixth vcmi devilutionx > logs/reteste-$t.log 2>&1
  r=$(grep "^relatório:" logs/reteste-$t.log | cut -d' ' -f2-)
  if [ -n "$r" ] && ! grep -q "!! GPU" "$r" && grep -q RESUMO "$r"; then echo "OK $r"; grep -A5 RESUMO "$r"; break; fi
  echo "INVALIDA $t (${r:-sem relatório}): GPU ou queda; espero o tablet voltar"; sleep 120
done
echo "TESTE fim"
# alternador: fechar pelo ✕ (WM_DELETE → SIGTERM → XKillClient), com a lima conferida
scripts/ssh-tablet.sh 'mkdir -p /tmp/jogos-teste-bin; cat > /tmp/jogos-teste-bin/alternador-fecha.sh; chmod +x /tmp/jogos-teste-bin/alternador-fecha.sh' < scripts/testes/jogos/alternador-fecha.sh
timeout 300 scripts/ssh-tablet.sh 'timeout 280 flock /tmp/tablet-teste.lock sh /tmp/jogos-teste-bin/alternador-fecha.sh'
echo "ALTERNADOR fim"
