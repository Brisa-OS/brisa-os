################################################################################
# yt — Brisa YT (cliente; app da loja, receita loja/receitas/tv.receita). 17/12/2026.
################################################################################
YT_VERSION = 0.3
# código do cliente: projeto à parte (projetos/brisa-yt/cliente); o scripts/03 copia projetos/ para $(BR2_EXTERNAL)/..
YT_SITE = $(BR2_EXTERNAL_AINOL_PATH)/../projetos/brisa-yt/cliente
YT_SITE_METHOD = local
YT_LICENSE = GPL-3.0+
YT_DEPENDENCIES = xlib_libX11 cairo host-pkgconf

define YT_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) CC="$(TARGET_CC)" CFLAGS="$(TARGET_CFLAGS)" LDFLAGS="$(TARGET_LDFLAGS)" \
		PKG_CONFIG="$(PKG_CONFIG_HOST_BINARY)" ESTACAO="$(BR2_EXTERNAL_AINOL_PATH)/package/comum"
endef
define YT_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/yt $(TARGET_DIR)/usr/bin/yt
endef
$(eval $(generic-package))
