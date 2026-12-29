/* 用最小堆构建确定性的哈夫曼树，按根到叶的路径生成码表。 */
#include "huffman.h"
#include "min_heap.h"

#include <stdbool.h>
#include <string.h>

HuffStatus build_huffman_tree(const FreqTable *table, HuffTree *tree)
{
    if (!table || !tree) {
        return HUFF_INVALID_ARGUMENT;
    }
    tree->count = 0;
    tree->root = HUFF_NONE;
    MinHeap heap;
    if (min_heap_init(&heap, tree) != HEAP_OK) {
        return HUFF_INVALID_ARGUMENT;
    }

    for (uint16_t b = 0; b < HUFF_SYMBOLS; ++b) {
        if (table->count[b] == 0) {
            continue;
        }
        HuffIndex index = tree->count++;
        tree->nodes[index] = (HuffNode){
            .weight = table->count[b], .order_id = b,
            .left = HUFF_NONE, .right = HUFF_NONE, .symbol = (uint8_t)b
        };
        if (min_heap_push(&heap, index) != HEAP_OK) {
            return HUFF_CAPACITY_EXCEEDED;
        }
    }

    /* k 个叶子只会追加 k-1 个父节点，节点总数最多为 511。 */
    uint16_t order = HUFF_SYMBOLS;
    while (heap.size > 1) {
        HuffIndex left, right;
        if (min_heap_pop(&heap, &left) != HEAP_OK ||
            min_heap_pop(&heap, &right) != HEAP_OK) {
            return HUFF_INVALID_TREE;
        }
        HuffIndex parent = tree->count++;
        tree->nodes[parent] = (HuffNode){
            .weight = tree->nodes[left].weight + tree->nodes[right].weight,
            .order_id = order++, .left = left, .right = right
        };
        if (min_heap_push(&heap, parent) != HEAP_OK) {
            return HUFF_CAPACITY_EXCEEDED;
        }
    }
    if (heap.size && min_heap_pop(&heap, &tree->root) != HEAP_OK) {
        return HUFF_INVALID_TREE;
    }
    return HUFF_OK;
}

typedef struct {
    bool seen[HUFF_MAX_NODES];
    uint8_t path[HUFF_MAX_BITS];
    size_t visited;
} Traversal;

static bool visit(const HuffTree *tree, HuffIndex index, size_t depth,
                  Traversal *state, HuffCodeMap *map)
{
    /* 已访问节点再次出现，说明有环或两个分支共用子树。 */
    if (index >= tree->count || state->seen[index]) {
        return false;
    }
    state->seen[index] = true;
    ++state->visited;
    const HuffNode *node = &tree->nodes[index];
    if (node->left == HUFF_NONE && node->right == HUFF_NONE) {
        HuffCode *code = &map->codes[node->symbol];
        if (code->len != 0) {
            return false;
        }
        memcpy(code->bits, state->path, depth);
        /* 单叶树沿用清零后的首位，确保每个字节消耗一位。 */
        code->len = depth == 0 ? 1 : (uint8_t)depth;
        return true;
    }
    if (depth >= HUFF_MAX_BITS || node->left == HUFF_NONE ||
        node->right == HUFF_NONE) {
        return false;
    }

    state->path[depth] = 0;
    if (!visit(tree, node->left, depth + 1, state, map)) {
        return false;
    }
    state->path[depth] = 1;
    return visit(tree, node->right, depth + 1, state, map);
}

HuffStatus generate_codes(const HuffTree *tree, HuffCodeMap *map)
{
    if (!tree || !map) {
        return HUFF_INVALID_ARGUMENT;
    }
    memset(map, 0, sizeof *map);
    if (tree->count == 0) {
        return tree->root == HUFF_NONE ? HUFF_OK : HUFF_INVALID_TREE;
    }
    Traversal state = {0};
    if (tree->count > HUFF_MAX_NODES ||
        !visit(tree, tree->root, 0, &state, map) ||
        state.visited != tree->count) {
        return HUFF_INVALID_TREE;
    }
    return HUFF_OK;
}
