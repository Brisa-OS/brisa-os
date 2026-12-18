# idioma.sh — tradução nos scripts de shell da Brisa (15/12, prova de conceito; plano em docs/19-idiomas.md).
# Instalado em /usr/lib/estacao/idioma.sh. Uso:
#   IDIOMA_APP=carga . /usr/lib/estacao/idioma.sh     (lê o idioma uma vez; IDIOMA_APP = catálogo do script)
#   t_var tit "Bateria muito baixa"                   → $tit traduzido, SEM processo (use em serviços)
#   t_var msg "Restam {1}%. Conecte o carregador." "$c"   ({1}..{9} = argumentos, em qualquer ordem)
#   aviso "$(t 'Bateria esgotada')" ...               → imprime (cria um subshell: só fora de laços de serviço)
#   idioma_le                                         → relê o idioma (scripts que ficam rodando)
# Mesmo catálogo dos apps em C: /usr/share/estacao/idiomas/<código>/<app>.txt e comum.txt,
# linhas "texto em português<TAB>tradução". Português (padrão) = nenhum arquivo é lido, custo zero.
# Só builtins do ash (read, case, ${v#}, eval): nada de sed/grep por texto (CPU em repouso, ver CLAUDE.md).
_ID_PASTA=${ESTACAO_IDIOMAS:-/usr/share/estacao/idiomas}
idioma_le() {
  IDIOMA=${ESTACAO_IDIOMA:-}
  if [ -z "$IDIOMA" ]; then
    _id_f=/tmp/estacao.conf; [ -e /mnt/sd/lost+found ] && _id_f=/mnt/sd/estacao.conf   # = est_conf_arq()
    if [ -r "$_id_f" ]; then
      while IFS='=' read -r _id_k _id_v; do [ "$_id_k" = idioma ] && IDIOMA=$_id_v; done < "$_id_f"
    fi
  fi
  case $IDIOMA in [a-z][a-z]|[a-z][a-z][a-z]) ;; *) IDIOMA=pt ;; esac
  _ID_OK=   # catálogo recarregado na próxima tradução
}
_ID_NL='
'
# Carrega o catálogo UMA vez (na 1ª tradução), repartido em variáveis pelo tamanho do texto (_ID_L<n>).
# Medido no notebook (15/12), 300 textos: ler o arquivo a cada busca = ~20 ms (o "read" do ash lê byte a byte);
# uma variável só com ${v#*padrão} = 750 ms (o ash casa prefixos em tempo quadrático). Por tamanho, cada
# variável tem poucos textos e a busca fica em microssegundos.
_id_carrega() {
  _ID_OK=1
  [ "$IDIOMA" = pt ] && return 0
  for _id_a in "$_ID_PASTA/$IDIOMA/comum.txt" "$_ID_PASTA/$IDIOMA/${IDIOMA_APP:-comum}.txt"; do   # o do app por último: vence
    [ -r "$_id_a" ] || continue
    while IFS= read -r _id_l; do
      case $_id_l in '#'*) continue ;; *"	"?*) ;; *) continue ;; esac
      _id_k=${_id_l%%"	"*}
      eval "_ID_L${#_id_k}=\$_ID_NL\$_id_l\$_ID_L${#_id_k}"   # o mais novo na frente: vence o comum
    done < "$_id_a"
    [ "${IDIOMA_APP:-comum}" = comum ] && break
  done
  return 0   # (com "set -e" no script, um status 1 aqui o derrubaria)
}
t_var() {
  _tv_n=$1; _tv_s=$2; shift 2
  [ -n "$_ID_OK" ] || _id_carrega
  if [ "$IDIOMA" != pt ]; then
    eval "_tv_b=\$_ID_L${#_tv_s}"
    case $_tv_b in
      *"$_ID_NL$_tv_s	"*) _tv_r=${_tv_b#*"$_ID_NL$_tv_s	"}; _tv_s=${_tv_r%%"$_ID_NL"*} ;;
    esac
  fi
  _tv_i=1
  for _tv_a; do   # {1}, {2}...: troca todas as ocorrências (o argumento pode conter "{1}" sem laço infinito)
    _tv_o=
    while :; do
      case $_tv_s in *"{$_tv_i}"*) ;; *) break ;; esac
      _tv_o=$_tv_o${_tv_s%%"{$_tv_i}"*}$_tv_a; _tv_s=${_tv_s#*"{$_tv_i}"}
    done
    _tv_s=$_tv_o$_tv_s; _tv_i=$((_tv_i + 1))
  done
  eval "$_tv_n=\$_tv_s"
}
t() { t_var _t_saida "$@"; printf '%s\n' "$_t_saida"; }
idioma_le
