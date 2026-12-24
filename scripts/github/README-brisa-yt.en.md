🇺🇸 English · [🇧🇷 Português](README.md)

# Brisa YT

**YouTube on weak tablets.** All the heavy work happens on your own server: search, lists, thumbnails and a video that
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

> **Disclaimer.** A personal and educational project, **not affiliated with YouTube or Google** in any way. Users
> are responsible for following the [YouTube Terms of Service](https://www.youtube.com/t/terms) and respecting
> creators' rights. Brisa YT does not store or redistribute videos: it only adapts, on the fly, the video the user
> asked to watch. Do not use it to download, republish or distribute third-party content.
> Search and extraction use [yt-dlp](https://github.com/yt-dlp/yt-dlp) (a third-party project, licensed under the
> [Unlicense](https://github.com/yt-dlp/yt-dlp/blob/master/LICENSE)) and [FFmpeg](https://ffmpeg.org/) (LGPL/GPL).

## Features

- Home with *New*, *My channels* (from your account) and *Favourites*; Videos and Channels tabs; history with
  "continue watching"; settings for quality, order, Shorts and double tap.
- **Works without an account by default.** Optionally, the server can use a cookies file of **your own** in the
  Netscape format understood by yt-dlp (`/dados/cookies.txt` in the container's data volume; see the
  [yt-dlp FAQ](https://github.com/yt-dlp/yt-dlp/wiki/FAQ#how-do-i-pass-cookies-to-yt-dlp)). Your password never
  passes through Brisa YT.
- Small HTTP API with a token (`X-YT-Token`): search, channel, favourites, thumbnail, video, status.

## Parts

| Folder | Contents |
|---|---|
| `servidor/` | Docker server (Python + yt-dlp + ffmpeg), example `docker-compose.exemplo.yml`, yt-dlp updater, Docker firewall rules |
| `cliente/` | `yt` app for the tablet (C + cairo); playback goes through the Brisa Videos app |
| `loja/` | Brisa store recipe |
| `docs/` | design notes (in Portuguese) |

Setup: copy `servidor/docker-compose.exemplo.yml` to `docker-compose.yml`, put `YT_TOKEN=<long random text>` in
`/etc/brisa-yt/yt.env` (root, 600), open TCP 8097 only between the tablet and the server, and run
`sudo docker compose up -d --build`. On the tablet: `/mnt/sd/yt.conf` with `servidor=http://SERVER_IP:8097` and
`token=`. The token lives only on the server and on the tablet's SD card, never in the repository.

@HARDWARE@

@AUTORES@

## License

GPL-3.0 or later.
