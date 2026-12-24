🇺🇸 English · [🇧🇷 Português](README.md)

# Brisa YT

**YouTube on weak tablets.** All the heavy work happens on a home server: search, lists, thumbnails and a video that
is already the right size for the tablet's hardware decoder. The tablet receives only text, 160×90 PNG thumbnails
(~12 KB) and H.264 + AAC video at the chosen height (180p to 720p).

Part of **[Brisa OS](https://github.com/@DONO@/brisa-os)**, a lightweight, touch-first Linux system for old tablets.

```
tablet: "yt" app (C + cairo)                   server: brisa-yt container (Python + yt-dlp + ffmpeg)
  search / favourite channels  --- text (TSV) --->   yt-dlp: search, channel videos, history
  thumbnails                   <--- PNG 160x90 ---   resized and cached
  play (Videos app, VPU)       <--- live Matroska -- H.264 at the requested height: remux only (almost no CPU);
                                                     otherwise x264 Baseline
```

## Features

- Home with *New*, *My channels* (from your account) and *Favourites*; Videos and Channels tabs; history with
  "continue watching"; settings for quality, order, Shorts and double tap.
- Optional YouTube account (Premium: no ads), through the cookies of a logged-in browser: your password never
  passes through Brisa YT.
- Small HTTP API with a token (`X-YT-Token`): search, channel, favourites, thumbnail, video, status.

## Parts

| Folder | Contents |
|---|---|
| `servidor/` | Docker server (Python + yt-dlp + ffmpeg), yt-dlp updater, Docker firewall rules, account login helper |
| `cliente/` | `yt` app for the tablet (C + cairo); playback goes through the Brisa Videos app |
| `loja/` | Brisa store recipe |
| `docs/` | design notes (in Portuguese) |

The token lives only on the server and on the tablet's SD card, never in the repository.

@HARDWARE@

@AUTORES@

## License

GPL-3.0 or later.
