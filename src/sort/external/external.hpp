#pragma once

#ifndef EMS_EXTERNAL_HPP
#define EMS_EXTERNAL_HPP

#include <iostream>

#include "../../common.hpp"

using namespace std;

// Items-Pages Collection: Utility for iterating over and manipulating a collection of pages
//  - Input: Reading and iterating over items (repeating when the end is reached)
//  - Output: Writing items (flushing once the end is reached)
// Important: Having all properties accessible externally - The class simply serves as a wrapper with minor utilities
class items_pages_collection_t
{
public:
  // State / properties
  item_t *data_pages; // Pointer to the buffer of pages which stores the items (For input / output)
  size_t items_count; // Total number of items in the buffer / pages
  size_t item_idx;    // IDX of the current item

  // Allowing explicit and default construction (Allowing pre-initialization)
  items_pages_collection_t() : data_pages(nullptr), items_count(0), item_idx(0) {};
  items_pages_collection_t(item_t *data, size_t items_count) : data_pages(data), items_count(items_count), item_idx(0) {};
  // Copying and moving constructors are auto-generated -> For copying / moving in the Binary-Heap

  // Not deallocating the buffer -> No destructor

  // Note: Not caching / pre-computing to save space (8 bytes per each item is quite a lot)
  inline size_t pages_count()
  {
    return items_pages_count_for(items_count);
  }

  // IMPORTANT: TRUSTING READERS AND WRITERS / GETTERS AND SETTERS
  inline item_t read_item()
  {
    return data_pages[item_idx];
  }
  inline void write_item(item_t item)
  {
    data_pages[item_idx] = item;
  }

  // Only going to the next item if there is one
  inline bool next()
  {
    if ((item_idx + 1) < items_count)
    {
      item_idx++;
      return true;
    }

    return false;
  }
};

//
// Sorted runs: Represent series of consequtive pages of sorted items
//

struct sorted_run_t
{
  // Number of the page in the work-file / on-disk to read from (Starting -> Current)
  size_t page_number;

  // Number of items in the run (Total -> Current)
  size_t items_count;
};
const size_t SORTED_RUN_SIZE = sizeof(sorted_run_t);
const size_t SORTED_RUNS_PER_PAGE = PAGE_SIZE / SORTED_RUN_SIZE;

//
// Merge-run items: Used for merging sorted runs together one item at a time
// Data: A collection of buffer pages with the input -> Can access the current item
// Metadata: Associative information about the run -> Retrieving more items
//

struct merge_run_item_t
{
  // Data
  items_pages_collection_t items;

  // Metadata
  sorted_run_t *sorted_run_ptr;
};
const size_t MERGE_RUN_ITEM_SIZE = sizeof(merge_run_item_t);
const size_t MERGE_RUN_ITEMS_PER_PAGE = PAGE_SIZE / MERGE_RUN_ITEM_SIZE;

inline size_t merge_run_items_pages_count_for(size_t runs_to_merge_count)
{
  // IMPORTANT: +1 to take the fact that the pages are dedicated to a Binary-Heap
  size_t mr_items_count = runs_to_merge_count + 1;
  return mr_items_count / MERGE_RUN_ITEMS_PER_PAGE + ((mr_items_count % MERGE_RUN_ITEMS_PER_PAGE == 0) ? 0 : 1);
}

//
// External-Merge-Sort: Allows splitting the data and pieces of functionality nicely
//

class external_merge_sorter_t
{
private:
  //
  // Inputs / data
  //

  // File-descriptors for data-file (input / output) and work-file (tmp work-space)
  int data_file_fd;
  int work_file_fd;

  // Number of actual items to merge
  size_t items_count;

  // Work memory -> Gets split into individual pieces in the internal state
  char *work_mem;
  size_t work_mem_size;

  //
  // Internal state
  //

  // Total number of pages with the items
  size_t items_pages_count;

  // Total number of pages available for all work
  size_t work_pages_count;

  // Common: Phases 1 (Sorting) and 2 (Merging)
  // Pages for storing sorted-runs -> Backing the queue / circular-array
  sorted_run_t *sorted_runs;
  size_t sorted_runs_pages_count;
  // Pages for performing the actual work
  //  - Phase 1: Sorting individual runs
  //  - Phase 2: Merging runs (Input / Output / Binary-Heap pages)
  item_t *buffer_pages;
  size_t buffer_pages_count;

  // Phase 1: No extra internal state

  // Phase 2: Maximum number of sorted-runs that can be merged together
  //  - Taking the number of buffer-pages into account (Input and Output)
  //  - Taking the number of pages needed to be dedicated to the Binary-Heap into account
  size_t max_sorted_runs_merge_count;

  // Flag: Determined if the sorting has been performed -> Avoiding repeating
  bool is_sorted = false;

public:
  // Disabling move and copy constructors
  external_merge_sorter_t(const external_merge_sorter_t &) = delete;
  external_merge_sorter_t(external_merge_sorter_t &&) = delete;
  external_merge_sorter_t &operator=(const external_merge_sorter_t &) = delete;
  external_merge_sorter_t &operator=(external_merge_sorter_t &&) = delete;

  // Initilaizes the internal state
  external_merge_sorter_t(
      int data_file_fd,
      int work_file_fd,
      size_t items_count,
      char *work_mem,
      size_t work_mem_size);

  // Actually performs the sorting
  void sort_data();

  // For debugging / checking
  inline void show_state()
  {
    cout << "EXTERNAL-MERGE-SORT INTERNAL-STATE: START" << endl;
    cout << sorted_runs_pages_count << " - " << sorted_runs << endl;
    cout << buffer_pages_count << " - " << buffer_pages << endl;
    cout << max_sorted_runs_merge_count << endl;
    cout << "EXTERNAL-MERGE-SORT INTERNAL-STATE: END" << endl;
  }
};

#endif
