#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
build="$root/build"

cmake -S "$root" -B "$build" -DCMAKE_C_COMPILER=gcc -DCMAKE_BUILD_TYPE=Debug
cmake --build "$build"

dest_dir="${HOME}/bin"
mkdir -p "$dest_dir"
cp -f "$build/swp" "$dest_dir/swp"
chmod +x "$dest_dir/swp"

bashrc="${HOME}/.bashrc"
marker="# Swept: swp on PATH"
if [[ ! -f "$bashrc" ]] || ! grep -qF "$marker" "$bashrc"; then
    printf '\n%s\nexport PATH="$HOME/bin:$PATH"\n' "$marker" >> "$bashrc"
fi

echo "swp is in ${dest_dir}/swp"
echo "Open a new shell, or run: source ~/.bashrc"
