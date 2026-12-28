/* 验证下标与排序键分离、建树期间追加节点、容量和错误行为。 */
#include "min_heap.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>

static void expect_pop(MinHeap *heap, HuffIndex expected)
{
    HuffIndex actual = HUFF_NONE;
    assert(min_heap_pop(heap, &actual) == HEAP_OK);
    assert(actual == expected);
}

static void check_errors(void)
{
    HuffTree tree = {0};
    MinHeap heap = {0};
    HuffIndex index = HUFF_NONE;
    assert(min_heap_init(NULL, &tree) == HEAP_INVALID_ARGUMENT);
    assert(min_heap_init(&heap, NULL) == HEAP_INVALID_ARGUMENT);
    assert(min_heap_push(NULL, 0) == HEAP_INVALID_ARGUMENT);
    assert(min_heap_pop(NULL, &index) == HEAP_INVALID_ARGUMENT);
    assert(min_heap_push(&heap, 0) == HEAP_INVALID_ARGUMENT);
    assert(min_heap_pop(&heap, &index) == HEAP_INVALID_ARGUMENT);
    assert(min_heap_init(&heap, &tree) == HEAP_OK);
    assert(min_heap_pop(&heap, &index) == HEAP_EMPTY);
    assert(index == HUFF_NONE);
    tree.count = 1;
    assert(min_heap_push(&heap, 0) == HEAP_OK);
    assert(min_heap_push(&heap, 1) == HEAP_INVALID_ARGUMENT);
    assert(min_heap_push(&heap, HUFF_NONE) == HEAP_INVALID_ARGUMENT);
    assert(min_heap_pop(&heap, NULL) == HEAP_INVALID_ARGUMENT);
    assert(heap.size == 1);
    expect_pop(&heap, 0);
    assert(heap.size == 0);
}

static void check_merge(void)
{
    HuffTree tree = {.count = 3};
    tree.nodes[0] = (HuffNode){.weight = 1, .order_id = 67};
    tree.nodes[1] = (HuffNode){.weight = 2, .order_id = 65};
    tree.nodes[2] = (HuffNode){.weight = 1, .order_id = 66};
    MinHeap heap;
    assert(min_heap_init(&heap, &tree) == HEAP_OK);
    for (HuffIndex i = 0; i < tree.count; ++i) {
        assert(min_heap_push(&heap, i) == HEAP_OK);
    }
    expect_pop(&heap, 2);
    expect_pop(&heap, 0);
    tree.nodes[tree.count++] = (HuffNode){.weight = 2, .order_id = 256};
    assert(min_heap_push(&heap, 3) == HEAP_OK);
    expect_pop(&heap, 1);
    expect_pop(&heap, 3);
}

static void check_capacity(void)
{
    HuffTree tree = {.count = HUFF_MAX_NODES};
    MinHeap heap;
    assert(min_heap_init(&heap, &tree) == HEAP_OK);
    /* 反向插入，混合相同权重和跨 32 位的权重，最高合法下标为 510。 */
    for (unsigned i = 0; i < HUFF_SYMBOLS; ++i) {
        HuffIndex index = HUFF_MAX_NODES - 1 - i;
        tree.nodes[index].weight = ((uint64_t)(i % 8) << 32) + 1;
        tree.nodes[index].order_id = HUFF_SYMBOLS - 1 - i;
        assert(min_heap_push(&heap, index) == HEAP_OK);
    }
    assert(min_heap_push(&heap, 0) == HEAP_FULL);
    assert(heap.size == HUFF_SYMBOLS);
    for (int group = 0; group < 8; ++group) {
        for (int i = 248 + group; i >= 0; i -= 8) {
            expect_pop(&heap, HUFF_MAX_NODES - 1 - i);
        }
    }
    assert(heap.size == 0);
}

int main(void)
{
    check_errors();
    check_merge();
    check_capacity();
    puts("min_heap: PASS");
    return 0;
}
