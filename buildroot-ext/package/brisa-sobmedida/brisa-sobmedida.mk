################################################################################
# brisa-sobmedida — Brisa Sob Medida (23/12/2026, F4–F6 do docs/34-interfaces.md). Vai NA IMAGEM.
#   brisa-sobmedida  a casca (C99 + libxcb só): tela inicial em blocos, gaveta de apps, cortina, editor, gestos
#   sobmedida-prep   prepara os caches (atlas de fonte, ícones, fundo) com cairo/Imlib2, só quando faltam
#   sobmedida-teste  teste automático (relatório /tmp/sobmedida-teste.txt; o interface-teste chama)
################################################################################
BRISA_SOBMEDIDA_VERSION = 0.1
BRISA_SOBMEDIDA_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-sobmedida/src
BRISA_SOBMEDIDA_SITE_METHOD = local
BRISA_SOBMEDIDA_LICENSE = GPL-3.0+
BRISA_SOBMEDIDA_DEPENDENCIES = libxcb cairo imlib2 xlib_libX11 xlib_libXtst xlib_libXi host-pkgconf
BRISA_SOBMEDIDA_CFLAGS = $(TARGET_CFLAGS) -std=gnu99 -O2 -fno-math-errno -Wall -Wno-format-truncation -Wno-unused-function -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum

define BRISA_SOBMEDIDA_BUILD_CMDS
	$(TARGET_CC) $(BRISA_SOBMEDIDA_CFLAGS) -o $(@D)/brisa-sobmedida $(@D)/brisa-sobmedida.c \
		`$(PKG_CONFIG_HOST_BINARY) --cflags --libs xcb` -lm $(TARGET_LDFLAGS)
	$(TARGET_CC) $(BRISA_SOBMEDIDA_CFLAGS) -o $(@D)/sobmedida-prep $(@D)/sobmedida-prep.c \
		`$(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo imlib2` -lm $(TARGET_LDFLAGS)
	$(TARGET_CC) $(BRISA_SOBMEDIDA_CFLAGS) -o $(@D)/sobmedida-teste $(@D)/sobmedida-teste.c \
		`$(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo x11 xtst xi` -lm $(TARGET_LDFLAGS)
endef

define BRISA_SOBMEDIDA_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/brisa-sobmedida $(TARGET_DIR)/usr/bin/brisa-sobmedida
	$(INSTALL) -D -m 0755 $(@D)/sobmedida-prep $(TARGET_DIR)/usr/bin/sobmedida-prep
	$(INSTALL) -D -m 0755 $(@D)/sobmedida-teste $(TARGET_DIR)/usr/bin/sobmedida-teste
	$(INSTALL) -D -m 0644 $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-sobmedida/idiomas/en.txt $(TARGET_DIR)/usr/share/estacao/idiomas/en/sobmedida.txt
endef

$(eval $(generic-package))
