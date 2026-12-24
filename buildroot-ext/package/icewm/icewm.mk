################################################################################
# icewm — gerenciador de janelas da interface Brisa Retrô (22/12/2026, F2 do docs/34-interfaces.md).
# IceWM 4.2.0 (LGPL-2.0) compilado enxuto: sem som, sem NLS, sem sessão (SM), sem fribidi, sem SVG, sem menus fdo
# (o menu Iniciar vem do menu-classico --icewm). Só o binário "icewm" vai para a imagem (icesh, icewmbg, icehelp e
# afins ficam de fora: a área de trabalho é a brisa-classica --retro). Tema "brisa-retro" e configuração próprios em
# /usr/share/icewm (arte nossa: scripts/gera-tema-retro.py).
################################################################################
ICEWM_VERSION = 4.2.0
ICEWM_SOURCE = icewm-$(ICEWM_VERSION).tar.lz
ICEWM_SITE = https://github.com/ice-wm/icewm/releases/download/$(ICEWM_VERSION)
ICEWM_LICENSE = LGPL-2.0
ICEWM_LICENSE_FILES = COPYING
ICEWM_DEPENDENCIES = host-pkgconf xlib_libX11 xlib_libXext xlib_libXrender xlib_libXft xlib_libXrandr xlib_libXinerama \
	xlib_libXcomposite xlib_libXdamage xlib_libXfixes xlib_libXcursor xlib_libXres fontconfig imlib2
ICEWM_CONF_OPTS = --disable-nls --disable-sm --disable-fribidi --disable-menus-fdo --disable-librsvg --disable-xpm \
	--disable-gdk-pixbuf --enable-xfreetype --with-icesound= --disable-debug --without-libintl-prefix
# -Os: o IceWM é C++ grande (~1,6 MB de código no x86); com -Os cabe melhor no limite de +2 MB da imagem
ICEWM_CONF_ENV = CXXFLAGS="$(TARGET_CXXFLAGS) -Os" CFLAGS="$(TARGET_CFLAGS) -Os" \
	ac_cv_func_malloc_0_nonnull=yes ac_cv_func_realloc_0_nonnull=yes
# o configure do IceWM roda programas de teste (strlcpy, strlcat, C++11) sem caminho para compilação cruzada:
# troca "rodar" por "ligar" só nesse trecho (glibc 2.38+ tem strlcpy; o g++ 13 é C++11+). Testado em 22/12.
define ICEWM_CRUZADO
	$(SED) '/checking for strlcpy/,/Need C++11/{s/if test "$$cross_compiling" = yes; then :/if false; then :/;s/ac_fn_cxx_try_run /ac_fn_cxx_try_link /}' $(@D)/configure
endef
ICEWM_POST_PATCH_HOOKS += ICEWM_CRUZADO
# só o binário principal (o "make" inteiro roda o genpref, que no cruzado não executa)
define ICEWM_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D)/src icewm
endef
define ICEWM_INSTALL_TARGET_CMDS
	# src/icewm é o invólucro do libtool; o binário de verdade fica em src/.libs
	if [ -f $(@D)/src/.libs/icewm ]; then b=$(@D)/src/.libs/icewm; else b=$(@D)/src/icewm; fi; \
		$(INSTALL) -D -m 0755 $$b $(TARGET_DIR)/usr/bin/icewm
	mkdir -p $(TARGET_DIR)/usr/share/icewm/themes/brisa-retro/taskbar $(TARGET_DIR)/usr/share/icewm/icons
	$(INSTALL) -m 0644 $(BR2_EXTERNAL_AINOL_PATH)/package/icewm/cfg/* $(TARGET_DIR)/usr/share/icewm/
	$(INSTALL) -m 0644 $(BR2_EXTERNAL_AINOL_PATH)/package/icewm/tema/brisa-retro/*.png $(BR2_EXTERNAL_AINOL_PATH)/package/icewm/tema/brisa-retro/default.theme \
		$(TARGET_DIR)/usr/share/icewm/themes/brisa-retro/
	$(INSTALL) -m 0644 $(BR2_EXTERNAL_AINOL_PATH)/package/icewm/tema/brisa-retro/taskbar/*.png $(TARGET_DIR)/usr/share/icewm/themes/brisa-retro/taskbar/
	$(INSTALL) -m 0644 $(BR2_EXTERNAL_AINOL_PATH)/package/icewm/icones/*.png $(TARGET_DIR)/usr/share/icewm/icons/
endef
$(eval $(autotools-package))
