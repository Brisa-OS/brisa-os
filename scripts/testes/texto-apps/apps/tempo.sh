# tempo (F6, fork A): tela 0 = sem dados; 1 = com o cache (formato do brisa-info: cidade=, agora=, d⇥…, h⇥…)
TELAS="0 1"
fixture_app() {
  mkdir -p "$X/tempo-cache"; t=$(date +%s)
  { printf 'cidade=São José dos Campos, São Paulo\natualizado=%s\nagora=27\t2\t1\t65\t29\t12\n' $t
    for i in 0 1 2 3 4 5 6; do printf 'd\t2026-12-%02d\t31\t19\t%d\t%d\t05:12\t18:47\n' $((24+i)) $((i*20 % 95)) $((i*15)); done
    for i in 0 1 2 3 4 5 6 7 8 9; do printf 'h\t%02dh\t%d\t%d\t%d\t1\n' $((14+i)) $((27-i)) $((i % 4)) $((i*10)); done
  } > "$X/tempo-cache/tempo.txt"
}
previa_app() { if [ "$tl" = 1 ]; then export INFO_CACHE=$X/tempo-cache; else export INFO_CACHE=$X/tempo-vazio; fi
  TEMPO_PNG=$p TEMPO_W=$W TEMPO_H=$H "$B/tempo"; }
