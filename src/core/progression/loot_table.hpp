#pragma once

#include <array.hpp>

#include <core/progression/item_catalog.hpp>

// What an enemy may drop. NO_ITEM is a valid entry: most kills drop nothing.
class LootTable
{
public:
  void add(ItemId item, int weight)
  {
    total += weight;
    entries.append(Entry{item, total});
  }

  int total_weight() const { return total; }

  // roll goes from 0 to total_weight() - 1. The caller rolls, so the table can be tested.
  ItemId pick(int roll) const
  {
    if (entries.is_empty() || total <= 0)
      return NO_ITEM;
    if (roll < 0)
      roll = 0;
    else if (roll >= total)
      roll = total - 1;

    // J-010: a straight scan beats a binary search at this size, by not missing branches.
    Designar::nat_t at = 0;
    const Designar::nat_t last = entries.size() - 1;
    while (at < last && entries[at].upper <= roll)
      ++at;
    return entries[at].item;
  }

private:
  struct Entry
  {
    ItemId item;
    int upper; // The weight of this entry and every one before it.
  };

  Designar::DynArray<Entry> entries;
  int total = 0;
};
