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
