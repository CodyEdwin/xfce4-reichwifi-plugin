# Maintainer: ReichWiFi contributors
# Build from a dedicated directory: scripts/package.sh stages the release
# tarball and this PKGBUILD under dist/, then run `makepkg -si` there.
pkgname=xfce4-reichwifi-plugin
pkgver=0.1.0
pkgrel=1
pkgdesc="Native Xfce4 Wi-Fi panel plugin and hacker-style NetworkManager browser"
arch=('x86_64' 'aarch64')
url="https://github.com/CodyEdwin/xfce4-reichwifi-plugin"
license=('MIT')
depends=('gtk3' 'libnm' 'libxfce4panel' 'libxfce4ui' 'glib2' 'hicolor-icon-theme')
makedepends=('base-devel' 'pkgconf')
# The project is hosted at https://github.com/CodyEdwin/xfce4-reichwifi-plugin.
# The release tarball is generated from this repository's own git tag by
# scripts/package.sh; no AUR or registry upload is configured.
source=("$pkgname-$pkgver.tar.gz")
sha256sums=('SKIP')

build() {
    cd "$srcdir/$pkgname-$pkgver"
    make
}

check() {
    cd "$srcdir/$pkgname-$pkgver"
    make test
}

package() {
    cd "$srcdir/$pkgname-$pkgver"
    make install DESTDIR="$pkgdir" PREFIX=/usr
    install -Dm644 LICENSE "$pkgdir/usr/share/licenses/$pkgname/LICENSE"
}
