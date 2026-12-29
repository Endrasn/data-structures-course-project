#include "codec.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void print_usage(FILE *out)
{
    fprintf(out,
            "Usage:\n"
            "  hufflog compress [-H freq|tree] <input> <output.huf>\n"
            "  hufflog decompress <input.huf> <restored>\n"
            "  hufflog verify <original> <restored>\n"
            "  hufflog stats <input>\n"
            "  hufflog -h | --help\n");
}

int main(int argc, char **argv)
{
    if (argc >= 2 && (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0)) {
        print_usage(stdout);
        return EXIT_SUCCESS;
    }
    if (argc < 2) {
        fprintf(stderr, "error: missing command\n");
        print_usage(stderr);
        return EXIT_FAILURE;
    }

    if (strcmp(argv[1], "compress") == 0) {
        HeaderMode mode = HEADER_FREQ;
        const char *input = NULL;
        const char *output = NULL;
        int i;

        for (i = 2; i < argc; i++) {
            if (strcmp(argv[i], "-H") == 0) {
                if (i + 1 >= argc) {
                    fprintf(stderr, "error: -H requires 'freq' or 'tree'\n");
                    return EXIT_FAILURE;
                }
                i++;
                if (strcmp(argv[i], "freq") == 0) {
                    mode = HEADER_FREQ;
                } else if (strcmp(argv[i], "tree") == 0) {
                    mode = HEADER_TREE;
                } else {
                    fprintf(stderr, "error: unknown mode '%s' (expected freq or tree)\n",
                            argv[i]);
                    return EXIT_FAILURE;
                }
            } else if (argv[i][0] == '-') {
                fprintf(stderr, "error: unknown option '%s'\n", argv[i]);
                return EXIT_FAILURE;
            } else if (input == NULL) {
                input = argv[i];
            } else if (output == NULL) {
                output = argv[i];
            } else {
                fprintf(stderr, "error: too many arguments for compress\n");
                print_usage(stderr);
                return EXIT_FAILURE;
            }
        }
        if (input == NULL || output == NULL) {
            fprintf(stderr, "error: compress requires <input> and <output.huf>\n");
            print_usage(stderr);
            return EXIT_FAILURE;
        }

        CodecStats stats;
        clock_t start = clock();
        CodecStatus status = encode_file(input, output, mode, &stats);
        clock_t finish = clock();
        if (status != CODEC_OK) {
            fprintf(stderr, "error: compress failed: %s\n", codec_status_message(status));
            return EXIT_FAILURE;
        }

        double seconds = (double)(finish - start) / CLOCKS_PER_SEC;
        printf("mode: %s\n", stats.mode == HEADER_TREE ? "tree" : "freq");
        printf("original size: %" PRIu64 " bytes\n", stats.orig_size);
        printf("header size: %" PRIu64 " bytes\n", stats.header_size);
        printf("archive size: %" PRIu64 " bytes\n", stats.archive_size);
        printf("time: %.6f s\n", seconds);
        if (stats.orig_size == 0) {
            printf("compression ratio: N/A\n");
        } else {
            double ratio = (double)stats.archive_size / (double)stats.orig_size;
            printf("compression ratio: %.4f (%.2f%%)\n", ratio, ratio * 100.0);
        }
        if (stats.orig_size == 0 || seconds <= 0.0) {
            printf("speed: N/A\n");
        } else {
            printf("speed: %.2f bytes/s\n", (double)stats.orig_size / seconds);
        }
        return EXIT_SUCCESS;
    }

    if (strcmp(argv[1], "decompress") == 0) {
        if (argc != 4) {
            fprintf(stderr, "error: decompress requires <input.huf> and <restored>\n");
            print_usage(stderr);
            return EXIT_FAILURE;
        }

        CodecStats stats;
        clock_t start = clock();
        CodecStatus status = decode_file(argv[2], argv[3], &stats);
        clock_t finish = clock();
        if (status != CODEC_OK) {
            fprintf(stderr, "error: decompress failed: %s\n", codec_status_message(status));
            return EXIT_FAILURE;
        }

        double seconds = (double)(finish - start) / CLOCKS_PER_SEC;
        printf("mode: %s\n", stats.mode == HEADER_TREE ? "tree" : "freq");
        printf("original size: %" PRIu64 " bytes\n", stats.orig_size);
        printf("header size: %" PRIu64 " bytes\n", stats.header_size);
        printf("archive size: %" PRIu64 " bytes\n", stats.archive_size);
        printf("time: %.6f s\n", seconds);
        if (stats.orig_size == 0 || seconds <= 0.0) {
            printf("speed: N/A\n");
        } else {
            printf("speed: %.2f bytes/s\n", (double)stats.orig_size / seconds);
        }
        return EXIT_SUCCESS;
    }

    if (strcmp(argv[1], "verify") == 0) {
        if (argc != 4) {
            fprintf(stderr, "error: verify requires <original> and <restored>\n");
            print_usage(stderr);
            return EXIT_FAILURE;
        }

        uint64_t offset = 0;
        CodecStatus status = verify_files(argv[2], argv[3], &offset);
        if (status == CODEC_OK) {
            printf("verify OK: files are identical (%" PRIu64 " bytes)\n", offset);
            return EXIT_SUCCESS;
        }
        if (status == CODEC_DIFFERENT) {
            fprintf(stderr, "verify failed: files differ at offset %" PRIu64 "\n", offset);
        } else {
            fprintf(stderr, "verify failed: %s\n", codec_status_message(status));
        }
        return EXIT_FAILURE;
    }

    if (strcmp(argv[1], "stats") == 0) {
        if (argc != 3) {
            fprintf(stderr, "error: stats requires <input>\n");
            print_usage(stderr);
            return EXIT_FAILURE;
        }

        HuffAnalysis analysis;
        CodecStatus status = analyze_file(argv[2], &analysis);
        if (status != CODEC_OK) {
            fprintf(stderr, "error: stats failed: %s\n", codec_status_message(status));
            return EXIT_FAILURE;
        }

        printf("hex    char  freq  len  code\n");
        for (int b = 0; b < HUFF_SYMBOLS; b++) {
            if (analysis.frequencies.count[b] == 0) {
                continue;
            }
            HuffCode code = analysis.map.codes[b];
            char ch = (b >= 32 && b <= 126) ? (char)b : '.';
            printf("0x%02X   %c     %-5" PRIu32 " %-4u ",
                   (unsigned)b, ch, analysis.frequencies.count[b], (unsigned)code.len);
            for (int j = 0; j < code.len; j++) {
                putchar('0' + code.bits[j]);
            }
            putchar('\n');
        }
        return EXIT_SUCCESS;
    }

    fprintf(stderr, "error: unknown command '%s'\n", argv[1]);
    print_usage(stderr);
    return EXIT_FAILURE;
}
