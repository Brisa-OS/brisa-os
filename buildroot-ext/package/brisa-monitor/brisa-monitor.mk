################################################################################
# brisa-monitor — Brisa Monitor: o tablet vigia as máquinas do homelab, sem servidor e sem agente (app da loja).
# 0.1 19/12/2026; 0.2 20/12: NetBox, 4 grupos, Proxmox, painel, monitor-teste.
################################################################################
BRISA_MONITOR_VERSION = 0.2
BRISA_MONITOR_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/brisa-monitor/src
BRISA_MONITOR_SITE_METHOD = local
BRISA_MONITOR_LICENSE = GPL-3.0+
BRISA_MONITOR_DEPENDENCIES = xlib_libX11 cairo
define BRISA_MONITOR_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/monitor $(@D)/monitor.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm -lpthread $(TARGET_LDFLAGS)
endef
define BRISA_MONITOR_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/monitor $(TARGET_DIR)/usr/bin/monitor
	$(INSTALL) -D -m 0755 $(@D)/monitor-teste $(TARGET_DIR)/usr/bin/monitor-teste
endef
$(eval $(generic-package))
