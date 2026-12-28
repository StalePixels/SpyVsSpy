#!/bin/sh
# Paints every picture, and makes the palettes and the masks. Run it from the folder of the game.
set -e
python3 tools/map/tables.py
python3 tools/art/things.py
python3 tools/art/spies.py
python3 tools/art/panel.py
python3 tools/art/scene.py
tools/masks.py palette loading art/loading/screen.png
tools/masks.py palette game art/loading/screen.png
tools/masks.py make
tools/masks.py check
