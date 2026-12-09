SC_IM_VERSION = 0.8.4
SC_IM_SOURCE = v$(SC_IM_VERSION).tar.gz
SC_IM_SITE = https://github.com/andmarti1424/sc-im/archive/refs/tags
SC_IM_LICENSE = BSD-4-Clause
SC_IM_LICENSE_FILES = LICENSE
SC_IM_DEPENDENCIES = ncurses host-bison host-pkgconf
# sem Lua/xlsx/xls (leveza): o Makefile detecta pelo pkg-config; LUA_PKGNAME vazio desliga o Lua
# CFLAGS/LDFLAGS pelo ambiente: o Makefile faz "CFLAGS +=" (na linha de comando anularia os -D dele)
SC_IM_MAKE_OPTS = CC="$(TARGET_CC)" YACC="$(HOST_DIR)/bin/bison -y" prefix=/usr LUA_PKGNAME=
define SC_IM_BUILD_CMDS
	$(TARGET_MAKE_ENV) CFLAGS="$(TARGET_CFLAGS) -std=gnu99" LDFLAGS="$(TARGET_LDFLAGS)" $(MAKE) -C $(@D)/src $(SC_IM_MAKE_OPTS)
endef
define SC_IM_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/src/sc-im $(TARGET_DIR)/usr/bin/sc-im
	$(INSTALL) -D -m 0644 $(@D)/src/doc $(TARGET_DIR)/usr/share/sc-im/sc-im_help
endef
$(eval $(generic-package))
