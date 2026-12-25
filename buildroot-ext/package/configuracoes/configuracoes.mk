CONFIGURACOES_VERSION = 3.1
CONFIGURACOES_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/configuracoes/src
CONFIGURACOES_SITE_METHOD = local
CONFIGURACOES_LICENSE = GPL-3.0+
CONFIGURACOES_DEPENDENCIES = xlib_libX11 xlib_libXtst xlib_libXi cairo imlib2 host-pkgconf
define CONFIGURACOES_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/configuracoes $(@D)/configuracoes.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11 imlib2) -lm $(TARGET_LDFLAGS)
	# 23/12: teste automático de Energia e bateria (energia-teste; toque virtual pelo uinput/XTest)
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/energia-teste $(@D)/energia-teste.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo x11 xtst xi) -lm $(TARGET_LDFLAGS)
	# 24/12 (3.0, docs/36 §6.3/§8.6): teste das Configurações 3.0 (config-teste) e de texto (texto-teste, sem X)
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/config-teste $(@D)/config-teste.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo x11 xtst xi) -lm $(TARGET_LDFLAGS)
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -o $(@D)/texto-teste $(@D)/texto-teste.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo) $(TARGET_LDFLAGS)
endef
define CONFIGURACOES_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/configuracoes $(TARGET_DIR)/usr/bin/configuracoes
	$(INSTALL) -D -m 0755 $(@D)/energia-teste $(TARGET_DIR)/usr/bin/energia-teste
	$(INSTALL) -D -m 0755 $(@D)/config-teste $(TARGET_DIR)/usr/bin/config-teste
	$(INSTALL) -D -m 0755 $(@D)/texto-teste $(TARGET_DIR)/usr/bin/texto-teste
	# catálogos de tradução (15/12, docs/19-idiomas.md): idiomas/<código>.txt → /usr/share/estacao/idiomas/<código>/configuracoes.txt
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/configuracoes/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/configuracoes.txt || exit 1; \
	done
endef
$(eval $(generic-package))
