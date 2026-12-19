################################################################################
# dos-cosmo1 — Cosmo's Cosmic Adventure (shareware original da Apogee, zip SEM mudança; app da loja via dos-jogo). 19/12/2026.
# Licença: VENDOR.DOC da Apogee — distribuição gratuita/não comercial permitida do pacote completo no formato
# original. Fonte: espelho Apogee do FUNET (lista usada pelo game-data-packager do Debian). SHA256 no .hash.
################################################################################
DOS_COSMO1_VERSION = 1
DOS_COSMO1_SITE = http://ftp.funet.fi/pub/msdos/games/apogee
DOS_COSMO1_SOURCE = 1cosmo.zip
DOS_COSMO1_LICENSE = Apogee shareware (VENDOR.DOC)
DOS_COSMO1_LICENSE_FILES =
define DOS_COSMO1_EXTRACT_CMDS
	true
endef
define DOS_COSMO1_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0644 $(DOS_COSMO1_DL_DIR)/1cosmo.zip $(TARGET_DIR)/usr/share/estacao/dos/cosmo1.zip
	$(INSTALL) -D -m 0644 $(BR2_EXTERNAL_AINOL_PATH)/package/dos-cosmo1/dados/cosmo1.ini $(TARGET_DIR)/usr/share/estacao/dos/cosmo1.ini
endef
$(eval $(generic-package))
