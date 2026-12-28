/* HUF1 单文件编解码。归档整数逐字节小端存储，正文按位传输。 */
#include "codec.h"
#include "bitstream.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#ifndef _WIN32
#include <sys/stat.h>
#endif

static bool valid_path(const char *path)
{
    return path && *path;
}

static CodecStatus analyze(const char *path, HuffAnalysis *data, HuffTree *tree)
{
    FreqStatus status = build_freq_table(path, &data->frequencies, &data->orig_size);
    if (status != FREQ_OK) {
        return status == FREQ_OVERFLOW ? CODEC_OVERFLOW : CODEC_IO_ERROR;
    }
    if (build_huffman_tree(&data->frequencies, tree) != HUFF_OK ||
        generate_codes(tree, &data->map) != HUFF_OK) {
        return CODEC_INTERNAL_ERROR;
    }
    return CODEC_OK;
}

CodecStatus analyze_file(const char *path, HuffAnalysis *data)
{
    if (!valid_path(path) || !data) {
        return CODEC_INVALID_ARGUMENT;
    }
    HuffTree tree;
    return analyze(path, data, &tree);
}

static CodecStatus read_error(FILE *file)
{
    return ferror(file) ? CODEC_IO_ERROR : CODEC_TRUNCATED;
}

static bool write_le(FILE *file, uint64_t value, unsigned width)
{
    for (unsigned i = 0; i < width; ++i) {
        if (fputc((int)(value & 255), file) == EOF) {
            return false;
        }
        value >>= 8;
    }
    return true;
}

static bool read_le(FILE *file, uint64_t *value, unsigned width)
{
    *value = 0;
    for (unsigned i = 0; i < width; ++i) {
        int byte = fgetc(file);
        if (byte == EOF) {
            return false;
        }
        *value |= (uint64_t)byte << (8 * i);
    }
    return true;
}

static CodecStatus read_bit(BitReader *reader, uint8_t *bit)
{
    BitStatus status = bit_reader_read_bit(reader, bit);
    if (status == BIT_EOF) {
        return CODEC_TRUNCATED;
    }
    return status == BIT_OK ? CODEC_OK : CODEC_IO_ERROR;
}

/* 非空树有 k 个叶子和 k-1 个内部节点，前序表示占 10k-1 位。 */
static uint64_t tree_header_size(const HuffTree *tree)
{
    unsigned leaves = (tree->count + 1u) / 2;
    return HUFF_PREFIX_BYTES + (10 * leaves + 6) / 8;
}

static bool write_node(BitWriter *writer, const HuffTree *tree, HuffIndex index)
{
    const HuffNode *node = &tree->nodes[index];
    bool leaf = node->left == HUFF_NONE;
    if (bit_writer_write_bit(writer, leaf) != BIT_OK) {
        return false;
    }
    if (!leaf) {
        return write_node(writer, tree, node->left) &&
               write_node(writer, tree, node->right);
    }
    for (int i = 7; i >= 0; --i) {
        if (bit_writer_write_bit(writer, (node->symbol >> i) & 1) != BIT_OK) {
            return false;
        }
    }
    return true;
}

typedef struct {
    BitReader reader;
    bool seen[HUFF_SYMBOLS];
    uint16_t next_order;
} TreeParser;

static CodecStatus read_node(TreeParser *parser, HuffTree *tree,
                             HuffIndex *index, unsigned depth)
{
    if (tree->count >= HUFF_MAX_NODES) {
        return CODEC_INVALID_HEADER;
    }
    uint8_t leaf;
    CodecStatus status = read_bit(&parser->reader, &leaf);
    if (status != CODEC_OK) {
        return status;
    }
    *index = tree->count++;
    HuffNode *node = &tree->nodes[*index];
    *node = (HuffNode){.left = HUFF_NONE, .right = HUFF_NONE};
    if (leaf) {
        for (int i = 7; i >= 0; --i) {
            uint8_t bit;
            status = read_bit(&parser->reader, &bit);
            if (status != CODEC_OK) {
                return status;
            }
            node->symbol |= (uint8_t)(bit << i);
        }
        if (parser->seen[node->symbol]) {
            return CODEC_INVALID_HEADER;
        }
        parser->seen[node->symbol] = true;
        node->order_id = node->symbol;
        return CODEC_OK;
    }
    if (depth >= HUFF_MAX_BITS || parser->next_order >= HUFF_MAX_NODES) {
        return CODEC_INVALID_HEADER;
    }
    node->order_id = parser->next_order++;
    status = read_node(parser, tree, &node->left, depth + 1);
    if (status != CODEC_OK) {
        return status;
    }
    return read_node(parser, tree, &node->right, depth + 1);
}

