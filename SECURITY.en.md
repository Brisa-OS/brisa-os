[🇧🇷 Português](SECURITY.md) · 🇺🇸 English

# Security

## Supported versions

| Version | Gets fixes |
|---|---|
| Latest stable (*Latest* in Releases) | ✅ |
| Unstable (`instavel`) | ✅ (fixes land here first) |
| Older stable versions | ❌ (update over the network: Settings → Updates) |

## Reporting a vulnerability

**Please do not open a public issue** for a security problem. Use
[GitHub private reporting](https://github.com/Brisa-OS/brisa-os/security/advisories/new) (*Security* tab → *Report a
vulnerability*). Include the version, what is needed to exploit it (local network, physical access…) and, if you can,
how to reproduce it. We answer as soon as we can: the project is maintained by volunteers.

## Known threat model

Brisa is a system for **personal use on a home network**:

- SSH (dropbear) accepts keys only and only starts with the owner's key installed; the public image ships **without** a key;
- home-server services (Navegador Brisa, Brisa YT, Brisa Info, Heroes Remote) require a **token** and should stay
  behind a firewall, never exposed to the Internet (use a VPN when away);
- the PIN lock protects against casual use, not against someone with the device and a USB cable (FEL mode);
- Wi-Fi passwords are stored only as derived PSK; NAS/VPN passwords stay on the tablet's microSD with mode 600.
