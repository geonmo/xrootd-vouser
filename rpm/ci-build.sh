#!/bin/bash
# Build the RPM and SRPM inside an AlmaLinux 9 container (GitHub Actions).
#   SPEC            spec file path relative to the repository root
#   OSG_SERIES      OSG release series to install the repositories from (default 26-main)
#   DIST            %{dist} value, e.g. .osg26.el9
#   XROOTD_MAJOR    6 (passed to the spec as xrootd_major: dependency range, plugin suffix)
#   XROOTD_VERSION  xrootd devel packages to build against (epoch 1), e.g. 6.2.2-1.1.osg26.el9
#   XROOTD_REPOS    extra OSG repositories to enable, e.g. osg-testing (optional)
#   OUT             directory to copy the built RPMs into (default: dist/)
# Usage: rpm/ci-build.sh   (run from the repository root, checkout of the commit to build)
set -euo pipefail
: "${SPEC:?}" "${DIST:?}" "${XROOTD_MAJOR:?}" "${XROOTD_VERSION:?}"
OUT=${OUT:-dist}
OSG_SERIES=${OSG_SERIES:-26-main}
enable=()
for r in ${XROOTD_REPOS:-}; do enable+=(--enablerepo="$r"); done

dnf -y -q install epel-release dnf-plugins-core
dnf config-manager --set-enabled crb
dnf -y -q install "https://repo.opensciencegrid.org/osg/${OSG_SERIES}/osg-${OSG_SERIES}-el9-release-latest.rpm"
dnf -y -q "${enable[@]}" install git rpm-build rpmdevtools gzip \
  "xrootd-devel-1:${XROOTD_VERSION}" "xrootd-server-devel-1:${XROOTD_VERSION}" \
  "xrootd-private-devel-1:${XROOTD_VERSION}" "xrootd-server-libs-1:${XROOTD_VERSION}"
git config --global --add safe.directory "$PWD"

defs=(--define "dist $DIST" --define "xrootd_major $XROOTD_MAJOR")
name=$(rpmspec -q --srpm "${defs[@]}" --qf '%{name}' "$SPEC")
version=$(rpmspec -q --srpm "${defs[@]}" --qf '%{version}' "$SPEC")
release=$(rpmspec -q --srpm "${defs[@]}" --qf '%{release}' "$SPEC")
echo "building ${name}-${version}-${release} (xrootd ${XROOTD_VERSION}) from $(git describe --tags --always)"

top=$(rpm --eval '%{_topdir}')
mkdir -p "$top/SOURCES"
git archive --prefix="${name}-${version}/" HEAD | gzip -7 > "$top/SOURCES/${name}-${version}.tar.gz"
dnf -y -q "${enable[@]}" builddep "${defs[@]}" "$SPEC"
rpmbuild -ba "${defs[@]}" "$SPEC"

# the installed xrootd must still be the one we asked for (builddep must not have changed it)
rpm -q --qf '%{epoch}:%{version}-%{release}\n' xrootd-server-devel | grep -qx "1:${XROOTD_VERSION}" \
  || { echo "xrootd-server-devel is $(rpm -q xrootd-server-devel), expected ${XROOTD_VERSION}" >&2; exit 1; }

mkdir -p "$OUT"
cp -v "$top"/RPMS/*/"${name}"-*.rpm "$top"/SRPMS/"${name}-${version}-${release}".src.rpm "$OUT"/
rm -f "$OUT"/*-debuginfo-*.rpm "$OUT"/*-debugsource-*.rpm
ls -l "$OUT"
