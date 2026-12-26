################################################################################
# carga (06/12): energia — tela de carga com o tablet desligado (modo-carga), aviso na tela (aviso-janela; 22/12: era
# "aviso", que colidia com o comando da central Brisa Avisos e o sobrescrevia na imagem),
# guarda da bateria (aviso 5%, desliga 3%), desligar (apaga a marca do AXP), watchdog.
# 1.6 (25/12): vigia-x — vigia da sessão gráfica (X 60 s sem resposta ou GPU lima com erro fatal → log e reinício).
################################################################################
CARGA_VERSION = 1.7
CARGA_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/carga/src
CARGA_SITE_METHOD = local
CARGA_LICENSE = GPL-3.0+
CARGA_DEPENDENCIES = xlib_libX11 cairo libxcb
define CARGA_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -o $(@D)/modo-carga $(@D)/modo-carga.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo) -lm $(TARGET_LDFLAGS)
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/aviso $(@D)/aviso.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo x11) -lm $(TARGET_LDFLAGS)
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/menu-energia $(@D)/menu-energia.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo x11) -lm $(TARGET_LDFLAGS)
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -o $(@D)/vigia-x $(@D)/vigia-x.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs xcb) $(TARGET_LDFLAGS)
endef
define CARGA_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/modo-carga $(TARGET_DIR)/usr/sbin/modo-carga
	$(INSTALL) -D -m 0755 $(@D)/aviso $(TARGET_DIR)/usr/bin/aviso-janela
	$(INSTALL) -D -m 0755 $(@D)/menu-energia $(TARGET_DIR)/usr/bin/menu-energia
	$(INSTALL) -D -m 0755 $(@D)/desligar $(TARGET_DIR)/usr/bin/desligar
	$(INSTALL) -D -m 0755 $(@D)/guarda-bateria $(TARGET_DIR)/usr/sbin/guarda-bateria
	$(INSTALL) -D -m 0755 $(@D)/S03carga $(TARGET_DIR)/etc/init.d/S03carga
	$(INSTALL) -D -m 0755 $(@D)/S04watchdog $(TARGET_DIR)/etc/init.d/S04watchdog
	$(INSTALL) -D -m 0755 $(@D)/S97bateria $(TARGET_DIR)/etc/init.d/S97bateria
	$(INSTALL) -D -m 0755 $(@D)/vigia-boot $(TARGET_DIR)/usr/sbin/vigia-boot
	$(INSTALL) -D -m 0755 $(@D)/S99vigia $(TARGET_DIR)/etc/init.d/S99vigia
	$(INSTALL) -D -m 0755 $(@D)/vigia-x $(TARGET_DIR)/usr/sbin/vigia-x
	$(INSTALL) -D -m 0755 $(@D)/vigia-x-teste $(TARGET_DIR)/usr/bin/vigia-x-teste
	$(INSTALL) -D -m 0755 $(@D)/S99vigia-x $(TARGET_DIR)/etc/init.d/S99vigia-x
	# catálogos de tradução (15/12, docs/19-idiomas.md) → /usr/share/estacao/idiomas/<código>/carga.txt
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/carga/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/carga.txt || exit 1; \
	done
	# ícone de cortina (24/12, docs/36 §10.3; gerado por scripts/icones-cortina.py)
	$(INSTALL) -D -m 0644 $(BR2_EXTERNAL_AINOL_PATH)/package/carga/extra/cortina/sistema/desligar.png $(TARGET_DIR)/usr/share/estacao/cortina/sistema/desligar.png
endef
$(eval $(generic-package))