static CodecStatus read_tree(FILE *in, HuffTree *tree, CodecStats *stats)
{
    tree->count = 0;
    tree->root = HUFF_NONE;
    if (stats->orig_size) {
        TreeParser parser = {.next_order = HUFF_SYMBOLS};
        bit_reader_init(&parser.reader, in);
        CodecStatus status = read_node(&parser, tree, &tree->root, 0);
        if (status != CODEC_OK) {
            return status;
        }
        if (bit_reader_align(&parser.reader) != BIT_OK ||
            (tree->count + 1u) / 2 > stats->orig_size) {
            return CODEC_INVALID_HEADER;
        }
    }
    stats->header_size = tree_header_size(tree);
    return CODEC_OK;
}

static CodecStatus write_header(FILE *out, const FreqTable *table,
                                const HuffTree *tree, CodecStats *stats)
{
    if (fwrite(HUFF_MAGIC, 1, 4, out) != 4 || fputc(stats->mode, out) == EOF ||
        !write_le(out, stats->orig_size, 8)) {
        return CODEC_IO_ERROR;
    }
    if (stats->mode == HEADER_TREE) {
        BitWriter writer;
        bit_writer_init(&writer, out);
        if ((tree->count && !write_node(&writer, tree, tree->root)) ||
            bit_writer_align(&writer) != BIT_OK) {
            return CODEC_IO_ERROR;
        }
        stats->header_size = tree_header_size(tree);
        return CODEC_OK;
    }
    for (size_t i = 0; i < HUFF_SYMBOLS; ++i) {
        if (!write_le(out, table->count[i], 4)) {
            return CODEC_IO_ERROR;
        }
    }
    stats->header_size = HUFF_PREFIX_BYTES + HUFF_FREQ_BYTES;
    return CODEC_OK;
}

static CodecStatus read_header(FILE *in, FreqTable *table, HuffTree *tree,
                               CodecStats *stats)
{
    char magic[4];
    if (fread(magic, 1, sizeof magic, in) != sizeof magic) {
        return read_error(in);
    }
    if (memcmp(magic, HUFF_MAGIC, 4)) {
        return CODEC_INVALID_HEADER;
    }
    int mode = fgetc(in);
    if (mode == EOF) {
        return read_error(in);
    }
    if (mode != HEADER_FREQ && mode != HEADER_TREE) {
        return CODEC_INVALID_HEADER;
    }
    stats->mode = (HeaderMode)mode;
    if (!read_le(in, &stats->orig_size, 8)) {
        return read_error(in);
    }
    if (mode == HEADER_TREE) {
        /* 两种模式都以 256 个 32 位计数为输入，限制位数累加的上界。 */
        if (stats->orig_size > (uint64_t)HUFF_SYMBOLS * UINT32_MAX) {
            return CODEC_INVALID_HEADER;
        }
        return read_tree(in, tree, stats);
    }
    uint64_t sum = 0;
    for (size_t i = 0; i < HUFF_SYMBOLS; ++i) {
        uint64_t value;
        if (!read_le(in, &value, 4)) {
            return read_error(in);
        }
        table->count[i] = (uint32_t)value;
        sum += value;
    }
    if (sum != stats->orig_size) {
        return CODEC_INVALID_HEADER;
    }
    stats->header_size = HUFF_PREFIX_BYTES + HUFF_FREQ_BYTES;
    return build_huffman_tree(table, tree) == HUFF_OK ? CODEC_OK : CODEC_INTERNAL_ERROR;
}

static CodecStatus encode_stream(FILE *in, FILE *out, HuffAnalysis *data,
                                 const HuffTree *tree, CodecStats *stats)
{
    stats->orig_size = data->orig_size;
    CodecStatus status = write_header(out, &data->frequencies, tree, stats);
    if (status != CODEC_OK) {
        return status;
    }
    BitWriter writer;
    bit_writer_init(&writer, out);
    uint64_t bits = 0;
    for (uint64_t n = 0; n < data->orig_size; ++n) {
        int byte = fgetc(in);
        /* 第二遍消耗首遍计数，拒绝长度或频度已经变化的输入。 */
        if (byte == EOF || !data->frequencies.count[byte]) {
            return CODEC_IO_ERROR;
        }
        --data->frequencies.count[byte];
        const HuffCode *code = &data->map.codes[byte];
        for (size_t j = 0; j < code->len; ++j) {
            if (bit_writer_write_bit(&writer, code->bits[j]) != BIT_OK) {
                return CODEC_IO_ERROR;
            }
        }
        bits += code->len;
    }
    if (fgetc(in) != EOF || ferror(in) || bit_writer_align(&writer) != BIT_OK) {
        return CODEC_IO_ERROR;
    }
    stats->archive_size = stats->header_size + (bits + 7) / 8;
    return CODEC_OK;
}

