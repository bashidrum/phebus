#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# PHEBUS's website for GitHub Pages (CI publishes docs/ to the gh-pages branch):
#   docs/index.html, img/, fonts/   the landing page (web/landing)
#   docs/emu/                       the browser simulator (build/emu: build it first, sh web/emu/build.sh)
#   docs/webapp/editor/             the backup page (web/editor.html, and its offline copy)
#   docs/webapp/installer/          the web installer (web/make_site.py: build/phebus.fwsc, the dual-core build)
#   docs/firmware/phebus-VER.fwsc   the package it installs (KARMA_VERSION, default 1.0)
#   sh tools/make_pages.sh
set -e
cd "$(dirname "$0")/.."
[ -f build/emu/sloop.wasm ] || { echo "build the simulator first: sh web/emu/build.sh"; exit 1; }
rm -rf docs
mkdir -p docs/emu docs/webapp/editor docs/webapp/installer
touch docs/.nojekyll
cp web/landing/index.html docs/index.html
cp -R web/landing/img web/landing/fonts docs/
cp build/emu/index.html build/emu/worklet.js build/emu/sloop.wasm build/emu/cheatsheet.html docs/emu/
cp -R build/emu/fonts docs/emu/
# the installer, the backup page (+ its offline copy) and the package: web/make_site.py, from the dual-core build
[ -f build/phebus.fwsc ] || { echo "build the firmware first: sh build.sh"; exit 1; }
SITE=$(mktemp -d)
python3 web/make_site.py build/phebus.fwsc "${KARMA_VERSION:-1.0}" "$SITE"
cp -R "$SITE/webapp" "$SITE/firmware" docs/
rm -rf "$SITE"
du -sh docs
