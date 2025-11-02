#pragma once

#ifndef EMS_COMMON_HPP
#define EMS_COMMON_HPP

#include <cstdlib>
#include <unistd.h>

//
// Type-definitions and constants
//

// Items are 8 bytes and represented / interpreted as long internally
typedef long long item_t;
const size_t ITEM_SIZE = sizeof(item_t);

// Pages are expected to be 4KB in size (Reconfigure for huge-pages)
const size_t PAGE_SIZE = 4096;
const size_t ITEMS_PER_PAGE = PAGE_SIZE / ITEM_SIZE;

//
// Helpers / Utilities (Can be inlined)
//

// Parsing count / number of items to manipulate from the input arguments
inline size_t parse_items_count_from(char *raw)
{
  // Returns 0 when parsing fails as well
  size_t items_count = strtoul(raw, nullptr, 10);

  // Note: Number of items to manipulate cannot be zero
  if (items_count == 0)
  {
    throw "INVALID ITEMS COUNT PROVIDED";
  }

  return items_count;
}

// Counting the number of pages needed to support a certain number of items
inline size_t items_pages_count_for(size_t items_count)
{
  return items_count / ITEMS_PER_PAGE + ((items_count % ITEMS_PER_PAGE == 0) ? 0 : 1);
}

#endif
