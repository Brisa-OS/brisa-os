################################################################################
# vnc-servidor — Brisa VNC Servidor (liga/desliga o x11vnc; app da loja). 18/12/2026.
################################################################################
VNC_SERVIDOR_VERSION = 0.1
VNC_SERVIDOR_SITE = $(BR2_EXTERNAL_AINOL_PATH)/../projetos/brisa-vnc/compartilhar
VNC_SERVIDOR_SITE_METHOD = local
VNC_SERVIDOR_LICENSE = GPL-3.0+
VNC_SERVIDOR_DEPENDENCIES = xlib_libX11 cairo host-pkgconf
define VNC_SERVIDOR_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) CC="$(TARGET_CC)" CFLAGS="$(TARGET_CFLAGS)" LDFLAGS="$(TARGET_LDFLAGS)" \
		PKG_CONFIG="$(PKG_CONFIG_HOST_BINARY)" ESTACAO="$(BR2_EXTERNAL_AINOL_PATH)/package/comum"
endef
define VNC_SERVIDOR_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/vnc-servidor $(TARGET_DIR)/usr/bin/vnc-servidor
endef
$(eval $(generic-package))
