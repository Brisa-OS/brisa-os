################################################################################
# dos-jogo — scripts comuns dos jogos de DOS (dos-roda, dos-acha-exe, dos-jogo, conf). 19/12/2026.
# Antes viviam na raiz da receita "dosbox"; viraram pacote para os apps de jogo (dos-<id>) usarem também.
################################################################################
DOS_JOGO_VERSION = 1.0
DOS_JOGO_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/dos-jogo/src
DOS_JOGO_SITE_METHOD = local
DOS_JOGO_LICENSE = GPL-3.0+
define DOS_JOGO_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/usr/bin/dos-roda $(TARGET_DIR)/usr/bin/dos-roda
	$(INSTALL) -D -m 0755 $(@D)/usr/bin/dos-acha-exe $(TARGET_DIR)/usr/bin/dos-acha-exe
	$(INSTALL) -D -m 0755 $(@D)/usr/bin/dos-jogo $(TARGET_DIR)/usr/bin/dos-jogo
	$(INSTALL) -D -m 0644 $(@D)/usr/share/estacao/dosbox-jogo.conf $(TARGET_DIR)/usr/share/estacao/dosbox-jogo.conf
endef
$(eval $(generic-package))
