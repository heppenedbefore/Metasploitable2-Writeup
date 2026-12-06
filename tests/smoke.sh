#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
python3 tools/nmap_inventory.py examples/baseline.xml > "$tmp/before.csv"
python3 tools/nmap_inventory.py examples/retest.xml > "$tmp/after.csv"
! grep -q '192.0.2.10' "$tmp/before.csv"
[[ $(wc -l < "$tmp/before.csv") -eq 5 ]]
build/inventory_diff "$tmp/before.csv" "$tmp/after.csv" > "$tmp/diff"
grep -q 'Summary: added=1 removed=2 changed=1 unchanged=1' "$tmp/diff"
build/elf_inspect build/elf_inspect | grep -q '^Class: ELF'
printf 'not ELF' > "$tmp/bad"
if build/elf_inspect "$tmp/bad" >/dev/null 2>&1; then exit 1; fi
if python3 tools/nmap_inventory.py "$tmp/bad" >/dev/null 2>&1; then exit 1; fi
bash tools/evidence_manifest.sh assets/evidence > "$tmp/manifest"
(cd assets/evidence && sha256sum -c "$tmp/manifest" >/dev/null)
printf 'All smoke tests passed.\n'
