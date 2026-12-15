# lote 3 de jogos (12/12). GTK2 (já usado por outros apps da loja); binários com prefixo "sgt-" (nomes curtos como
# "net" e "map" colidiriam com comandos do sistema). Sem ícones nem manual (o build deles roda os puzzles no PC).
SGT_PUZZLES_VERSION = 20261129.8291b01
SGT_PUZZLES_SOURCE = puzzles-$(SGT_PUZZLES_VERSION).tar.gz
SGT_PUZZLES_SITE = https://www.chiark.greenend.org.uk/~sgtatham/puzzles
SGT_PUZZLES_LICENSE = MIT
SGT_PUZZLES_LICENSE_FILES = LICENCE
SGT_PUZZLES_DEPENDENCIES = libgtk2 host-pkgconf
SGT_PUZZLES_CONF_OPTS = -DPUZZLES_GTK_VERSION=2 -DNAME_PREFIX=sgt-
$(eval $(cmake-package))
