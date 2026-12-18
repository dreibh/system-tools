%global _lto_cflags %{?_lto_cflags:%{_lto_cflags} -ffat-lto-objects}

Name: td-system-tools
Version: 3.0.2
Release: 1
Summary: Tools for basic system management
License: GPL-3.0-or-later
URL: https://www.nntb.no/~dreibh/system-tools/
Source: https://www.nntb.no/~dreibh/system-tools/download/%{name}-%{version}.tar.xz

BuildRequires: cmake
BuildRequires: gcc
BuildRequires: gcc-c++
BuildRequires: gettext
BuildRequires: openssh-clients
BuildRequires: openssl
BuildRequires: openssl-devel
BuildRequires: systemd-devel
BuildRequires: util-linux
%if 0%{?fedora} || 0%{?rhel}
BuildRequires: glibc-langpack-de
BuildRequires: glibc-langpack-en
BuildRequires: glibc-langpack-nb
%endif
%if 0%{?suse_version}
BuildRequires: glibc-locale
%endif

Requires: %{name}-basic = %{version}-%{release}


%description
System-Tools is a collection of utilities for system management and
maintenance.

The basic suite includes:
- System-Info: Displays system status (CPU, memory, storage, network)
  and configurable login banners.
- Get-System-Info: Prints machine-readable system status information
  for use in shell scripts.
- System-Maintenance: Automates package updates, old kernel removal,
  and storage cleanup (e.g., SSD trimming).
- Reset-Machine-ID: Resets machine IDs, hostnames, and SSH keys for
  cloned machines.
- Fingerprint-SSH-Keys: Shows the machine's SSH public key fingerprints
  in different formats.
- Configure-GRUB: Configures options for the GRUB boot loader.
- Print-UTF8: Prints UTF-8 text with options for centering,
  indentation, and display width measurement.
- Text-Block: Edits files or streams by inserting, replacing, or
  removing text blocks.
- Unix-Timestamp-Tools: Convert Unix timestamps (s, ms, us, ns) to
  and from date/time strings.
- Try-Hard: Retries commands with a configurable backoff.
- Random-Sleep: Waits for a random time span, with support for
  fractional seconds.
- X.509-Tools: Provide utilities for viewing, verifying, and
  converting X.509 certificates, and testing TLS connections.

The utilities are suitable for non-interactive use in shell scripts and
feature native internationalization support via GNU gettext.
This package pulls in %{name}-basic; install %{name}-complete
to also include the GIMP image processing scripts and example files.

%prep
%setup -q

%build
%cmake -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_INSTALL_SYSCONFDIR=/etc
%cmake_build

%install
%cmake_install
%find_lang Fingerprint-SSH-Keys
%find_lang Reset-Machine-ID
%find_lang System-Info
%find_lang System-Maintenance
%find_lang check-certificate
%find_lang configure-grub
%find_lang der2pem
%find_lang extract-pem
%find_lang get-system-info
%find_lang gimp-scripts
%find_lang pem2der
%find_lang print-utf8
%find_lang random-sleep
%find_lang test-tls-connection
%find_lang text-block
%find_lang time2unixts
%find_lang try-hard
%find_lang unixts2time
%find_lang view-certificate
%find_lang view-crl

# ====== Apply shebang fix for scripts (skip ELF binaries) ==================
for directory in %{_bindir} \
                 %{_datadir}/System-Info/ \
                 %{_datadir}/system-tools/ \
                 %{_sysconfdir}/system-info.d/ \
                 %{_sysconfdir}/system-maintenance.d/ \
                 ; do
   [ -d "%{buildroot}${directory}" ] || continue
   find "%{buildroot}${directory}" -type f -exec sh -c '
      for f in "$@" ; do
         if [ "$(head -c 2 "$f" 2>/dev/null | tr -d "\0")" = "#!" ] ; then
            sed -i \
               -e "s|^#!/usr/bin/env bash|#!/usr/bin/bash|" \
               -e "s|^#!/usr/bin/env python3|#!/usr/bin/python3|" \
               -e "s|^#!/usr/bin/env Rscript|#!/usr/bin/Rscript|" \
               "$f"
         fi
      done
   ' _ {} +
