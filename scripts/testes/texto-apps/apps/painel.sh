# painel (F6, fork C): painéis reais da loja (Ferramentas do sistema e Segurança).
TELAS="sistema seguranca"
previa_app() {
  RC="$NASP/buildroot-ext/loja/receitas"
  case $tl in sistema) f="$RC/ferramentas-sistema/raiz/usr/share/estacao/paineis/ferramentas-sistema.painel" ;;
              *) f="$RC/seguranca/raiz/usr/share/estacao/paineis/seguranca.painel" ;; esac
  PAINEL_PNG=$p PAINEL_W=$W PAINEL_H=$H "$B/painel" "$f"
}
