#!/bin/sh
# Builds Doodle as a window on this Mac and starts it, to play with the keyboard or the mouse: tools/play_mac.sh
set -e
cd "$(dirname "$0")/.."
mkdir -p build/mac
for f in core/*.c; do
    clang -std=c99 -O2 -g -ffp-contract=off -Wall -c "$f" -o "build/mac/$(basename "$f" .c).o" &
done
wait
clang -fobjc-arc -O2 -Wall port/mac/main.m build/mac/*.o -framework Cocoa -framework AudioToolbox -o build/h1mac
exec build/h1mac "$@"
