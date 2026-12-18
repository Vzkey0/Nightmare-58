#pragma once

#include <array.hpp>
#include <heap.hpp>

#include <core/ai/combat_profile.hpp>
#include <core/ai/enemy_actions.hpp>

enum class SilbonPhase
{
  Phase1 = 1,
  Phase2 = 2,
  Phase3 = 3
};

struct SilbonAttackSpec
{
  EnemyAction action;
  SilbonPhase min_phase;
  float min_range;
  float ideal_range;
  float max_range;
  float base_weight;
  float cooldown;
  float phase_bonus[3];
};

// Candidate evaluated in the priority heap during El Silbón's attack selection.
struct SilbonCandidate
{
  EnemyAction action = EnemyAction::None;
  float priority = 0.f;
};

// Max-heap comparator for DeSiGNAR's FixedHeap (DeSiGNAR sifts up when cmp(child, parent) is true).
struct HigherAttackPriority
{
  bool operator()(const SilbonCandidate & a, const SilbonCandidate & b) const
  {
    if (a.priority != b.priority)
      return a.priority > b.priority;
    return static_cast<int>(a.action) < static_cast<int>(b.action);
  }
};

// El Silbón's 3-phase combat brain: ranks every unlocked, ready, in-range attack with a DeSiGNAR
// FixedHeap by distance fit, phase weight, cooldown readiness, and variety.
class SilbonAI
{
public:
  static constexpr int ATTACK_COUNT = 7;
  static constexpr float PHASE_2_THRESHOLD = 0.66f;
  static constexpr float PHASE_3_THRESHOLD = 0.33f;

  // Inverted whistle folklore: close sounds faint/distant, far sounds loud/close.
  static constexpr float WHISTLE_NEAR_DISTANCE = 4.f;
  static constexpr float WHISTLE_FAR_DISTANCE = 26.f;
  static constexpr float WHISTLE_MIN_GAIN = 0.06f;
  static constexpr float WHISTLE_MAX_GAIN = 1.f;

  SilbonAI();
  SilbonAI(const SilbonAI &) = delete;
  SilbonAI & operator=(const SilbonAI &) = delete;

  static SilbonPhase phase_for(float health_ratio);
  static float haste_for(SilbonPhase phase);
  static float cooldown_scale_for(SilbonPhase phase);
  static float wait_min_for(SilbonPhase phase);
  static float wait_max_for(SilbonPhase phase);
  static bool unlocked_in(EnemyAction action, SilbonPhase phase);
  static const SilbonAttackSpec & spec_of(EnemyAction action);

  // Linear gain [WHISTLE_MIN_GAIN, WHISTLE_MAX_GAIN] and decibels, rising with distance.
  static float inverted_whistle_gain(float distance);
  static float inverted_whistle_db(float distance);

  // Advances phase monotonically when health crosses a threshold; returns true on transition
  // (caller should play the `enrage` clip and trigger HUD feedback).
  bool check_phase_transition(float health_ratio);
  void update(float delta);

  // Pure priority query using DeSiGNAR FixedHeap; does not consume cooldowns until commit_attack.
  // Call prepare_candidates() + pop_next_attack() to extract secondary fallbacks in O(lg k)
  // when the top choice is rejected by line-of-sight or facing constraints.
  int prepare_candidates(float distance);
  bool has_candidate() const { return !priority_heap.is_empty(); }
  EnemyAction pop_next_attack();
  EnemyAction select_attack(float distance);
  void ranked_candidates(float distance, Designar::DynArray<SilbonCandidate> & out) const;
  void commit_attack(EnemyAction action);

  // Applies adaptive priority bonuses computed from the player's CombatProfile.
  void apply_profile(const CombatProfile & profile);
  void clear_adaptation();
  float adaptive_bonus_for(EnemyAction action) const;
  float priority_for(EnemyAction action, float distance) const;
  const CombatAnalysis & current_analysis() const { return analysis; }

  SilbonPhase phase() const { return current_phase; }
  float cooldown_remaining(EnemyAction action) const;
  EnemyAction last_used() const { return last_attack; }
  void reset();

private:
  static int index_of(EnemyAction action);
  float score(int index, float distance) const;

  // J-017: boss attacks compete by dynamic priority (distance, phase, variety); FixedHeap extracts
  // the top choice in O(lg k) without heap allocations during combat.
  Designar::FixedHeap<SilbonCandidate, HigherAttackPriority, ATTACK_COUNT> priority_heap;

  SilbonPhase current_phase = SilbonPhase::Phase1;
  float cooldowns[ATTACK_COUNT] = {};
  float since_used[ATTACK_COUNT] = {};
  float adaptive_bonus[ATTACK_COUNT] = {};
  CombatAnalysis analysis;
  EnemyAction last_attack = EnemyAction::None;
};
