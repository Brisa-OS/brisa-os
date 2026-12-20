################################################################################
# stratagus — motor livre de estratégia em tempo real (19/12/2026), base do StarCraft (Stargus) na loja.
# Commit fixo do master (a última versão marcada, 3.3.2, é de 2022 e não casa com o Stargus atual).
# Dependências próprias do projeto (Lua 5.1, tolua++, mdns, spiritless_po…) vêm do repositório
# Wargus/dependencies (submódulo "third-party", que o tarball do GitHub não traz).
################################################################################
STRATAGUS_VERSION = f9e030b2c7d22c5b5289d957d4e8ffb55dff5135
STRATAGUS_SITE = $(call github,Wargus,stratagus,$(STRATAGUS_VERSION))
STRATAGUS_DEPS_VERSION = f6d8876065510eeb713033e253e942d6785b8577
STRATAGUS_EXTRA_DOWNLOADS = https://github.com/Wargus/dependencies/archive/$(STRATAGUS_DEPS_VERSION).tar.gz
STRATAGUS_LICENSE = GPL-2.0
STRATAGUS_LICENSE_FILES = COPYING
STRATAGUS_SUPPORTS_IN_SOURCE_BUILD = NO
STRATAGUS_DEPENDENCIES = sdl2 sdl2_mixer sdl2_image libpng zlib bzip2 libogg libvorbis

define STRATAGUS_EXTRAI_DEPENDENCIAS
	mkdir -p $(@D)/third-party
	gzip -dc $(STRATAGUS_DL_DIR)/$(STRATAGUS_DEPS_VERSION).tar.gz | \
		$(TAR) -x --strip-components=1 -C $(@D)/third-party
endef
STRATAGUS_POST_EXTRACT_HOOKS += STRATAGUS_EXTRAI_DEPENDENCIAS

# tolua++ do notebook (gera os bindings Lua na hora do build; o do alvo é ARM e não roda aqui)
STRATAGUS_LUA51 = $(@D)/third-party/lua-5.1.5
define STRATAGUS_TOLUA_HOST
	mkdir -p $(@D)/host-tolua
	$(HOSTCC) -O2 -w -DLUA_USE_POSIX -I$(STRATAGUS_LUA51)/src -I$(STRATAGUS_LUA51)/toluapp-simple \
		-o $(@D)/host-tolua/toluapp $(STRATAGUS_LUA51)/toluapp-simple/*.c \
		$$(ls $(STRATAGUS_LUA51)/src/*.c | grep -v -e '/lua\.c$$' -e '/luac\.c$$' -e '/print\.c$$') -lm
endef
STRATAGUS_PRE_CONFIGURE_HOOKS += STRATAGUS_TOLUA_HOST

# leve: sem OpenMP (1 núcleo), sem vídeos Theora, sem stacktrace; Lua 5.1 embutido (estático)
STRATAGUS_CONF_OPTS = -DBUILD_VENDORED_LUA=ON -DSTRATAGUS_HOST_TOLUAPP=$(@D)/host-tolua/toluapp \
	-DBUILD_VENDORED_SDL=OFF -DBUILD_VENDORED_MEDIA_LIBS=OFF -DDOWNLOAD_FREEPATS=OFF \
	-DWITH_OPENMP=OFF -DWITH_THEORA=OFF -DWITH_STACKTRACE=OFF -DWITH_BZIP2=ON -DWITH_OGGVORBIS=ON \
	-DENABLE_DOC=OFF -DENABLE_DEV=OFF -DENABLE_UPX=OFF -DENABLE_STRIP=OFF -DBUILD_TESTING=OFF \
	-DGAMEDIR=/usr/bin -DBINDIR=/usr/bin \
	-DCMAKE_DISABLE_FIND_PACKAGE_OpenMP=ON -DCMAKE_DISABLE_FIND_PACKAGE_Theora=ON \
	-DCMAKE_DISABLE_FIND_PACKAGE_Doxygen=ON -DCMAKE_DISABLE_FIND_PACKAGE_StackTrace=ON \
	-DCMAKE_DISABLE_FIND_PACKAGE_SelfPackers=ON

# só o motor: fora o conversor png2stratagus e o manual
STRATAGUS_SEM_EXTRAS = usr/bin/png2stratagus usr/share/man/man6/stratagus.6
define STRATAGUS_TIRA_EXTRAS
	cd $(TARGET_DIR) && rm -f $(STRATAGUS_SEM_EXTRAS)
endef
STRATAGUS_POST_INSTALL_TARGET_HOOKS += STRATAGUS_TIRA_EXTRAS

$(eval $(cmake-package))
