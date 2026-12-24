################################################################################
# brisa-monitor — Brisa Monitor: o tablet vigia as máquinas do homelab, sem servidor e sem agente (app da loja).
# 0.1 19/12/2026; 0.2 20/12: NetBox, 4 grupos, Proxmox, painel, monitor-teste.
# 2.0 22/12: Ligar (Wake-on-LAN, portas 9/7, relé), painel/quiosque com disponibilidade de 24 h, formulário de ativos,
#     reconhecer alerta, Central de avisos, visual da Loja 4.0, pt/en; monitor-teste com toque (uinput) + monitor-teste-rede.
################################################################################
BRISA_MONITOR_VERSION = 2.0
BRISA_MONITOR_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-monitor/src
BRISA_MONITOR_SITE_METHOD = local
BRISA_MONITOR_LICENSE = GPL-3.0+
BRISA_MONITOR_DEPENDENCIES = xlib_libX11 xlib_libXtst xlib_libXi cairo host-pkgconf
define BRISA_MONITOR_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/monitor $(@D)/monitor.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm -lpthread $(TARGET_LDFLAGS)
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/monitor-teste $(@D)/monitor-teste.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo x11 xtst xi) -lm $(TARGET_LDFLAGS)
endef
define BRISA_MONITOR_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/monitor $(TARGET_DIR)/usr/bin/monitor
	$(INSTALL) -D -m 0755 $(@D)/monitor-teste $(TARGET_DIR)/usr/bin/monitor-teste
	$(INSTALL) -D -m 0755 $(@D)/monitor-teste-rede $(TARGET_DIR)/usr/bin/monitor-teste-rede
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-monitor/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/monitor.txt || exit 1; \
	done
endef
$(eval $(generic-package))
