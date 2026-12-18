# $NetBSD$

PKG_OPTIONS_VAR=		PKG_OPTIONS.td-system-tools

PKG_SUPPORTED_OPTIONS=		nls \
				td-system-tools-configure-grub \
				td-system-tools-fingerprint-ssh-keys \
				td-system-tools-get-system-info \
				td-system-tools-gimp-scripts \
				td-system-tools-gimp-scripts-examples \
				td-system-tools-libdisplaywidth \
				td-system-tools-libpropertyformatter \
				td-system-tools-libsysteminfo \
				td-system-tools-print-utf8 \
				td-system-tools-random-sleep \
				td-system-tools-reset-machine-id \
				td-system-tools-system-info \
				td-system-tools-system-info-default-banner \
				td-system-tools-system-info-examples \
				td-system-tools-system-info-in-profiles \
				td-system-tools-system-maintenance \
				td-system-tools-text-block \
				td-system-tools-try-hard \
				td-system-tools-unix-timestamp-tools \
				td-system-tools-x509-tools

PKG_SUGGESTED_OPTIONS=		${PKG_SUPPORTED_OPTIONS:Ntd-system-tools-configure-grub:Ntd-system-tools-gimp-scripts:Ntd-system-tools-gimp-scripts-examples}

.include "../../mk/bsd.options.mk"

PLIST_VARS+=			configure_grub \
				fingerprint_ssh_keys \
				get_system_info \
				gimp_scripts \
				gimp_scripts_examples \
				libdisplaywidth \
				libpropertyformatter \
				libsysteminfo \
				nls \
				print_utf8 \
				random_sleep \
				reset_machine_id \
				system_info \
				system_info_default_banner \
				system_info_examples \
				system_info_in_profiles \
				system_maintenance \
				text_block \
				try_hard \
				unix_timestamp_tools \
				x509_tools

# ====== Resolve option implications (matching CMakeLists.txt & FreeBSD) =====
USE_OPT_CONFIGURE_GRUB=			${"${PKG_OPTIONS:Mtd-system-tools-configure-grub}":?yes:no}
USE_OPT_FINGERPRINT_SSH_KEYS=		${"${PKG_OPTIONS:Mtd-system-tools-fingerprint-ssh-keys}":?yes:no}
USE_OPT_GET_SYSTEM_INFO=		${"${PKG_OPTIONS:Mtd-system-tools-get-system-info}":?yes:no}
USE_OPT_GIMP_SCRIPTS_EXAMPLES=		${"${PKG_OPTIONS:Mtd-system-tools-gimp-scripts-examples}":?yes:no}
USE_OPT_RESET_MACHINE_ID=		${"${PKG_OPTIONS:Mtd-system-tools-reset-machine-id}":?yes:no}
USE_OPT_SYSTEM_INFO_DEFAULT_BANNER=	${"${PKG_OPTIONS:Mtd-system-tools-system-info-default-banner}":?yes:no}
USE_OPT_SYSTEM_INFO_EXAMPLES=		${"${PKG_OPTIONS:Mtd-system-tools-system-info-examples}":?yes:no}
USE_OPT_SYSTEM_INFO_IN_PROFILES=	${"${PKG_OPTIONS:Mtd-system-tools-system-info-in-profiles}":?yes:no}
USE_OPT_SYSTEM_MAINTENANCE=		${"${PKG_OPTIONS:Mtd-system-tools-system-maintenance}":?yes:no}
USE_OPT_TRY_HARD=			${"${PKG_OPTIONS:Mtd-system-tools-try-hard}":?yes:no}
USE_OPT_X509_TOOLS=			${"${PKG_OPTIONS:Mtd-system-tools-x509-tools}":?yes:no}

.if !empty(PKG_OPTIONS:Mtd-system-tools-gimp-scripts) || !empty(USE_OPT_GIMP_SCRIPTS_EXAMPLES:Myes)
USE_OPT_GIMP_SCRIPTS=			yes
.else
USE_OPT_GIMP_SCRIPTS=			no
.endif

.if !empty(PKG_OPTIONS:Mtd-system-tools-system-info) || \
    !empty(USE_OPT_SYSTEM_INFO_DEFAULT_BANNER:Myes) || \
    !empty(USE_OPT_SYSTEM_INFO_EXAMPLES:Myes) || \
    !empty(USE_OPT_SYSTEM_INFO_IN_PROFILES:Myes)
