################################################################################
# brisa-contatos — Brisa Contatos (C15, docs/28): agenda em vCard local (/root/Contatos), lista, busca, ficha,
# editar, importar .vcf do celular. 0.1 21/12/2026. contatos-teste: teste automático (/tmp/contatos-teste.txt). App da loja.
################################################################################
BRISA_CONTATOS_VERSION = 0.1
BRISA_CONTATOS_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-contatos/src
BRISA_CONTATOS_SITE_METHOD = local
BRISA_CONTATOS_LICENSE = GPL-3.0+
BRISA_CONTATOS_DEPENDENCIES = xlib_libX11 xlib_libXtst xlib_libXi cairo host-pkgconf
define BRISA_CONTATOS_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/contatos $(@D)/contatos.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/contatos-teste $(@D)/contatos-teste.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo x11 xtst xi) -lm $(TARGET_LDFLAGS)
endef
define BRISA_CONTATOS_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/contatos $(TARGET_DIR)/usr/bin/contatos
	$(INSTALL) -D -m 0755 $(@D)/contatos-teste $(TARGET_DIR)/usr/bin/contatos-teste
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-contatos/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/contatos.txt || exit 1; \
	done
endef
$(eval $(generic-package))
