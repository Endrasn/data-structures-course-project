#ifndef HUFFLOG_CODEC_H
#define HUFFLOG_CODEC_H

#include <stdint.h>
#include "freq.h"
#include "huffman.h"

#define HUFF_MAGIC "HUF1" /* 归档只写前 4 字节。 */
enum { HUFF_PREFIX_BYTES = 13, HUFF_FREQ_BYTES = 4 * HUFF_SYMBOLS };

typedef enum {
    HEADER_FREQ = 0,
    HEADER_TREE = 1
} HeaderMode;

typedef struct {
    HeaderMode mode;
    uint64_t orig_size;    /* 原始字节数，解压成功时也等于还原长度。 */
    uint64_t archive_size; /* 整个归档的字节数，含头部和补齐位。 */
    uint64_t header_size;  /* 含公共前缀及头部补齐，等于正文偏移。 */
} CodecStats;

typedef struct {
    FreqTable frequencies;
    uint64_t orig_size;
    HuffCodeMap map;
} HuffAnalysis;

typedef enum {
    CODEC_OK = 0,
    CODEC_INVALID_ARGUMENT,
    CODEC_IO_ERROR,
    CODEC_SAME_FILE,
    CODEC_OVERFLOW,
    CODEC_INVALID_HEADER,
    CODEC_TRUNCATED,
    CODEC_INVALID_PAYLOAD,
    CODEC_DIFFERENT,
    CODEC_INTERNAL_ERROR
} CodecStatus;

/* 所有指针参数均必填。除 verify_files 的差异偏移外，输出只在成功时有效。
 * 文件由函数内部打开和关闭。输出路径须不存在，失败清理本次创建的文件。 */
CodecStatus encode_file(const char *input_path, const char *archive_path,
                        HeaderMode mode, CodecStats *stats);
CodecStatus decode_file(const char *archive_path, const char *restore_path,
                        CodecStats *stats);

/* stats 命令使用。与压缩共享统计、建树和生成码表逻辑。 */
CodecStatus analyze_file(const char *input_path, HuffAnalysis *analysis);

/* 相同返回 CODEC_OK，*offset 为公共长度。不同返回 CODEC_DIFFERENT，
 * *offset 为首个差异的零基偏移，含一方提前结束的情形。 */
CodecStatus verify_files(const char *original_path, const char *restored_path,
                         uint64_t *offset);

/* 返回静态只读说明，未知状态也返回非空字符串，调用方不释放。 */
const char *codec_status_message(CodecStatus status);

#endif
