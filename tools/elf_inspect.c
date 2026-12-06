/* Read ELF metadata without executing the input file or mapping its segments. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint16_t u16(const unsigned char *p, int little) {
    return little ? (uint16_t)(p[0] | (p[1] << 8)) : (uint16_t)((p[0] << 8) | p[1]);
}
static const char *machine(uint16_t m) {
    switch (m) { case 3: return "x86"; case 62: return "x86-64";
    case 40: return "ARM"; case 183: return "AArch64"; case 243: return "RISC-V";
    default: return "other"; }
}
static const char *type(uint16_t t) {
    switch (t) { case 1: return "relocatable"; case 2: return "executable";
    case 3: return "shared object / PIE"; case 4: return "core"; default: return "other"; }
}
int main(int argc, char **argv) {
    unsigned char h[64];
    if (argc != 2) { fprintf(stderr, "Usage: %s ELF_FILE\n", argv[0]); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror("open"); return 1; }
    size_t n = fread(h, 1, sizeof h, f);
    int failed = ferror(f);
    fclose(f);
    if (failed || n < 16 || memcmp(h, "\177ELF", 4) ||
        (h[4] != 1 && h[4] != 2) || (h[5] != 1 && h[5] != 2) || h[6] != 1) {
        fprintf(stderr, "Invalid or unsupported ELF identification\n"); return 1;
    }
    size_t expected = h[4] == 1 ? 52 : 64;
    int little = h[5] == 1;
    if (n < expected || u16(h + (h[4] == 1 ? 40 : 52), little) != expected) {
        fprintf(stderr, "Truncated or inconsistent ELF header\n"); return 1;
    }
    uint16_t m = u16(h + 18, little), t = u16(h + 16, little);
    printf("Class: ELF%u\nByte order: %s\nMachine: %s (%u)\nType: %s (%u)\nOS ABI: %u\n",
           h[4] == 1 ? 32u : 64u, little ? "little-endian" : "big-endian",
           machine(m), (unsigned)m, type(t), (unsigned)t, (unsigned)h[7]);
    return 0;
}
