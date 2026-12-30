#!/usr/bin/env bash
# Build a Debian/Ubuntu package: packages/mdhoney_<version>_<arch>.deb
#
# The version comes from the VERSION file. The maintainer comes from DEB_MAINTAINER
# ("Name <email>"), or else from your git identity. It is stored in the package.
set -euo pipefail
umask 022
cd "$(dirname "$(readlink -f "$0")")"

die() { echo "generate-deb.sh: $*" >&2; exit 1; }

for tool in make dpkg-deb dpkg-shlibdeps dpkg-architecture strip gzip; do
    command -v "$tool" >/dev/null || die "$tool not found. Try: sudo apt install build-essential dpkg-dev"
done

version=$(cat VERSION)
[[ $version =~ ^[0-9][A-Za-z0-9.+~]*$ ]] || die "VERSION is not a valid package version: '$version'"
arch=$(dpkg-architecture -qDEB_HOST_ARCH)

maintainer=${DEB_MAINTAINER:-}
if [[ -z $maintainer ]]; then
    name=$(git config user.name || true)
    email=$(git config user.email || true)
    [[ -n $name && -n $email ]] || die 'set DEB_MAINTAINER="Name <email>"'
    maintainer="$name <$email>"
fi

work=build/deb
root=$work/root
doc=$root/usr/share/doc/mdhoney
fonts=/usr/share/mdhoney/fonts
deb=packages/mdhoney_${version}_${arch}.deb

# A separate build folder, because the packaged program looks for its fallback fonts in $fonts.
make -j"$(nproc)" BUILD=$work/build FONT_DIR=$fonts
rm -rf "$root"
make install BUILD=$work/build FONT_DIR=$fonts DESTDIR="$PWD/$root" PREFIX=/usr \
    BINDIR=/usr/bin DATADIR=/usr/share MANDIR=/usr/share/man

strip --strip-unneeded "$root/usr/bin/mdhoney"
gzip -9n "$root/usr/share/man/man1/mdhoney.1"
install -Dm644 -t "$root$fonts" third_party/nanovgx/example/Roboto-{Regular,Bold}.ttf

# Licences of mdhoney and everything built into it.
install -d "$doc"
for f in LICENSE third_party/md4c/LICENSE.md third_party/litehtml/LICENSE \
         third_party/litehtml/src/gumbo/LICENSE third_party/nanovgx/LICENSE.txt \
         third_party/nanovgx/example/LICENSE_OFL.txt; do
    printf '==== %s ====\n\n' "$f"
    cat "$f"
    printf '\n\n'
done > "$doc/copyright"

# Work out the library packages the program needs. dpkg-shlibdeps insists on a debian/control.
mkdir -p $work/debian
printf 'Source: mdhoney\n\nPackage: mdhoney\nArchitecture: any\n' > $work/debian/control
depends=$(cd $work && dpkg-shlibdeps -O root/usr/bin/mdhoney | sed -n 's/^shlibs:Depends=//p')
[[ -n $depends ]] || die "could not work out the package dependencies"

size=$(du -sk "$root/usr" | cut -f1)
install -d "$root/DEBIAN"
cat > "$root/DEBIAN/control" <<EOF
Package: mdhoney
Version: $version
Architecture: $arch
Maintainer: $maintainer
Installed-Size: $size
Depends: $depends
Recommends: xdg-utils, curl, fonts-dejavu-core
Suggests: fonts-noto-cjk
Section: text
Priority: optional
Homepage: https://github.com/damir-sijakovic/mdhoney
Description: small, fast Markdown reader
 mdhoney displays Markdown files in a window, drawn with OpenGL ES 3.
 It supports GitHub-style tables, task lists and links, live reload,
 light and dark themes, find in page, and text selection.
EOF
(cd "$root" && find usr -type f -print0 | sort -z | xargs -0 md5sum) > "$root/DEBIAN/md5sums"

mkdir -p packages
dpkg-deb --root-owner-group --build "$root" "$deb"
echo
echo "Built $deb"
echo "Install it with: sudo apt install ./$deb"
