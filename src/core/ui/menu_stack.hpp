#pragma once

#include <stack.hpp>

enum class MenuScreen { Chapel, Stats, Inventory, Pause, Options, Controls, Title, Slots, Confirm, Name, Shop, ShopBuy, ShopSell, Machete, Bestiary, Records };

// Going back returns to the row the player left, on any depth of menu.
class MenuStack
{
public:
  static constexpr int MAX_DEPTH = 8;

  bool is_open() const { return !screens.is_empty(); }
  int depth() const { return static_cast<int>(screens.size()); }
  MenuScreen screen() const { return screens.is_empty() ? MenuScreen::Pause : screens.top().screen; }
  int cursor() const { return screens.is_empty() ? 0 : screens.top().cursor; }

  void open(MenuScreen screen)
  {
    if (!screens.is_full())
      screens.push(Entry{screen, 0});
  }

  void back()
  {
    if (!screens.is_empty())
      screens.pop();
  }

  void close() { screens.clear(); }

  void move_cursor(int step, int rows)
  {
    if (!screens.is_empty() && rows > 0)
      screens.top().cursor = ((screens.top().cursor + step) % rows + rows) % rows;
  }

  // For a list that got shorter while it was open.
  void keep_cursor_within(int rows)
  {
    if (screens.is_empty())
      return;
    if (screens.top().cursor >= rows)
      screens.top().cursor = rows > 0 ? rows - 1 : 0;
  }

private:
  struct Entry
  {
    MenuScreen screen;
    int cursor;
  };

  // J-014: menus nest in the order they close, and never deeper than this.
  Designar::FixedStack<Entry, MAX_DEPTH> screens;
};
