#!/bin/bash
# Rack Live: compila e instala em ~/Applications (Apple Silicon). Rode no Terminal ou com dois cliques.
set -e
cd "$(dirname "$0")"; PROJ="$(pwd)"
TRAB="$HOME/Library/Caches/MesaPA"; mkdir -p "$TRAB" "$HOME/Applications"
if pgrep -xq "Mesa PA" || pgrep -xq "Rack Live"; then echo "Feche o Rack Live antes de atualizar."; exit 1; fi
if ! xcode-select -p >/dev/null 2>&1; then echo "Instale as ferramentas da Apple na janela que vai abrir e rode de novo."; xcode-select --install || true; exit 1; fi
CMAKE="$(command -v cmake || true)"
for c in /opt/homebrew/bin/cmake /usr/local/bin/cmake /Applications/CMake.app/Contents/bin/cmake "$HOME"/Library/Python/*/bin/cmake; do [ -z "$CMAKE" ] && [ -x "$c" ] && CMAKE="$c"; done
if [ -z "$CMAKE" ]; then echo "Instalando o CMake (so desta vez)..."; python3 -m pip install --user --quiet cmake; CMAKE="$(ls "$HOME"/Library/Python/*/bin/cmake | tail -1)"; fi
if [ ! -f "$TRAB/JUCE/.completo" ]; then echo "Baixando o JUCE (so desta vez)..."; rm -rf "$TRAB/JUCE"; git clone --depth 1 --branch 9.0.7 https://github.com/juce-framework/JUCE.git "$TRAB/JUCE"; touch "$TRAB/JUCE/.completo"; fi
echo "== Testando o motor de audio =="
clang++ -std=c++20 -O2 -w "$PROJ/testes/teste_motor.cpp" -o "$TRAB/teste_motor" && SEG=3 "$TRAB/teste_motor"
echo "== Compilando =="
"$CMAKE" -S "$PROJ" -B "$TRAB/build" -DCMAKE_BUILD_TYPE=Release -DJUCE_DIR_LOCAL="$TRAB/JUCE" 2>&1 | tee "$PROJ/compilacao.log" | tail -3
set -o pipefail
"$CMAKE" --build "$TRAB/build" --config Release --target MesaPA -j "$(sysctl -n hw.ncpu)" 2>&1 | tee -a "$PROJ/compilacao.log" | grep -E "error|%\]" || { echo "NAO COMPILOU. Me avise: o motivo ficou em compilacao.log"; exit 1; }
APP="$(find "$TRAB/build/MesaPA_artefacts" -maxdepth 2 -name "Rack Live.app" | head -1)"
[ -d "$APP" ] || { echo "NAO COMPILOU. Me avise: o motivo ficou em compilacao.log"; exit 1; }
DEST="$HOME/Applications/Rack Live.app"; [ -d "$DEST" ] || { [ -d "$HOME/Applications/Mesa PA.app" ] && mv "$HOME/Applications/Mesa PA.app" "$DEST"; } || true
codesign --force --deep -s - "$APP"
if [ -d "$DEST" ]; then rm -rf "$TRAB/anterior"; mkdir -p "$TRAB/anterior"; mv "$DEST" "$TRAB/anterior/Rack Live.app"; ditto -c -k --keepParent "$TRAB/anterior/Rack Live.app" "$PROJ/Rack Live - versao anterior.zip"; fi
ditto "$APP" "$DEST"
bash "$PROJ/fazer_dmg.sh" "$APP" "$PROJ/Rack Live.dmg"
echo; echo "Pronto: Rack Live instalado em Aplicativos da sua pasta pessoal."; open "$HOME/Applications/Rack Live.app"