done
# ===========================================================================

%check
%ctest --label-exclude network

%files


%package -n libdisplaywidth3
Summary: UTF-8 and ANSI terminal display width calculation library
Group: System/Libraries
Provides: %{name}-libdisplaywidth = %{version}-%{release}

%description -n libdisplaywidth3
libdisplaywidth computes terminal column widths for UTF-8 strings,
handling ANSI escape sequences, zero-width combining marks, bidirectional
control characters, and wide CJK/Emoji glyphs.
This package contains the shared runtime library.

%post -n libdisplaywidth3 -p /sbin/ldconfig
%postun -n libdisplaywidth3 -p /sbin/ldconfig

%files -n libdisplaywidth3
%{_libdir}/libdisplaywidth.so.*


%package -n libdisplaywidth-devel
Summary: UTF-8 and ANSI terminal display width calculation library (development files)
Group: Development/Libraries/C and C++
Requires: libdisplaywidth3 = %{version}-%{release}
Provides: %{name}-libdisplaywidth-devel = %{version}-%{release}

%description -n libdisplaywidth-devel
libdisplaywidth computes terminal column widths for UTF-8 strings,
handling ANSI escape sequences, zero-width combining marks, bidirectional
control characters, and wide CJK/Emoji glyphs.
This package contains development headers and library symlinks.

%files -n libdisplaywidth-devel
%{_includedir}/displaywidth.h
%{_libdir}/libdisplaywidth*.so
%{_libdir}/libdisplaywidth.a
%{_libdir}/pkgconfig/libdisplaywidth.pc


%package -n libpropertyformatter3
Summary: Terminal key-value property formatting library
Group: System/Libraries
Provides: %{name}-libpropertyformatter = %{version}-%{release}

%description -n libpropertyformatter3
libpropertyformatter formats aligned, multi-level key-value properties
and section headers for terminal output with support for ANSI color
sequences, multi-line values, and bidirectional (LTR/RTL) text.
This package contains the shared runtime library.

%post -n libpropertyformatter3 -p /sbin/ldconfig
%postun -n libpropertyformatter3 -p /sbin/ldconfig

%files -n libpropertyformatter3
%{_libdir}/libpropertyformatter.so.*


%package -n libpropertyformatter-devel
Summary: Terminal key-value property formatting library (development files)
Group: Development/Libraries/C and C++
Requires: libdisplaywidth-devel = %{version}-%{release}
Requires: libpropertyformatter3 = %{version}-%{release}
Provides: %{name}-libpropertyformatter-devel = %{version}-%{release}

%description -n libpropertyformatter-devel
libpropertyformatter formats aligned, multi-level key-value properties
and section headers for terminal output with support for ANSI color
sequences, multi-line values, and bidirectional (LTR/RTL) text.
This package contains development headers and library symlinks.

%files -n libpropertyformatter-devel
%{_includedir}/propertyformatter.h
%{_libdir}/libpropertyformatter*.so
%{_libdir}/libpropertyformatter.a
%{_libdir}/pkgconfig/libpropertyformatter.pc


%package -n libsysteminfo3
Summary: System information helper library for System-Info
Group: System/Libraries
Provides: %{name}-libsysteminfo = %{version}-%{release}

%description -n libsysteminfo3
libsysteminfo obtains information about the system, including:
* CPU and load,
* Operating system and kernel,
* Network interface and status,
* Memory and swap status,
* Disk space on /, /home, and /tmp.
The obtained information can be queried by the API.
This package contains the shared runtime library.

%post -n libsysteminfo3 -p /sbin/ldconfig
%postun -n libsysteminfo3 -p /sbin/ldconfig

%files -n libsysteminfo3
%{_libdir}/libsysteminfo.so.*


%package -n libsysteminfo-devel
Summary: System information helper library for System-Info (development files)
Group: Development/Libraries/C and C++
Requires: libsysteminfo3 = %{version}-%{release}
Requires: systemd-devel
Provides: %{name}-libsysteminfo-devel = %{version}-%{release}
Obsoletes: %{name}-libsysteminfo-devel < 3.0.0~

