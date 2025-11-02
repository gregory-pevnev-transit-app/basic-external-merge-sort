#include <iostream>
#include <cstdlib>
#include <unistd.h>
#include <fcntl.h>
#include <algorithm>
#include <sys/mman.h>

#include "external.hpp"

using namespace std;

int main(int argc, char **argv)
{
  try
  {
    // Note: Does NOT use work-memory, simply compatible with EMS
    if (argc != 5)
    {
      throw "Invalid number of arguments (Should be the data-file, the number of items to sort, work-file and work-memory)";
    }

    // Important: Direct-IO to avoid using kernel-memory (page-cache / page-buffer)
    int data_file_fd = open(argv[1], O_RDWR | O_DIRECT);
    if (data_file_fd < 0)
    {
      throw "Could not open the data-file for sorting";
    }

    size_t items_count = parse_items_count_from(argv[2]);

    // Important: Direct-IO (Same reasons)
    // Additional: Creating a TMP-File to out-cleanup on completion (Persistence not needed)
    int work_file_fd = open(argv[3], O_TMPFILE | O_RDWR | O_DIRECT, 0644);
    if (work_file_fd < 0)
    {
      throw "Could not open the work-file for sorting";
    }

    size_t work_mem_size = strtoul(argv[4], nullptr, 10);
    if (work_mem_size < 0 || work_mem_size % PAGE_SIZE != 0)
    {
      throw "Invalid work-memory size";
    }
    // Important: ALWAYS pre-allocates all the available work-memory, even when it needs less
    //  - Does NOT matter as memory is on-demand (Phsyical-pages NOT allocated until actually used)
    char *work_mem = (char *)mmap(nullptr, work_mem_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

    // Performing the actual sorting internally
    external_merge_sorter_t sorter(data_file_fd, work_file_fd, items_count, work_mem, work_mem_size);
    sorter.sort_data();

    // Releasing the work-memory
    munmap(work_mem, work_mem_size);

    // Deleting the TMP work-file
    close(work_file_fd);

    // Synchronizing + Closing the data-file
    fsync(data_file_fd);
    close(data_file_fd);

    return 0;
  }
  catch (char const *error)
  {
    cerr << "EXTERNAL-SORTING FAILED WITH AN ERROR" << endl;
    cerr << error << endl;
    return 1;
  }
}
