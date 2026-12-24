#!/usr/bin/env bash
# tela-servidor-teste.sh [sobe|para|estado|log] — instância de TESTE do servidor da Tela Remota / Navegador (23/12/2026)
# no SERVIDOR-CASA, ao lado da de produção (brisa-tela, porta 8095), sem mexer nela:
#   contêiner brisa-tela-teste, imagem brisa-tela-servidor:teste, só em 127.0.0.1:8195 (o teste do PC roda na própria
#   máquina), perfil próprio (volume brisa-tela-teste_perfil), mesma rede brisa-tela_tela (o firewall DOCKER-USER que
#   barra a LAN vale também para ela). Token próprio em /srv/build/brisa-tela-teste/tela.env (600, gerado aqui, fora do
#   projeto) e o tela.conf do cliente de teste ao lado.
# "sobe" copia projetos/brisa-tela/servidor/ e reconstrói (cache do Docker: só as camadas que mudaram).
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}
R=/srv/build/brisa-tela-teste
case "${1:-sobe}" in
  sobe)
    rsync -a --delete --exclude 'docker-compose.yml' "$PROJ/projetos/brisa-tela/servidor/" "$SRV:$R/"
    ssh "$SRV" bash -s -- "$R" <<'EOS'
set -e
cd "$1"
if [ ! -f tela.env ]; then
  umask 077; t=$(head -c 24 /dev/urandom | base64 | tr -d '/+=' | head -c 32)
  printf 'TELA_TOKEN=%s\n' "$t" > tela.env
  printf 'servidor=http://127.0.0.1:8195/tela\ntoken=%s\n' "$t" > tela.conf
fi
cat > docker-compose.yml <<'EOF'
services:
  tela-teste:
    build: .
    image: brisa-tela-servidor:teste
    container_name: brisa-tela-teste
    restart: "no"
    env_file: ./tela.env
    environment: { TELA_LARG: "800", TELA_ALT: "424", TELA_QPS: "15", TELA_KBPS: "600", TELA_AUDIO: "opus" }
    ports: ["127.0.0.1:8195:8095"]
    volumes: [perfil:/home/tela/perfil]
    shm_size: "512m"
    tmpfs: ["/tmp:mode=1777,size=512m"]
    mem_limit: "2g"
    cpus: 3
    security_opt: ["no-new-privileges:true"]
    networks: [tela]
volumes:
  perfil:
networks:
  tela:
    external: true
    name: brisa-tela_tela
EOF
sudo nice -n 10 docker compose -p brisa-tela-teste up -d --build 2>&1 | tail -3
for i in $(seq 40); do curl -s -o /dev/null -w '%{http_code}' -H "X-Tela-Token: $(sed -n 's/^TELA_TOKEN=//p' tela.env)" http://127.0.0.1:8195/tela/estado | grep -q 200 && { echo "servidor de teste no ar ($i s)"; exit 0; }; sleep 1; done
echo "servidor de teste NÃO respondeu"; sudo docker logs --tail 20 brisa-tela-teste; exit 1
EOS
    ;;
  para) ssh "$SRV" "cd $R && sudo docker compose -p brisa-tela-teste down" ;;
  estado) ssh "$SRV" "cd $R && curl -s -H \"X-Tela-Token: \$(sed -n 's/^TELA_TOKEN=//p' tela.env)\" http://127.0.0.1:8195/tela/estado" ;;
  log) ssh "$SRV" "sudo docker logs --tail ${2:-40} brisa-tela-teste 2>&1" ;;
  *) echo "uso: $0 sobe|para|estado|log [n]"; exit 2 ;;
esac