%description -n libsysteminfo-devel
libsysteminfo obtains information about the system, including:
* CPU and load,
* Operating system and kernel,
* Network interface and status,
* Memory and swap status,
* Disk space on /, /home, and /tmp.
The obtained information can be queried by the API.
This package contains development headers and library symlinks.

%files -n libsysteminfo-devel
%{_includedir}/libsysteminfo.h
%{_libdir}/libsysteminfo*.so
%{_libdir}/libsysteminfo.a
%{_libdir}/pkgconfig/libsysteminfo.pc


%package -n td-system-info
Summary: Print basic system information and banners
Provides: %{name}-system-info = %{version}-%{release}
Obsoletes: %{name}-system-info < 3.0.0~
Requires: td-print-utf8 = %{version}-%{release}
Requires: libpropertyformatter3 = %{version}-%{release}
Requires: libsysteminfo3 = %{version}-%{release}
Requires: (figlet or toilet)
Requires: gettext-runtime
Requires: util-linux
Recommends: subnetcalc

%description -n td-system-info
This program displays basic status information about the system:
hostname, uptime, CPU, memory statistics, disk space statistics,
SSH public key hashes, and networking information. Furthermore,
it can be configured to show one or more banners (for example,
a project name).
System-Info can be configured to be automatically run when logging
in, providing the user an up-to-date overview of the system.

%files -n td-system-info -f System-Info.lang
%{_bindir}/System-Info
%{_datadir}/bash-completion/completions/System-Info
%dir %attr(0755, root, root) %{_datadir}/System-Info
%{_datadir}/System-Info/01-example
%{_datadir}/System-Info/09-hostname-example
%{_datadir}/System-Info/10-company-logo-example
%{_datadir}/System-Info/banner-helper
%{_mandir}/man1/System-Info.1*
%config(noreplace) %{_sysconfdir}/system-info.conf
%config(noreplace) %{_sysconfdir}/profile.d/system-info.sh
%config(noreplace) %{_sysconfdir}/profile.d/system-info.csh
%dir %attr(0755, root, root) %{_sysconfdir}/system-info.d
%config(noreplace) %{_sysconfdir}/system-info.d/banner-helper
%config(noreplace) %{_sysconfdir}/system-info.d/01-example


%package -n td-get-system-info
Summary: Obtain basic system information
Provides: %{name}-get-system-info = %{version}-%{release}
Obsoletes: %{name}-get-system-info < 3.0.0~
Requires: libsysteminfo3 = %{version}-%{release}

%description -n td-get-system-info
This small program obtains basic status information about the system:
hostname, uptime, CPU, memory statistics, and networking information.
The output is printed in machine-readable form, which can be evaluated
in shell scripts for further processing.

%files -n td-get-system-info -f get-system-info.lang
%{_bindir}/get-system-info
%{_datadir}/bash-completion/completions/get-system-info
%{_mandir}/man1/get-system-info.1*


%package -n td-system-maintenance
Summary: Perform basic system maintenance
BuildArch: noarch
Provides: %{name}-system-maintenance = %{version}-%{release}
Obsoletes: %{name}-system-maintenance < 3.0.0~
Requires: findutils
Requires: gettext-runtime
Requires: sudo
Requires: util-linux
Recommends: td-system-info

%description -n td-system-maintenance
This program runs basic system maintenance tasks:
trying to repair broken package management, updating the package
management databases, installing all available updates, checking
for old kernels and removing them, trimming SSDs, or unmapping
unused storage.

%files -n td-system-maintenance -f System-Maintenance.lang
%{_bindir}/System-Maintenance
%{_datadir}/bash-completion/completions/System-Maintenance
%{_mandir}/man1/System-Maintenance.1*
%dir %attr(0755, root, root) %{_sysconfdir}/system-maintenance.d
%config(noreplace) %{_sysconfdir}/system-maintenance.d/XX-example


