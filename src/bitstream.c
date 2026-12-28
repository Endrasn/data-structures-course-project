/* 借用二进制文件流，按最高位优先的顺序读写和对齐。 */
#include "bitstream.h"

BitStatus bit_writer_init(BitWriter *writer, FILE *stream)
{
    if (!writer || !stream) {
        return BIT_INVALID_ARGUMENT;
    }
    *writer = (BitWriter){.stream = stream};
    return BIT_OK;
}

BitStatus bit_reader_init(BitReader *reader, FILE *stream)
{
    if (!reader || !stream) {
        return BIT_INVALID_ARGUMENT;
    }
    *reader = (BitReader){.stream = stream};
    return BIT_OK;
}

BitStatus bit_writer_align(BitWriter *writer)
{
    if (!writer || !writer->stream || writer->used > 8) {
        return BIT_INVALID_ARGUMENT;
    }
    if (writer->used) {
        if (fputc(writer->buffer, writer->stream) == EOF) {
            return BIT_IO_ERROR;
        }
        writer->used = 0;
        writer->buffer = 0;
    }
    return BIT_OK;
}

BitStatus bit_writer_write_bit(BitWriter *writer, uint8_t bit)
{
    if (!writer || !writer->stream || writer->used >= 8 || bit > 1) {
        return BIT_INVALID_ARGUMENT;
    }
    writer->buffer |= (uint8_t)(bit << (7 - writer->used));
    ++writer->used;
    return writer->used == 8 ? bit_writer_align(writer) : BIT_OK;
}

BitStatus bit_reader_read_bit(BitReader *reader, uint8_t *bit)
{
    if (!reader || !reader->stream || !bit || reader->remaining > 8) {
        return BIT_INVALID_ARGUMENT;
    }
    if (!reader->remaining) {
        int byte = fgetc(reader->stream);
        if (byte == EOF) {
            return ferror(reader->stream) ? BIT_IO_ERROR : BIT_EOF;
        }
        reader->buffer = (uint8_t)byte;
        reader->remaining = 8;
    }
    --reader->remaining;
    *bit = (reader->buffer >> reader->remaining) & 1u;
    return BIT_OK;
}

BitStatus bit_reader_align(BitReader *reader)
{
    if (!reader || !reader->stream || reader->remaining > 8) {
        return BIT_INVALID_ARGUMENT;
    }
    if (reader->buffer & ((1u << reader->remaining) - 1u)) {
        return BIT_INVALID_PADDING;
    }
    reader->remaining = 0;
    return BIT_OK;
}
