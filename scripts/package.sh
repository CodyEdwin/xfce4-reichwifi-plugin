#!/bin/sh
# Stage an Arch source package for ReichWiFi from the local git tag.
# Produces dist/xfce4-reichwifi-plugin-<version>.tar.gz and dist/PKGBUILD, then
# run `cd dist && makepkg -si` to build and install the package.
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$here"
version=$(cat VERSION)
tag="v$version"
dist="$here/dist"

if ! git rev-parse -q --verify "refs/tags/$tag" >/dev/null 2>&1; then
    echo "package: git tag $tag not found; create it first (git tag -a $tag)" >&2
    exit 1
fi

mkdir -p "$dist"
name="xfce4-reichwifi-plugin"
git archive --format=tar.gz --prefix="$name-$version/" \
    -o "$dist/$name-$version.tar.gz" "$tag"
cp PKGBUILD "$dist/PKGBUILD"
echo "staged $dist/$name-$version.tar.gz and $dist/PKGBUILD"
echo "next: cd $dist && makepkg -si"
