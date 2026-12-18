#include <core/ai/combat_profile.hpp>

#include <cmath>

namespace
{
constexpr int MIN_ACTIONS_FOR_ADAPTATION = 6;
constexpr int FULL_CONFIDENCE_ACTIONS = 28;

// Indices matching SPECS order in silbon_ai.cpp:
// 0: SilbonRake, 1: SackSweep, 2: SackSlam, 3: SilbonLunge, 4: BoneThrow, 5: Flurry, 6: Scream.
constexpr int IDX_RAKE = 0;
constexpr int IDX_SWEEP = 1;
constexpr int IDX_SLAM = 2;
constexpr int IDX_LUNGE = 3;
constexpr int IDX_BONE = 4;
constexpr int IDX_FLURRY = 5;
constexpr int IDX_SCREAM = 6;

float clampf(float value, float low, float high)
{
  if (value < low)
    return low;
  return value > high ? high : value;
}

float smooth_excess(float value, float start, float span)
{
  if (span <= 0.f)
    return 0.f;
  return clampf((value - start) / span, 0.f, 1.f);
}

void describe_style(CombatStyle style, CombatAnalysis & out)
{
  out.style = style;
  switch (style)
  {
    case CombatStyle::LightSpammer:
      out.style_id = "combos_rapidos";
      out.style_label = "Combos rápidos";
      out.weakness_summary = "Abusas de tajos rápidos cuerpo a cuerpo y quedas expuesto a interrupciones.";
      out.counter_strategy = "Prioriza Zarpazo rápido, Ráfaga y Barrido de saco para cortar tus combos.";
      out.intro_whisper = "«Tantos tajos apurados... ven a ver si cortas la niebla.»";
      break;
    case CombatStyle::HeavyCommittal:
      out.style_id = "golpes_pesados";
      out.style_label = "Golpes pesados";
      out.weakness_summary = "Te comprometes en golpes lentos y dejas ventanas largas de castigo.";
      out.counter_strategy = "Prioriza Golpe de saco, Barrido y Alarido para castigar cada recuperación.";
      out.intro_whisper = "«Cargas ese machete con demasiada rabia... y demasiado lento.»";
      break;
    case CombatStyle::DodgeReliant:
      out.style_id = "esquive_excesivo";
      out.style_label = "Esquive excesivo";
      out.weakness_summary = "Ruedas demasiado seguido, gastando energía y saliendo en arcos predecibles.";
      out.counter_strategy = "Prioriza Barrido amplio, Ráfaga encadenada y Alarido radial para cazar tus esquives.";
      out.intro_whisper = "«Ruedas y huyes en círculos... el llano siempre te alcanza.»";
      break;
    case CombatStyle::Kiter:
      out.style_id = "juego_a_distancia";
      out.style_label = "Juego a distancia";
      out.weakness_summary = "Mantienes distancia y dependes de lanzar el machete o alejarte.";
      out.counter_strategy = "Prioriza Hueso lanzado y Estocada larga para cerrar la brecha sin tregua.";
      out.intro_whisper = "«Te escondes lejos... mis huesos llegan mucho más lejos.»";
      break;
    case CombatStyle::CoffeeReliant:
      out.style_id = "dependiente_del_cafe";
      out.style_label = "Dependiente del café";
      out.weakness_summary = "Recibes golpes frecuentes y dependes del café para sostener el combate.";
      out.counter_strategy = "Prioriza Estocada, Hueso lanzado y Zarpazo para castigar cada pausa al curarte.";
      out.intro_whisper = "«Hueles a café recién colado... no te dejaré ni un respiro.»";
      break;
    case CombatStyle::Rusher:
      out.style_id = "embestida_constante";
      out.style_label = "Embestida constante";
      out.weakness_summary = "Entras corriendo o rodando directo al pecho sin medir el retroceso.";
      out.counter_strategy = "Prioriza Golpe de saco, Alarido y Zarpazo para frenar en seco cada entrada.";
      out.intro_whisper = "«Corres directo hacia el saco... como todos los demás.»";
      break;
    case CombatStyle::Balanced:
    default:
      out.style_id = "equilibrado";
      out.style_label = "Equilibrado";
      out.weakness_summary = "Alternas bien tus recursos sin exponer una debilidad única.";
      out.counter_strategy = "El Silbón ajusta sutilmente sus pesos según tus hábitos recientes.";
      out.intro_whisper = "";
      break;
  }
}
}

void CombatProfile::reset()
{
  *this = CombatProfile{};
}

