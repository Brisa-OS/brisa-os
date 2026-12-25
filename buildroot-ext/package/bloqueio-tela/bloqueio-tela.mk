################################################################################
# bloqueio-tela — Brisa Bloqueio com PIN (C7, docs/28). 0.1 21/12/2026. Vai NA IMAGEM (o energia chama ao apagar a
# tela). PIN só como hash (SHA-256 iterado com sal) em /root/.estacao/pin; desligado por padrão.
# Recuperação por SSH: bloqueio-tela --desliga. bloqueio-teste: teste automático (relatório /tmp/bloqueio-teste.txt).
################################################################################
BLOQUEIO_TELA_VERSION = 0.1
BLOQUEIO_TELA_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/bloqueio-tela/src
BLOQUEIO_TELA_SITE_METHOD = local
BLOQUEIO_TELA_LICENSE = GPL-3.0+
BLOQUEIO_TELA_DEPENDENCIES = xlib_libX11 xlib_libXtst xlib_libXi cairo host-pkgconf
define BLOQUEIO_TELA_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/bloqueio-tela $(@D)/bloqueio-tela.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/bloqueio-teste $(@D)/bloqueio-teste.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo x11 xtst xi) -lm $(TARGET_LDFLAGS)
endef
define BLOQUEIO_TELA_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/bloqueio-tela $(TARGET_DIR)/usr/bin/bloqueio-tela
	$(INSTALL) -D -m 0755 $(@D)/bloqueio-teste $(TARGET_DIR)/usr/bin/bloqueio-teste
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/bloqueio-tela/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/bloqueio.txt || exit 1; \
	done
	# ícone de cortina (24/12, docs/36 §10.3; gerado por scripts/icones-cortina.py)
	$(INSTALL) -D -m 0644 $(BR2_EXTERNAL_AINOL_PATH)/package/bloqueio-tela/extra/cortina/sistema/bloquear.png $(TARGET_DIR)/usr/share/estacao/cortina/sistema/bloquear.png
endef
$(eval $(generic-package))
