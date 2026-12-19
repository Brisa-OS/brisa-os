################################################################################
# dos-keen1 — Commander Keen 1 (shareware original da Apogee, zip SEM mudança; app da loja via dos-jogo). 19/12/2026.
# Licença: VENDOR.DOC da Apogee — distribuição gratuita/não comercial permitida do pacote completo no formato
# original. Fonte: espelho Apogee do FUNET (lista usada pelo game-data-packager do Debian). SHA256 no .hash.
################################################################################
DOS_KEEN1_VERSION = 1
DOS_KEEN1_SITE = http://ftp.funet.fi/pub/msdos/games/apogee
DOS_KEEN1_SOURCE = 1keen.zip
DOS_KEEN1_LICENSE = Apogee shareware (VENDOR.DOC)
DOS_KEEN1_LICENSE_FILES =
define DOS_KEEN1_EXTRACT_CMDS
	true
endef
define DOS_KEEN1_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0644 $(DOS_KEEN1_DL_DIR)/1keen.zip $(TARGET_DIR)/usr/share/estacao/dos/keen1.zip
	$(INSTALL) -D -m 0644 $(BR2_EXTERNAL_AINOL_PATH)/package/dos-keen1/dados/keen1.ini $(TARGET_DIR)/usr/share/estacao/dos/keen1.ini
endef
$(eval $(generic-package))
