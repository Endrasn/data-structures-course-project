#ifndef HUFFLOG_HUFFMAN_H
#define HUFFLOG_HUFFMAN_H

#include <stdint.h>
#include "freq.h"

enum {
    HUFF_MAX_NODES = 2 * HUFF_SYMBOLS - 1,
    HUFF_MAX_BITS = HUFF_SYMBOLS - 1
};

typedef uint16_t HuffIndex;
#define HUFF_NONE UINT16_MAX

typedef struct {
    uint64_t weight;
    uint16_t order_id; /* 叶子为字节值，内部节点从 256 递增。 */
    HuffIndex left;
    HuffIndex right;
    uint8_t symbol;    /* 仅当左右均为 HUFF_NONE 时有效。 */
} HuffNode;

typedef struct {
    HuffNode nodes[HUFF_MAX_NODES];
    uint16_t count; /* 有效下标为 [0, count)。 */
    HuffIndex root; /* 空树为 HUFF_NONE，下标 0 有效。 */
} HuffTree;

typedef struct {
    uint8_t bits[HUFF_MAX_BITS]; /* 每项存数字 0 或 1，根到叶顺序。 */
    uint8_t len;                 /* 0 表示未出现，不使用字符串结束符。 */
} HuffCode;

typedef struct {
    HuffCode codes[HUFF_SYMBOLS];
} HuffCodeMap;

typedef enum {
    HUFF_OK = 0,
    HUFF_INVALID_ARGUMENT,
    HUFF_INVALID_TREE,
    HUFF_CAPACITY_EXCEEDED
} HuffStatus;

/* 由调用方提供输出空间。按 (weight, order_id) 升序弹出，先左后右。
 * 全零表成功产生空树。函数不保存输入指针。 */
HuffStatus build_huffman_tree(const FreqTable *table, HuffTree *tree);

/* 左 0 右 1。空树生成全空码表，单叶树生成一位 0。
 * 结构无效或深度超过 HUFF_MAX_BITS 时返回 HUFF_INVALID_TREE。 */
HuffStatus generate_codes(const HuffTree *tree, HuffCodeMap *map);

#endif