%package -n td-reset-machine-id
Summary: Reset machine identity state
BuildArch: noarch
Provides: %{name}-reset-machine-id = %{version}-%{release}
Obsoletes: %{name}-reset-machine-id < 3.0.0~
Requires: findutils
Requires: gettext-runtime
Requires: sudo
Requires: util-linux
Requires: uuid
Recommends: openssh-clients
Recommends: td-system-info
Recommends: td-system-maintenance

%description -n td-reset-machine-id
This program helps to reset the machine identity state: resetting the
machine ID, changing the hostname, replacing SSH keys, and suggesting
hardened SSH client and server settings.

%files -n td-reset-machine-id -f Reset-Machine-ID.lang
%{_bindir}/Reset-Machine-ID
%{_datadir}/bash-completion/completions/Reset-Machine-ID
%{_mandir}/man1/Reset-Machine-ID.1*


%package -n td-fingerprint-ssh-keys
Summary: Print SSH key fingerprints
BuildArch: noarch
Provides: %{name}-fingerprint-ssh-keys = %{version}-%{release}
Obsoletes: %{name}-fingerprint-ssh-keys < 3.0.0~
Requires: findutils
Requires: gettext-runtime
Requires: util-linux
Recommends: openssh-clients
Recommends: td-system-info

%description -n td-fingerprint-ssh-keys
This program prints the SSH key fingerprints of the local machine
in different formats: SSH hash, DNS SSHFP RR.

%files -n td-fingerprint-ssh-keys -f Fingerprint-SSH-Keys.lang
%{_bindir}/Fingerprint-SSH-Keys
%{_datadir}/bash-completion/completions/Fingerprint-SSH-Keys
%{_mandir}/man1/Fingerprint-SSH-Keys.1*


%package -n td-configure-grub
Summary: Helper tool to adjust GRUB configuration
BuildArch: noarch
Provides: %{name}-configure-grub = %{version}-%{release}
Obsoletes: %{name}-configure-grub < 3.0.0~
Provides: td-system-configure-grub = %{version}-%{release}
Obsoletes: td-system-configure-grub < 3.0.0~
Provides: %{name}-system-configure-grub = %{version}-%{release}
Obsoletes: %{name}-system-configure-grub < 3.0.0~
Requires: gettext-runtime
Requires: util-linux
Recommends: (grub2-common or grub2)
Recommends: td-system-maintenance

%description -n td-configure-grub
This program adjusts a GRUB configuration file by applying a configuration
from a template, and merging the existing configuration settings with
additional customisations. It can for example be used to set a custom
screen resolution (GRUB_GFXMODE option) or startup tune (GRUB_INIT_TUNE
option).
Warning: This program is meant to be used by expert users! Do not modify
a working GRUB configuration without knowing how to boot the system from
a rescue medium to fix a broken configuration!

%files -n td-configure-grub -f configure-grub.lang
%{_bindir}/configure-grub
%{_datadir}/bash-completion/completions/configure-grub
%dir %attr(0755, root, root) %{_datadir}/configure-grub
%{_datadir}/configure-grub/grub-defaults-nornet
%{_datadir}/configure-grub/grub-defaults-standard
%{_mandir}/man1/configure-grub.1*


%package -n td-print-utf8
Summary: Print UTF-8 strings and obtain size/length/width information
Provides: %{name}-print-utf8 = %{version}-%{release}
Obsoletes: %{name}-print-utf8 < 3.0.0~
Requires: libdisplaywidth3 = %{version}-%{release}

%description -n td-print-utf8
The print-utf8 tool is a simple program to print UTF-8 strings in the
console with options for indentation, centering, and separators, as well
as size/length/width information.
This package also includes cls to reset terminal attributes and clear the
screen.

%files -n td-print-utf8 -f print-utf8.lang
%{_bindir}/cls
%{_bindir}/print-utf8
%{_mandir}/man1/cls.1*
%{_mandir}/man1/print-utf8.1*
%{_datadir}/bash-completion/completions/print-utf8


%package -n td-text-block
Summary: Apply modifications to text
Provides: %{name}-text-block = %{version}-%{release}
Obsoletes: %{name}-text-block < 3.0.0~

