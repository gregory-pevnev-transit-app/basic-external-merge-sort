//
// Initializing the state external-merge-sorter (Involves validation / memory-partitioning / etc.)
//

#include "external.hpp"

// How may sorted-runs of the specified size are needed to hold all of the items on the provided number of pages
inline size_t count_sorted_runs_for(size_t sort_buffer_pages_count, size_t items_pages_count)
{
  return (items_pages_count / sort_buffer_pages_count) + (items_pages_count % sort_buffer_pages_count == 0 ? 0 : 1);
}

//
// Preparing work-memory to be used by the algorithm -> Partitioning / Splitting / Sharding
// Layout: Using the allocated work-memory the following way
// Stage 1 (Sorting runs): [Sorted-runs array (Circular array)][Buffer pages (Sorting-memory)]
//  - Sorted-runs array: Storing data about each sorted run in the work-file -> As little as possible => JUST ENOUGH
//  - Runs sorting-memory: Memory for actually sorting runs -> All remaining pages => Making initial runs as big as possible
// Stage 2 (Merging runs): [Sorted-runs array (Circular array)][Merge-run-items array (Binary-heap)][Output pages][Input pages]
//  - Sorted-runs array: Keeping track of runs (Both initial and merged)
//  - Merge-run-items array: Backing the binary-heap for choosing items to merge -> An item for each run getting merged
//  - Output-pages: Page(s) for outputting the merged run
//  - Input-pages: Page(s) for loading pages of a sorted-run getting merged
//
external_merge_sorter_t::external_merge_sorter_t(
    int data_file_fd,
    int work_file_fd,
    size_t items_count,
    char *work_mem,
    size_t work_mem_size) : data_file_fd(data_file_fd),
                            work_file_fd(work_file_fd),
                            items_count(items_count),
                            work_mem(work_mem),
                            work_mem_size(work_mem_size)
{
  // Number of items to sort in terms of pages (The last can be semi-filled)
  items_pages_count = items_pages_count_for(items_count);

  // Guaranteed to be exactly page-sized (Validated)
  work_pages_count = work_mem_size / PAGE_SIZE;

  // Finding the minimum possible (but still usable) number of pages to use for holding sorted-runs
  // Sizes:
  //  - Items (8 bytes): One 4KB page can hold 512 items
  //  - Sorted-runs (16 bytes): One 4KB page can hold 256 sorted-runs (Points to N pages of sorted items)
  // Examples: Ignoring how work-memory would be used afterwards (NOT enough in all the cases below)
  //  - 1500 items + 2 work-memory pages: Valid
  //    - Sort-memory: 1 page -> Runs are of size 512 at most => 3 sorted-runs are needed ([1500/512])
  //    - Sorted-runs: 1 page -> Can hold 256 sorted-runs (Only needs to hold 3 sorted-runs in reality)
  //  - 131073 items + 2 work-memory pages: Invalid
  //    - Sort-memory: 1 page -> Runs are of size 512 at most => 257 sorted-runs
  //    - Sorted-runs: 1 page -> Can only hold 256 sorted-runs (NOT ENOUGH) => OUT OF WORK MEMORY
  //  - 131073 items + 3 work-memory pages: Valid (Larger SORTED-RUNS, NOT THE MEMORY TO HOLD THEM)
  //    - Sort-memory: 2 pages -> Runs are of size 1024 at most => 129 sorted-runs
  //    - Sorted-runs: 1 page -> Can STILL only hold 256 sorted-runs (BUT IT IS ENOUGH NOW)
  //  - 524288 items + 4 work-memory pages: Valid (Having to extend sorted-runs memory as well)
  //    - Sort-memory: 2 pages -> Runs are of size 1024 at most => 512 sorted-runs
  //    - Sorted-runs: 2 pages -> Can now hold 512 sorted-runs (JUST ENOUGH, ONE MORE ITEM / SORTED RUN AND IT WOULD BE TO MUCH)
  sorted_runs_pages_count = 1;
  buffer_pages_count = work_pages_count - 1;
  while (buffer_pages_count >= 1 && (sorted_runs_pages_count * SORTED_RUNS_PER_PAGE < count_sorted_runs_for(buffer_pages_count, items_pages_count)))
  {
    sorted_runs_pages_count++;
    buffer_pages_count--;
  }
  if (buffer_pages_count < 1)
    throw "INITIALIZATION ERROR: Out of work-memory: Cannot hold all of the sorted runs in memory";

  // Determining the maximum number of sorted-runs that can be merged at a time
  // Approach: Finding the minimum possible number of pages to use for holding merge-run items
  // Sizes:
  //  - Merge-run items (32 bytes): One 4KB page can hold 128 merge-run items -> TAKING THE 0 EMPTY-ITEM OF BINARY-HEAP ARRAY INTO ACCOUNT (-1)
  //  - Items / Sorted-runs: Do NOT matter (Only caring about having enough memory to merge N runs at a time using buffer-pages)
  // Examples: Do NOT take the sorted-runs and memory allocated to them into account
  //  - 4 work-memory pages: The minimum number of pages needed to perform merge-operation
  //    - Output-page: 1 (CONSTANT)
  //    - Buffer-pages: 2 (As many as possible)
  //    - Merge-run items (Binary-Heap): 1 page -> Can keep track of 128 buffer-pages (Only needs to track 2)
  //  - 129 work-memory pages:
  //    - Output-page: 1 (CONSTANT)
  //    - Buffer-pages: 127 (As many as possible)
  //    - Merge-run items (Binary-Heap): 1 page -> Can keep track of 127 buffer-pages (JUST ENOUGH)
  //  - 258 work-memory pages:
  //    - Output-page: 1 (CONSTANT)
  //    - Buffer-pages: 255 (As many as possible)
  //    - Merge-run items (Binary-Heap): 2 pages -> Can keep track of 255 buffer-pages (JUST ENOUGH ONCE AGAIN)
  size_t merge_run_items_pages_count = 1;
  max_sorted_runs_merge_count = buffer_pages_count - 2; // Taking binary-heap and output-page into account
  while (max_sorted_runs_merge_count >= 2 && (merge_run_items_pages_count * MERGE_RUN_ITEMS_PER_PAGE - 1 < max_sorted_runs_merge_count))
  {
    merge_run_items_pages_count++;
    max_sorted_runs_merge_count--;
  }
  if (max_sorted_runs_merge_count < 2)
    throw "INITIALIZATION ERROR: Out of work-memory: Not enough for merging sorted runs";

  // Only performing assignment of work-memory once everything is deemed valid
  sorted_runs = (sorted_run_t *)work_mem;
  buffer_pages = (item_t *)(work_mem + PAGE_SIZE * sorted_runs_pages_count);
}
