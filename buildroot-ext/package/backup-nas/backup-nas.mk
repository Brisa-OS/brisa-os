################################################################################
# backup-nas: app "Backup no NAS" (Brisa Backup 2.0, 15/12): tela nativa + backup-nas-motor (vai pela loja)
################################################################################
BACKUP_NAS_VERSION = 2.1
BACKUP_NAS_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/backup-nas/src
BACKUP_NAS_SITE_METHOD = local
BACKUP_NAS_LICENSE = GPL-3.0+
BACKUP_NAS_DEPENDENCIES = xlib_libX11 cairo
define BACKUP_NAS_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/backup-nas $(@D)/backup-nas.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11) -lm $(TARGET_LDFLAGS)
endef
define BACKUP_NAS_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/backup-nas $(TARGET_DIR)/usr/bin/backup-nas
	$(INSTALL) -D -m 0755 $(@D)/backup-nas-motor $(TARGET_DIR)/usr/bin/backup-nas-motor
	# catálogos de tradução (15/12, docs/19-idiomas.md) → /usr/share/estacao/idiomas/<código>/backup-nas.txt
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/backup-nas/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/backup-nas.txt || exit 1; \
	done
endef
$(eval $(generic-package))
