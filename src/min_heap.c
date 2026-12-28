/* 数组最小堆。堆内只移动下标，节点由调用方的 HuffTree 持有。 */
#include "min_heap.h"

#include <stdbool.h>
#include <stddef.h>

static bool precedes(const HuffTree *tree, HuffIndex a, HuffIndex b)
{
    const HuffNode *x = &tree->nodes[a];
    const HuffNode *y = &tree->nodes[b];
    if (x->weight != y->weight) {
        return x->weight < y->weight;
    }
    return x->order_id < y->order_id;
}

HeapStatus min_heap_init(MinHeap *heap, const HuffTree *tree)
{
    if (!heap || !tree || tree->count > HUFF_MAX_NODES) {
        return HEAP_INVALID_ARGUMENT;
    }
    heap->tree = tree;
    heap->size = 0;
    return HEAP_OK;
}

HeapStatus min_heap_push(MinHeap *heap, HuffIndex index)
{
    if (!heap || !heap->tree || heap->tree->count > HUFF_MAX_NODES ||
        index >= heap->tree->count) {
        return HEAP_INVALID_ARGUMENT;
    }
    if (heap->size >= HUFF_SYMBOLS) {
        return HEAP_FULL;
    }

    size_t pos = heap->size++;
    while (pos > 0) {
        size_t parent = (pos - 1) / 2;
        if (!precedes(heap->tree, index, heap->items[parent])) {
            break;
        }
        heap->items[pos] = heap->items[parent];
        pos = parent;
    }
    heap->items[pos] = index;
    return HEAP_OK;
}

HeapStatus min_heap_pop(MinHeap *heap, HuffIndex *index)
{
    if (!heap || !heap->tree || !index || heap->size > HUFF_SYMBOLS ||
        heap->tree->count > HUFF_MAX_NODES) {
        return HEAP_INVALID_ARGUMENT;
    }
    if (heap->size == 0) {
        return HEAP_EMPTY;
    }

    *index = heap->items[0];
    HuffIndex last = heap->items[--heap->size];
    if (heap->size == 0) {
        return HEAP_OK;
    }

    /* 让较小的孩子上移，直到末尾节点可以填入空位。 */
    size_t pos = 0;
    while (2 * pos + 1 < heap->size) {
        size_t child = 2 * pos + 1;
        if (child + 1 < heap->size &&
            precedes(heap->tree, heap->items[child + 1], heap->items[child])) {
            ++child;
        }
        if (!precedes(heap->tree, heap->items[child], last)) {
            break;
        }
        heap->items[pos] = heap->items[child];
        pos = child;
    }
    heap->items[pos] = last;
    return HEAP_OK;
}