void CombatProfile::push_recent(CombatEvent event)
{
  if (recent_events.is_full())
  {
    const CombatEvent oldest = recent_events.get();
    const int old_idx = static_cast<int>(oldest);
    if (old_idx >= 0 && old_idx < EVENT_KIND_COUNT && recent_hist[old_idx] > 0)
      --recent_hist[old_idx];
  }
  recent_events.put(event);
  const int idx = static_cast<int>(event);
  if (idx >= 0 && idx < EVENT_KIND_COUNT)
    ++recent_hist[idx];
}

int CombatProfile::recent_count(CombatEvent event) const
{
  const int idx = static_cast<int>(event);
  return (idx >= 0 && idx < EVENT_KIND_COUNT) ? recent_hist[idx] : 0;
}

void CombatProfile::record_hit_landed(int damage)
{
  ++hits_landed;
  if (damage > 0)
    damage_dealt += damage;
}

void CombatProfile::record_hit_taken(int damage)
{
  ++hits_taken;
  if (damage > 0)
    damage_taken += damage;
}

void CombatProfile::record_combat_distance(float meters)
{
  if (meters < 0.f || meters > 60.f)
    return;
  combat_distance_sum += meters;
  ++combat_distance_samples;
}

void CombatProfile::record_silbon_attack(EnemyAction action)
{
  const int idx = silbon_attack_index(action);
  if (idx >= 0 && idx < SILBON_ATTACK_COUNT)
    ++silbon_attacks_used[idx];
}

int CombatProfile::total_melee_attacks() const
{
  return light_attacks + combo_finishers + heavy_attacks + roll_attacks + run_attacks + air_attacks;
}

int CombatProfile::total_attacks() const
{
  return total_melee_attacks() + machete_throws;
}

int CombatProfile::total_actions() const
{
  return total_attacks() + dodges + coffee_heals + jumps + rage_activations;
}

float CombatProfile::avg_combat_distance() const
{
  if (combat_distance_samples <= 0)
    return 0.f;
  return combat_distance_sum / static_cast<float>(combat_distance_samples);
}

float CombatProfile::light_share() const
{
  const int attacks = total_attacks();
  if (attacks <= 0)
    return 0.f;
  return static_cast<float>(light_attacks + combo_finishers) / static_cast<float>(attacks);
}

float CombatProfile::heavy_share() const
{
  const int attacks = total_attacks();
  if (attacks <= 0)
    return 0.f;
  return static_cast<float>(heavy_attacks) / static_cast<float>(attacks);
}

float CombatProfile::ranged_share() const
{
  const int attacks = total_attacks();
  if (attacks <= 0)
    return 0.f;
  return static_cast<float>(machete_throws) / static_cast<float>(attacks);
}

float CombatProfile::rush_share() const
{
  const int attacks = total_attacks();
  if (attacks <= 0)
    return 0.f;
  return static_cast<float>(run_attacks + roll_attacks) / static_cast<float>(attacks);
}

float CombatProfile::dodge_to_attack_ratio() const
{
  const int denom = total_attacks() > 0 ? total_attacks() : 1;
  return static_cast<float>(dodges) / static_cast<float>(denom);
}

float CombatProfile::coffee_per_hit_ratio() const
{
  const int denom = hits_taken > 0 ? hits_taken : 1;
  return static_cast<float>(coffee_heals) / static_cast<float>(denom);
}

