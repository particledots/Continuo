#!/bin/bash
# Copies the Continuo presets to where Logic looks for them: ~/Library/Audio/Presets/particledots/Continuo
# No password. It only writes there: presets with the same name are replaced, anything else is left alone.
# It does not touch the plugin itself.
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$HERE/presets"
DEST="$HOME/Library/Audio/Presets/particledots/Continuo"

if [ ! -d "$SRC" ]; then
  echo "Cannot find the 'presets' folder next to this file."
  read -n 1 -s -r -p "Press any key to close."
  exit 1
fi

if mkdir -p "$DEST" && cp -R "$SRC/." "$DEST/"; then
  echo "Installed $(find "$SRC" -name '*.aupreset' | wc -l | tr -d ' ') Continuo presets in:"
  echo "  $DEST"
  echo "Now quit Logic and open it again."
else
  echo "Install FAILED: could not write to $DEST"
fi
echo
read -n 1 -s -r -p "Press any key to close."
