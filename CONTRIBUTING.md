🇧🇷 Português · [🇺🇸 English](CONTRIBUTING.en.md)

# Como contribuir

Obrigado pelo interesse no Brisa! O projeto é pequeno e feito com calma: toda ajuda conta, de um relato de defeito a
um tablet novo funcionando.

## Formas de ajudar

- **Relatar um defeito:** abra uma [*issue*](https://github.com/Brisa-OS/brisa-os/issues/new/choose) com o modelo
  "Defeito". Diga a versão (Configurações → Sobre, ou `/etc/estacao-versao`), a interface em uso, o que fez, o que
  esperava e o que aconteceu. Uma captura de tela (segure o botão Home) ajuda muito.
- **"Roda no meu tablet":** use o modelo "Outro aparelho". Processador, placa, tela, touch e Wi-Fi já ajudam quem
  vem depois ([compatibilidade](docs/15-compatibilidade.md), [portar](docs/16-portar-para-outra-placa.md)).
- **Ideia de app ou melhoria:** modelo "Ideia". Diga para que serve no dia a dia; o Brisa prefere poucas coisas que
  funcionam bem.
- **Tradução:** os catálogos ficam em `buildroot-ext/package/<app>/idiomas/<língua>.txt` (veja
  [`docs/19-idiomas.md`](docs/19-idiomas.md) e `scripts/idioma.py`).
- **Código:** *pull requests* são bem-vindos. Para algo grande, abra antes uma *issue* para conversar.

## Regras do projeto (resumo do [guia de apps](docs/10-guia-de-apps.md))

1. **Leveza em primeiro lugar:** entre duas soluções, a mais leve. Apps em C + cairo + Xlib com `estacao.h`
   (biblioteca [brisa-base](https://github.com/Brisa-OS/brisa-base)), sem toolkit.
2. **Feito para o toque:** alvos ≥ 44 px (área de toque maior que o desenho), tela cheia, nada que dependa de mouse ou
   teclado; campo sempre visível acima do teclado na tela.
3. **Nenhum app abre duas vezes** (`est_unico`), **senha nunca gravada** sem o usuário pedir, **CPU parada em
   repouso** (sem laços de espera; meça os processos criados em `/proc/stat`).
4. **Teste automático junto:** toda melhoria vem com um teste que roda no próprio tablet (toque virtual pelo
   `uinput`, `xdotool`, `captura`) e escreve PASSOU/FALHOU por passo.
5. **Imagem limpa:** apps da loja nunca entram na imagem do sistema (o build barra crescimento > 2 MB).
6. **Português primeiro**, inglês como opção, em textos, documentos e mensagens.

## Ambiente

```bash
git clone https://github.com/Brisa-OS/brisa-os && cd brisa-os
scripts/03-build-linux.sh          # Buildroot 2024.02 + kernel 6.12: imagem e pacotes da loja
scripts/04-fel-boot-linux.sh 5     # testa pela RAM, sem gravar nada (tablet em modo FEL)
```

Para iterar num app só, compile com a toolchain do Buildroot e rode o binário de `/tmp` no tablet por SSH; um
reinício volta ao sistema limpo. **Nunca grave a NAND para testar uma mudança pequena.**

## Pull requests

- Um assunto por PR, com a descrição do que muda e de como testou (no tablet ou no PC).
- Commits em português, no imperativo ou descritivos ("Loja: corrige ícone em retrato").
- Sem segredos: senhas, chaves, endereços da sua rede e dados pessoais ficam fora do repositório.
- Ao contribuir, você concorda em licenciar o código sob a licença da pasta (GPL-2.0 no sistema, GPL-3.0 nos apps,
  MIT no teclado) e em seguir o [código de conduta](CODE_OF_CONDUCT.md).