%description -n td-text-block
The text-block tool reads text from standard input or given file, and
writes it to standard output or a given file. Various modifications can
be applied to the text depending on the operation mode.

%files -n td-text-block -f text-block.lang
%{_bindir}/text-block
%{_mandir}/man1/text-block.1*
%{_datadir}/bash-completion/completions/text-block
%dir %attr(0755, root, root) %{_datadir}/text-block
%{_datadir}/text-block/example1.txt
%{_datadir}/text-block/example2.txt
%{_datadir}/text-block/insert.txt
%{_datadir}/text-block/numbers.txt


%package -n td-unixtimestamp-tools
Summary: Unix timestamp handling tools
Group: Applications/System
Provides: %{name}-unixtimestamp-tools = %{version}-%{release}
Obsoletes: %{name}-unixtimestamp-tools < 3.0.0~

%description -n td-unixtimestamp-tools
This package contains two simple tools:
time2unixts converts a time string to a Unix timestamp.
unixts2time converts a Unix timestamp to a time string.
These tools support Unix timestamps (i.e. the time since
January 1, 1970, 00:00:00.000000000 UTC) in seconds,
milliseconds, microseconds, and nanoseconds.

%files -n td-unixtimestamp-tools -f unixts2time.lang -f time2unixts.lang
%{_bindir}/time2unixts
%{_bindir}/unixts2time
%{_datadir}/bash-completion/completions/time2unixts
%{_datadir}/bash-completion/completions/unixts2time
%{_mandir}/man1/time2unixts.1*
%{_mandir}/man1/unixts2time.1*


%package -n td-try-hard
Summary: Make multiple trials to successfully run a command
BuildArch: noarch
Provides: %{name}-try-hard = %{version}-%{release}
Obsoletes: %{name}-try-hard < 3.0.0~
Provides: td-misc = %{version}-%{release}
Obsoletes: td-misc < 2.4.1
Provides: %{name}-misc = %{version}-%{release}
Obsoletes: %{name}-misc < 2.4.1
Requires: td-random-sleep = %{version}-%{release}
Requires: gettext-runtime
Requires: util-linux

%description -n td-try-hard
Try-hard runs a command and retries for a given number of times in case
of error, with a delay between the trials.

%files -n td-try-hard -f try-hard.lang
%{_bindir}/try-hard
%{_datadir}/bash-completion/completions/try-hard
%{_mandir}/man1/try-hard.1*


%package -n td-random-sleep
Summary: Wait for a random time span
Provides: %{name}-random-sleep = %{version}-%{release}
Obsoletes: %{name}-random-sleep < 3.0.0~

%description -n td-random-sleep
Random-sleep waits for a random time span, selected from a given
interval, with support for fractional seconds.

%files -n td-random-sleep -f random-sleep.lang
%{_bindir}/random-sleep
%{_datadir}/bash-completion/completions/random-sleep
%{_mandir}/man1/random-sleep.1*


%package -n td-x509-tools
Summary: X.509 certificate handling tools
Provides: %{name}-x509-tools = %{version}-%{release}
Obsoletes: %{name}-x509-tools < 3.0.0~
Provides: td-x509 = %{version}-%{release}
Obsoletes: td-x509 < 2.2.0
Provides: %{name}-x509 = %{version}-%{release}
Obsoletes: %{name}-x509 < 2.2.0
Requires: td-print-utf8 = %{version}-%{release}
Requires: td-text-block = %{version}-%{release}
Requires: libpropertyformatter3 = %{version}-%{release}
Requires: gettext-runtime
Requires: openssl
Requires: util-linux
# Fedora has the GnuTLS tools in a separate package:
Recommends: gnutls-utils
# OpenSUSE has the GnuTLS tools in one package:
Recommends: gnutls
# Fedora and OpenSUSE use different package names:
Recommends: (nss-tools or mozilla-nss-tools)
Suggests: pwgen
Suggests: python3
Suggests: python3-psutil

