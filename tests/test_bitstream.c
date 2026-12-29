/* 独立检查落盘字节、读写边界和补齐规则。 */
#include "bitstream.h"

#undef NDEBUG
#include <assert.h>

int main(void)
{
    FILE *file = fopen("bits.bin", "wb+x");
    assert(file);
    BitWriter writer;
    BitReader reader;
    assert(bit_writer_init(NULL, file) == BIT_INVALID_ARGUMENT);
    assert(bit_reader_init(&reader, NULL) == BIT_INVALID_ARGUMENT);
    assert(bit_writer_init(&writer, file) == BIT_OK);
    assert(bit_writer_write_bit(&writer, 2) == BIT_INVALID_ARGUMENT);
    assert(bit_writer_align(&writer) == BIT_OK);
    for (unsigned n = 1; n <= 16; ++n) {
        for (unsigned i = 0; i < n; ++i) {
            assert(bit_writer_write_bit(&writer, (0xb36du >> (15-i)) & 1) == BIT_OK);
        }
        assert(bit_writer_align(&writer) == BIT_OK);
        assert(bit_writer_align(&writer) == BIT_OK);
    }
    assert(fputc(0x81, file) == 0x81);
    rewind(file);
    for (unsigned n = 1; n <= 16; ++n) {
        unsigned expected = 0xb36du & (0xffffu << (16-n));
        assert(fgetc(file) == (int)(expected >> 8));
        if (n > 8) {
            assert(fgetc(file) == (int)(expected & 255));
        }
    }
    rewind(file);
    assert(bit_reader_init(&reader, file) == BIT_OK);
    uint8_t bit;
    assert(bit_reader_read_bit(&reader, NULL) == BIT_INVALID_ARGUMENT);
    for (unsigned n = 1; n <= 16; ++n) {
        for (unsigned i = 0; i < n; ++i) {
            assert(bit_reader_read_bit(&reader, &bit) == BIT_OK);
            assert(bit == ((0xb36du >> (15-i)) & 1));
        }
        assert(bit_reader_align(&reader) == BIT_OK);
    }
    assert(bit_reader_read_bit(&reader, &bit) == BIT_OK && bit == 1);
    assert(bit_reader_align(&reader) == BIT_INVALID_PADDING);
    for (unsigned i = 0; i < 7; ++i) {
        assert(bit_reader_read_bit(&reader, &bit) == BIT_OK);
    }
    assert(bit_reader_read_bit(&reader, &bit) == BIT_EOF && bit == 1);
    assert(fclose(file) == 0);
    assert(remove("bits.bin") == 0);
    puts("bitstream: PASS");
    return 0;
}
