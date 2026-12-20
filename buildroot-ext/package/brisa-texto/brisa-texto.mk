################################################################################
# brisa-texto — Copiar/Colar/Selecionar 2.2 (19/12/2026): substitui area-transf + toque-longo.
# brisa-texto-teste: teste automatizado do Selecionar no tablet (toque virtual pelo uinput; só roda à mão).
################################################################################
BRISA_TEXTO_VERSION = 2.2
BRISA_TEXTO_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-texto/src
BRISA_TEXTO_SITE_METHOD = local
BRISA_TEXTO_LICENSE = GPL-3.0+
BRISA_TEXTO_DEPENDENCIES = xlib_libX11 xlib_libXfixes xlib_libXtst xlib_libXext xlib_libXi cairo host-pkgconf
define BRISA_TEXTO_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/brisa-texto $(@D)/brisa-texto.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11 xfixes xtst xext xi) -lm $(TARGET_LDFLAGS)
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/brisa-texto-teste $(@D)/brisa-texto-teste.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11 xtst xi) -lm $(TARGET_LDFLAGS)
endef
# area-transf: nome antigo, para scripts que ainda chamem "area-transf --copia/--mostra"
define BRISA_TEXTO_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/brisa-texto $(TARGET_DIR)/usr/bin/brisa-texto
	$(INSTALL) -D -m 0755 $(@D)/brisa-texto-teste $(TARGET_DIR)/usr/bin/brisa-texto-teste
	ln -sf brisa-texto $(TARGET_DIR)/usr/bin/area-transf
endef
$(eval $(generic-package))
