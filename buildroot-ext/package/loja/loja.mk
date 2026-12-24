################################################################################
# loja — Loja de aplicativos da Brisa. 4.0 (21/12/2026): busca, chips de categoria, cartões menores em 2 colunas,
# Novidades, botão Abrir, barra de progresso do download, ícones sob demanda (docs/07, seção "Loja 4.0").
# loja-teste: teste automático no tablet (uinput/XTest; relatório /tmp/loja-teste.txt), numa loja só do teste em /tmp.
################################################################################
LOJA_VERSION = 4.0
LOJA_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/loja/src
LOJA_SITE_METHOD = local
LOJA_LICENSE = GPL-3.0+
LOJA_DEPENDENCIES = xlib_libX11 xlib_libXtst xlib_libXi cairo host-pkgconf
LOJA_CFLAGS = $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum
define LOJA_BUILD_CMDS
	$(TARGET_CC) $(LOJA_CFLAGS) -o $(@D)/loja $(@D)/loja.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
	$(TARGET_CC) $(LOJA_CFLAGS) -o $(@D)/loja-teste $(@D)/loja-teste.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo x11 xtst xi) -lm $(TARGET_LDFLAGS)
endef
define LOJA_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/loja $(TARGET_DIR)/usr/bin/loja
	$(INSTALL) -D -m 0755 $(@D)/loja-teste $(TARGET_DIR)/usr/bin/loja-teste
	# catálogos de tradução (15/12, docs/19-idiomas.md) → /usr/share/estacao/idiomas/<código>/loja.txt
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/loja/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/loja.txt || exit 1; \
	done
endef
$(eval $(generic-package))