CombatAnalysis CombatProfile::analyze() const
{
  CombatAnalysis out;
  const int actions = total_actions();
  if (actions < MIN_ACTIONS_FOR_ADAPTATION)
  {
    describe_style(CombatStyle::Balanced, out);
    out.confidence = 0.f;
    return out;
  }

  out.confidence = clampf(
    static_cast<float>(actions - MIN_ACTIONS_FOR_ADAPTATION) /
      static_cast<float>(FULL_CONFIDENCE_ACTIONS - MIN_ACTIONS_FOR_ADAPTATION),
    0.15f,
    1.f);

  float l_share = light_share();
  float h_share = heavy_share();
  float r_share = ranged_share();
  float rush = rush_share();
  float dodge_ratio = dodge_to_attack_ratio();

  // J-021: when live recent actions are available in the FixedQueue sliding window, blend 55%
  // recent habits with 45% lifetime profile so El Silbón adapts mid-fight to tactical shifts.
  const int recent_n = recent_window_size();
  if (recent_n >= MIN_ACTIONS_FOR_ADAPTATION)
  {
    const int r_light = recent_count(CombatEvent::Light);
    const int r_heavy = recent_count(CombatEvent::Heavy);
    const int r_rush = recent_count(CombatEvent::Rush);
    const int r_throw = recent_count(CombatEvent::Throw);
    const int r_dodge = recent_count(CombatEvent::Dodge);
    const int r_attacks = r_light + r_heavy + r_rush + r_throw;
    if (r_attacks > 0)
    {
      constexpr float RECENT_WEIGHT = 0.55f;
      constexpr float LIFE_WEIGHT = 1.f - RECENT_WEIGHT;
      const float fa = static_cast<float>(r_attacks);
      l_share = l_share * LIFE_WEIGHT + (static_cast<float>(r_light) / fa) * RECENT_WEIGHT;
      h_share = h_share * LIFE_WEIGHT + (static_cast<float>(r_heavy) / fa) * RECENT_WEIGHT;
      r_share = r_share * LIFE_WEIGHT + (static_cast<float>(r_throw) / fa) * RECENT_WEIGHT;
      rush = rush * LIFE_WEIGHT + (static_cast<float>(r_rush) / fa) * RECENT_WEIGHT;
      dodge_ratio = dodge_ratio * LIFE_WEIGHT + (static_cast<float>(r_dodge) / fa) * RECENT_WEIGHT;
    }
    else if (r_dodge >= MIN_ACTIONS_FOR_ADAPTATION)
    {
      dodge_ratio = std::fmax(dodge_ratio, static_cast<float>(r_dodge));
    }
  }

  const float avg_dist = avg_combat_distance();
  const bool has_dist = combat_distance_samples >= 5;
  const float coffee_pressure = coffee_heals >= 3
    ? clampf(static_cast<float>(coffee_heals) / 8.f + (hits_taken >= 6 ? 0.25f : 0.f), 0.f, 1.f)
    : 0.f;

  // Score each playstyle tendency in [0..1] to pick the clearest dominant weakness.
  const float score_light = smooth_excess(l_share, 0.56f, 0.34f) * (has_dist && avg_dist > 5.8f ? 0.5f : 1.f);
  const float score_heavy = smooth_excess(h_share, 0.24f, 0.36f);
  const float score_dodge = smooth_excess(dodge_ratio, 0.62f, 0.78f);
  const float dist_kite = has_dist ? smooth_excess(avg_dist, 4.9f, 4.2f) : 0.f;
  const float score_kiter = clampf(smooth_excess(r_share, 0.16f, 0.34f) * 0.85f + dist_kite * 0.85f, 0.f, 1.f);
  const float score_coffee = (coffee_heals >= 3 && (coffee_per_hit_ratio() >= 0.32f || coffee_heals >= 5))
    ? clampf(coffee_pressure, 0.f, 1.f)
    : 0.f;
  const float score_rusher = smooth_excess(rush, 0.22f, 0.36f);

  CombatStyle best_style = CombatStyle::Balanced;
  float best_score = 0.28f; // Threshold below which the player reads as Balanced.
  const struct { CombatStyle style; float value; } candidates[] = {
    {CombatStyle::DodgeReliant, score_dodge},
    {CombatStyle::Kiter, score_kiter},
    {CombatStyle::HeavyCommittal, score_heavy},
    {CombatStyle::Rusher, score_rusher},
    {CombatStyle::CoffeeReliant, score_coffee},
    {CombatStyle::LightSpammer, score_light},
  };
  for (const auto & c : candidates)
  {
    if (c.value > best_score)
    {
      best_score = c.value;
      best_style = c.style;
    }
  }
  describe_style(best_style, out);

  // Continuous, metric-driven adaptive weights (scaled by confidence) so mixed styles still adapt smoothly.
  float raw[SILBON_ATTACK_COUNT] = {};

  // Light spam -> punish with fast Rake, multi-hit Flurry, and wide Sweep.
  raw[IDX_RAKE]   += score_light * 17.f;
  raw[IDX_FLURRY] += score_light * 18.f;
  raw[IDX_SWEEP]  += score_light * 9.f;
  raw[IDX_BONE]   -= score_light * 4.f;

  // Heavy commitment -> punish slow recovery with SackSlam, Sweep, and Scream.
  raw[IDX_SLAM]   += score_heavy * 20.f;
  raw[IDX_SWEEP]  += score_heavy * 11.f;
  raw[IDX_SCREAM] += score_heavy * 12.f;
  raw[IDX_RAKE]   -= score_heavy * 3.f;

  // Excessive dodging -> roll-catch with wide SackSweep, multi-hit Flurry, and radial Scream.
  raw[IDX_SWEEP]  += score_dodge * 21.f;
  raw[IDX_FLURRY] += score_dodge * 17.f;
  raw[IDX_SCREAM] += score_dodge * 15.f;
  raw[IDX_SLAM]   -= score_dodge * 5.f;

  // Kiting / throwing machete -> close distance and pressure with BoneThrow & SilbonLunge.
  raw[IDX_BONE]   += score_kiter * 22.f;
  raw[IDX_LUNGE]  += score_kiter * 20.f;
  raw[IDX_RAKE]   -= score_kiter * 4.f;

  // Coffee / heal reliance -> interrupt healing windows with Lunge, BoneThrow, and quick Rake.
  raw[IDX_LUNGE]  += score_coffee * 16.f;
  raw[IDX_BONE]   += score_coffee * 15.f;
  raw[IDX_RAKE]   += score_coffee * 12.f;

  // Rushdown (run/roll attacks) -> stop entries with SackSlam, Scream, and Rake.
  raw[IDX_SLAM]   += score_rusher * 18.f;
  raw[IDX_SCREAM] += score_rusher * 15.f;
  raw[IDX_RAKE]   += score_rusher * 11.f;
  raw[IDX_BONE]   -= score_rusher * 3.f;

  // Reinforce the detected archetype slightly so the shift is clearly observable in combat and on F9.
  switch (best_style)
  {
    case CombatStyle::LightSpammer:
      raw[IDX_RAKE] += 7.f;
      raw[IDX_FLURRY] += 7.f;
      break;
    case CombatStyle::HeavyCommittal:
      raw[IDX_SLAM] += 8.f;
      raw[IDX_SCREAM] += 5.f;
      break;
    case CombatStyle::DodgeReliant:
      raw[IDX_SWEEP] += 8.f;
      raw[IDX_FLURRY] += 6.f;
      break;
    case CombatStyle::Kiter:
      raw[IDX_BONE] += 7.f;
      raw[IDX_LUNGE] += 7.f;
      break;
    case CombatStyle::CoffeeReliant:
      raw[IDX_LUNGE] += 7.f;
      raw[IDX_BONE] += 6.f;
      break;
    case CombatStyle::Rusher:
      raw[IDX_SLAM] += 7.f;
      raw[IDX_SCREAM] += 6.f;
      break;
    case CombatStyle::Balanced:
    default:
      break;
  }

  for (int i = 0; i < SILBON_ATTACK_COUNT; ++i)
  {
    const float scaled = raw[i] * out.confidence;
    out.attack_bonuses[i] = clampf(std::round(scaled * 10.f) / 10.f, MIN_ADAPTIVE_BONUS, MAX_ADAPTIVE_BONUS);
  }
  return out;
}