%description -n td-x509-tools
This package contains X.509 certificate handling tools:
* The view-certificate tool displays an X.509 certificate and its hierarchy.
* The view-crl tool shows an X.509 certificate revocation list (CRL).
* The check-certificate tool verifies an X.509 certificate using a CA
  certificate and optionally a revocation list.
* The extract-pem tool extracts a PEM file.
* The der2pem tool converts a certificate, CRL, or CSR in DER format to PEM
  format.
* The pem2der tool converts a certificate, CRL, or CSR in PEM format to DER
  format.
* The test-tls-connection tool tests a TCP TLS connection to a remote endpoint.

%files -n td-x509-tools -f check-certificate.lang -f der2pem.lang -f extract-pem.lang -f pem2der.lang -f test-tls-connection.lang -f view-certificate.lang -f view-crl.lang
%{_bindir}/check-certificate
%{_bindir}/der2pem
%{_bindir}/extract-pem
%{_bindir}/pem2der
%{_bindir}/test-tls-connection
%{_bindir}/view-certificate
%{_bindir}/view-crl
%{_datadir}/bash-completion/completions/check-certificate
%{_datadir}/bash-completion/completions/der2pem
%{_datadir}/bash-completion/completions/extract-pem
%{_datadir}/bash-completion/completions/pem2der
%{_datadir}/bash-completion/completions/test-tls-connection
%{_datadir}/bash-completion/completions/view-certificate
%{_datadir}/bash-completion/completions/view-crl
%dir %attr(0755, root, root) %{_datadir}/system-tools
%{_datadir}/system-tools/CertificateHelper.py
%{_datadir}/system-tools/generate-test-certificates
%{_datadir}/system-tools/make-test-certificates
%{_mandir}/man1/check-certificate.1*
%{_mandir}/man1/der2pem.1*
%{_mandir}/man1/extract-pem.1*
%{_mandir}/man1/pem2der.1*
%{_mandir}/man1/test-tls-connection.1*
%{_mandir}/man1/view-certificate.1*
%{_mandir}/man1/view-crl.1*


%package -n td-gimp-scripts
Summary: GIMP image processing scripts
Group: Applications/System
BuildArch: noarch
Provides: %{name}-gimp-scripts = %{version}-%{release}
Obsoletes: %{name}-gimp-scripts < 3.0.0~
Requires: findutils
Requires: fontconfig
Requires: gettext-runtime
Requires: gimp
Requires: GraphicsMagick
Requires: util-linux
Recommends: fractgen-clifractgen
Recommends: open-sans-fonts
Recommends: urw-base35-fonts
Suggests: td-gimp-scripts-examples

%description -n td-gimp-scripts
This package contains some GIMP scripts for automated image processing.
The main purpose of these scripts is to generate background images for
desktops, boot splashes, etc. with some branding.

%files -n td-gimp-scripts -f gimp-scripts.lang
%{_bindir}/gs-bumpmap
%{_bindir}/gs-caption
%{_bindir}/gs-clothify
%{_bindir}/gs-glossytext
%{_bindir}/gs-list-fonts
%{_bindir}/gs-list-gradients
%{_bindir}/gs-list-patterns
%{_bindir}/gs-mosaic
%{_bindir}/gs-oilify
%{_bindir}/gs-oldphoto
%{_bindir}/gs-resize-with-cropping
%{_bindir}/gs-test-gimp
%{_datadir}/bash-completion/completions/gs-bumpmap
%{_datadir}/bash-completion/completions/gs-caption
%{_datadir}/bash-completion/completions/gs-clothify
%{_datadir}/bash-completion/completions/gs-glossytext
%{_datadir}/bash-completion/completions/gs-mosaic
%{_datadir}/bash-completion/completions/gs-oilify
%{_datadir}/bash-completion/completions/gs-oldphoto
%{_datadir}/bash-completion/completions/gs-resize-with-cropping
%{_datadir}/bash-completion/completions/gs-test-gimp
%{_mandir}/man1/gs-bumpmap.1*
%{_mandir}/man1/gs-caption.1*
%{_mandir}/man1/gs-clothify.1*
%{_mandir}/man1/gs-glossytext.1*
%{_mandir}/man1/gs-list-fonts.1*
%{_mandir}/man1/gs-list-gradients.1*
%{_mandir}/man1/gs-list-patterns.1*
%{_mandir}/man1/gs-mosaic.1*
%{_mandir}/man1/gs-oilify.1*
%{_mandir}/man1/gs-oldphoto.1*
%{_mandir}/man1/gs-resize-with-cropping.1*
%{_mandir}/man1/gs-test-gimp.1*


