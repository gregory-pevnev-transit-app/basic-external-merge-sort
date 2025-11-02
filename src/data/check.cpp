#include <iostream>
#include <cstdlib>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>

#include "../common.hpp"

using namespace std;

int main(int argc, char **argv)
{
  try
  {
    if (argc != 3)
    {
      throw "Invalid number of arguments (Should be the data-file and the number of items to check)";
    }

    int fd = open(argv[1], O_RDONLY);
    if (fd < 0)
    {
      throw "Could not open the file for checking";
    }

    size_t items_count = parse_items_count_from(argv[2]);
    size_t items_pages_count = items_pages_count_for(items_count);
    size_t data_size = items_pages_count * PAGE_SIZE;

    // Mapping the data-file (all the necessary pages) -> For checking
    // Mapping: File-based private (No need to output anything / read-only memory)
    void *data_ptr = mmap(nullptr, data_size, PROT_READ, MAP_PRIVATE | MAP_FILE, fd, 0);
    item_t *items = (item_t *)data_ptr;

    // Checking (Should be sequential numbers starting from 1)
    item_t val = 1;
    for (size_t i = 0; i < items_count; i++)
    {
      if (items[i] != val)
      {
        cerr << "INVALID ITEM: " << items[i] << " (" << i << ")" << " != " << val << endl;
        throw "Invalid item";
      }
      val++;
    }

    // Unmapping and closing the file
    munmap(data_ptr, data_size);
    close(fd);

    return 0;
  }
  catch (char const *error)
  {
    cerr << "CHECKING FAILED WITH AN ERROR" << endl;
    cerr << error << endl;
    return 1;
  }
}
