# Assessment automation

These utilities separate repeatable data handling from manual security judgment. They run locally and require no access to the vulnerable VM. The examples are synthetic inputs, not raw historical scans or proof of remediation.

## Requirements

Linux (including Kali), GNU coreutils/findutils, Bash, Python 3.9+, Make, a C11 compiler and a C++17 compiler. No third-party Python packages. Run the commands from the repository root.

## Bash — evidence integrity

```bash
mkdir -p out
bash tools/evidence_manifest.sh assets/evidence > out/evidence.sha256
(cd assets/evidence && sha256sum -c ../../out/evidence.sha256)
```

The manifest hashes the published images, not the original uncropped captures. It detects subsequent file changes; it does not prove who made a screenshot or when.

## Python — service inventory

```bash
python3 tools/nmap_inventory.py examples/baseline.xml > out/baseline.csv
python3 tools/nmap_inventory.py examples/retest.xml > out/retest.csv
```

The parser takes a saved Nmap XML file containing exactly one host and outputs open services only. It excludes host address elements, script results, hostnames, and extra banner data, but product and version strings still need a privacy review before publishing. It is not a scanner, CVE matcher, or universal sanitizer.

## C — binary metadata

```bash
make all
build/elf_inspect build/elf_inspect
```

The inspector reads the ELF identification and fixed header to report bitness, byte order, machine, type and ABI. This is useful for checking architecture before analyzing a Linux binary. It does not execute the file or determine exploit mitigations such as NX, PIE or RELRO; an ET_DYN header alone cannot distinguish every PIE from a shared object.

## C++ — baseline/retest comparison

```bash
build/inventory_diff out/baseline.csv out/retest.csv
```

The program compares normalized service rows by protocol and port and reports added, removed, changed or unchanged entries. A missing entry is not necessarily a closed service: scan coverage, host identity and conditions must match before drawing conclusions. Version changes do not prove patch effectiveness. The input format is the restricted CSV emitted by the Python tool, not arbitrary quoted CSV.

## Reproducibility

`make test` compiles both native tools, tests the XML parser, inventory diff, ELF parser and evidence hashes. `make demo` runs the full local workflow. Generated files stay in `build/` and `out/`, both ignored by Git. The CI workflow runs the smoke tests on GitHub Actions.
