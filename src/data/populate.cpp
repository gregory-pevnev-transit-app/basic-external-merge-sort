#include <iostream>
#include <cstdlib>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <random>

#include "../common.hpp"

using namespace std;

int main(int argc, char **argv)
{
  try
  {
    if (argc != 3)
    {
      throw "Invalid number of arguments (Should be the data-file and the number of items to generate)";
    }

    int fd = open(argv[1], O_CREAT | O_TRUNC | O_RDWR, 0644);
    if (fd < 0)
    {
      throw "Could not open the file for population";
    }

    size_t items_count = parse_items_count_from(argv[2]);
    size_t items_pages_count = items_pages_count_for(items_count);
    size_t data_size = items_pages_count * PAGE_SIZE;

    // Initializing the data-file to a specific size -> Necessary for the memory-mapping to work as expected
    // Note: Truncating does not mean only removing data
    ftruncate(fd, data_size);

    // Mapping the data-file (all the necessary pages) -> For population
    // Mapping: File-based shared (Outputting the data to the file-system / file)
    void *data_ptr = mmap(nullptr, data_size, PROT_WRITE | PROT_READ, MAP_SHARED | MAP_FILE, fd, 0);
    item_t *items = (item_t *)data_ptr;

    // Population
    // Step 1. Assigning numbers 1->[COUNT] (Sequential order)
    item_t val = 1;
    for (size_t i = 0; i < items_count; i++)
      items[i] = val++;
    // Step 2. Shuffling all the items into a random order (For sorting to actually be useful)
    random_device dev;
    mt19937 rng(dev());
    item_t tmp;
    for (size_t i = items_count - 1; i > 0; i--)
    {
      uniform_int_distribution<size_t> dist(0, i - 1); // Allows retrieving a random item until the current one
      size_t rnd_pos = dist(rng);                      // Generating a random position in the items array

      // Swapping the current item and an item from a randomly-selected position
      tmp = items[i];
      items[i] = items[rnd_pos];
      items[rnd_pos] = tmp;
    }

    // Flushing all the changes and deleting the mapping
    msync(data_ptr, data_size, MS_SYNC | MS_INVALIDATE);
    munmap(data_ptr, data_size);

    // Closing the file
    close(fd);

    return 0;
  }
  catch (char const *error)
  {
    cerr << "POPULATION FAILED WITH AN ERROR" << endl;
    cerr << error << endl;
    return 1;
  }
}
