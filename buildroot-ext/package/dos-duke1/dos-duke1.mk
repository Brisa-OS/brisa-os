################################################################################
# dos-duke1 — Duke Nukem 1 (shareware original da Apogee, zip SEM mudança; app da loja via dos-jogo). 19/12/2026.
# Licença: VENDOR.DOC da Apogee — distribuição gratuita/não comercial permitida do pacote completo no formato
# original. Fonte: espelho Apogee do FUNET (lista usada pelo game-data-packager do Debian). SHA256 no .hash.
################################################################################
DOS_DUKE1_VERSION = 1
DOS_DUKE1_SITE = http://ftp.funet.fi/pub/msdos/games/apogee
DOS_DUKE1_SOURCE = 1duke.zip
DOS_DUKE1_LICENSE = Apogee shareware (VENDOR.DOC)
DOS_DUKE1_LICENSE_FILES =
define DOS_DUKE1_EXTRACT_CMDS
	true
endef
define DOS_DUKE1_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0644 $(DOS_DUKE1_DL_DIR)/1duke.zip $(TARGET_DIR)/usr/share/estacao/dos/duke1.zip
	$(INSTALL) -D -m 0644 $(BR2_EXTERNAL_AINOL_PATH)/package/dos-duke1/dados/duke1.ini $(TARGET_DIR)/usr/share/estacao/dos/duke1.ini
endef
$(eval $(generic-package))
