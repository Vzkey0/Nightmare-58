#pragma once

#include <queue.hpp>

#include <core/progression/inventory.hpp>

// The front of the queue is the item in hand; cycling sends it to the back.
class QuickSlots
{
public:
  // Room for every consumable in the catalog (7 today) without dropping late-game items like greases.
  static constexpr int CAPACITY = 12;

  void add(ItemId item)
  {
    if (slots.is_full() || holds(item))
      return;
    slots.put(item);
  }

  ItemId current() const { return slots.is_empty() ? NO_ITEM : slots.front(); }

  // Moves an already-held item to the front so the player can equip a consumable from the bag.
  bool select(ItemId item)
  {
    if (!holds(item))
      return false;
    for (int turn = static_cast<int>(slots.size()); turn > 0; --turn)
    {
      if (slots.front() == item)
        return true;
      rotate();
    }
    return false;
  }

  // Skips what the player has run out of, unless nothing else is left.
  void next(const Inventory & inventory)
  {
    const int size = static_cast<int>(slots.size());
    for (int turn = 1; turn < size; ++turn)
    {
      rotate();
      if (inventory.count(slots.front()) > 0)
        return;
    }
    if (size > 0)
      rotate();
  }

  // How many distinct consumables in the bar currently have stock (> 0).
  int available_count(const Inventory & inventory)
  {
    int available = 0;
    for (int turn = static_cast<int>(slots.size()); turn > 0; --turn)
    {
      if (inventory.count(slots.front()) > 0)
        ++available;
      rotate();
    }
    return available;
  }

  // Ends where it started, however the queue is laid out.
  bool holds(ItemId item)
  {
    bool found = false;
    for (int turn = static_cast<int>(slots.size()); turn > 0; --turn)
    {
      found = found || slots.front() == item;
      rotate();
    }
    return found;
  }

private:
  void rotate() { slots.put(slots.get()); }

  // J-013: rotating is two O(1) steps, and the capacity is small and known.
  Designar::FixedQueue<ItemId, CAPACITY> slots;
};
