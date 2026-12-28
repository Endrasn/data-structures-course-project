/* 按原始字节分块统计，读取和关闭均成功后才交付结果。 */
#include "freq.h"

#include <stdio.h>

FreqStatus build_freq_table(const char *input_path, FreqTable *table,
                            uint64_t *orig_size)
{
    if (!input_path || !*input_path || !table || !orig_size) {
        return FREQ_INVALID_ARGUMENT;
    }
    FILE *input = fopen(input_path, "rb");
    if (!input) {
        return FREQ_IO_ERROR;
    }

    FreqTable result = {0};
    uint64_t total = 0;
    uint8_t buffer[4096];
    FreqStatus status = FREQ_OK;
    size_t n;
    while ((n = fread(buffer, 1, sizeof buffer, input)) != 0) {
        for (size_t i = 0; i < n; ++i) {
            uint32_t *count = &result.count[buffer[i]];
            if (*count == UINT32_MAX) {
                status = FREQ_OVERFLOW;
                goto finish;
            }
            ++*count;
        }
        /* 256 个计数均不超过 UINT32_MAX，总和可由 uint64_t 容纳。 */
        total += n;
    }
    if (ferror(input)) {
        status = FREQ_IO_ERROR;
    }

finish:
    if (fclose(input) != 0 && status == FREQ_OK) {
        status = FREQ_IO_ERROR;
    }
    if (status == FREQ_OK) {
        *table = result;
        *orig_size = total;
    }
    return status;
}
