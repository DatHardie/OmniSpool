#!/bin/sh
# Makes an AppImage from the Linux package
# packaging/appimage.sh PACKAGE.tar.gz APPIMAGETOOL RUNTIME
set -eu
package=$1 tool=$(realpath "$2") runtime=$(realpath "$3")
id=io.github.dathardie.OmniSpool
folder=$(mktemp -d)
trap 'rm -rf "$folder"' EXIT
mkdir "$folder/AppDir"
tar xf "$package" -C "$folder/AppDir"
mv "$folder"/AppDir/* "$folder/usr"
mv "$folder/usr" "$folder/AppDir/usr"
cd "$folder/AppDir"
ln -s usr/bin/OmniSpool AppRun
ln -s usr/share/applications/$id.desktop $id.desktop
ln -s usr/share/icons/hicolor/256x256/apps/$id.png $id.png
ln -s $id.png .DirIcon
cd - > /dev/null
# No FUSE in containers
"$tool" --appimage-extract-and-run --no-appstream --runtime-file "$runtime" "$folder/AppDir" "${package%.tar.gz}.AppImage"
