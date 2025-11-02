#include <iostream>
#include <cstdlib>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <algorithm>

#include "../common.hpp"

using namespace std;

//
// Mapped implementation: At the very least works
//  - Memory: No double-bufferring (Operating on the physical-pages in the page-cache directly)
//    - Still causes a lot of memory-pressure on reaching the memory-limit (Paging in and out of the file-system cache)
//    - At the very least does NOT cause OOMs (Just constantly paging in and out) - Unless memory-limit is set EXTREMELY low
//  - Disk-IO: Reading / writing on every page-in / page-out -> Still thrashing
// Overall: Guaranteed to work, but excessive thrashing causes most of the time to get spent stalling due to IO / thrashing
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

    // 1. Memory-mapping directly into the file to sort the data directly
    // Mapping: File-backed shared for persisting changes -> Can get paged in and out on memory-pressure
    void *data_ptr = mmap(nullptr, data_size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FILE, fd, 0);
    item_t *items = (item_t *)data_ptr;

    // 2. Performing the actual sorting
    sort(items, items + items_count);

    // 3. Flushing all the changes and deleting the mapping
    msync(data_ptr, data_size, MS_SYNC | MS_INVALIDATE);
    munmap(data_ptr, data_size);

    // Closing the file
    close(fd);

    return 0;
  }
  catch (char const *error)
  {
    cerr << "MAPPED-SORTING FAILED WITH AN ERROR" << endl;
    cerr << error << endl;
    return 1;
  }
}
