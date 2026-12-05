#!/bin/sh
# Copies the one Studio 87 wood (walnut, from the cat-ui repo) into this repo.
# Usage: sh tools/sync_wood.sh /path/to/cat-ui
# Then re-run the mockup wood step: the .cheek CSS in docs/mockup/index.html is the content of cat-ui/assets/wood/cat-wood.css.
set -e
SRC="${1:-../cat-ui}"
mkdir -p assets/wood
cp "$SRC/assets/wood/wood-left.jpg" "$SRC/assets/wood/wood-right.jpg" assets/wood/
echo "wood copied from $SRC"
