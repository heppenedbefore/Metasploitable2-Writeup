CC ?= cc
CXX ?= c++
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror
.PHONY: all test demo clean
all: build/elf_inspect build/inventory_diff
build:
	mkdir -p $@
build/elf_inspect: tools/elf_inspect.c | build
	$(CC) $(CFLAGS) $< -o $@
build/inventory_diff: tools/inventory_diff.cpp | build
	$(CXX) $(CXXFLAGS) $< -o $@
test: all
	bash tests/smoke.sh
demo: all
	mkdir -p out
	python3 tools/nmap_inventory.py examples/baseline.xml > out/baseline.csv
	python3 tools/nmap_inventory.py examples/retest.xml > out/retest.csv
	build/inventory_diff out/baseline.csv out/retest.csv
	build/elf_inspect build/elf_inspect
	bash tools/evidence_manifest.sh assets/evidence > out/evidence.sha256
clean:
	rm -rf build out