USE_OPT_SYSTEM_INFO=			yes
.else
USE_OPT_SYSTEM_INFO=			no
.endif

.if !empty(PKG_OPTIONS:Mtd-system-tools-random-sleep) || !empty(USE_OPT_TRY_HARD:Myes)
USE_OPT_RANDOM_SLEEP=			yes
.else
USE_OPT_RANDOM_SLEEP=			no
.endif

.if !empty(PKG_OPTIONS:Mtd-system-tools-unix-timestamp-tools) || !empty(USE_OPT_X509_TOOLS:Myes)
USE_OPT_UNIX_TIMESTAMP_TOOLS=		yes
.else
USE_OPT_UNIX_TIMESTAMP_TOOLS=		no
.endif

.if !empty(PKG_OPTIONS:Mtd-system-tools-text-block) || !empty(USE_OPT_X509_TOOLS:Myes)
USE_OPT_TEXT_BLOCK=			yes
.else
USE_OPT_TEXT_BLOCK=			no
.endif

.if !empty(PKG_OPTIONS:Mtd-system-tools-print-utf8) || !empty(USE_OPT_SYSTEM_INFO:Myes) || !empty(USE_OPT_X509_TOOLS:Myes)
USE_OPT_PRINT_UTF8=			yes
.else
USE_OPT_PRINT_UTF8=			no
.endif

.if !empty(PKG_OPTIONS:Mtd-system-tools-libsysteminfo) || !empty(USE_OPT_GET_SYSTEM_INFO:Myes) || !empty(USE_OPT_SYSTEM_INFO:Myes)
USE_OPT_LIBSYSTEMINFO=			yes
.else
USE_OPT_LIBSYSTEMINFO=			no
.endif

.if !empty(PKG_OPTIONS:Mtd-system-tools-libpropertyformatter) || !empty(USE_OPT_SYSTEM_INFO:Myes) || !empty(USE_OPT_X509_TOOLS:Myes)
USE_OPT_LIBPROPERTYFORMATTER=		yes
.else
USE_OPT_LIBPROPERTYFORMATTER=		no
.endif

.if !empty(PKG_OPTIONS:Mtd-system-tools-libdisplaywidth) || !empty(USE_OPT_LIBPROPERTYFORMATTER:Myes) || !empty(USE_OPT_PRINT_UTF8:Myes)
USE_OPT_LIBDISPLAYWIDTH=		yes
.else
USE_OPT_LIBDISPLAYWIDTH=		no
.endif

# ====== Configure CMake flags, PLIST variables, and dependencies ============
.if !empty(USE_OPT_CONFIGURE_GRUB:Myes)
CMAKE_CONFIGURE_ARGS+=	-DWITH_CONFIGURE_GRUB=ON
PLIST.configure_grub=	yes
.else
CMAKE_CONFIGURE_ARGS+=	-DWITH_CONFIGURE_GRUB=OFF
.endif

.if !empty(USE_OPT_FINGERPRINT_SSH_KEYS:Myes)
CMAKE_CONFIGURE_ARGS+=		-DWITH_FINGERPRINT_SSH_KEYS=ON
PLIST.fingerprint_ssh_keys=	yes
.else
CMAKE_CONFIGURE_ARGS+=		-DWITH_FINGERPRINT_SSH_KEYS=OFF
.endif

.if !empty(USE_OPT_GET_SYSTEM_INFO:Myes)
CMAKE_CONFIGURE_ARGS+=	-DWITH_GET_SYSTEM_INFO=ON
PLIST.get_system_info=	yes
.else
CMAKE_CONFIGURE_ARGS+=	-DWITH_GET_SYSTEM_INFO=OFF
.endif

.if !empty(USE_OPT_GIMP_SCRIPTS:Myes)
CMAKE_CONFIGURE_ARGS+=	-DWITH_GIMP_SCRIPTS=ON
PLIST.gimp_scripts=	yes
DEPENDS+=		fontconfig-[0-9]*:../../fonts/fontconfig
DEPENDS+=		gimp>=3.0:../../graphics/gimp
DEPENDS+=		GraphicsMagick-[0-9]*:../../graphics/GraphicsMagick
DEPENDS+=		noto-ttf-[0-9]*:../../fonts/noto-ttf
DEPENDS+=		urw-fonts-[0-9]*:../../fonts/urw-fonts
.else
CMAKE_CONFIGURE_ARGS+=	-DWITH_GIMP_SCRIPTS=OFF
.endif

