#!/usr/bin/env python3
"""gera-guia.py <destino> (24/12): GUIA.md e GUIDE.en.md do brisa-os público.
Desde 24/12 o docs/ e o CLAUDE.md não vão para o GitHub (decisão do Alan). O guia público junta o que é genérico:
hardware (scripts/github/hardware*.md), compatibilidade (docs/15, docs/en/compatibility.md), portar (docs/16,
docs/en/porting.md) e resumos curtos da NAND, de como criar um app e dos idiomas. Sem infraestrutura de casa."""
import os, re, sys
P = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
def le(c): return open(os.path.join(P, c), encoding='utf-8').read()
def corpo(txt, titulo):
    """tira a 1ª linha de seletor e o título "# ", rebaixa os cabeçalhos um nível e põe o título novo"""
    ls = txt.split('\n'); out = []; achou = False
    for l in ls:
        if not achou:
            if l.startswith('# '): achou = True
            continue
        out.append('#' + l if l.startswith('#') else l)
    return f'## {titulo}\n' + '\n'.join(out).strip() + '\n'
def hardware(c):
    """só a tabela do bloco comum (o parágrafo de abertura e a linha final apontam para este guia)"""
    t = le(c); return '\n'.join(l for l in t.split('\n') if l.startswith('|')).strip() + '\n'
LINKS = [(r'\(en/compatibility\.md\)|\(compatibility\.md\)', '(#compatibility)'), (r'\(en/porting\.md\)|\(porting\.md\)', '(#porting-to-another-tablet)'),
         (r'\(15-compatibilidade\.md\)', '(#compatibilidade)'), (r'\(16-portar-para-outra-placa\.md\)', '(#portar-para-outro-tablet)'),
         (r'\(\.\./15-compatibilidade\.md\)', '(GUIA.md#compatibilidade)'), (r'\(\.\./16-portar-para-outra-placa\.md\)', '(GUIA.md#portar-para-outro-tablet)')]
TROCA = [("(ver `docs/11-nand-interna.md`)", "(ver [NAND interna](#nand-interna))"),
         ("(see `docs/11-nand-interna.md`, in Portuguese)", "(see [Internal NAND](#internal-nand))"),
         ("o diário (`docs/03-diagnostico-e-achados.md`) tem cada problema que tivemos", "o [CHANGELOG](CHANGELOG.md) resume cada problema que tivemos"),
         ("the project diary (`docs/03-diagnostico-e-achados.md`, in Portuguese) has", "the [CHANGELOG](CHANGELOG.en.md) sums up")]
def links(t):
    for a, b in TROCA: t = t.replace(a, b)
    for a, b in LINKS: t = re.sub(a, b, t)
    return t