static CodecStatus decode_stream(FILE *in, FILE *out, CodecStats *stats)
{
    FreqTable table;
    HuffTree tree;
    CodecStatus status = read_header(in, &table, &tree, stats);
    if (status != CODEC_OK) {
        return status;
    }
    BitReader reader;
    bit_reader_init(&reader, in);
    uint64_t bits = 0;
    for (uint64_t n = 0; n < stats->orig_size; ++n) {
        HuffIndex index = tree.root;
        do {
            uint8_t bit;
            status = read_bit(&reader, &bit);
            if (status != CODEC_OK) {
                return status;
            }
            ++bits;
            const HuffNode *node = &tree.nodes[index];
            if (node->left == HUFF_NONE) {
                /* 单叶树也必须消耗一位 0。 */
                if (bit) {
                    return CODEC_INVALID_PAYLOAD;
                }
                break;
            }
            index = bit ? node->right : node->left;
        } while (tree.nodes[index].left != HUFF_NONE);

        uint8_t byte = tree.nodes[index].symbol;
        if (stats->mode == HEADER_FREQ) {
            if (!table.count[byte]) {
                return CODEC_INVALID_PAYLOAD;
            }
            --table.count[byte];
        }
        if (fputc(byte, out) == EOF) {
            return CODEC_IO_ERROR;
        }
    }
    if (bit_reader_align(&reader) != BIT_OK || fgetc(in) != EOF) {
        return CODEC_INVALID_PAYLOAD;
    }
    stats->archive_size = stats->header_size + (bits + 7) / 8;
    return ferror(in) ? CODEC_IO_ERROR : CODEC_OK;
}

static bool same_file(const char *a, const char *b)
{
    if (!strcmp(a, b)) {
        return true;
    }
#ifndef _WIN32
    struct stat x, y;
    return stat(a, &x) == 0 && stat(b, &y) == 0 &&
           x.st_dev == y.st_dev && x.st_ino == y.st_ino;
#else
    /* Windows 路径别名由排他创建保护。 */
    return false;
#endif
}

static CodecStatus transform(const char *source, const char *target,
                             HeaderMode mode, bool encode, CodecStats *stats)
{
    if (!valid_path(source) || !valid_path(target) || !stats) {
        return CODEC_INVALID_ARGUMENT;
    }
    if (same_file(source, target)) {
        return CODEC_SAME_FILE;
    }
    HuffAnalysis data;
    HuffTree tree;
    if (encode) {
        CodecStatus status = analyze(source, &data, &tree);
        if (status != CODEC_OK) {
            return status;
        }
    }
    FILE *in = fopen(source, "rb");
    if (!in) {
        return CODEC_IO_ERROR;
    }
    /* 排他创建，确保失败清理时不会删除已有文件。 */
    FILE *out = fopen(target, "wbx");
    if (!out) {
        fclose(in);
        return CODEC_IO_ERROR;
    }
    CodecStats result = {.mode = mode};
    CodecStatus status = encode ? encode_stream(in, out, &data, &tree, &result)
                                : decode_stream(in, out, &result);
    int input_error = fclose(in);
    int output_error = fclose(out);
    if (input_error || output_error) {
        status = CODEC_IO_ERROR;
    }
    if (status != CODEC_OK) {
        return remove(target) == 0 ? status : CODEC_IO_ERROR;
    }
    *stats = result;
    return CODEC_OK;
}

CodecStatus encode_file(const char *source, const char *target, HeaderMode mode,
                        CodecStats *stats)
{
    if (mode != HEADER_FREQ && mode != HEADER_TREE) {
        return CODEC_INVALID_ARGUMENT;
    }
    return transform(source, target, mode, true, stats);
}

CodecStatus decode_file(const char *source, const char *target, CodecStats *stats)
{
    return transform(source, target, HEADER_FREQ, false, stats);
}

CodecStatus verify_files(const char *a, const char *b, uint64_t *offset)
{
    if (!valid_path(a) || !valid_path(b) || !offset) {
        return CODEC_INVALID_ARGUMENT;
    }
    FILE *left = fopen(a, "rb");
    if (!left) {
        return CODEC_IO_ERROR;
    }
    FILE *right = fopen(b, "rb");
    if (!right) {
        fclose(left);
        return CODEC_IO_ERROR;
    }
    uint8_t x[4096], y[4096];
    uint64_t pos = 0;
    CodecStatus status = CODEC_OK;
    for (;;) {
        size_t nx = fread(x, 1, sizeof x, left);
        size_t ny = fread(y, 1, sizeof y, right);
        if (ferror(left) || ferror(right)) {
            status = CODEC_IO_ERROR;
            break;
        }
        size_t i = 0;
        while (i < nx && i < ny && x[i] == y[i]) {
            ++i;
        }
        pos += i;
        if (i != nx || i != ny) {
            status = CODEC_DIFFERENT;
            break;
        }
        if (nx < sizeof x) {
            break;
        }
    }
    int first = fclose(left);
    if (fclose(right) || first) {
        return CODEC_IO_ERROR;
    }
    if (status != CODEC_IO_ERROR) {
        *offset = pos;
    }
    return status;
}

const char *codec_status_message(CodecStatus status)
{
    static const char *const messages[] = {
        "success", "invalid argument", "file I/O error or output already exists",
        "same input and output", "count overflow", "invalid archive header",
        "truncated archive", "invalid payload", "files differ", "internal error"
    };
    return (unsigned)status < sizeof messages / sizeof *messages
           ? messages[status] : "unknown codec status";
}