.if !empty(USE_OPT_GIMP_SCRIPTS_EXAMPLES:Myes)
CMAKE_CONFIGURE_ARGS+=		-DWITH_GIMP_SCRIPTS_EXAMPLES=ON
PLIST.gimp_scripts_examples=	yes
.else
CMAKE_CONFIGURE_ARGS+=		-DWITH_GIMP_SCRIPTS_EXAMPLES=OFF
.endif

.if !empty(USE_OPT_LIBDISPLAYWIDTH:Myes)
CMAKE_CONFIGURE_ARGS+=	-DWITH_LIBDISPLAYWIDTH=ON
PLIST.libdisplaywidth=	yes
.else
CMAKE_CONFIGURE_ARGS+=	-DWITH_LIBDISPLAYWIDTH=OFF
.endif

.if !empty(USE_OPT_LIBPROPERTYFORMATTER:Myes)
CMAKE_CONFIGURE_ARGS+=		-DWITH_LIBPROPERTYFORMATTER=ON
PLIST.libpropertyformatter=	yes
.else
CMAKE_CONFIGURE_ARGS+=		-DWITH_LIBPROPERTYFORMATTER=OFF
.endif

.if !empty(USE_OPT_LIBSYSTEMINFO:Myes)
CMAKE_CONFIGURE_ARGS+=	-DWITH_LIBSYSTEMINFO=ON
PLIST.libsysteminfo=	yes
.else
CMAKE_CONFIGURE_ARGS+=	-DWITH_LIBSYSTEMINFO=OFF
.endif

.if !empty(USE_OPT_PRINT_UTF8:Myes)
CMAKE_CONFIGURE_ARGS+=	-DWITH_PRINT_UTF8=ON
PLIST.print_utf8=	yes
.else
CMAKE_CONFIGURE_ARGS+=	-DWITH_PRINT_UTF8=OFF
.endif

.if !empty(USE_OPT_RANDOM_SLEEP:Myes)
CMAKE_CONFIGURE_ARGS+=	-DWITH_RANDOM_SLEEP=ON
PLIST.random_sleep=	yes
.else
CMAKE_CONFIGURE_ARGS+=	-DWITH_RANDOM_SLEEP=OFF
.endif

.if !empty(USE_OPT_RESET_MACHINE_ID:Myes)
CMAKE_CONFIGURE_ARGS+=	-DWITH_RESET_MACHINE_ID=ON
PLIST.reset_machine_id=	yes
.else
CMAKE_CONFIGURE_ARGS+=	-DWITH_RESET_MACHINE_ID=OFF
.endif

.if !empty(USE_OPT_SYSTEM_INFO:Myes)
CMAKE_CONFIGURE_ARGS+=	-DWITH_SYSTEM_INFO=ON
PLIST.system_info=	yes
DEPENDS+=		figlet-[0-9]*:../../misc/figlet
OWN_DIRS+=		${PKG_SYSCONFDIR}/system-info.d
CONF_FILES+=		${PREFIX}/${EGDIR}/system-info.conf \
			${PKG_SYSCONFDIR}/system-info.conf
CONF_FILES_PERMS+=	${PREFIX}/${EGDIR}/system-info.d/banner-helper \
			${PKG_SYSCONFDIR}/system-info.d/banner-helper \
			${REAL_ROOT_USER} ${REAL_ROOT_GROUP} 0755
.else
CMAKE_CONFIGURE_ARGS+=	-DWITH_SYSTEM_INFO=OFF
.endif

.if !empty(USE_OPT_SYSTEM_INFO_DEFAULT_BANNER:Myes)
CMAKE_CONFIGURE_ARGS+=			-DWITH_SYSTEM_INFO_DEFAULT_BANNER=ON
PLIST.system_info_default_banner=	yes
CONF_FILES_PERMS+=			${PREFIX}/${EGDIR}/system-info.d/01-example \
					${PKG_SYSCONFDIR}/system-info.d/01-example \
					${REAL_ROOT_USER} ${REAL_ROOT_GROUP} 0755
.else
CMAKE_CONFIGURE_ARGS+=			-DWITH_SYSTEM_INFO_DEFAULT_BANNER=OFF
.endif

.if !empty(USE_OPT_SYSTEM_INFO_EXAMPLES:Myes)
CMAKE_CONFIGURE_ARGS+=		-DWITH_SYSTEM_INFO_EXAMPLES=ON
PLIST.system_info_examples=	yes
.else
CMAKE_CONFIGURE_ARGS+=		-DWITH_SYSTEM_INFO_EXAMPLES=OFF
.endif

