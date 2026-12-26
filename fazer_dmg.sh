#!/bin/bash
# uso: fazer_dmg.sh "Rack Live.app" "saida.dmg"
set -e
T="$(mktemp -d)"; ditto "$1" "$T/Rack Live.app"; ln -s /Applications "$T/Aplicativos"
rm -f "$2"; hdiutil create -volname "Rack Live" -srcfolder "$T" -ov -format UDZO "$2" >/dev/null; rm -rf "$T"; echo "DMG pronto: $2"
