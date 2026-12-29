/* 在 CTest 分配的独立工作目录中测试真实二进制文件。 */
#include "freq.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static const char path[] = "bytes.bin";

static void check_bytes(const uint8_t *data, size_t size)
{
    FILE *file = fopen(path, "wbx");
    assert(file);
    assert(fwrite(data, 1, size, file) == size);
    assert(fclose(file) == 0);

    FreqTable expected = {0};
    for (size_t i = 0; i < size; ++i) {
        ++expected.count[data[i]];
    }
    FreqTable actual;
    memset(&actual, 0xff, sizeof actual);
    uint64_t total = UINT64_MAX;
    assert(build_freq_table(path, &actual, &total) == FREQ_OK);
    assert(total == size);
    for (size_t i = 0; i < HUFF_SYMBOLS; ++i) {
        assert(actual.count[i] == expected.count[i]);
    }
    assert(remove(path) == 0);
}

static void check_errors(void)
{
    FreqTable table = {0};
    uint64_t size = 42;
    assert(build_freq_table(NULL, &table, &size) == FREQ_INVALID_ARGUMENT);
    assert(build_freq_table("", &table, &size) == FREQ_INVALID_ARGUMENT);
    assert(build_freq_table(path, NULL, &size) == FREQ_INVALID_ARGUMENT);
    assert(build_freq_table(path, &table, NULL) == FREQ_INVALID_ARGUMENT);
    assert(build_freq_table(path, &table, &size) == FREQ_IO_ERROR);
    assert(build_freq_table(".", &table, &size) == FREQ_IO_ERROR);
    assert(size == 42);
}

#if defined(_WIN32) || LONG_MAX >= UINT32_MAX
static void check_large(void)
{
    /* 稀疏文件先写满 UINT32_MAX 个零和一个 1，随后追加一个零。 */
    FILE *file = fopen(path, "wbx");
    assert(file);
#ifdef _WIN32
    /* Windows 的 long 为 32 位，使用 64 位文件偏移。 */
    assert(_fseeki64(file, (int64_t)UINT32_MAX, SEEK_SET) == 0);
#else
    assert(fseek(file, (long)UINT32_MAX, SEEK_SET) == 0);
#endif
    assert(fputc(1, file) == 1);
    assert(fclose(file) == 0);

    FreqTable table;
    uint64_t total = 0;
    assert(build_freq_table(path, &table, &total) == FREQ_OK);
    assert(total == (uint64_t)UINT32_MAX + 1);
    assert(table.count[0] == UINT32_MAX && table.count[1] == 1);

    file = fopen(path, "ab");
    assert(file);
    assert(fputc(0, file) == 0);
    assert(fclose(file) == 0);
    assert(build_freq_table(path, &table, &total) == FREQ_OVERFLOW);
    assert(remove(path) == 0);
    puts("freq 4 GiB boundary: PASS");
}
#endif

int main(int argc, char **argv)
{
    check_errors();
    const uint8_t mixed[] = {0, 255, 128, 13, 10, 26, 255, 0, 0};
    check_bytes(mixed, 0);
    check_bytes(mixed, 1);
    check_bytes(mixed, sizeof mixed);
    uint8_t bytes[8193];
    for (size_t i = 0; i < sizeof bytes; ++i) {
        bytes[i] = (uint8_t)i;
    }
    check_bytes(bytes, 4095);
    check_bytes(bytes, 4096);
    check_bytes(bytes, 4097);
    check_bytes(bytes, sizeof bytes);
    memset(bytes, 255, sizeof bytes);
    check_bytes(bytes, sizeof bytes);
    puts("freq: PASS");
    if (argc == 2 && strcmp(argv[1], "--large") == 0) {
#if defined(_WIN32) || LONG_MAX >= UINT32_MAX
        check_large();
#else
        fputs("Large test requires 64-bit long.\n", stderr);
        return 1;
#endif
    }
    return 0;
}
