#pragma once

#ifndef EMS_CIRCULAR_ARRAY_HPP
#define EMS_CIRCULAR_ARRAY_HPP

//
// Idea
// Providing N sorted-runs to merge at a time -> Picking the smallest runs first for efficiency
//  - Runs need to be read / written for every merge (Regardless of the sizes of other runs) -> Need to be careful which runs to pick for merging
//  - Picking largest runs can cause a lot of unnecessary IO (Only merging the first few pages) -> Causing extra IO
//  - Picking the smallest runs ensures that merging (and therefore reading / writing) the largest runs is delayed as much as possible / to the end
// Proof: 2-way merging of 4 runs 1-page each
//  - Picking the largest ones: [1, 1, 1, 1] -[2R+2W]-> [2, 1, 1] -[3R+3W]-> [3, 1] -[4R+4W]-> [4] ===> 9R + 9W
//  - Pucking the smallest ones: [1, 1, 1, 1] -[2R+2W]-> [2, 1, 1] -[2R+2W]-> [2, 2] -[4R+4W]-> [4] ===> 8R + 8W
// Result: The difference might be small, but it is amplified exponentially as runs keep getting larger
// Take-away: Needing a data-structure that can keep giving the smallest runs - Priority-Queue / Min-Heap comes to mind first
//

//
// Observation
// Older runs (initial) are ALWAYS smaller than the newer runs (merged) -> Stays true for the entire merge process
// Approach: Simply needing to keep picking the old runs and putting the merged / new runs for later -> Queue / Linked-List (NO POINT IN PQ / MH)
// Problem: Implementing a Linked-List / Queue is expensive and requires memory-allocations, pointers, etc. -> Too inefficient for fixed-memory algorithm
// Solution: Using a circular-array internally to model a linked-list / queue - Can take advantage of the specifics of the application
//

//
// Implementation
// Circular-array for keeping track of sorted-runs (Pushing and poppping)
// Model: Linked-list / Queue that allows pushing items to the end and popping items from the front
// Guarantee: The pointer to the popped item is going to remain valid as long as new items are not pushed
//  -> Not a problem for the algorithm (Only pushing a new run when all the sub-runs used for merging are processed)
// Requirement: Cannot go above the initial number of items / run (Causing data to be overwritten)
//  -> Also not a problem as the number of runs can only decrease (Merging)
// Memory: Expects the sorted-runs to be pre-allocated in the provided array -> No allocations => NO DEALLOCATIONS EITHER
//

#include "../external.hpp"

class sorted_runs_queue_t
{
private:
  // Actual underlying array
  sorted_run_t *sorted_runs_array;
  const size_t sorted_runs_array_size; // Static / Unchanging

  // Logical queue / linked-list (Circular)
  size_t start_idx, end_idx;
  size_t count;

public:
  // Disabling move and copy constructors
  sorted_runs_queue_t(const sorted_runs_queue_t &) = delete;
  sorted_runs_queue_t(sorted_runs_queue_t &&) = delete;
  sorted_runs_queue_t &operator=(const sorted_runs_queue_t &) = delete;
  sorted_runs_queue_t &operator=(sorted_runs_queue_t &&) = delete;

  sorted_runs_queue_t(sorted_run_t *sorted_runs, size_t sorted_runs_count);

  void push(sorted_run_t item);

  sorted_run_t *pop();

  inline size_t size()
  {
    return count;
  }
};

#endif
