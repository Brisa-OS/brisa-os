################################################################################
# menu-iniciar — Menu iniciar da Brisa. 3.0 (22/12/2026): busca no topo (sem acento, aproximada; package/comum/busca.h,
# a mesma da Loja 4.0), categorias em chips, Recentes + Favoritos + Todos, atalhos Loja/Configurações/Energia,
# ícones sob demanda. 3.1 (24/12, F4 "Menu clean", docs/36 §5): busca + ⏻ + ⋯, chip Todos, segurar = folha do app
# (Favoritar, Fixar no dock, Loja, Desinstalar), aba inicial menu_aba. menu-teste: teste automático no tablet (uinput/XTest; relatório /tmp/menu-teste.txt).
################################################################################
MENU_INICIAR_VERSION = 3.1
MENU_INICIAR_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/menu-iniciar/src
MENU_INICIAR_SITE_METHOD = local
MENU_INICIAR_LICENSE = GPL-3.0+
MENU_INICIAR_DEPENDENCIES = xlib_libX11 xlib_libXtst xlib_libXi cairo host-pkgconf
MENU_INICIAR_CFLAGS = $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum
define MENU_INICIAR_BUILD_CMDS
	$(TARGET_CC) $(MENU_INICIAR_CFLAGS) -o $(@D)/menu-iniciar $(@D)/menu-iniciar.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
	$(TARGET_CC) $(MENU_INICIAR_CFLAGS) -Wno-unused-function -o $(@D)/menu-teste $(@D)/menu-teste.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo x11 xtst xi) -lm $(TARGET_LDFLAGS)
endef
define MENU_INICIAR_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/menu-iniciar $(TARGET_DIR)/usr/bin/menu-iniciar
	$(INSTALL) -D -m 0755 $(@D)/menu-teste $(TARGET_DIR)/usr/bin/menu-teste
	# catálogos de tradução (15/12, docs/19-idiomas.md) → /usr/share/estacao/idiomas/<código>/menu-iniciar.txt
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/menu-iniciar/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/menu-iniciar.txt || exit 1; \
	done
endef
$(eval $(generic-package))
