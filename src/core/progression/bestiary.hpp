#pragma once

#include <string>

#include <array.hpp>
#include <map.hpp>
#include <trie.hpp>

enum class BestiaryCategory
{
  Enemy,
  Miniboss,
  Boss,
  Lore
};

enum class BestiarySort
{
  Difficulty,
  Zone,
  Unlocked,
  Name
};

constexpr int BESTIARY_SORTS = 4;

struct BestiaryEntry
{
  const char * key = "";
  const char * name = "";
  const char * zone = "";
  const char * weakness = "";
  const char * lore = "";
  BestiaryCategory category = BestiaryCategory::Enemy;
  int max_health = 0;
  int reward_lochas = 0;
  int zone_order = 0;
};

// J-019: Bestiary & Venezuelan folklore glossary indexed with Designar::Trie<char>
// for O(L) prefix validation and O(L + m) autocomplete independent of total entry count.
class Bestiary
{
public:
  // Reserved PlayerProgress pickup bits for defeated beast unlocks (clear of tutorial bits 220..228).
  static constexpr int BIT_SKELETON = 230;
  static constexpr int BIT_RAT = 231;
  static constexpr int BIT_DOG = 232;
  static constexpr int BIT_GUINO = 233;
  static constexpr int BIT_SILBON = 234;

  Bestiary();

  static const Bestiary & catalog();
  static std::string normalize(const std::string & text);
  static int unlock_bit_for(const std::string & key);

  int size() const { return static_cast<int>(entries.size()); }
  int beast_count() const;
  bool is_beast(int index) const;
  const BestiaryEntry & operator[](int index) const { return entries[static_cast<Designar::nat_t>(index)]; }

  // Returns entry indices sorted by useful gameplay criteria.
  Designar::DynArray<int> sorted(BestiarySort mode, const Designar::DynArray<bool> & unlocked) const;

  // O(L) exact and prefix checks directly on Designar::Trie<char>.
  bool has_exact(const std::string & query) const;
  bool has_prefix(const std::string & prefix) const;

  // Returns matching entry indices for any prefix (empty prefix returns all entries).
  Designar::DynArray<int> search_prefix(const std::string & prefix) const;

  // Adds a custom entry (also useful for benchmarks and future chapters).
  int add_entry(const BestiaryEntry & entry, const Designar::DynArray<std::string> & aliases);

private:
  void index_term(const std::string & normalized_term, int entry_id);

  Designar::DynArray<BestiaryEntry> entries;

  // J-019: prefix tree over normalized ASCII letters; rejects unknown prefixes in O(L).
  Designar::Trie<char> prefix_trie;

  // Maps every indexed prefix present in the Trie to the unique list of matching entry indices.
  Designar::HashMap<std::string, Designar::DynArray<int>> prefix_hits;
};
