#include <core/ai/silbon_ai.hpp>

#include <cmath>

namespace
{
constexpr float DISTANCE_WEIGHT = 30.f;
constexpr float STALENESS_RATE = 1.5f;
constexpr float STALENESS_CAP = 18.f;
constexpr float REPEAT_PENALTY = 28.f;

constexpr SilbonAttackSpec SPECS[SilbonAI::ATTACK_COUNT] = {
  // action,                   min_phase,          min,  ideal, max,   base,  cd,   phase_bonus {P1, P2, P3}
  {EnemyAction::SilbonRake,  SilbonPhase::Phase1, 0.f,  2.6f,  4.2f,  60.f,  2.2f, {0.f,  2.f,  4.f}},
  {EnemyAction::SackSweep,   SilbonPhase::Phase1, 0.f,  3.2f,  4.8f,  66.f,  4.0f, {0.f,  4.f,  6.f}},
  {EnemyAction::SackSlam,    SilbonPhase::Phase1, 0.f,  3.4f,  5.0f,  72.f,  5.5f, {0.f,  4.f,  8.f}},
  {EnemyAction::SilbonLunge, SilbonPhase::Phase1, 4.5f, 6.8f,  9.8f,  86.f,  6.0f, {0.f,  6.f, 10.f}},
  {EnemyAction::BoneThrow,   SilbonPhase::Phase1, 6.0f, 11.5f, 22.0f, 80.f,  4.5f, {0.f,  4.f,  6.f}},
  {EnemyAction::Flurry,      SilbonPhase::Phase2, 0.f,  3.0f,  4.8f,  88.f,  6.5f, {0.f, 12.f, 14.f}},
  {EnemyAction::Scream,      SilbonPhase::Phase3, 0.f,  3.2f,  6.2f,  96.f,  8.0f, {0.f,  0.f, 18.f}},
};

float clampf(float value, float low, float high)
{
  if (value < low)
    return low;
  return value > high ? high : value;
}
}

SilbonAI::SilbonAI()
{
  reset();
}

SilbonPhase SilbonAI::phase_for(float health_ratio)
{
  if (health_ratio < PHASE_3_THRESHOLD)
    return SilbonPhase::Phase3;
  if (health_ratio < PHASE_2_THRESHOLD)
    return SilbonPhase::Phase2;
  return SilbonPhase::Phase1;
}

float SilbonAI::haste_for(SilbonPhase phase)
{
  switch (phase)
  {
    case SilbonPhase::Phase1: return 1.f;
    case SilbonPhase::Phase2: return 1.15f;
    case SilbonPhase::Phase3: return 1.3f;
  }
  return 1.f;
}

float SilbonAI::cooldown_scale_for(SilbonPhase phase)
{
  switch (phase)
  {
    case SilbonPhase::Phase1: return 1.f;
    case SilbonPhase::Phase2: return 0.85f;
    case SilbonPhase::Phase3: return 0.7f;
  }
  return 1.f;
}

float SilbonAI::wait_min_for(SilbonPhase phase)
{
  switch (phase)
  {
    case SilbonPhase::Phase1: return 0.65f;
    case SilbonPhase::Phase2: return 0.35f;
    case SilbonPhase::Phase3: return 0.15f;
  }
  return 0.65f;
}

float SilbonAI::wait_max_for(SilbonPhase phase)
{
  switch (phase)
  {
    case SilbonPhase::Phase1: return 1.35f;
    case SilbonPhase::Phase2: return 0.85f;
    case SilbonPhase::Phase3: return 0.5f;
  }
  return 1.35f;
}

bool SilbonAI::unlocked_in(EnemyAction action, SilbonPhase phase)
{
  const int idx = index_of(action);
  if (idx < 0)
    return false;
  return static_cast<int>(phase) >= static_cast<int>(SPECS[idx].min_phase);
}

const SilbonAttackSpec & SilbonAI::spec_of(EnemyAction action)
{
  const int idx = index_of(action);
  return SPECS[idx >= 0 ? idx : 0];
}

float SilbonAI::inverted_whistle_gain(float distance)
{
  const float span = WHISTLE_FAR_DISTANCE - WHISTLE_NEAR_DISTANCE;
  const float t = clampf((distance - WHISTLE_NEAR_DISTANCE) / span, 0.f, 1.f);
  // Smoothstep for natural audio swelling as El Silbón moves farther away.
  const float smooth = t * t * (3.f - 2.f * t);
  return WHISTLE_MIN_GAIN + (WHISTLE_MAX_GAIN - WHISTLE_MIN_GAIN) * smooth;
}

float SilbonAI::inverted_whistle_db(float distance)
{
  const float gain = inverted_whistle_gain(distance);
  return 20.f * std::log10(gain);
}

