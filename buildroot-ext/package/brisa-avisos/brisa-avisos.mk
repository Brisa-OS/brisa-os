################################################################################
# brisa-avisos — Brisa Avisos (C14, docs/28): comando "aviso" (alarmes, bateria, backup, Monitor e loja avisam) e o
# app "avisos" (lista com os não lidos realçados + balão no alto da tela). 0.1 21/12/2026. Vai NA IMAGEM (o comando
# precisa existir para quem avisa). avisos-teste: teste automático (relatório /tmp/avisos-teste.txt).
################################################################################
BRISA_AVISOS_VERSION = 0.2
BRISA_AVISOS_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-avisos/src
BRISA_AVISOS_SITE_METHOD = local
BRISA_AVISOS_LICENSE = GPL-3.0+
BRISA_AVISOS_DEPENDENCIES = xlib_libX11 xlib_libXtst xlib_libXi cairo host-pkgconf
define BRISA_AVISOS_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/avisos $(@D)/avisos.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/avisos-teste $(@D)/avisos-teste.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo x11 xtst xi) -lm $(TARGET_LDFLAGS)
endef
define BRISA_AVISOS_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/avisos $(TARGET_DIR)/usr/bin/avisos
	$(INSTALL) -D -m 0755 $(@D)/avisos-teste $(TARGET_DIR)/usr/bin/avisos-teste
	$(INSTALL) -D -m 0755 $(@D)/aviso $(TARGET_DIR)/usr/bin/aviso
	$(INSTALL) -D -m 0644 $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-avisos/avisos.desktop $(TARGET_DIR)/usr/share/applications/avisos.desktop
	$(INSTALL) -D -m 0644 $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-avisos/extra/avisos.png $(TARGET_DIR)/usr/share/estacao/icones/avisos.png
	$(INSTALL) -D -m 0644 $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-avisos/extra/32/avisos.png $(TARGET_DIR)/usr/share/estacao/icones/32/avisos.png
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-avisos/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/avisos.txt || exit 1; \
	done
endef
$(eval $(generic-package))
