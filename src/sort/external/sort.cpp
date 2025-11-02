//
// Performing the actual sorting of the external-merge-sort after everything's initialized and set up
//

#include <cstring>
#include <cstdlib>
#include <cmath>
#include <unistd.h>
#include <fcntl.h>
#include <algorithm>
#include <sys/mman.h>

#include "external.hpp"
#include "binary_heap/binary_heap.hpp"
#include "queue/queue.hpp"

using namespace std;

// Notes:
//  - Performing positional reads / writes -> Keeping track of exact pages manually (Not bothering with file-offsets)
//    - Data-File: Data needs to be re-written at the very end
//    - Work-File: Data needs to be read and written at random locations

void external_merge_sorter_t::sort_data()
{
  // Check if everything is already sorted
  if (is_sorted)
    return;

  //
  // Special case: Can sort everything in-memory in one go
  //
  if (work_pages_count * ITEMS_PER_PAGE >= items_count)
  {
    item_t *sort_pages = (item_t *)work_mem;

    size_t items_size_in_bytes = items_pages_count * PAGE_SIZE;
    if (pread(data_file_fd, sort_pages, items_size_in_bytes, 0) != (ssize_t)items_size_in_bytes)
    {
      throw "EXTERNAL-SORT: SPECIAL CASE: COULD NOT READ DATA CORRECTLY";
    }

    sort(sort_pages, sort_pages + items_count);

    if (pwrite(data_file_fd, sort_pages, items_size_in_bytes, 0) != (ssize_t)items_size_in_bytes)
    {
      throw "EXTERNAL-SORT: SPECIAL CASE: COULD NOT WRITE DATA CORRECTLY";
    }

    is_sorted = true;

    return;
  }

  // Finding out how many items can be sorted at a time
  const size_t max_sorted_run_items_count = buffer_pages_count * ITEMS_PER_PAGE;

  // Pointing to the page to read from / write to (Same locations during the first phase)
  //  - Data-File: Pointing to the page to read a new run from
  //  - Work-File: Pointing to the page to write the sorted run onto
  // -> Becomes a work-file pointer after the first phase (Outputting merged-runs)
  // => Going back to pointing to the data-file for the output (Outputting the last merged-run)
  size_t page_num = 0;

  // Keeping track of the total number of runs produced
  // Note: GUARANTEED to be within the work-memory partition (Work-memory initialization)
  size_t sorted_runs_count = 0;

  //
  // Stage 1: Producing sorted runs
  //
  {
    size_t current_sorted_run_items_count;
    size_t current_sorted_run_items_pages_count;
    size_t sorted_run_size_in_bytes; // Number of bytes that should be read / written for the sorted-run
    while (items_count > 0)
    {
      // 1. Determining the number of items to put into the run -> Corresponding number of pages
      current_sorted_run_items_count = min(items_count, max_sorted_run_items_count);
      current_sorted_run_items_pages_count = items_pages_count_for(current_sorted_run_items_count);
      sorted_run_size_in_bytes = current_sorted_run_items_pages_count * PAGE_SIZE; // Should read / write complete pages

      // 2. Reading the data / items into the run
      if (pread(data_file_fd, buffer_pages, sorted_run_size_in_bytes, page_num * PAGE_SIZE) != (ssize_t)sorted_run_size_in_bytes)
      {
        throw "EXTERNAL-SORT: PHASE 1: COULD NOT READ AN INITIAL SORTED-RUN CORRECTLY";
      }

      // 3. Performing the actual sorting
      sort(buffer_pages, buffer_pages + current_sorted_run_items_count);

      // 4. Outputting the run to the work-file -> To be used for merging later
      if (pwrite(work_file_fd, buffer_pages, sorted_run_size_in_bytes, page_num * PAGE_SIZE) != (ssize_t)sorted_run_size_in_bytes)
      {
        throw "EXTERNAL-SORT: PHASE 1: COULD NOT WRITE AN INITIAL SORTED-RUN CORRECTLY";
      }

      // 5. Storing the sorted-run
      sorted_runs[sorted_runs_count] = sorted_run_t{
          page_num,
          current_sorted_run_items_count,
      };
      sorted_runs_count++;

      // Preparing for the next runs
      page_num += current_sorted_run_items_pages_count;
      items_count -= current_sorted_run_items_count;
    }
  }

  // Stage 2: Merging the sorted runs
  {
    // For choosing the smallest runs first
    sorted_runs_queue_t sorted_runs_queue(sorted_runs, sorted_runs_count);

    // Splitting the buffer-pages into pages to be used for
    // 1) Backing the binary-heap with items of runs to merge -> Take the first pages of the memory (Used first)
    merge_run_item_t *merge_run_items = (merge_run_item_t *)buffer_pages;
    size_t merge_run_items_pages_count;
    // 2) Pages used for input and output of items-pages -> Go after the binary heap (Used second)
    item_t *items_buffer_pages;
    size_t items_buffer_pages_count;

    // Keeping track of whether the merge is the last one ->
    //  - Not recording it as a sorted-run (For exiting the loop)
    //  - Outputting it to the data-file instead of the work-file
    bool is_last_merge = false;

    // For checking read / write results more conveniently
    size_t data_size_in_bytes;

    // Merging runs as long as there are any
    while (sorted_runs_queue.size() > 0)
    {
      // Preparation 1: Determining the number of runs to merge + If it is the last time
      //  -> Number of pages to be used for the merge-runs binary-heap
      //  => Pages to be used for input / output of items
      size_t runs_to_merge_count;
      if (sorted_runs_queue.size() <= max_sorted_runs_merge_count)
      {
        is_last_merge = true;
        runs_to_merge_count = sorted_runs_queue.size();
      }
      else
      {
        runs_to_merge_count = max_sorted_runs_merge_count;
      }
      merge_run_items_pages_count = merge_run_items_pages_count_for(runs_to_merge_count);
      items_buffer_pages = buffer_pages + (ITEMS_PER_PAGE * merge_run_items_pages_count);
      items_buffer_pages_count = buffer_pages_count - merge_run_items_pages_count;

      // Prepration 2: Deciding on where to output data
      //  - The last run -> Data-file => RESETTING THE PAGE-NUMBER FOR OVERWRITING
      //  - Not the last run (More to merge) -> Work-file (No intermediate data) + Recording the first-page of the merged-run
      int output_file_fd;
      size_t merged_run_page_num;
      if (is_last_merge)
      {
        output_file_fd = data_file_fd;
        page_num = 0;
      }
      else
      {
        output_file_fd = work_file_fd;
        merged_run_page_num = page_num;
      }

      // Preparation 3: Selecting sorted-runs to merge
      //  - Picking the first ones -> Should be smaller than the last ones (In general / Best effort)
      //  - Simply initializing merge-items -> Buffer-pages are assigned / Data is loaded at the next step
      size_t total_items_count = 0, max_items_count = 0;
      {
        sorted_run_t *current_sorted_run_ptr;
        for (size_t run_num = 1; run_num <= runs_to_merge_count; run_num++)
        {
          current_sorted_run_ptr = sorted_runs_queue.pop();

          // Increasing the count of total items getting merged
          total_items_count += current_sorted_run_ptr->items_count;

          // Tracking the maximum number of items
          max_items_count = max(max_items_count, current_sorted_run_ptr->items_count);

          // IMPORTANT: Keeping the binary-heap constraint of keeping the 0th index empty
          merge_run_items[run_num] = merge_run_item_t{
              items_pages_collection_t{}, // Populated afterwards
              current_sorted_run_ptr,
          };
        }
      }

      // Preparation 4: Splitting the buffer-pages amongst sorted-runs getting merged and initilizing
      //  - Output-buffer: Pages dedicated for writing out the new merged-run (One or more pages at a time)
      //  - Input-buffer: Pages dedicated for reading specific sorted-runs (One or more pages at a time)
      // Idea: Assigning a portion of the total buffer pages to an input / output based on its size
      //  - The larger input sorted-runs should be given more buffer-pages to load data more efficiently
      //  - Attempting the output to have the same number of buffer-pages as the largest input (Optimizing seq-writes)
      // Approach:
      //  - Making sure that the remaining runs each get at least 1 page (Ensuring that all of them can be loaded properly)
      //    - Can happen when a single run is much larger than the others (99% of the proportion / leaves less than 1 page to the rest)
      //    - The output is prioritized over the inputs with this approach (May be the only one to get more than 1 page in critical cases)
      //  - Rounding up the number of buffer-pages to assign -> Assigning pages optimistically
      //    - It is better to over-assign unevenly than under-assign fairly -> Utilizing the work-memory / buffer-pages to the max
      //    - The output is once again prioritized (random writes are more expensive than random reads on average)
      // FUTURE: Optimize this part the most by finding a better heuristic
      items_pages_collection_t output_items_pages;
      {
        // Notes:
        //  - Using doubles for counts in order to perform ceil-rounding / rounding-up
        //  - Adjusting for the output-pages / output-buffer when calculating the share of pages to assign
        double total_count = total_items_count + max_items_count;
        double current_count;
        size_t items_buffer_pages_left_count = items_buffer_pages_count;
        size_t run_pages_count;
        sorted_run_t *current_sorted_run_ptr;
        for (
            // IMPORTANT: TAKING THE OUTPUT-BUFFER INTO ACCOUNT (+1 run)
            size_t run_num = 0, remaining_runs_count = runs_to_merge_count;
            run_num <= runs_to_merge_count;
            run_num++, remaining_runs_count--)
        {
          // Important: Attempting dedicating the most pages to the output-buffer (The most important one)
          //  -> Assigning buffer-pages to it first and giving it the most weight
          current_count = run_num == 0 ? max_items_count : merge_run_items[run_num].sorted_run_ptr->items_count;

          // Giving the proportional number of buffer-pages to the input / output buffer based on its number of items
          // Important: Ensuring that there is at least a single page for all the remaining runs left
          //  - Can happen when one run is MUCH bigger than the others (Getting 99% share, which makes further allocation impossible)
          run_pages_count = (size_t)ceil(((double)items_buffer_pages_count) * (current_count / total_count));
          if (remaining_runs_count + run_pages_count > items_buffer_pages_left_count)
          {
            run_pages_count = items_buffer_pages_left_count - remaining_runs_count;
          }

          // Assigning the actual buffer-pages and initializing them accordingly
          if (run_num == 0)
          {
            // Output: Simply assigning the available pages and zeroing them (Avoiding writing out garbage)

            output_items_pages.data_pages = items_buffer_pages;
            output_items_pages.items_count = run_pages_count * ITEMS_PER_PAGE;

            memset(items_buffer_pages, 0, run_pages_count * PAGE_SIZE);
          }
          else
          {
            // Input: Assigning the available pages -> Loading the initial items of the run into them

            current_sorted_run_ptr = merge_run_items[run_num].sorted_run_ptr;

            // Important: The number of assigned pages can be more than the actual number of items
            //  -> Taking into account when loading the actual data
            size_t input_items_count = min(
                current_sorted_run_ptr->items_count,
                run_pages_count * ITEMS_PER_PAGE);
            size_t input_items_pages_count = items_pages_count_for(input_items_count);

            merge_run_items[run_num].items.data_pages = items_buffer_pages;
            merge_run_items[run_num].items.items_count = input_items_count;

            data_size_in_bytes = input_items_pages_count * PAGE_SIZE;
            if (
                pread(
                    work_file_fd,
                    items_buffer_pages,
                    data_size_in_bytes,
                    current_sorted_run_ptr->page_number * PAGE_SIZE) != (ssize_t)data_size_in_bytes)
            {
              throw "EXTERNAL-SORT: PHASE 2: COULD NOT READ SORTED-RUN";
            }
          }

          // Taking the pages getting dedicated to the current buffer (input / output) into account
          items_buffer_pages += (run_pages_count * ITEMS_PER_PAGE); // Pointing to the next set of pages to assign
          items_buffer_pages_left_count -= run_pages_count;         // Tracking how many pages can get assigned
        }
      }

      // Actually performing the merging using the binary-heap
      {
        // Important: Only initializing the binary-heap once all the items are initialized and ready to use
        merge_run_items_binary_heap_t merge_run_items_binary_heap(merge_run_items, runs_to_merge_count);
        merge_run_item_t merge_run_item;
        while (!merge_run_items_binary_heap.is_empty())
        {
          // Step 1. Getting the merge-run item
          merge_run_item = merge_run_items_binary_heap.pop();

          // Step 2. Ouputting the item and moving the pointer / counter -> Writing out the page if full
          output_items_pages.write_item(merge_run_item.items.read_item());
          if (!output_items_pages.next())
          {
            data_size_in_bytes = output_items_pages.pages_count() * PAGE_SIZE;
            if (
                pwrite(
                    output_file_fd,
                    output_items_pages.data_pages,
                    data_size_in_bytes,
                    page_num * PAGE_SIZE) != (ssize_t)data_size_in_bytes)
            {
              throw "EXTERNAL-SORT: PHASE 2: COULD NOT WRITE A MERGED-RUN";
            }

            page_num += output_items_pages.pages_count();

            // Resetting the output
            output_items_pages.item_idx = 0;
            memset(output_items_pages.data_pages, 0, output_items_pages.pages_count() * PAGE_SIZE);
          }

          // Step 3. Putting the next item of the run onto the binary-heap (If there are any left)
          // Case 1. More items in the buffer page -> Take the next one
          if (merge_run_item.items.next())
          {
            // Important: Re-inserting explicitly to have the Binary-Heap logic kick in
            merge_run_items_binary_heap.push(merge_run_item);
          }
          // Case 2. No more items in the buffer page -> Loading the next buffer page (IF ONE IS PRESENT)
          else
          {
            // Checking that there are more items in the run
            merge_run_item.sorted_run_ptr->items_count -= merge_run_item.items.items_count;
            if (merge_run_item.sorted_run_ptr->items_count > 0)
            {
              // Pointing to the next pages to read into the buffer
              merge_run_item.sorted_run_ptr->page_number += merge_run_item.items.pages_count();

              // The number of items that can be loaded is set to the maximum until the last remaining pages
              //  -> Not getting used after that anyway
              //  => Can usesafely
              size_t max_items_to_read = merge_run_item.items.pages_count() * ITEMS_PER_PAGE;

              // Resetting the collection for re-iteration
              merge_run_item.items.item_idx = 0;
              merge_run_item.items.items_count = min(
                  merge_run_item.sorted_run_ptr->items_count,
                  max_items_to_read);

              data_size_in_bytes = merge_run_item.items.pages_count() * PAGE_SIZE;
              if (
                  pread(
                      work_file_fd,
                      merge_run_item.items.data_pages,
                      data_size_in_bytes,
                      merge_run_item.sorted_run_ptr->page_number * PAGE_SIZE) != (ssize_t)data_size_in_bytes)
              {
                throw "EXTERNAL-SORT: PHASE 2: COULD NOT READ SORTED-RUN";
              }

              merge_run_items_binary_heap.push(merge_run_item);
            }
          }
        }

        // IMPORTANT: Writing out leftover output-page if there is anything left
        if (output_items_pages.item_idx > 0)
        {
          size_t partial_pages_count = items_pages_count_for(output_items_pages.item_idx);

          data_size_in_bytes = partial_pages_count * PAGE_SIZE;
          if (
              pwrite(
                  output_file_fd,
                  output_items_pages.data_pages,
                  data_size_in_bytes,
                  page_num * PAGE_SIZE) != (ssize_t)data_size_in_bytes)
          {
            throw "EXTERNAL-SORT: PHASE 2: COULD NOT WRITE A MERGED-RUN";
          }
          page_num += partial_pages_count;
        }

        if (!is_last_merge)
        {
          // IMPORTANT: Only getting put onto the queue if it is NOT the last one
          sorted_runs_queue.push({
              merged_run_page_num,
              total_items_count,
          });
        }
      }
    }
  }

  is_sorted = true;
}