PT = {'titulo': 'Guia do Brisa OS', 'sel': '🇧🇷 Português · [🇺🇸 English](GUIDE.en.md)',
 'intro': 'Tudo o que é preciso para entender o hardware, saber se o Brisa roda no seu tablet, portá-lo e escrever apps. O README tem a instalação e o build.',
 'hw': 'O Brisa OS foi feito e testado neste aparelho. Em outro hardware mudam o DTS, o U-Boot, os drivers e a calibração do touch; a interface, a loja e os apps não dependem dele.',
 'sec': ['Hardware', 'Compatibilidade', 'Portar para outro tablet', 'NAND interna', 'Criar um app', 'Idiomas'],
 'nand': '''## NAND interna

O sistema roda da memória interna (NAND Hynix H27UBG8T2BTR, 4 GB MLC), sem microSD:

- **Modo SLC:** a NAND MLC é usada só na página "rápida" de cada par (~2 GB úteis, muito mais confiável). O kernel precisa do
  esquema de pares da família Hynix BTR (patch em `patches/linux/`).
- **Boot:** SPL, U-Boot e kernel ficam fora do UBI (o U-Boot 2024.10 não entende o modo SLC). Cada parte é gravada em
  **blocos cheios**, preenchidos até o fim: a última página de um bloco MLC incompleto apodrece em dias.
- **UBI:** volumes `sistema` (seletor de boot), `sistema-a` e `sistema-b` (atualização A/B com volta automática) e `dados`.
- **Gravação:** só pelo modo FEL (cabo USB), com os scripts `13` (sistema), `14` (boot, lê de volta e compara) e `15` (tudo).
- **Atualização:** pela rede, no slot que não está em uso; kernel novo entra por `kexec`, sem cabo.
''',
 'app': '''## Criar um app

Os apps nativos são C + cairo + Xlib, com a biblioteca comum [brisa-base](https://github.com/Brisa-OS/brisa-base) (`estacao.h`):

- **Toque primeiro:** alvos de pelo menos 44 px (a zona de toque é maior que o desenho), tela cheia, nada que dependa de
  mouse ou teclado físico; o campo em edição fica sempre acima do teclado na tela.
- **Instância única:** tocar de novo no ícone traz a janela para a frente (`est_unico`); visualizadores trocam o arquivo.
- **Leve:** sem processos em laço; em repouso o app não acorda a CPU. Medir CPU e forks antes de publicar.
- **GPU (lima):** app GL desmonta tudo antes de sair (`glFinish`, texturas, renderer e janela); sair sem isso trava o próximo app GL.
- **Senhas:** nunca gravadas em disco; use o cofre do [brisa-senhas](https://github.com/Brisa-OS/brisa-senhas).
- **Teste automático:** cada app traz um teste que roda no tablet sem ninguém tocando (toque virtual pelo `uinput`,
  `xdotool`, `captura`) e escreve PASSOU/FALHOU por passo.
- **Loja:** o app vira uma receita em `buildroot-ext/loja/receitas/<id>.receita` (campos `PACOTE`, `REV`, `JANELA`, `UNICO`...);
  veja o guia "crie a sua loja" no [brisa-loja](https://github.com/Brisa-OS/brisa-loja).
''',
 'idi': '''## Idiomas

Português é a língua principal; o inglês é opção (Configurações → Tela → Idioma), trocada ao vivo, sem reiniciar.

- **C:** `idioma.h` (no brisa-base). O texto em português é a chave: `_("Memória")`. Em português não há catálogo (custo zero).
- **Shell:** `idioma.sh`, com `t_var VAR "Texto"` (só builtins, sem processo).
- **Catálogo:** um por programa, em `package/<app>/idiomas/en.txt` (linhas `português = inglês`); cada repositório leva a sua tradução.
- **Loja:** `NOME_en` e `DESCRICAO_en` na receita.
- Traduções novas são bem-vindas: veja o [CONTRIBUTING](CONTRIBUTING.md).
'''}
EN = {'titulo': 'Brisa OS guide', 'sel': '[🇧🇷 Português](GUIA.md) · 🇺🇸 English',
 'intro': 'Everything you need to understand the hardware, check whether Brisa runs on your tablet, port it and write apps. Installation and build are in the README.',
 'hw': 'Brisa OS was built and tested on this device. On other hardware the DTS, U-Boot, drivers and touch calibration change; the interface, the store and the apps do not depend on it.',
 'sec': ['Hardware', 'Compatibility', 'Porting to another tablet', 'Internal NAND', 'Writing an app', 'Languages'],
 'nand': '''## Internal NAND

The system runs from internal storage (Hynix H27UBG8T2BTR NAND, 4 GB MLC), with no microSD:

- **SLC mode:** the MLC NAND uses only the "fast" page of each pair (~2 GB usable, far more reliable). The kernel needs the
  Hynix BTR page-pairing scheme (patch in `patches/linux/`).
- **Boot:** SPL, U-Boot and kernel live outside UBI (U-Boot 2024.10 does not understand SLC mode). Each part is written in
  **full blocks**, padded to the end: the last page of an incomplete MLC block rots within days.
- **UBI:** volumes `sistema` (boot selector), `sistema-a` and `sistema-b` (A/B updates with automatic rollback) and `dados`.
- **Flashing:** only through FEL mode (USB cable), with scripts `13` (system), `14` (boot, read back and compared) and `15` (everything).
- **Updates:** over the network, into the slot not in use; a new kernel comes in through `kexec`, no cable.
''',
 'app': '''## Writing an app

Native apps are C + cairo + Xlib, using the shared library [brisa-base](https://github.com/Brisa-OS/brisa-base) (`estacao.h`):

- **Touch first:** targets of at least 44 px (the touch zone is larger than the drawing), full screen, nothing that needs a
  mouse or physical keyboard; the field being edited always stays above the on-screen keyboard.
- **Single instance:** tapping the icon again brings the window to the front (`est_unico`); viewers swap the file.
- **Light:** no busy loops; when idle the app does not wake the CPU. Measure CPU and forks before publishing.
- **GPU (lima):** a GL app tears everything down before exiting (`glFinish`, textures, renderer and window); skipping it hangs the next GL app.
- **Passwords:** never written to disk; use the vault in [brisa-senhas](https://github.com/Brisa-OS/brisa-senhas).
- **Automated test:** every app ships a test that runs on the tablet with nobody touching it (virtual touch through `uinput`,
  `xdotool`, `captura`) and writes PASS/FAIL per step.
- **Store:** the app becomes a recipe in `buildroot-ext/loja/receitas/<id>.receita` (fields `PACOTE`, `REV`, `JANELA`, `UNICO`...);
  see the "create your own store" guide in [brisa-loja](https://github.com/Brisa-OS/brisa-loja).
''',
 'idi': '''## Languages

Portuguese is the main language; English is an option (Settings → Display → Language), switched live, no reboot.

- **C:** `idioma.h` (in brisa-base). The Portuguese text is the key: `_("Memória")`. Portuguese has no catalog (zero cost).
- **Shell:** `idioma.sh`, with `t_var VAR "Texto"` (builtins only, no process).
- **Catalog:** one per program, in `package/<app>/idiomas/en.txt` (lines `portuguese = english`); each repository carries its own translation.
- **Store:** `NOME_en` and `DESCRICAO_en` in the recipe.
- New translations are welcome: see [CONTRIBUTING](CONTRIBUTING.en.md).
'''}
def gera(L, hw, comp, port, nome):
    s = L['sec']; anc = lambda t: '#' + re.sub(r'[^\w\- ]', '', t.lower()).replace(' ', '-')
    toc = '\n'.join(f'{i+1}. [{t}]({anc(t)})' for i, t in enumerate(s))
    t = f"{L['sel']}\n\n# {L['titulo']}\n\n{L['intro']}\n\n{toc}\n\n## {s[0]}\n\n{L['hw']}\n\n{hardware(hw)}\n{links(corpo(le(comp), s[1]))}\n{links(corpo(le(port), s[2]))}\n{L['nand']}\n{L['app']}\n{L['idi']}"
    open(os.path.join(sys.argv[1], nome), 'w', encoding='utf-8').write(t)
gera(PT, 'scripts/github/hardware.md', 'docs/15-compatibilidade.md', 'docs/16-portar-para-outra-placa.md', 'GUIA.md')
gera(EN, 'scripts/github/hardware.en.md', 'docs/en/compatibility.md', 'docs/en/porting.md', 'GUIDE.en.md')
