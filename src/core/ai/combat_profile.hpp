#pragma once

#include <queue.hpp>

#include <core/ai/enemy_actions.hpp>

enum class CombatStyle
{
  Balanced = 0,
  LightSpammer,
  HeavyCommittal,
  DodgeReliant,
  Kiter,
  CoffeeReliant,
  Rusher
};

// Discrete events pushed into the sliding FixedQueue so El Silbón reacts to recent playstyle shifts.
enum class CombatEvent : unsigned char
{
  Light = 0,
  Heavy,
  Rush,
  Throw,
  Dodge,
  Coffee,
  Jump,
  Rage
};

// Pure-core summary produced from CombatProfile metrics: detected style, weakness,
// counter-strategy text, confidence [0..1], and bounded priority bonuses for El Silbón's 7 moves.
struct CombatAnalysis
{
  static constexpr int SILBON_ATTACK_COUNT = 7;

  CombatStyle style = CombatStyle::Balanced;
  const char * style_id = "equilibrado";
  const char * style_label = "Equilibrado";
  const char * weakness_summary = "Sin un patrón dominante todavía.";
  const char * counter_strategy = "El Silbón mantiene su repertorio base equilibrado.";
  const char * intro_whisper = "";
  float confidence = 0.f;
  float attack_bonuses[SILBON_ATTACK_COUNT] = {};
};

// Tracks player combat habits across a playthrough (persisted to a human-readable JSON file)
// plus a fixed-capacity sliding window of recent actions (DeSiGNAR FixedQueue, J-021),
// computing bounded priority modifiers for El Silbón's DeSiGNAR FixedHeap attack selector.
class CombatProfile
{
public:
  static constexpr int SILBON_ATTACK_COUNT = 7;
  static constexpr Designar::nat_t RECENT_WINDOW = 32;
  static constexpr float MIN_ADAPTIVE_BONUS = -8.f;
  static constexpr float MAX_ADAPTIVE_BONUS = 26.f;

  // Raw player telemetry counters.
  int light_attacks = 0;
  int combo_finishers = 0;
  int heavy_attacks = 0;
  int roll_attacks = 0;
  int run_attacks = 0;
  int air_attacks = 0;
  int machete_throws = 0;
  int dodges = 0;
  int jumps = 0;
  int coffee_heals = 0;
  int rage_activations = 0;
  int hits_landed = 0;
  int damage_dealt = 0;
  int hits_taken = 0;
  int damage_taken = 0;
  int deaths = 0;
  float combat_distance_sum = 0.f;
  int combat_distance_samples = 0;

  // Live audit trail of which attacks El Silbón actually executed against this profile.
  int silbon_attacks_used[SILBON_ATTACK_COUNT] = {};

  void reset();

  void record_light_attack() { ++light_attacks; push_recent(CombatEvent::Light); }
  void record_combo_finisher() { ++combo_finishers; push_recent(CombatEvent::Light); }
  void record_heavy_attack() { ++heavy_attacks; push_recent(CombatEvent::Heavy); }
  void record_roll_attack() { ++roll_attacks; push_recent(CombatEvent::Rush); }
  void record_run_attack() { ++run_attacks; push_recent(CombatEvent::Rush); }
  void record_air_attack() { ++air_attacks; push_recent(CombatEvent::Light); }
  void record_machete_throw() { ++machete_throws; push_recent(CombatEvent::Throw); }
  void record_dodge() { ++dodges; push_recent(CombatEvent::Dodge); }
  void record_jump() { ++jumps; push_recent(CombatEvent::Jump); }
  void record_coffee_heal() { ++coffee_heals; push_recent(CombatEvent::Coffee); }
  void record_rage_activation() { ++rage_activations; push_recent(CombatEvent::Rage); }
  void record_hit_landed(int damage);
  void record_hit_taken(int damage);
  void record_death() { ++deaths; }
  void record_combat_distance(float meters);
  void record_silbon_attack(EnemyAction action);

  int recent_window_size() const { return static_cast<int>(recent_events.size()); }
  int recent_count(CombatEvent event) const;

  int total_melee_attacks() const;
  int total_attacks() const;
  int total_actions() const;
  float avg_combat_distance() const;
  float light_share() const;
  float heavy_share() const;
  float ranged_share() const;
  float rush_share() const;
  float dodge_to_attack_ratio() const;
  float coffee_per_hit_ratio() const;

  CombatAnalysis analyze() const;

  static int silbon_attack_index(EnemyAction action);
  static EnemyAction silbon_attack_at(int index);
  static const char * silbon_attack_key(int index);
  static const char * silbon_attack_label(int index);

private:
  static constexpr int EVENT_KIND_COUNT = 8;

  void push_recent(CombatEvent event);

  // J-021: sliding window of the last 32 combat actions; O(1) push/pop, zero heap allocations,
  // paired with O(1) running histograms so analyze() blends recent shifts without scanning the queue.
  Designar::FixedQueue<CombatEvent, RECENT_WINDOW> recent_events;
  int recent_hist[EVENT_KIND_COUNT] = {};
};
