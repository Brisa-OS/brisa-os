🇧🇷 Português · [🇺🇸 English](SECURITY.en.md)

# Segurança

## Versões cobertas

| Versão | Recebe correções |
|---|---|
| Estável mais recente (*Latest* nas Releases) | ✅ |
| Instável (`instavel`) | ✅ (é onde a correção entra primeiro) |
| Estáveis anteriores | ❌ (atualize pela rede: Configurações → Atualizações) |

## Como relatar uma falha

**Não abra uma *issue* pública** para uma falha de segurança. Use o
[relato privado do GitHub](https://github.com/Brisa-OS/brisa-os/security/advisories/new) (aba *Security* →
*Report a vulnerability*). Diga a versão, o que é preciso para explorar (rede local, acesso físico…) e, se possível,
como reproduzir. Respondemos assim que der: o projeto é mantido por voluntários.

## O que já sabemos (modelo de ameaça)

O Brisa é um sistema para **uso pessoal em rede de casa**:

- o SSH (dropbear) só aceita chave e só sobe com a chave instalada pelo dono; a imagem pública vem **sem** chave;
- os serviços do servidor de casa (Navegador Brisa, Brisa YT, Brisa Info, Heroes Remoto) exigem **token** e devem
  ficar atrás de firewall, sem exposição à Internet (fora de casa, use VPN);
- o bloqueio com PIN protege contra uso casual, não contra quem tem o aparelho e um cabo USB (modo FEL);
- senhas de Wi-Fi ficam só como PSK derivado; senhas de NAS/VPN ficam no microSD do tablet com permissão 600.
