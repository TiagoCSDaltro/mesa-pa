#!/bin/bash
# uso: fazer_dmg.sh "Mesa PA.app" "saida.dmg"
set -e
T="$(mktemp -d)"; ditto "$1" "$T/Mesa PA.app"; ln -s /Applications "$T/Aplicativos"
rm -f "$2"; hdiutil create -volname "Mesa PA" -srcfolder "$T" -ov -format UDZO "$2" >/dev/null; rm -rf "$T"; echo "DMG pronto: $2"
