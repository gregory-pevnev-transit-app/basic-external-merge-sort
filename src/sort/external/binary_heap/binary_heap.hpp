#pragma once

#ifndef EMS_BINARY_HEAP_HPP
#define EMS_BINARY_HEAP_HPP

//
// Binary-heap specifically for finding the smallest run-item when merging runs
//  - Performance: x3 faster than the STL implementation (Less overheads / More specific operations)
//  - Memory: Allows using pre-allocated memory provided via a pointer -> No extra heap allocations
// Features:
//  - Min-Heap: Finding the smallest run-item to merge first -> NO CUSTOM COMPARATORS / HEAVY LOGIC
//  - Fixed-size: The heap can only become smaller (Runs running out of items) -> NEVER GOING TO RUN OUT OF CAPACITY
//  - No allocations: Using the pre-allocated area for storing all the items / data -> CAN USE ALLOCATED MEMORY => NO DEALLOCATION
//  - Unsynchronized: Expected to be used by a single thread / process -> NO LOCKS / SYNCHRONIZATIONS NEEDED
//

#include "../external.hpp"

class merge_run_items_binary_heap_t
{
private:
  merge_run_item_t *items;
  size_t size;

  inline void swap_items(size_t idx1, size_t idx2)
  {
    // Note: Can use the 0-index item as swap-space (Not used for anything)
    items[0] = items[idx1];
    items[idx1] = items[idx2];
    items[idx2] = items[0];
  }

  inline void move_up(size_t idx)
  {
    size_t next_idx;

    while (idx > 1)
    {
      next_idx = idx / 2;

      if (items[idx].items.read_item() < items[next_idx].items.read_item())
      {
        swap_items(idx, next_idx);
        idx = next_idx;
      }
      else
        break;
    }
  }

  inline void move_down(size_t idx)
  {
    size_t next_idx, left_idx, right_idx;

    while (idx * 2 <= size)
    {
      left_idx = idx * 2;
      right_idx = idx * 2 + 1;

      // Choosing the child-node to attempt swapping / moving down to
      if (right_idx > size)
      {
        next_idx = left_idx;
      }
      else
      {
        next_idx = items[left_idx].items.read_item() < items[right_idx].items.read_item() ? left_idx : right_idx;
      }

      if (items[next_idx].items.read_item() < items[idx].items.read_item())
      {
        swap_items(idx, next_idx);
        idx = next_idx;
      }
      else
        break;
    }
  }

public:
  // Disabling move and copy constructors
  merge_run_items_binary_heap_t(const merge_run_items_binary_heap_t &) = delete;
  merge_run_items_binary_heap_t(merge_run_items_binary_heap_t &&) = delete;
  merge_run_items_binary_heap_t &operator=(const merge_run_items_binary_heap_t &) = delete;
  merge_run_items_binary_heap_t &operator=(merge_run_items_binary_heap_t &&) = delete;

  merge_run_items_binary_heap_t(merge_run_item_t *items, size_t size);

  void push(merge_run_item_t item);

  merge_run_item_t pop();

  inline merge_run_item_t top()
  {
    return items[1];
  }

  inline bool is_empty()
  {
    return size == 0;
  }
};

#endif
