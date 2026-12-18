# $NetBSD$

DISTNAME=	td-system-tools-3.0.1
PKGNAME=	${DISTNAME:S/~//}
CATEGORIES=	net sysutils
MASTER_SITES=	https://www.nntb.no/~dreibh/system-tools/download/
EXTRACT_SUFX=	.tar.xz

MAINTAINER=	thomas.dreibholz@gmail.com
HOMEPAGE=	https://www.nntb.no/~dreibh/system-tools/
COMMENT=	Tools for basic system management and maintenance
LICENSE=	gnu-gpl-v3

USE_LANGUAGES=		c c++
USE_CXX_FEATURES=	c++20 filesystem
GCC_REQD+=		14
USE_TOOLS+=		bash bash:run pkg-config

DEPENDS+=		getopt-[0-9]*:../../misc/getopt

TEST_DEPENDS+=		bash-[0-9]*:../../shells/bash
TEST_DEPENDS+=		getopt-[0-9]*:../../misc/getopt

SHLIB_VER=		${DISTNAME:S/^td-system-tools-//:C/[^0-9.].*$//}
PLIST_SUBST+=		SHLIB_VER=${SHLIB_VER:Q}

EGDIR=			share/examples/${PKGBASE}

CMAKE_CONFIGURE_ARGS+=	-DCMAKE_INSTALL_SYSCONFDIR=${PKG_SYSCONFDIR}
CMAKE_CONFIGURE_ARGS+=	-DCMAKE_INSTALL_RPATH=${PREFIX}/lib

PKGCONFIG_OVERRIDE+=	src/libdisplaywidth/libdisplaywidth.pc.in
PKGCONFIG_OVERRIDE+=	src/libpropertyformatter/libpropertyformatter.pc.in
PKGCONFIG_OVERRIDE+=	src/libsysteminfo/libsysteminfo.pc.in

REPLACE_BASH+=		src/Configure-GRUB/configure-grub
REPLACE_BASH+=		src/Fingerprint-SSH-Keys/Fingerprint-SSH-Keys
REPLACE_BASH+=		src/GIMP-Scripts/gs-bumpmap
REPLACE_BASH+=		src/GIMP-Scripts/gs-caption
REPLACE_BASH+=		src/GIMP-Scripts/gs-clothify
REPLACE_BASH+=		src/GIMP-Scripts/gs-glossytext
REPLACE_BASH+=		src/GIMP-Scripts/gs-list-fonts
REPLACE_BASH+=		src/GIMP-Scripts/gs-list-gradients
REPLACE_BASH+=		src/GIMP-Scripts/gs-list-patterns
REPLACE_BASH+=		src/GIMP-Scripts/gs-mosaic
REPLACE_BASH+=		src/GIMP-Scripts/gs-oilify
REPLACE_BASH+=		src/GIMP-Scripts/gs-oldphoto
REPLACE_BASH+=		src/GIMP-Scripts/gs-resize-with-cropping
REPLACE_BASH+=		src/GIMP-Scripts/gs-test-gimp
REPLACE_BASH+=		src/Reset-Machine-ID/Reset-Machine-ID
REPLACE_BASH+=		src/System-Info/system-info.d/01-example
REPLACE_BASH+=		src/System-Info/system-info.d/09-hostname-example
REPLACE_BASH+=		src/System-Info/system-info.d/10-company-logo-example
REPLACE_BASH+=		src/System-Info/system-info.d/banner-helper
REPLACE_BASH+=		src/System-Maintenance/System-Maintenance
REPLACE_BASH+=		src/System-Maintenance/system-maintenance.d/XX-example
REPLACE_BASH+=		src/Try-Hard/try-hard
REPLACE_BASH+=		src/X509/check-certificate
REPLACE_BASH+=		src/X509/der2pem
REPLACE_BASH+=		src/X509/extract-pem
REPLACE_BASH+=		src/X509/make-test-certificates
REPLACE_BASH+=		src/X509/pem2der
REPLACE_BASH+=		src/X509/test-tls-connection

TEST_LIB_PATH=		${WRKSRC}/${CMAKE_BUILD_DIR}/src/libdisplaywidth:${WRKSRC}/${CMAKE_BUILD_DIR}/src/libpropertyformatter:${WRKSRC}/${CMAKE_BUILD_DIR}/src/libsysteminfo
TEST_ENV+=		LD_LIBRARY_PATH=${TEST_LIB_PATH}

.include "options.mk"

post-install:
.if !empty(USE_OPT_SYSTEM_INFO:Myes)
	${INSTALL_DATA_DIR} ${DESTDIR}${PREFIX}/${EGDIR}/system-info.d
	${MV} ${DESTDIR}${PKG_SYSCONFDIR}/system-info.conf \
		${DESTDIR}${PREFIX}/${EGDIR}/system-info.conf
	${MV} ${DESTDIR}${PKG_SYSCONFDIR}/system-info.d/banner-helper \
		${DESTDIR}${PREFIX}/${EGDIR}/system-info.d/banner-helper
.  if !empty(USE_OPT_SYSTEM_INFO_DEFAULT_BANNER:Myes)
	${MV} ${DESTDIR}${PKG_SYSCONFDIR}/system-info.d/01-example \
		${DESTDIR}${PREFIX}/${EGDIR}/system-info.d/01-example
.  endif
.  if !empty(USE_OPT_SYSTEM_INFO_IN_PROFILES:Myes)
	${INSTALL_DATA_DIR} ${DESTDIR}${PREFIX}/${EGDIR}/profile.d
	${MV} ${DESTDIR}${PKG_SYSCONFDIR}/profile.d/system-info.csh \
		${DESTDIR}${PREFIX}/${EGDIR}/profile.d/system-info.csh
	${MV} ${DESTDIR}${PKG_SYSCONFDIR}/profile.d/system-info.sh \
		${DESTDIR}${PREFIX}/${EGDIR}/profile.d/system-info.sh
.  endif
.endif
.if !empty(USE_OPT_SYSTEM_MAINTENANCE:Myes)
	${INSTALL_DATA_DIR} ${DESTDIR}${PREFIX}/${EGDIR}/system-maintenance.d
	${MV} ${DESTDIR}${PKG_SYSCONFDIR}/system-maintenance.d/XX-example \
		${DESTDIR}${PREFIX}/${EGDIR}/system-maintenance.d/XX-example
.endif
	${RM} -rf ${DESTDIR}${PKG_SYSCONFDIR}

do-test:
	${RUN} cd ${WRKSRC}/${CMAKE_BUILD_DIR} && \
		${SETENV} ${TEST_ENV} \
		PATH=${WRKDIR}/.tools/bin:${PREFIX}/bin:$${PATH} \
		ctest --output-on-failure -LE network

.include "../../devel/cmake/build.mk"
.include "../../mk/bsd.pkg.mk"
