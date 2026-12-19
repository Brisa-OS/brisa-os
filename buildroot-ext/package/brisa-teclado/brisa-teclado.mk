################################################################################
# brisa-teclado — Brisa Teclados (completo, numérico e só letras; app da loja). 19/12/2026.
################################################################################
BRISA_TECLADO_VERSION = 0.1
BRISA_TECLADO_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-teclado/src
BRISA_TECLADO_SITE_METHOD = local
BRISA_TECLADO_LICENSE = GPL-3.0+
BRISA_TECLADO_DEPENDENCIES = xlib_libX11 xlib_libXtst cairo host-pkgconf
define BRISA_TECLADO_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) CC="$(TARGET_CC)" CFLAGS="$(TARGET_CFLAGS)" LDFLAGS="$(TARGET_LDFLAGS)" \
		PKG_CONFIG="$(PKG_CONFIG_HOST_BINARY)" ESTACAO="$(BR2_EXTERNAL_AINOL_PATH)/package/comum"
endef
define BRISA_TECLADO_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/brisa-teclado $(TARGET_DIR)/usr/bin/brisa-teclado
	# catálogos de tradução (19/12, docs/19-idiomas.md) → /usr/share/estacao/idiomas/<código>/brisa-teclado.txt
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-teclado/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/brisa-teclado.txt || exit 1; \
	done
endef
$(eval $(generic-package))
