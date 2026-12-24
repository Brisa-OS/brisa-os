include $(sort $(wildcard $(BR2_EXTERNAL_AINOL_PATH)/package/*/*.mk))

# MuPDF sem as fontes embutidas extras (CJK, Noto, SIL): a libmupdf caía de ~46 MB para alguns MB.
# Variável na linha de comando do make tem precedência sobre o XCFLAGS do ambiente.
MUPDF_MAKE_OPTS += XCFLAGS="$(TARGET_CFLAGS) -DTOFU -DTOFU_CJK -DTOFU_SIL -DTOFU_NOTO"

# libvncserver (Brisa VNC, 18/12): com o OpenSSL 3 o DES simples só existe no provedor "legacy"; a senha VNC
# (desafio DES) saía errada e todo login dava "password check failed". Cripto embutida da própria libvncserver.
LIBVNCSERVER_CONF_OPTS += -DWITH_OPENSSL=OFF -DWITH_GCRYPT=OFF

# SDL2_mixer com MP3 (Alan, 20/12: música do Heroes III pelo VCMI). O pacote do Buildroot passa --disable-music-mp3;
# o último argumento vale: liga só o dr_mp3 embutido (sem libmad/mpg123, ~60 KB a mais na bib-sdl2_mixer da Loja).
SDL2_MIXER_CONF_OPTS += --enable-music-mp3 --enable-music-mp3-drmp3 --disable-music-mp3-mpg123

# Dependências implícitas de SDL2 (21/12, achadas no 1º build do zero no servidor, docs/32): com o sdl2 no staging,
# o ffmpeg liga o SDL2 sozinho (libavdevice passa a exigir libSDL2, sem ffplay e sem dependência declarada) e o
# mpg123 prefere o sdl2 ao sdl 1.2 (o .mk só declara o sdl). No notebook isso não aparecia porque os dois foram
# compilados em 27/11, antes do sdl2 (08/12). O loja.py verificar barrava (musica-texto, tela, tocador, videos-hw, yt).
FFMPEG_CONF_OPTS += --disable-sdl2
MPG123_CONF_ENV += SDL_CFLAGS="`$(PKG_CONFIG_HOST_BINARY) --cflags sdl`" SDL_LIBS="`$(PKG_CONFIG_HOST_BINARY) --libs sdl`"

# Virada para o servidor (22/12, docs/32 "Medições"): o build do zero no servidor ligou sozinho o que a config atual
# permite, mas o notebook (pacotes base de 25/11) nunca usou. Para a imagem do servidor ser a mesma que o Alan testa:
# - cairo com GLESv2 (o .mk escolhe GL quando há libGL; com GL cada app nosso carrega a libGL do Mesa: +4 libs, +0,5 MB
#   mapeados; os apps usam só cairo-xlib);
# - chrony sem gnutls (NTS não é usado; o chronyd passava a carregar a gnutls, ~5,6 MB mapeados, só para o relógio).
CAIRO_CONF_OPTS += --disable-gl --enable-glesv2
CHRONY_CONF_OPTS += --without-gnutls --without-nettle   # nettle: o notebook usa o MD5 interno do chrony
