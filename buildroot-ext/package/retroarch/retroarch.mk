################################################################################
# RetroArch 1.19.1 (29/11): GLES2 por EGL no X11 (Mali-400/lima), menu RGUI (sem assets), ALSA.
# Sem Qt, Vulkan, Wayland, KMS, ffmpeg, rede (sem o "atualizador online": os núcleos vêm da loja).
# CROSS_COMPILE não pode ficar vazio (o configure põe -L/usr/lib64 do notebook); --enable-neon exige -mfpu=neon.
################################################################################
RETROARCH_VERSION = 1.19.1
RETROARCH_SITE = https://github.com/libretro/RetroArch/archive/refs/tags
RETROARCH_SOURCE = v$(RETROARCH_VERSION).tar.gz
RETROARCH_LICENSE = GPL-3.0+
RETROARCH_LICENSE_FILES = COPYING
# --disable-ssa (02/12): legendas ASS do ffmpeg; o configure achava a libass no staging (não declarada) e o
# retroarch não abria no tablet (libass.so.9 faltando)
RETROARCH_DEPENDENCIES = alsa-lib zlib xlib_libX11 xlib_libXext xlib_libXxf86vm libegl libgles

RETROARCH_CONF_OPTS = --prefix=/usr --enable-x11 --enable-egl --enable-opengles --disable-opengl1 \
	--disable-qt --disable-vulkan --disable-wayland --disable-kms --disable-ffmpeg --disable-networking \
	--disable-discord --disable-pulse --disable-oss --disable-jack --enable-alsa --disable-sdl --disable-sdl2 \
	--disable-freetype --disable-cg --disable-xmb --disable-ozone --disable-materialui --enable-rgui \
	--disable-videocore --disable-mali_fbdev --disable-caca --disable-libusb --disable-udev \
	--disable-mmap --disable-builtinmbedtls --disable-ssl --enable-zlib --disable-7zip --disable-cheevos \
	--disable-ssa --disable-update_cores --disable-update_assets --disable-online_updater --disable-v4l2 --enable-neon --enable-floathard

define RETROARCH_CONFIGURE_CMDS
	cd $(@D) && rm -rf config.cache && \
	$(TARGET_CONFIGURE_OPTS) \
	CROSS_COMPILE="$(TARGET_CROSS)" \
	CFLAGS="$(TARGET_CFLAGS) -mfpu=neon -I$(STAGING_DIR)/usr/include" \
	CXXFLAGS="$(TARGET_CXXFLAGS) -mfpu=neon" \
	LDFLAGS="$(TARGET_LDFLAGS) -L$(STAGING_DIR)/usr/lib" \
	PKG_CONF_PATH="$(PKG_CONFIG_HOST_BINARY)" \
	./configure $(RETROARCH_CONF_OPTS)
endef
define RETROARCH_BUILD_CMDS
	$(TARGET_CONFIGURE_OPTS) $(MAKE) CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" LD="$(TARGET_LD)" AR="$(TARGET_AR)" -C $(@D)
endef
define RETROARCH_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/retroarch $(TARGET_DIR)/usr/bin/retroarch
	$(INSTALL) -D -m 0755 $(RETROARCH_PKGDIR)/estacao/retroarch-sistema $(TARGET_DIR)/usr/bin/retroarch-sistema
	$(INSTALL) -D -m 0644 $(RETROARCH_PKGDIR)/estacao/retroarch.cfg $(TARGET_DIR)/usr/share/estacao/retroarch/retroarch.cfg
	$(INSTALL) -D -m 0644 $(RETROARCH_PKGDIR)/estacao/retroarch.conf $(TARGET_DIR)/usr/share/estacao/controles/retroarch.conf
endef
$(eval $(generic-package))
