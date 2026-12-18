include $(sort $(wildcard $(BR2_EXTERNAL_AINOL_PATH)/package/*/*.mk))

# MuPDF sem as fontes embutidas extras (CJK, Noto, SIL): a libmupdf caía de ~46 MB para alguns MB.
# Variável na linha de comando do make tem precedência sobre o XCFLAGS do ambiente.
MUPDF_MAKE_OPTS += XCFLAGS="$(TARGET_CFLAGS) -DTOFU -DTOFU_CJK -DTOFU_SIL -DTOFU_NOTO"

# libvncserver (Brisa VNC, 18/12): com o OpenSSL 3 o DES simples só existe no provedor "legacy"; a senha VNC
# (desafio DES) saía errada e todo login dava "password check failed". Cripto embutida da própria libvncserver.
LIBVNCSERVER_CONF_OPTS += -DWITH_OPENSSL=OFF -DWITH_GCRYPT=OFF