%package -n td-gimp-scripts-examples
Summary: Example files for the GIMP image processing scripts
Group: Applications/System
BuildArch: noarch
Provides: %{name}-gimp-scripts-examples = %{version}-%{release}
Obsoletes: %{name}-gimp-scripts-examples < 3.0.0~

%description -n td-gimp-scripts-examples
The GIMP scripts are scripts for automated image processing.
The main purpose of these scripts is to generate background images for
desktops, boot splashes, etc. with some branding.
This package contains some example input files for testing the GIMP
scripts.

%files -n td-gimp-scripts-examples
%dir %attr(0755, root, root) %{_datadir}/system-tools
%dir %attr(0755, root, root) %{_datadir}/system-tools/gimp-scripts-examples
%{_datadir}/system-tools/gimp-scripts-examples/Bergen.webp
%{_datadir}/system-tools/gimp-scripts-examples/Fractal.fsf
%{_datadir}/system-tools/gimp-scripts-examples/Portobello.webp


%package basic
Summary: Metapackage for basic System-Tools sub-packages
BuildArch: noarch
Requires: td-fingerprint-ssh-keys = %{version}-%{release}
Requires: td-get-system-info = %{version}-%{release}
Requires: td-print-utf8 = %{version}-%{release}
Requires: td-random-sleep = %{version}-%{release}
Requires: td-reset-machine-id = %{version}-%{release}
Requires: td-system-info = %{version}-%{release}
Requires: td-system-maintenance = %{version}-%{release}
Requires: td-text-block = %{version}-%{release}
Requires: td-try-hard = %{version}-%{release}
Requires: td-unixtimestamp-tools = %{version}-%{release}
Requires: td-x509-tools = %{version}-%{release}
Recommends: td-configure-grub = %{version}-%{release}

%description basic
This metapackage installs the basic System-Tools utilities:
System-Info, Get-System-Info, System-Maintenance, Reset-Machine-ID,
Fingerprint-SSH-Keys, Print-UTF8, Text-Block, Unix-Timestamp-Tools,
Try-Hard, Random-Sleep, and X.509-Tools.

Note that td-configure-grub is only added as a weak dependency
("recommends"), since GRUB is only available on selected architectures.

%files basic


%package complete
Summary: Metapackage for all System-Tools sub-packages
BuildArch: noarch
Requires: %{name}-basic = %{version}-%{release}
Requires: td-gimp-scripts = %{version}-%{release}
Requires: td-gimp-scripts-examples = %{version}-%{release}

%description complete
This metapackage installs all System-Tools sub-packages, combining
%{name}-basic with the automated GIMP image processing scripts
(td-gimp-scripts) and their example input files
(td-gimp-scripts-examples).

%files complete