bool SilbonAI::check_phase_transition(float health_ratio)
{
  const SilbonPhase target = phase_for(health_ratio);
  if (static_cast<int>(target) <= static_cast<int>(current_phase))
    return false;

  current_phase = target;
  // Make newly unlocked signature moves immediately available after the enrage roar.
  for (int i = 0; i < ATTACK_COUNT; ++i)
    if (SPECS[i].min_phase == current_phase)
      cooldowns[i] = 0.f;
  return true;
}

void SilbonAI::update(float delta)
{
  if (delta <= 0.f)
    return;
  for (int i = 0; i < ATTACK_COUNT; ++i)
  {
    cooldowns[i] = cooldowns[i] > delta ? cooldowns[i] - delta : 0.f;
    since_used[i] += delta;
  }
}

int SilbonAI::prepare_candidates(float distance)
{
  priority_heap.clear();
  for (int i = 0; i < ATTACK_COUNT; ++i)
  {
    const SilbonAttackSpec & spec = SPECS[i];
    if (static_cast<int>(current_phase) < static_cast<int>(spec.min_phase))
      continue;
    if (cooldowns[i] > 0.f)
      continue;
    if (distance < spec.min_range || distance > spec.max_range)
      continue;

    priority_heap.insert(SilbonCandidate{spec.action, score(i, distance)});
  }
  return static_cast<int>(priority_heap.size());
}

EnemyAction SilbonAI::pop_next_attack()
{
  if (priority_heap.is_empty())
    return EnemyAction::None;
  return priority_heap.get().action;
}

EnemyAction SilbonAI::select_attack(float distance)
{
  prepare_candidates(distance);
  if (priority_heap.is_empty())
    return EnemyAction::None;
  return priority_heap.top().action;
}

void SilbonAI::ranked_candidates(float distance, Designar::DynArray<SilbonCandidate> & out) const
{
  out.clear();
  Designar::FixedHeap<SilbonCandidate, HigherAttackPriority, ATTACK_COUNT> scratch;
  for (int i = 0; i < ATTACK_COUNT; ++i)
  {
    const SilbonAttackSpec & spec = SPECS[i];
    if (static_cast<int>(current_phase) < static_cast<int>(spec.min_phase))
      continue;
    if (cooldowns[i] > 0.f)
      continue;
    if (distance < spec.min_range || distance > spec.max_range)
      continue;
    scratch.insert(SilbonCandidate{spec.action, score(i, distance)});
  }
  while (!scratch.is_empty())
    out.append(scratch.get());
}

void SilbonAI::commit_attack(EnemyAction action)
{
  const int idx = index_of(action);
  if (idx < 0)
    return;

  cooldowns[idx] = SPECS[idx].cooldown * cooldown_scale_for(current_phase);
  since_used[idx] = 0.f;
  last_attack = action;
}

void SilbonAI::apply_profile(const CombatProfile & profile)
{
  analysis = profile.analyze();
  for (int i = 0; i < ATTACK_COUNT; ++i)
    adaptive_bonus[i] = analysis.attack_bonuses[i];
}

void SilbonAI::clear_adaptation()
{
  analysis = CombatAnalysis{};
  for (int i = 0; i < ATTACK_COUNT; ++i)
    adaptive_bonus[i] = 0.f;
}

float SilbonAI::adaptive_bonus_for(EnemyAction action) const
{
  const int idx = index_of(action);
  return idx >= 0 ? adaptive_bonus[idx] : 0.f;
}

float SilbonAI::priority_for(EnemyAction action, float distance) const
{
  const int idx = index_of(action);
  return idx >= 0 ? score(idx, distance) : 0.f;
}

float SilbonAI::cooldown_remaining(EnemyAction action) const
{
  const int idx = index_of(action);
  return idx >= 0 ? cooldowns[idx] : 0.f;
}

void SilbonAI::reset()
{
  priority_heap.clear();
  current_phase = SilbonPhase::Phase1;
  last_attack = EnemyAction::None;
  for (int i = 0; i < ATTACK_COUNT; ++i)
  {
    cooldowns[i] = 0.f;
    since_used[i] = 0.f;
  }
}

int SilbonAI::index_of(EnemyAction action)
{
  for (int i = 0; i < ATTACK_COUNT; ++i)
    if (SPECS[i].action == action)
      return i;
  return -1;
}

float SilbonAI::score(int index, float distance) const
{
  const SilbonAttackSpec & spec = SPECS[index];
  const int phase_idx = static_cast<int>(current_phase) - 1;
  const float span = spec.max_range - spec.min_range;
  const float dist_fit = span > 0.f ? 1.f - std::fabs(distance - spec.ideal_range) / span : 1.f;
  const float staleness = clampf(since_used[index] * STALENESS_RATE, 0.f, STALENESS_CAP);
  const float repeat = spec.action == last_attack ? REPEAT_PENALTY : 0.f;
  return spec.base_weight + spec.phase_bonus[phase_idx] + dist_fit * DISTANCE_WEIGHT + staleness - repeat + adaptive_bonus[index];
}
