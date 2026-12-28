#ifndef HUFFLOG_BITSTREAM_H
#define HUFFLOG_BITSTREAM_H

#include <stdint.h>
#include <stdio.h>

typedef struct {
    FILE *stream;
    uint8_t buffer;
    uint8_t used; /* 高位起已填入的位数，满 8 位立即写出。 */
} BitWriter;

typedef struct {
    FILE *stream;
    uint8_t buffer;
    uint8_t remaining; /* 尚未读取的低位数量。 */
} BitReader;

typedef enum {
    BIT_OK = 0,
    BIT_INVALID_ARGUMENT,
    BIT_EOF,
    BIT_IO_ERROR,
    BIT_INVALID_PADDING
} BitStatus;

/* 借用当前文件位置，不定位、不关闭。所有位按 MSB-first 顺序传输。 */
BitStatus bit_writer_init(BitWriter *writer, FILE *stream);
BitStatus bit_reader_init(BitReader *reader, FILE *stream);

/* bit 只接受数字 0 或 1。 */
BitStatus bit_writer_write_bit(BitWriter *writer, uint8_t bit);
/* 低位补零并写出残余字节。已对齐时不写，不调用 fflush。 */
BitStatus bit_writer_align(BitWriter *writer);

/* 仅 BIT_OK 时设置 *bit。区分正常文件结束 BIT_EOF 与 BIT_IO_ERROR。 */
BitStatus bit_reader_read_bit(BitReader *reader, uint8_t *bit);
/* 只检查并丢弃当前缓冲中的零填充，不预读下一字节。 */
BitStatus bit_reader_align(BitReader *reader);

#endif