%changelog
* Fri Dec 18 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 3.0.2-1
- New upstream release.
* Fri Dec 18 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 3.0.1-1
- New upstream release.
* Sat Dec 12 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 3.0.0-1
- New upstream release.
* Fri Oct 02 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.7.15-1
- New upstream release.
* Tue Sep 08 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.7.14-1
- New upstream release.
* Fri Sep 04 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.7.13-1
- New upstream release.
* Mon Aug 31 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.7.12-1
- New upstream release.
* Fri Jul 31 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.7.11-1
- New upstream release.
* Thu Jul 16 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.7.10-1
- New upstream release.
* Wed Jul 15 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.7.9-1
- New upstream release.
* Sat Jul 11 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.7.8-1
- New upstream release.
* Wed Jul 01 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.7.7-1
- New upstream release.
* Tue Jun 30 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.7.6-1
- New upstream release.
* Fri Jun 26 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.7.5-1
- New upstream release.
* Fri Jun 12 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.7.4-1
- New upstream release.
* Fri Jun 05 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.7.3-1
- New upstream release.
* Mon Jun 01 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.7.2-1
- New upstream release.
* Sun May 31 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.7.1-1
- New upstream release.
* Sun May 31 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.7.0-1
- New upstream release.
* Sat May 23 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.6.4-1
- New upstream release.
* Fri May 22 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.6.3-1
- New upstream release.
* Sun May 17 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.6.2-1
- New upstream release.
* Sat May 09 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.6.1-1
- New upstream release.
* Fri May 08 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.6.0-1
- New upstream release.
* Fri May 08 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.5.6-1
- New upstream release.
* Thu May 07 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.5.5-1
- New upstream release.
* Wed May 06 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.5.4-1
- New upstream release.
* Tue May 05 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.5.3-1
- New upstream release.
* Mon May 04 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.5.2-1
- New upstream release.
* Sun May 03 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.5.1-1
- New upstream release.
* Sat May 02 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.5.0-1
- New upstream release.
* Thu Apr 30 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.4.4-1
- New upstream release.
* Thu Apr 30 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.4.3-1
- New upstream release.
* Sun Apr 26 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.4.2-1
- New upstream release.
* Sat Apr 25 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.4.1-1
- New upstream release.
* Fri Apr 24 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.4.0-1
- New upstream release.
* Thu Apr 23 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.3.2-1
- New upstream release.
* Mon Apr 20 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.3.1-1
- New upstream release.
* Sun Apr 19 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.3.0-1
- New upstream release.
* Wed Feb 25 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.2.5-1
- New upstream release.
* Mon Feb 09 2026 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.2.4-1
- New upstream release.
* Tue Dec 09 2025 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.2.3-1
- New upstream release.
* Tue Dec 09 2025 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.2.2-1
- New upstream release.
* Fri Nov 28 2025 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.2.1-1
- New upstream release.
* Wed Nov 26 2025 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.2.0-1
- New upstream release.
* Fri Nov 14 2025 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.1.9-1
- New upstream release.
* Sat Nov 01 2025 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.1.8-1
- New upstream release.
* Mon Oct 27 2025 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.1.7-1
- New upstream release.
* Fri Oct 24 2025 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.1.6-1
- New upstream release.
* Wed Oct 08 2025 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.1.5-1
- New upstream release.
* Sun Sep 21 2025 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.1.4-1
- New upstream release.
* Tue Jul 08 2025 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.1.3
- New upstream release.
* Wed Jun 18 2025 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.1.2
- New upstream release.
* Mon May 12 2025 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.1.1
- New upstream release.
* Sun Apr 27 2025 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.1.0
- New upstream release.
* Sat Apr 26 2025 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.0.10
- New upstream release.
* Mon Apr 14 2025 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.0.9
- New upstream release.
* Wed Mar 05 2025 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.0.8
- New upstream release.
* Fri Dec 20 2024 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.0.7
- New upstream release.
* Wed Dec 18 2024 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.0.6
- New upstream release.
* Fri Dec 13 2024 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.0.5
- New upstream release.
* Tue Dec 03 2024 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.0.4
- New upstream release.
* Tue Nov 12 2024 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.0.3
- New upstream release.
* Sat Nov 02 2024 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.0.2
- New upstream release.
* Fri Oct 25 2024 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.0.1
- New upstream release.
* Fri Oct 11 2024 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 2.0.0
- New upstream release.
* Wed Aug 28 2024 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 1.7.2
- New upstream release.
* Wed Aug 07 2024 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 1.7.1
- New upstream release.
* Mon Jun 17 2024 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 1.7.0
- New upstream release.
* Thu Apr 04 2024 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 1.6.1
- New upstream release.
* Sun Mar 31 2024 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 1.6.0
- New upstream release.
* Wed Dec 06 2023 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 1.5.6
- New upstream release.
* Wed Nov 15 2023 Thomas Dreibholz <thomas.dreibholz@gmail.com> - 1.5.6
- New upstream release.
