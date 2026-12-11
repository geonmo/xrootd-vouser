Name:      xrootd-vouser
Version:   1.0.0
Release:   3%{?dist}
Summary:   VO fallback account for unmapped X509/VOMS clients of XRootD

License:   Apache-2.0
URL:       https://github.com/geonmo/xrootd-vouser
# Generated from:
# git archive --prefix=xrootd-vouser-<version>/ -o ~/rpmbuild/SOURCES/xrootd-vouser-<version>.tar.gz HEAD
Source0:   %{name}-%{version}.tar.gz

# xrootd major to build against: rpmbuild --define 'xrootd_major 6'
%{!?xrootd_major: %global xrootd_major 6}
%global xrootd_next_major %{lua: print(tonumber(rpm.expand("%{xrootd_major}")) + 1)}

BuildRequires: cmake >= 3.16
BuildRequires: gcc-c++
# XrdHttpSecXtractor.hh includes openssl/ssl.h
BuildRequires: openssl-devel
BuildRequires: xrootd-server-devel >= 1:%{xrootd_major}.0
BuildRequires: xrootd-server-devel <  1:%{xrootd_next_major}
BuildRequires: xrootd-private-devel >= 1:%{xrootd_major}.0
BuildRequires: xrootd-private-devel <  1:%{xrootd_next_major}

Requires: xrootd-server >= 1:%{xrootd_major}.0
Requires: xrootd-server <  1:%{xrootd_next_major}.0.0-1
Requires: xrootd-voms
Recommends: xrootd-multiuser

%description
Two small XRootD plugins that add one rule to the stock X509/VOMS
authentication: a client of the configured VOMS VO whose DN is not in the
grid-mapfile gets a fallback account (or one per VOMS role) as its entity name.
 * libXrdSecEntityVoUser (sec.entitylib): xroot gsi logins.
 * libXrdHttpVoUser (http.secxtractor): HTTPS, wraps libXrdVoms.
Grid-mapfile mapping, VO enforcement and authorization stay with the stock
gsi/XrdHttp gridmap, libXrdVoms and XrdAcc/SciTokens/Macaroons.

%prep
%setup -q

%build
%cmake -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_TESTS=ON
%cmake_build

%check
%ctest

%install
%cmake_install

%files
%license LICENSE NOTICE
%{_docdir}/%{name}
%{_libdir}/libXrdSecEntityVoUser-%{xrootd_major}.so
%{_libdir}/libXrdHttpVoUser-%{xrootd_major}.so

%changelog
* Fri Dec 11 2026 Geonmo Ryu <geonmo@kisti.re.kr> - 1.0.0-3
- Rebuild against xrootd 6.2.2-1.1.osg26 (OSG 26 release repository)

* Fri Dec 04 2026 Geonmo Ryu <geonmo@kisti.re.kr> - 1.0.0-2
- Rebuild against xrootd 6.2.2-1.1.osg25up

* Wed Dec 02 2026 Geonmo Ryu <geonmo@kisti.re.kr> - 1.0.0-1
- Initial release
