/* 验证文件统计、最小堆建树和路径编码，以及外部树的结构约束。 */
#include "huffman.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void check_sample(const char *data, const char *expected)
{
    const char *path = "sample.bin";
    FILE *file = fopen(path, "wbx");
    assert(file);
    size_t length = strlen(data);
    assert(fwrite(data, 1, length, file) == length);
    assert(fclose(file) == 0);
    FreqTable table;
    uint64_t total;
    assert(build_freq_table(path, &table, &total) == FREQ_OK);
    assert(remove(path) == 0);
    assert(total == length);

    HuffTree tree;
    HuffCodeMap map;
    memset(&map, 0xff, sizeof map);
    assert(build_huffman_tree(&table, &tree) == HUFF_OK);
    assert(generate_codes(&tree, &map) == HUFF_OK);
    if (!length) {
        assert(tree.count == 0 && tree.root == HUFF_NONE);
    } else {
        assert(tree.root < tree.count && tree.nodes[tree.root].weight == total);
    }
    for (size_t b = 0; b < HUFF_SYMBOLS; ++b) {
        assert((map.codes[b].len != 0) == (table.count[b] != 0));
    }
    for (size_t i = 0; i < length; ++i) {
        const HuffCode *code = &map.codes[(uint8_t)data[i]];
        for (size_t j = 0; j < code->len; ++j) {
            assert(*expected && code->bits[j] == *expected - '0');
            ++expected;
        }
    }
    assert(!*expected);
}

static void check_full_table(void)
{
    FreqTable table;
    for (size_t i = 0; i < HUFF_SYMBOLS; ++i) {
        table.count[i] = UINT32_MAX;
    }
    HuffTree tree;
    HuffCodeMap map;
    assert(build_huffman_tree(&table, &tree) == HUFF_OK);
    assert(tree.count == HUFF_MAX_NODES);
    assert(tree.nodes[tree.root].weight == (uint64_t)UINT32_MAX * HUFF_SYMBOLS);
    assert(generate_codes(&tree, &map) == HUFF_OK);
    for (size_t i = 0; i < HUFF_SYMBOLS; ++i) {
        assert(map.codes[i].len == 8);
        for (size_t j = 0; j < 8; ++j) {
            assert(map.codes[i].bits[j] == ((i >> (7 - j)) & 1));
        }
    }
}

static void check_depth(void)
{
    /* 连续向右分支，两个最深的叶子恰好位于第 255 层。 */
    HuffTree tree = {.count = HUFF_MAX_NODES, .root = 0};
    for (HuffIndex i = 0; i < 255; ++i) {
        tree.nodes[i].left = 256 + i;
        tree.nodes[i].right = i + 1;
    }
    for (HuffIndex i = 255; i < tree.count; ++i) {
        tree.nodes[i] = (HuffNode){.left = HUFF_NONE, .right = HUFF_NONE,
                                   .symbol = (uint8_t)(i - 255)};
    }
    HuffCodeMap map;
    assert(generate_codes(&tree, &map) == HUFF_OK);
    assert(map.codes[0].len == 255 && map.codes[255].len == 255);
    for (size_t i = 0; i < 255; ++i) {
        assert(map.codes[0].bits[i] == 1);
    }
    assert(map.codes[255].bits[254] == 0);
    tree.nodes[255].left = 0;
    tree.nodes[255].right = 1;
    assert(generate_codes(&tree, &map) == HUFF_INVALID_TREE);
}

static void check_errors(void)
{
    FreqTable table = {.count = {1, 1}};
    HuffTree tree;
    HuffCodeMap map;
    assert(build_huffman_tree(NULL, &tree) == HUFF_INVALID_ARGUMENT);
    assert(build_huffman_tree(&table, NULL) == HUFF_INVALID_ARGUMENT);
    assert(generate_codes(NULL, &map) == HUFF_INVALID_ARGUMENT);
    assert(generate_codes(&tree, NULL) == HUFF_INVALID_ARGUMENT);
    assert(build_huffman_tree(&table, &tree) == HUFF_OK);
    HuffNode *root = &tree.nodes[tree.root];
    HuffIndex left = root->left;
    root->left = HUFF_NONE;
    assert(generate_codes(&tree, &map) == HUFF_INVALID_TREE);
    root->left = tree.count;
    assert(generate_codes(&tree, &map) == HUFF_INVALID_TREE);
    root->left = tree.root;
    assert(generate_codes(&tree, &map) == HUFF_INVALID_TREE);
    root->left = root->right;
    assert(generate_codes(&tree, &map) == HUFF_INVALID_TREE);
    root->left = left;
    tree.nodes[left].symbol = tree.nodes[root->right].symbol;
    assert(generate_codes(&tree, &map) == HUFF_INVALID_TREE);
    tree.root = left;
    assert(generate_codes(&tree, &map) == HUFF_INVALID_TREE);
    tree.count = HUFF_MAX_NODES + 1;
    assert(generate_codes(&tree, &map) == HUFF_INVALID_TREE);
}

int main(void)
{
    check_sample("", "");
    check_sample("AAAA", "0000");
    check_sample("ABBA", "0110");
    check_sample("AABC", "001011");
    check_full_table();
    check_depth();
    check_errors();
    puts("huffman: PASS");
    return 0;
}
