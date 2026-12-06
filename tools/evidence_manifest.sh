#!/usr/bin/env bash
# Hash published screenshots; no source paths or raw evidence are collected.
set -euo pipefail
if [[ $# -ne 1 || ! -d $1 ]]; then
    printf 'Usage: %s EVIDENCE_DIRECTORY\n' "$0" >&2
    exit 2
fi
cd -- "$1"
# Relative paths keep the manifest independent of the checkout location.
find . -type f \( -iname '*.png' -o -iname '*.jpg' -o -iname '*.jpeg' \) -print0 |
    LC_ALL=C sort -z | xargs -0 -r sha256sum --
