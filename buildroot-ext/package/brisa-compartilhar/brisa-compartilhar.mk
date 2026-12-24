################################################################################
# brisa-compartilhar — Brisa Compartilhar (C4, docs/28): celular ↔ tablet pelo navegador: mini servidor HTTP com código de 6 dígitos e QR.
# 0.1 21/12/2026. compartilhar-teste: teste automático no tablet (uinput; cliente HTTP próprio; /tmp/compartilhar-teste.txt). App da loja.
################################################################################
BRISA_COMPARTILHAR_VERSION = 0.1
BRISA_COMPARTILHAR_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-compartilhar/src
BRISA_COMPARTILHAR_SITE_METHOD = local
BRISA_COMPARTILHAR_LICENSE = GPL-3.0+
BRISA_COMPARTILHAR_DEPENDENCIES = xlib_libX11 xlib_libXtst xlib_libXi cairo libqrencode host-pkgconf
define BRISA_COMPARTILHAR_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/compartilhar $(@D)/compartilhar.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11 libqrencode) -lm $(TARGET_LDFLAGS)
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/compartilhar-teste $(@D)/compartilhar-teste.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo x11 xtst xi) -lm $(TARGET_LDFLAGS)
endef
define BRISA_COMPARTILHAR_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/compartilhar $(TARGET_DIR)/usr/bin/compartilhar
	$(INSTALL) -D -m 0755 $(@D)/compartilhar-teste $(TARGET_DIR)/usr/bin/compartilhar-teste
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-compartilhar/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/compartilhar.txt || exit 1; \
	done
endef
$(eval $(generic-package))
