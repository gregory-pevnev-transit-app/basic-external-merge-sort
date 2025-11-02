#include "binary_heap.hpp"

// Requirements:
// - Expecting the capacity to be equal to size + 1 (Empty 0-index)
// - Expecting the items to be populated in arbitrary order (Starting from 1-index)
merge_run_items_binary_heap_t::merge_run_items_binary_heap_t(merge_run_item_t *items, size_t size) : items(items), size(size)
{
  for (size_t idx = size / 2; idx > 0; idx--)
  {
    move_down(idx);
  }
}

// Important: Trusting that the heap is used correctly -> No checks to maximize efficiency
//  - Not checking size against capacity for pushing
//  - Not checking size to be 0 when popping

void merge_run_items_binary_heap_t::push(merge_run_item_t item)
{
  size++;
  items[size] = item;

  move_up(size);
}

merge_run_item_t merge_run_items_binary_heap_t::pop()
{
  merge_run_item_t item = items[1];

  items[1] = items[size];
  size--;

  move_down(1);

  return item;
}
