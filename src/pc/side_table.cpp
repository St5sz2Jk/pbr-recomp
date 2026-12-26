#include "platform.h"
#include <cstdlib>
#include <unordered_map>
void* pc_side_data(const void* key, unsigned size) {
  static std::unordered_map<const void*, void*> table;
  void*& p = table[key];
  if (!p) p = calloc(1, size);
  return p;
}
