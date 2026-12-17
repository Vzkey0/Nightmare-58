#pragma once

#include <string>

#include <array.hpp>
#include <avltree.hpp>

struct BossRecord
{
  std::string boss_id;
  std::string player_name;
  float duration_sec = 0.f;
  int damage_taken = 0;
  int deaths = 0;
  int score = 0;
  int sequence = 0; // Monotonic tie-breaker so RankedAVLTree keys are strictly ordered.
};

enum class RecordSort
{
  Score,
  Fastest,
  LeastDamage
};

struct HigherBossScore
{
  bool operator()(const BossRecord & a, const BossRecord & b) const
  {
    if (a.score != b.score)
      return a.score > b.score;
    if (a.duration_sec != b.duration_sec)
      return a.duration_sec < b.duration_sec;
    return a.sequence < b.sequence;
  }
};

// J-022: Boss victory leaderboard combining Designar::RankedAVLTree (O(lg n) live rank &
// k-th order-statistic queries) with Designar::quicksort (O(n lg n) multi-criteria sorting).
class BossRecords
{
public:
  static int compute_score(float duration_sec, int damage_taken, int deaths);

  // Inserts a new victory and returns its 1-based global rank by score (1 = best).
  int add(const std::string & boss_id, const std::string & player_name,
          float duration_sec, int damage_taken, int deaths);

  // O(lg n) order-statistic access via Designar::RankedAVLTree::select.
  bool kth_best(int zero_based_rank, BossRecord & out) const;
  int rank_of(const BossRecord & record) const;

  int count() const { return static_cast<int>(entries.size()); }
  bool is_empty() const { return entries.is_empty(); }
  void clear();

  // Returns records (optionally filtered by boss_id) sorted via Designar::quicksort.
  Designar::DynArray<BossRecord> sorted(RecordSort mode, const std::string & boss_filter = "") const;

  std::string to_text() const;
  bool from_text(const std::string & text);

private:
  Designar::DynArray<BossRecord> entries;

  // J-022: balanced order-statistics tree giving O(lg n) rank and k-th best record lookup.
  Designar::RankedAVLTree<BossRecord, HigherBossScore> ranked_tree;
  int next_sequence = 1;
};