.if !empty(USE_OPT_SYSTEM_INFO_IN_PROFILES:Myes)
CMAKE_CONFIGURE_ARGS+=		-DWITH_SYSTEM_INFO_IN_PROFILES=ON
PLIST.system_info_in_profiles=	yes
OWN_DIRS+=			${PKG_SYSCONFDIR}/profile.d
CONF_FILES+=			${PREFIX}/${EGDIR}/profile.d/system-info.csh \
				${PKG_SYSCONFDIR}/profile.d/system-info.csh
CONF_FILES+=			${PREFIX}/${EGDIR}/profile.d/system-info.sh \
				${PKG_SYSCONFDIR}/profile.d/system-info.sh
.else
CMAKE_CONFIGURE_ARGS+=		-DWITH_SYSTEM_INFO_IN_PROFILES=OFF
.endif

.if !empty(USE_OPT_SYSTEM_MAINTENANCE:Myes)
CMAKE_CONFIGURE_ARGS+=		-DWITH_SYSTEM_MAINTENANCE=ON
PLIST.system_maintenance=	yes
OWN_DIRS+=			${PKG_SYSCONFDIR}/system-maintenance.d
CONF_FILES_PERMS+=		${PREFIX}/${EGDIR}/system-maintenance.d/XX-example \
				${PKG_SYSCONFDIR}/system-maintenance.d/XX-example \
				${REAL_ROOT_USER} ${REAL_ROOT_GROUP} 0755
.else
CMAKE_CONFIGURE_ARGS+=		-DWITH_SYSTEM_MAINTENANCE=OFF
.endif

.if !empty(USE_OPT_RESET_MACHINE_ID:Myes) || !empty(USE_OPT_SYSTEM_MAINTENANCE:Myes)
DEPENDS+=		sudo-[0-9]*:../../security/sudo
.endif

.if !empty(USE_OPT_TEXT_BLOCK:Myes)
CMAKE_CONFIGURE_ARGS+=	-DWITH_TEXT_BLOCK=ON
PLIST.text_block=	yes
.else
CMAKE_CONFIGURE_ARGS+=	-DWITH_TEXT_BLOCK=OFF
.endif

.if !empty(USE_OPT_TRY_HARD:Myes)
CMAKE_CONFIGURE_ARGS+=	-DWITH_TRY_HARD=ON
PLIST.try_hard=		yes
.else
CMAKE_CONFIGURE_ARGS+=	-DWITH_TRY_HARD=OFF
.endif

.if !empty(USE_OPT_UNIX_TIMESTAMP_TOOLS:Myes)
CMAKE_CONFIGURE_ARGS+=		-DWITH_UNIX_TIMESTAMP_TOOLS=ON
PLIST.unix_timestamp_tools=	yes
.else
CMAKE_CONFIGURE_ARGS+=		-DWITH_UNIX_TIMESTAMP_TOOLS=OFF
.endif

.if !empty(USE_OPT_X509_TOOLS:Myes)
CMAKE_CONFIGURE_ARGS+=	-DWITH_X509_TOOLS=ON
PLIST.x509_tools=	yes
REPLACE_PYTHON+=	src/X509/generate-test-certificates
.  include "../../lang/python/application.mk"
.  include "../../security/openssl/buildlink3.mk"
.else
CMAKE_CONFIGURE_ARGS+=	-DWITH_X509_TOOLS=OFF
.endif

# ====== Internationalisation (gettext) ======================================
.if !empty(PKG_OPTIONS:Mnls)
PLIST.nls=		yes
USE_TOOLS+=		msgfmt msgmerge xgettext
TOOLS_PLATFORM.msgfmt=
TOOLS_PLATFORM.msgmerge=
TOOLS_PLATFORM.xgettext=
USE_BUILTIN.gettext=	no
DEPENDS+=		gettext-tools>=0.19:../../devel/gettext-tools
TEST_DEPENDS+=		gettext-tools>=0.19:../../devel/gettext-tools
CMAKE_CONFIGURE_ARGS+=	-DWITH_I18N=ON
.  include "../../devel/gettext-lib/buildlink3.mk"
CMAKE_CONFIGURE_ARGS+=	-DIntl_INCLUDE_DIR=${BUILDLINK_PREFIX.gettext}/include
.else
CMAKE_CONFIGURE_ARGS+=	-DWITH_I18N=OFF
.endif
