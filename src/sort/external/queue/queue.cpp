#include "queue.hpp"

sorted_runs_queue_t::sorted_runs_queue_t(sorted_run_t *sorted_runs, size_t sorted_runs_count) : sorted_runs_array(sorted_runs),
                                                                                                sorted_runs_array_size(sorted_runs_count),
                                                                                                start_idx(0),
                                                                                                end_idx(sorted_runs_count - 1),
                                                                                                count(sorted_runs_count) {}

// Important: Performing checks to guarantee validity of data, unlike with the custom Binary-Heap
//  - This DS is not as reliable / well-defined (Makes debugging more difficult)
//  - Calls are performed an order of magintude less (Almost no cost)

void sorted_runs_queue_t::push(sorted_run_t sorted_run)
{
  if (count == sorted_runs_array_size)
    throw "SORTED-RUNS QUEUE: PUSH FAILED (Array is full)";

  end_idx = (end_idx + 1) % sorted_runs_array_size;

  sorted_runs_array[end_idx] = sorted_run;

  count++;
}

sorted_run_t *sorted_runs_queue_t::pop()
{
  if (count == 0)
    throw "SORTED-RUNS QUEUE: POP FAILED (Array is empty)";

  sorted_run_t *ptr = &sorted_runs_array[start_idx];

  start_idx = (start_idx + 1) % sorted_runs_array_size;

  count--;

  return ptr;
}
