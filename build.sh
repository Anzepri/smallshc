#!/bin/sh

set -e

cd "$(dirname "$0")"

echo "Compiling Phase 1: Enhanced Unix Shell..."
gcc -Wall -Wextra -std=gnu11 smallsh.c -o smallshc

echo "Compiling Phase 2 Part A: File I/O..."
gcc -Wall -Wextra -std=c11 phase2/file_io.c -o phase2/file_io

echo "Compiling Phase 2 Part B: Process Creation..."
gcc -Wall -Wextra -std=c11 phase2/process_creation.c -o phase2/process_creation

echo "Setting script permissions..."
chmod +x phase2/scripts/*.sh

echo
echo "All programs compiled successfully."
echo "All benchmark scripts are executable."
echo "Run ./smallshc to launch the shell."
