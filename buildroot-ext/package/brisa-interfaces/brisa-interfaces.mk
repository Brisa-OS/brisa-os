################################################################################
# brisa-interfaces — Brisa Interfaces (22/12/2026, F0–F2 do docs/34-interfaces.md). Vai NA IMAGEM.
#   brisa-sessao     laço da sessão gráfica (WM + casca da interface escolhida; troca ao vivo por SIGHUP)
#   brisa-interface  escolher/trocar a interface (Configurações, tela de entrada, testes)
#   brisa-classica   Brisa Clássica: tela inicial + barra + cortina da BETA 0.6 (e --retro: área de trabalho da Retrô)
#   menu-classico    menu da Clássica (e --icewm: menu Iniciar da Retrô)
#   brisa-retro-wm   sobe o IceWM da Retrô (botão Iniciar no idioma)
#   interface-teste  teste automático (relatório /tmp/interface-teste.txt)
################################################################################
BRISA_INTERFACES_VERSION = 0.1
BRISA_INTERFACES_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-interfaces/src
BRISA_INTERFACES_SITE_METHOD = local
BRISA_INTERFACES_LICENSE = GPL-3.0+
BRISA_INTERFACES_DEPENDENCIES = xlib_libX11 cairo imlib2 host-pkgconf
define BRISA_INTERFACES_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/brisa-classica $(@D)/brisa-classica.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11 imlib2) -lm $(TARGET_LDFLAGS)
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/menu-classico $(@D)/menu-classico.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
endef
define BRISA_INTERFACES_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/brisa-classica $(TARGET_DIR)/usr/bin/brisa-classica
	$(INSTALL) -D -m 0755 $(@D)/menu-classico $(TARGET_DIR)/usr/bin/menu-classico
	for s in brisa-sessao brisa-interface brisa-retro-wm interface-teste retro-teste; do \
		$(INSTALL) -D -m 0755 $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-interfaces/scripts/$$s $(TARGET_DIR)/usr/bin/$$s || exit 1; \
	done
	for a in classica menu-classico; do \
		$(INSTALL) -D -m 0644 $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-interfaces/idiomas/$$a-en.txt $(TARGET_DIR)/usr/share/estacao/idiomas/en/$$a.txt || exit 1; \
	done
endef
$(eval $(generic-package))
