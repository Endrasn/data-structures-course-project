#ifndef HUFFLOG_FREQ_H
#define HUFFLOG_FREQ_H

#include <stdint.h>

enum { HUFF_SYMBOLS = 256 };

typedef struct {
    uint32_t count[HUFF_SYMBOLS]; /* 下标为原始字节值。 */
} FreqTable;

typedef enum {
    FREQ_OK = 0,
    FREQ_INVALID_ARGUMENT,
    FREQ_IO_ERROR,
    FREQ_OVERFLOW
} FreqStatus;

/* 内部以 rb 打开并关闭文件，分块统计。调用方无需预先清零。
 * 成功时 *orig_size 等于所有计数之和，单项超过 UINT32_MAX 即失败。 */
FreqStatus build_freq_table(const char *input_path, FreqTable *table,
                            uint64_t *orig_size);

#endif
