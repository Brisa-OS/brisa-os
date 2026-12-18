################################################################################
# camera — Brisa Câmera (16/12/2026; docs/25-camera.md)
################################################################################
CAMERA_VERSION = 1.0
CAMERA_SITE = $(BR2_EXTERNAL_AINOL_PATH)/package/camera/src
CAMERA_SITE_METHOD = local
CAMERA_LICENSE = GPL-3.0+
CAMERA_DEPENDENCIES = xlib_libX11 cairo jpeg libegl libgles
define CAMERA_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -O2 -Wall -I$(BR2_EXTERNAL_AINOL_PATH)/package/comum -o $(@D)/camera $(@D)/camera.c \
		$$($(PKG_CONFIG_HOST_BINARY) --cflags --libs cairo cairo-xlib x11 egl glesv2 libjpeg) -lm $(TARGET_LDFLAGS)
endef
define CAMERA_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/camera $(TARGET_DIR)/usr/bin/camera
	$(INSTALL) -D -m 0644 $(BR2_EXTERNAL_AINOL_PATH)/package/camera/raiz/usr/share/applications/camera.desktop \
		$(TARGET_DIR)/usr/share/applications/camera.desktop
	$(INSTALL) -D -m 0644 $(BR2_EXTERNAL_AINOL_PATH)/package/camera/raiz/usr/share/estacao/icones/camera.png \
		$(TARGET_DIR)/usr/share/estacao/icones/camera.png
	# catálogos de tradução (docs/19-idiomas.md) → /usr/share/estacao/idiomas/<código>/camera.txt
	for f in $(BR2_EXTERNAL_AINOL_PATH)/package/camera/idiomas/*.txt; do \
		$(INSTALL) -D -m 0644 $$f $(TARGET_DIR)/usr/share/estacao/idiomas/$$(basename $$f .txt)/camera.txt || exit 1; \
	done
endef
$(eval $(generic-package))
