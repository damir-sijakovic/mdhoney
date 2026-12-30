#!/usr/bin/env bash
# Build an RPM package: packages/mdhoney-<version>-1.<dist>.<arch>.rpm
#
# On Fedora and similar systems this uses the local rpmbuild. Anywhere else it builds in a
# Fedora container, using podman or docker, so the package matches Fedora's libraries.
# Set RPM_IMAGE to use another dnf-based image, for example a specific Fedora release.
set -euo pipefail
umask 022
cd "$(dirname "$(readlink -f "$0")")"

die() { echo "generate-rpm.sh: $*" >&2; exit 1; }

image=${RPM_IMAGE:-registry.fedoraproject.org/fedora:latest}
version=$(cat VERSION)
[[ $version =~ ^[0-9][A-Za-z0-9.+~]*$ ]] || die "VERSION is not a valid package version: '$version'"

work=$PWD/build/rpm
rm -rf "$work"
mkdir -p "$work" packages

tar -czf "$work/mdhoney-$version.tar.gz" --transform "s|^|mdhoney-$version/|" \
    Makefile VERSION LICENSE README.md src resources third_party

cat > "$work/mdhoney.spec" <<EOF
%global debug_package %{nil}
%global fonts %{_datadir}/mdhoney/fonts

Name:           mdhoney
Version:        $version
Release:        1%{?dist}
Summary:        Small, fast Markdown reader
License:        MIT AND BSD-3-Clause AND Apache-2.0 AND Zlib AND OFL-1.1
URL:            https://github.com/damir-sijakovic/mdhoney
Source0:        mdhoney-%{version}.tar.gz

BuildRequires:  make
BuildRequires:  gcc
BuildRequires:  gcc-c++
BuildRequires:  pkgconfig(glfw3)
BuildRequires:  pkgconfig(glesv2)
BuildRequires:  pkgconfig(fontconfig)
BuildRequires:  pkgconfig(dbus-1)
Requires:       hicolor-icon-theme
Recommends:     xdg-utils
Recommends:     curl
Recommends:     dejavu-sans-fonts
Suggests:       google-noto-sans-cjk-vf-fonts

%description
mdhoney displays Markdown files in a window, drawn with OpenGL ES 3.
It supports GitHub-style tables, task lists and links, live reload,
light and dark themes, find in page, and text selection.

%prep
%setup -q
# The licences of everything built into the program, under names that don't clash.
mkdir licenses
cp LICENSE licenses/LICENSE.mdhoney
cp third_party/md4c/LICENSE.md licenses/LICENSE.md4c
cp third_party/litehtml/LICENSE licenses/LICENSE.litehtml
cp third_party/litehtml/src/gumbo/LICENSE licenses/LICENSE.gumbo
cp third_party/nanovgx/LICENSE.txt licenses/LICENSE.nanovgx
cp third_party/nanovgx/example/LICENSE_OFL.txt licenses/LICENSE.roboto

%build
make %{?_smp_mflags} FONT_DIR=%{fonts} CFLAGS="%{optflags} -O3 -DNDEBUG" \\
    CXXFLAGS="%{optflags} -O3 -DNDEBUG" LDFLAGS="%{?build_ldflags}"

%install
make install FONT_DIR=%{fonts} DESTDIR=%{buildroot} PREFIX=%{_prefix} BINDIR=%{_bindir} \\
    DATADIR=%{_datadir} MANDIR=%{_mandir}
install -Dm644 -t %{buildroot}%{fonts} third_party/nanovgx/example/Roboto-Regular.ttf \\
    third_party/nanovgx/example/Roboto-Bold.ttf

%files
%license licenses/*
%{_bindir}/mdhoney
%{_datadir}/applications/mdhoney.desktop
%{_datadir}/icons/hicolor/scalable/apps/mdhoney.svg
%{_datadir}/metainfo/io.github.damir_sijakovic.mdhoney.metainfo.xml
%{_datadir}/mdhoney/
%{_mandir}/man1/mdhoney.1*
EOF

if command -v rpmbuild >/dev/null && rpm -q glibc >/dev/null 2>&1; then
    rpmbuild -bb --define "_topdir $work" --define "_sourcedir $work" "$work/mdhoney.spec" ||
        die "build failed. For missing packages, try: sudo dnf builddep $work/mdhoney.spec"
else
    engine=$(command -v podman || command -v docker) ||
        die "needs podman or docker (or rpmbuild on an RPM-based system)"
    echo "Building in a container: $image"
    # Only build/rpm is shared with the container.
    "$engine" run --rm --security-opt label=disable -v "$work:/work" "$image" sh -ec '
        dnf -y -q install rpm-build make gcc gcc-c++ "pkgconfig(glfw3)" "pkgconfig(glesv2)" \
            "pkgconfig(fontconfig)" "pkgconfig(dbus-1)"
        rpmbuild -bb --define "_topdir /tmp/rpm" --define "_sourcedir /work" /work/mdhoney.spec
        cp -r /tmp/rpm/RPMS /work/
        chown -R --reference=/work/mdhoney.spec /work/RPMS'
fi

echo
for rpm in "$work"/RPMS/*/*.rpm; do
    cp "$rpm" packages/
    echo "Built packages/${rpm##*/}"
    echo "Install it with: sudo dnf install ./packages/${rpm##*/}"
done
