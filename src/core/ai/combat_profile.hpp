#pragma once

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
// and computes bounded priority modifiers for El Silbón's DeSiGNAR FixedHeap attack selector.
class CombatProfile
{
public:
  static constexpr int SILBON_ATTACK_COUNT = 7;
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

  void record_light_attack() { ++light_attacks; }
  void record_combo_finisher() { ++combo_finishers; }
  void record_heavy_attack() { ++heavy_attacks; }
  void record_roll_attack() { ++roll_attacks; }
  void record_run_attack() { ++run_attacks; }
  void record_air_attack() { ++air_attacks; }
  void record_machete_throw() { ++machete_throws; }
  void record_dodge() { ++dodges; }
  void record_jump() { ++jumps; }
  void record_coffee_heal() { ++coffee_heals; }
  void record_rage_activation() { ++rage_activations; }
  void record_hit_landed(int damage);
  void record_hit_taken(int damage);
  void record_death() { ++deaths; }
  void record_combat_distance(float meters);
  void record_silbon_attack(EnemyAction action);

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
};
