################################################################################
# vnc — Brisa VNC (cliente de toque; app da loja, receita loja/receitas/vnc.receita). 18/12/2026.
################################################################################
VNC_VERSION = 0.1
VNC_SITE = $(BR2_EXTERNAL_AINOL_PATH)/../projetos/brisa-vnc/cliente
VNC_SITE_METHOD = local
VNC_LICENSE = GPL-3.0+
VNC_DEPENDENCIES = xlib_libX11 cairo libvncserver host-pkgconf
define VNC_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) CC="$(TARGET_CC)" CFLAGS="$(TARGET_CFLAGS)" LDFLAGS="$(TARGET_LDFLAGS)" \
		PKG_CONFIG="$(PKG_CONFIG_HOST_BINARY)" ESTACAO="$(BR2_EXTERNAL_AINOL_PATH)/package/comum"
endef
define VNC_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/vnc $(TARGET_DIR)/usr/bin/vnc
endef
$(eval $(generic-package))
