#ifndef HUFFLOG_MIN_HEAP_H
#define HUFFLOG_MIN_HEAP_H

#include <stdint.h>
#include "huffman.h"

typedef struct {
    const HuffTree *tree; /* 借用节点池，在堆使用期间须保持地址有效。 */
    HuffIndex items[HUFF_SYMBOLS];
    uint16_t size;
} MinHeap;

typedef enum {
    HEAP_OK = 0,
    HEAP_INVALID_ARGUMENT,
    HEAP_FULL,
    HEAP_EMPTY
} HeapStatus;

/* 初始化为空堆。允许建树方追加节点，已入堆节点的比较键不可修改。 */
HeapStatus min_heap_init(MinHeap *heap, const HuffTree *tree);

/* 仅插入有效且尚未入堆的节点下标，唯一性由调用方保证。 */
HeapStatus min_heap_push(MinHeap *heap, HuffIndex index);

/* 移除并返回 (weight, order_id) 字典序最小的下标。空堆返回 HEAP_EMPTY。
 * push 和 pop 失败均保持堆不变。 */
HeapStatus min_heap_pop(MinHeap *heap, HuffIndex *index);

#endif
