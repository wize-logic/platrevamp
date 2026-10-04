// Compress one module the way the SDK does, without a whole component around
// it. compstatic only offers the full static-plus-overlays path; this reaches
// the same routine for a single file, which is what checking a rebuilt overlay
// against the ROM's copy needs.
//
//   blzone <in> <out>
//
// Exits 2 when the module comes out no smaller, which is how the SDK decides an
// overlay ships uncompressed.

#include <stdio.h>
#include <stdlib.h>

#include "compress.c"

// main.c owns this, and main.c is the other program.
bool gDebugMode = false;

int main(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr, "usage: blzone <in> <out>\n");
        return 1;
    }

    FILE *in = fopen(argv[1], "rb");
    if (!in) {
        fprintf(stderr, "blzone: cannot open %s\n", argv[1]);
        return 1;
    }

    fseek(in, 0, SEEK_END);
    long size = ftell(in);
    fseek(in, 0, SEEK_SET);

    // Compress() wants a word-aligned buffer and writes its result back into
    // it, footer and alignment included, so leave it room past the input.
    char *content = aligned_alloc(4, ((size + 3) & ~3L) + 64);
    if (!content || fread(content, 1, size, in) != (size_t)size) {
        fprintf(stderr, "blzone: cannot read %s\n", argv[1]);
        return 1;
    }
    fclose(in);

    int result = Compress(content, (int)size);
    if (result == -1) return 2;
    if (result < 0) return 1;

    FILE *out = fopen(argv[2], "wb");
    if (!out) {
        fprintf(stderr, "blzone: cannot write %s\n", argv[2]);
        return 1;
    }
    fwrite(content, 1, result, out);
    fclose(out);

    printf("%ld -> %d bytes\n", size, result);
    return 0;
}