int CombatProfile::silbon_attack_index(EnemyAction action)
{
  switch (action)
  {
    case EnemyAction::SilbonRake: return IDX_RAKE;
    case EnemyAction::SackSweep: return IDX_SWEEP;
    case EnemyAction::SackSlam: return IDX_SLAM;
    case EnemyAction::SilbonLunge: return IDX_LUNGE;
    case EnemyAction::BoneThrow: return IDX_BONE;
    case EnemyAction::Flurry: return IDX_FLURRY;
    case EnemyAction::Scream: return IDX_SCREAM;
    default: return -1;
  }
}

EnemyAction CombatProfile::silbon_attack_at(int index)
{
  switch (index)
  {
    case IDX_RAKE: return EnemyAction::SilbonRake;
    case IDX_SWEEP: return EnemyAction::SackSweep;
    case IDX_SLAM: return EnemyAction::SackSlam;
    case IDX_LUNGE: return EnemyAction::SilbonLunge;
    case IDX_BONE: return EnemyAction::BoneThrow;
    case IDX_FLURRY: return EnemyAction::Flurry;
    case IDX_SCREAM: return EnemyAction::Scream;
    default: return EnemyAction::None;
  }
}

const char * CombatProfile::silbon_attack_key(int index)
{
  static const char * const KEYS[SILBON_ATTACK_COUNT] = {
    "silbon_rake",
    "sack_sweep",
    "sack_slam",
    "silbon_lunge",
    "bone_throw",
    "flurry",
    "scream",
  };
  return (index >= 0 && index < SILBON_ATTACK_COUNT) ? KEYS[index] : "none";
}

const char * CombatProfile::silbon_attack_label(int index)
{
  static const char * const LABELS[SILBON_ATTACK_COUNT] = {
    "Zarpazo",
    "Barrido de saco",
    "Golpe de saco",
    "Estocada",
    "Hueso lanzado",
    "Ráfaga",
    "Alarido",
  };
  return (index >= 0 && index < SILBON_ATTACK_COUNT) ? LABELS[index] : "—";
}
