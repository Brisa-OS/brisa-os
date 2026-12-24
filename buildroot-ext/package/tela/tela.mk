################################################################################
# tela — Navegador Brisa, antiga Tela Remota (cliente; app da loja desde 16/12, receita loja/receitas/tela.receita)
################################################################################
TELA_VERSION = 0.8
# código do cliente: projeto à parte (projetos/brisa-tela/cliente); o scripts/03 copia projetos/ para $(BR2_EXTERNAL)/..
TELA_SITE = $(BR2_EXTERNAL_AINOL_PATH)/../projetos/brisa-tela/cliente
TELA_SITE_METHOD = local
TELA_LICENSE = GPL-3.0+
TELA_DEPENDENCIES = xlib_libX11 xlib_libXtst xlib_libXi cairo libegl libgles ffmpeg alsa-lib gstreamer1 gst1-plugins-base gst1-plugins-bad host-pkgconf

define TELA_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) CC="$(TARGET_CC)" CFLAGS="$(TARGET_CFLAGS)" LDFLAGS="$(TARGET_LDFLAGS)" \
		PKG_CONFIG="$(PKG_CONFIG_HOST_BINARY)" COMUM="$(BR2_EXTERNAL_AINOL_PATH)/package/comum"
endef
define TELA_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/tela $(TARGET_DIR)/usr/bin/tela
	$(INSTALL) -D -m 0755 $(@D)/tela-teste $(TARGET_DIR)/usr/bin/tela-teste
	$(INSTALL) -D -m 0755 $(@D)/despacho-teste $(TARGET_DIR)/usr/bin/despacho-teste
endef
$(eval $(generic-package))
