# ponte (F6b, fork A): lista (SSH com nome comprido, SSH curto, RDP), formulário completo e formulário com foco no Servidor.
# Os servidores vêm de PONTE_CONF (fixture em $X/ponte); o /mnt/sd/ponte.conf não é lido nem gravado.
TELAS="lista form foco"
fixture_app() {
  mkdir -p $X/ponte
  printf 'ssh\tServidor de arquivos do homelab no porão\tservidor01.homelab.exemplo.com.br\t2222\tadministrador\t\nssh\tNAS\t192.168.0.30\t\troot\t\nrdp\tWindows do escritório\t192.168.0.40\t\tmaria.santos\t\n' > $X/ponte/ponte.conf
}
previa_app() { PONTE_CONF=$X/ponte/ponte.conf PONTE_TELA=$tl PONTE_PNG=$p PONTE_W=$W PONTE_H=$H "$B/ponte"; }
