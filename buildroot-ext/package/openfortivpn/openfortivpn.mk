OPENFORTIVPN_VERSION = 1.22.1
OPENFORTIVPN_SOURCE = v$(OPENFORTIVPN_VERSION).tar.gz
OPENFORTIVPN_SITE = https://github.com/adrienverge/openfortivpn/archive/refs/tags
OPENFORTIVPN_LICENSE = GPL-3.0+ with OpenSSL exception
OPENFORTIVPN_LICENSE_FILES = LICENSE LICENSE.OpenSSL
OPENFORTIVPN_AUTORECONF = YES
OPENFORTIVPN_DEPENDENCIES = openssl pppd host-pkgconf
# compilação cruzada: o configure não pode testar /proc, o pppd nem o resolvconf do host
OPENFORTIVPN_CONF_OPTS = --with-rt_dst=yes --with-pppd=/usr/sbin/pppd --enable-proc \
	--disable-resolvconf --with-resolvconf=DISABLED --without-systemdsystemunitdir
$(eval $(autotools-package))
