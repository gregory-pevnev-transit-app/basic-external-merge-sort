#include <iostream>
#include <cstdlib>
#include <unistd.h>
#include <fcntl.h>
#include <algorithm>

#include "../common.hpp"

using namespace std;

//
// Dumb implementation: Supposed to be the most inefficient
//  - Memory: Double-buffering at worst (Copying data in kernel-space and user-space)
//    - Causes a lot of internal memory-pressure and memory-swapping (If swap-space exists)
//    - Can cause an OOM if running out of both physical-memory and swap-space (Or it doesn't exist)
//  - Disk-IO: Reading / writing on every swap-in / swap-out (If swapping is enabled) -> Thrashing
// Overall: Semi-unusable without swap-space (The process can simply OOM without it if the data exceeds the memory-limit)
//  - Causes thrashing / memory-evictions to be performed both in user-space (swap-space) and kernel-space (page-cache)
//  - Depends entirely on the machine to be set up correctly -> HORRIBLE
//

int main(int argc, char **argv)
{
  try
  {
    // Note: Does NOT use work-memory and work-file, simply compatible with EMS
    if (argc < 3 || argc > 5)
    {
      throw "Invalid number of arguments (Should be the data-file and the number of items to sort + work-memory / work-file)";
    }

    int fd = open(argv[1], O_RDWR);
    if (fd < 0)
    {
      throw "Could not open the data-file for sorting";
    }

    size_t items_count = parse_items_count_from(argv[2]);
    size_t items_pages_count = items_pages_count_for(items_count);
    size_t data_size = items_pages_count * PAGE_SIZE;

    // 1. Allocating the memory-buffer in user-space (Actually performing the sorting)
    item_t *items = new item_t[items_count];

    // 2. Reading the data into the memory-buffer (CAUSES DOUBLE-BUFFERING WITH THE KERNEL-SPACE FILE PAGE-CACHE)
    // Note: Using positional-read to avoid bothering with file-offset (Overwriting the contents instead of appending)
    pread(fd, items, data_size, 0);

    // 3. Performing the actual sorting
    sort(items, items + items_count);

    // 4. Outputting the sorted items from the memory-buffer (CAUSES DOUBLE-BUFFERING ONCE AGAIN)
    // Note: Once again, positional write to avoid offsets + F-SYNCING AFTERWARDS FOR RELIABILITY
    pwrite(fd, items, data_size, 0);
    fsync(fd);

    close(fd);

    return 0;
  }
  catch (char const *error)
  {
    cerr << "DUMB-SORTING FAILED WITH AN ERROR" << endl;
    cerr << error << endl;
    return 1;
  }
}
