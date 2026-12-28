/* 在独立目录中生成归档，由下一次进程调用独立解压和比对。 */
#include "codec.h"

#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void save(const char *path, const void *data, size_t n)
{
    FILE *file = fopen(path, "wb");
    assert(file && fwrite(data, 1, n, file) == n);
    assert(fclose(file) == 0);
}

static void check_bad(const uint8_t *data, size_t n, CodecStatus expected)
{
    save("bad", data, n);
    CodecStats stats;
    assert(decode_file("bad", "failed", &stats) == expected);
    assert(fopen("failed", "rb") == NULL);
}

static void check_case(const uint8_t *bytes, size_t n, HeaderMode mode,
                       size_t header, int expected_byte)
{
    save("input", bytes, n);
    CodecStats enc, dec;
    assert(encode_file("input", "archive", mode, &enc) == CODEC_OK);
    assert(enc.mode == mode && enc.orig_size == n && enc.header_size == header);
    uint8_t buf[2048];
    FILE *file = fopen("archive", "rb");
    assert(file);
    size_t size = fread(buf, 1, sizeof buf, file);
    assert(feof(file) && !ferror(file) && fclose(file) == 0);
    assert(size == enc.archive_size && !memcmp(buf, "HUF1", 4));
    assert(buf[4] == mode && buf[5] == n);
    if (!n) {
        assert(size == header);
    } else if (expected_byte >= 0) {
        assert(size == header + 1 && buf[header] == expected_byte);
    } else {
        assert(size == header + 2 && !buf[header] && !buf[header+1]);
    }
    if (mode == HEADER_TREE && n == 4 && expected_byte == 0x2c) {
        const uint8_t expected[] = {0x50, 0x54, 0x2a, 0x18};
        assert(memcmp(buf + 13, expected, sizeof expected) == 0);
    }
    assert(decode_file("archive", "output", &dec) == CODEC_OK);
    assert(dec.header_size == header && dec.archive_size == size);
    assert(dec.mode == mode && dec.orig_size == n);
    uint64_t offset;
    assert(verify_files("input", "output", &offset) == CODEC_OK && offset == n);
    assert(remove("output") == 0 && remove("archive") == 0);

    for (size_t i = 0; i < size; ++i) {
        check_bad(buf, i, CODEC_TRUNCATED);
    }
    buf[size] = 0;
    check_bad(buf, size + 1, CODEC_INVALID_PAYLOAD);
    if (n) {
        buf[size-1] ^= 1;
        check_bad(buf, size, CODEC_INVALID_PAYLOAD);
        buf[size-1] ^= 1;
    }
    if (n == 1) {
        buf[header] = 0x80;
        check_bad(buf, size, CODEC_INVALID_PAYLOAD);
    }
    if (mode == HEADER_TREE && n) {
        buf[header-1] ^= 1;
        check_bad(buf, size, CODEC_INVALID_HEADER);
    }
    if (mode == HEADER_FREQ) {
        buf[13] = 1;
        check_bad(buf, size, CODEC_INVALID_HEADER);
    }
}

static void check_errors(void)
{
    CodecStats stats;
    HuffAnalysis data;
    assert(encode_file(NULL, "out", HEADER_FREQ, &stats) == CODEC_INVALID_ARGUMENT);
    assert(decode_file("", "out", &stats) == CODEC_INVALID_ARGUMENT);
    assert(analyze_file("missing", &data) == CODEC_IO_ERROR);
    save("input", "AAA", 3);
    assert(analyze_file("input", &data) == CODEC_OK);
    assert(data.orig_size == 3 && data.frequencies.count['A'] == 3);
    assert(data.map.codes['A'].len == 1);
    assert(encode_file("input", "input", HEADER_FREQ, &stats) == CODEC_SAME_FILE);
    save("existing", "AAB", 3);
    assert(encode_file("input", "existing", HEADER_FREQ, &stats) == CODEC_IO_ERROR);
    uint64_t offset;
    assert(verify_files("input", "existing", &offset) == CODEC_DIFFERENT && offset == 2);
    save("existing", "A", 1);
    assert(verify_files("input", "existing", &offset) == CODEC_DIFFERENT && offset == 1);
    check_bad((const uint8_t *)"BAD!", 4, CODEC_INVALID_HEADER);
    check_bad((const uint8_t *)"HUF1X", 5, CODEC_INVALID_HEADER);
    assert(codec_status_message((CodecStatus)99));
}

int main(int argc, char **argv)
{
    CodecStats stats;
    uint64_t offset;
    if (argc == 2 && !strcmp(argv[1], "--restore")) {
        assert(decode_file("freq.huf", "restored", &stats) == CODEC_OK);
        assert(verify_files("original", "restored", &offset) == CODEC_OK);
        assert(offset == 8192 && stats.orig_size == offset);
        assert(decode_file("tree.huf", "restored2", &stats) == CODEC_OK);
        assert(verify_files("original", "restored2", &offset) == CODEC_OK);
        assert(stats.header_size == 333 && stats.archive_size == 333 + offset);
        puts("codec independent decode: PASS");
        return 0;
    }
    check_errors();
    check_case((const uint8_t *)"", 0, HEADER_FREQ, 1037, -1);
    check_case((const uint8_t *)"A", 1, HEADER_FREQ, 1037, 0);
    check_case((const uint8_t *)"AAAAAAAAA", 9, HEADER_FREQ, 1037, -1);
    check_case((const uint8_t *)"ABBA", 4, HEADER_FREQ, 1037, 0x60);
    check_case((const uint8_t *)"AABC", 4, HEADER_FREQ, 1037, 0x2c);
    check_case((const uint8_t *)"", 0, HEADER_TREE, 13, -1);
    check_case((const uint8_t *)"A", 1, HEADER_TREE, 15, 0);
    check_case((const uint8_t *)"AAAAAAAAA", 9, HEADER_TREE, 15, -1);
    check_case((const uint8_t *)"ABBA", 4, HEADER_TREE, 16, 0x60);
    check_case((const uint8_t *)"AABC", 4, HEADER_TREE, 17, 0x2c);
    uint8_t malformed[45] = {'H','U','F','1',1,2};
    check_bad(malformed, sizeof malformed, CODEC_INVALID_HEADER);
    /* 根下两个叶子均为字节 0。 */
    malformed[13] = 0x40;
    malformed[14] = 0x20;
    check_bad(malformed, 16, CODEC_INVALID_HEADER);
    uint8_t bytes[8192];
    for (size_t i = 0; i < sizeof bytes; ++i) {
        bytes[i] = (uint8_t)i;
    }
    save("original", bytes, sizeof bytes);
    assert(encode_file("original", "freq.huf", HEADER_FREQ, &stats) == CODEC_OK);
    assert(stats.archive_size == 1037 + sizeof bytes);
    assert(encode_file("original", "tree.huf", HEADER_TREE, &stats) == CODEC_OK);
    assert(stats.archive_size == 333 + sizeof bytes);
    FILE *a = fopen("freq.huf", "rb"), *b = fopen("tree.huf", "rb");
    assert(a && b && !fseek(a, 1037, SEEK_SET) && !fseek(b, 333, SEEK_SET));
    for (size_t i = 0; i < sizeof bytes; ++i) {
        assert(fgetc(a) == bytes[i] && fgetc(b) == bytes[i]);
    }
    assert(fclose(a) == 0 && fclose(b) == 0);
    puts("codec: PASS");
    return 0;
}
