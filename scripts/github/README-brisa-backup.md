🇧🇷 Português · [🇺🇸 English](README.en.md)

# Brisa Backup

**Cópia de segurança do tablet num NAS ou servidor, com um toque.** Mostra se o último backup está em dia, faz o
backup com progresso real, guarda os últimos 5 e restaura com confirmação. Senhas **nunca** entram no backup.

App nativo (C + cairo + Xlib) do **[Brisa OS](https://github.com/@DONO@/brisa-os)**, na loja do Brisa
("Backup no NAS", categoria **Utilitários**).

## O que faz

- **Cartão de estado:** em dia / antigo / falhou / cancelado / nenhum, com data, "há quanto tempo", tamanho e destino.
- **Fazer backup agora:** progresso real (arquivos já copiados ÷ total) e *Cancelar*, sem deixar arquivo parcial.
  O backup roda destacado: fechar o app não o interrompe e reabrir mostra o andamento.
- **O que entra** (9 itens, com o tamanho de cada um): configurações, Wi-Fi, lista de apps da loja, Documentos,
  Imagens, Música, Vídeos, Jogos e ROMs, outros arquivos pessoais.
- **Agenda:** desligada, diária ou semanal. O serviço faz o backup sozinho quando vence, com Wi-Fi e bateria ≥ 30%
  (ou na tomada), e avisa na central de avisos.
- **Restaurar:** escolhe um dos backups do destino, confirma, e os apps da loja da lista são reinstalados.
- **Destinos:** o NAS do app Arquivos, **SMB** (com domínio, para redes com AD), **SFTP** (senha ou chave; precisa do
  `sshfs`, que vem no app Ponte) ou **WebDAV**.
- **Senhas fora:** as senhas do NAS, da VPN e da Ponte não vão para o backup. A senha do destino fica só no tablet
  (`/mnt/sd/backup.conf`, permissão 600) e nunca é mostrada de volta na tela; pode vir do cofre **Brisa Senhas** (🔑).

## Conteúdo

| Arquivo | O quê |
|---|---|
| `src/backup-nas.c` | a tela (app de toque) e o modo `--agenda` |
| `src/backup-nas-motor` | o trabalho (shell): `salvar`, `testar`, `enviar`, `listar`, `restaurar`, `tamanhos` |
| `src/backup-nas-servico` | inicia a agenda no começo da sessão |
| `src/backup-nas-teste.c` | teste automático no tablet (toque virtual, relatório PASSOU/FALHOU) |
| `idiomas/en.txt` | catálogo de tradução para o inglês |
| `Config.in`, `backup-nas.mk` | pacote do Buildroot (BR2_EXTERNAL do `brisa-os`) |

Teste sem NAS: `BACKUP_SD=/tmp/sd BACKUP_CONF=/tmp/sd/backup.conf BACKUP_TESTE_DIR=/tmp/destino backup-nas-motor enviar`.

## Compilar

Dentro do `brisa-os`, pelo `scripts/03-build-linux.sh`. Fora dele, num Linux com X11 e cairo, com os cabeçalhos do
[brisa-base](https://github.com/@DONO@/brisa-base):

```bash
gcc -std=gnu99 -O2 -I<caminho do brisa-base> src/backup-nas.c $(pkg-config --cflags --libs cairo cairo-xlib x11) -lm -o backup-nas
```

@HARDWARE@

@AUTORES@

## Licença

GPL-3.0 ou posterior.
