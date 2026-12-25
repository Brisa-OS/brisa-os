# aviso-janela (F6, fork C): título e texto de exemplo (bateria fraca); tela 1 = texto longo.
TELAS="0 1"
previa_app() {
  if [ "$tl" = 1 ]; then
    AVISO_JANELA_PNG=$p AVISO_JANELA_W=$W AVISO_JANELA_H=$H "$B/aviso-janela" "Atualização do sistema interrompida" "A atualização do sistema não terminou porque a bateria ficou abaixo de 60% no meio da cópia. O sistema anterior continua ativo e nada foi perdido. Ligue o carregador, espere a bateria passar de 60% e toque em Atualizar agora em Configurações, Atualizações. Se o problema voltar, veja o registro em /tmp/atualiza-sistema.log ou peça ajuda."
  else
    AVISO_JANELA_PNG=$p AVISO_JANELA_W=$W AVISO_JANELA_H=$H "$B/aviso-janela"
  fi
}
