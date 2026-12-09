SVKBD_VERSION = 0.4.2
SVKBD_SOURCE = svkbd-$(SVKBD_VERSION).tar.gz
SVKBD_SITE = https://dl.suckless.org/tools
SVKBD_LICENSE = MIT
SVKBD_DEPENDENCIES = xlib_libX11 xlib_libXft xlib_libXtst xlib_libXinerama fontconfig
SVKBD_MAKE_OPTS = CC="$(TARGET_CC)" \
	X11INC="$(STAGING_DIR)/usr/include" X11LIB="$(STAGING_DIR)/usr/lib" \
	FREETYPEINC="$(STAGING_DIR)/usr/include/freetype2" \
	LAYOUT=mobile-intl PREFIX=/usr
define SVKBD_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) $(SVKBD_MAKE_OPTS)
endef
define SVKBD_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/svkbd-mobile-intl $(TARGET_DIR)/usr/bin/svkbd-mobile-intl
endef
$(eval $(generic-package))
