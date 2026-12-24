🇺🇸 English · [🇧🇷 Português](README.md)

# Brisa Info

**Weather, news, currency rates, radio and podcasts for weak tablets.** A small home server fetches the sources,
merges them, strips the HTML and converts the audio. The tablet receives only a few lines of text (tab-separated,
UTF-8) and plain MP3 that `mpg123` can play.

Part of **[Brisa OS](https://github.com/@DONO@/brisa-os)**, a lightweight, touch-first Linux system for old tablets.

```
tablet (C + cairo apps)                 server: brisa-info container (Python standard library + ffmpeg)
  Weather    --- /info/tempo ------->     Open-Meteo (no API key)
  News       --- /info/noticias ---->     RSS/Atom feeds, configurable
  Converter  --- /info/cambio ------>     public exchange-rate APIs, 1 h cache
  Radio      <-- live MP3 96 kbit/s --    Radio Browser + ffmpeg (AAC/HLS/HTTPS → MP3)
  Podcasts   <-- MP3 mono 64 kbit/s --    podcast RSS; the newest episodes are converted ahead of time
```

## Parts

| Folder | Contents |
|---|---|
| `servidor/` | Docker server (Python, no third-party modules, + ffmpeg), installer that creates the token and the firewall |
| `cliente/` | the four tablet apps (Weather, Radio, News, Converter) and the shared `info-cliente.h` |
| `loja/` | Brisa store recipes |
| `docs/` | design notes (in Portuguese) |

All routes need a token (`X-Info-Token`), which lives only on the server and on the tablet's SD card. The apps keep
the last good answer, so they still show something without network.

@HARDWARE@

@AUTORES@

## License

GPL-3.0 or later.
