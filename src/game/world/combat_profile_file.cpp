#include "combat_profile_file.hpp"
#include "save_file.hpp"

#include <core/ai/combat_profile.hpp>

#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/json.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <cmath>

using namespace godot;

namespace
{
const char * const USER_MIRROR_PATH = "user://combat_profile.json";
const char * const PROJECT_MIRROR_PATH = "res://combat_profile.json";

bool running_in_editor()
{
  OS * os = OS::get_singleton();
  return os != nullptr && os->has_feature("editor");
}

String slot_profile_path(int slot)
{
  return vformat("user://combat_profile_slot_%d.json", slot + 1);
}

String utf8(const char * text)
{
  return String::utf8(text);
}

double round2(float value)
{
  return std::round(static_cast<double>(value) * 100.0) / 100.0;
}

double round1(float value)
{
  return std::round(static_cast<double>(value) * 10.0) / 10.0;
}

Dictionary serialize_profile(const CombatProfile & profile, const String & player_name)
{
  const CombatAnalysis analysis = profile.analyze();

  Dictionary stats;
  stats["light_attacks"] = profile.light_attacks;
  stats["combo_finishers"] = profile.combo_finishers;
  stats["heavy_attacks"] = profile.heavy_attacks;
  stats["roll_attacks"] = profile.roll_attacks;
  stats["run_attacks"] = profile.run_attacks;
  stats["air_attacks"] = profile.air_attacks;
  stats["machete_throws"] = profile.machete_throws;
  stats["dodges"] = profile.dodges;
  stats["jumps"] = profile.jumps;
  stats["coffee_heals"] = profile.coffee_heals;
  stats["rage_activations"] = profile.rage_activations;
  stats["hits_landed"] = profile.hits_landed;
  stats["damage_dealt"] = profile.damage_dealt;
  stats["hits_taken"] = profile.hits_taken;
  stats["damage_taken"] = profile.damage_taken;
  stats["deaths"] = profile.deaths;
  stats["avg_combat_distance_m"] = round2(profile.avg_combat_distance());
  stats["combat_distance_samples"] = profile.combat_distance_samples;

  Dictionary analysis_dict;
  analysis_dict["detected_style"] = utf8(analysis.style_id);
  analysis_dict["style_label"] = utf8(analysis.style_label);
  analysis_dict["confidence"] = round2(analysis.confidence);
  analysis_dict["weakness_detected"] = utf8(analysis.weakness_summary);
  analysis_dict["silbon_counter_strategy"] = utf8(analysis.counter_strategy);

  Dictionary bonuses;
  Dictionary executed;
  for (int i = 0; i < CombatProfile::SILBON_ATTACK_COUNT; ++i)
  {
    const String key = utf8(CombatProfile::silbon_attack_key(i));
    bonuses[key] = round1(analysis.attack_bonuses[i]);
    executed[key] = profile.silbon_attacks_used[i];
  }

  Dictionary silbon_dict;
  silbon_dict["attack_priority_bonuses"] = bonuses;
  silbon_dict["silbon_attacks_executed"] = executed;

  Dictionary root;
  root["version"] = 1;
  root["slot"] = SaveFile::active_slot() + 1;
  if (!player_name.is_empty())
    root["player_name"] = player_name;
  root["combat_stats"] = stats;
  root["analysis"] = analysis_dict;
  root["silbon_adaptation"] = silbon_dict;
  return root;
}

int read_int(const Dictionary & dict, const char * key, int fallback = 0)
{
  const String k(key);
  if (!dict.has(k))
    return fallback;
  return static_cast<int>(dict[k]);
}

float read_float(const Dictionary & dict, const char * key, float fallback = 0.f)
{
  const String k(key);
  if (!dict.has(k))
    return fallback;
  return static_cast<float>(static_cast<double>(dict[k]));
}

bool deserialize_profile(const String & json_text, CombatProfile & profile)
{
  const Variant parsed = JSON::parse_string(json_text);
  if (parsed.get_type() != Variant::DICTIONARY)
    return false;

  const Dictionary root = parsed;
  if (!root.has("combat_stats"))
    return false;
  const Variant stats_var = root["combat_stats"];
  if (stats_var.get_type() != Variant::DICTIONARY)
    return false;

  const Dictionary stats = stats_var;
  CombatProfile loaded;
  loaded.light_attacks = MAX(0, read_int(stats, "light_attacks"));
  loaded.combo_finishers = MAX(0, read_int(stats, "combo_finishers"));
  loaded.heavy_attacks = MAX(0, read_int(stats, "heavy_attacks"));
  loaded.roll_attacks = MAX(0, read_int(stats, "roll_attacks"));
  loaded.run_attacks = MAX(0, read_int(stats, "run_attacks"));
  loaded.air_attacks = MAX(0, read_int(stats, "air_attacks"));
  loaded.machete_throws = MAX(0, read_int(stats, "machete_throws"));
  loaded.dodges = MAX(0, read_int(stats, "dodges"));
  loaded.jumps = MAX(0, read_int(stats, "jumps"));
  loaded.coffee_heals = MAX(0, read_int(stats, "coffee_heals"));
  loaded.rage_activations = MAX(0, read_int(stats, "rage_activations"));
  loaded.hits_landed = MAX(0, read_int(stats, "hits_landed"));
  loaded.damage_dealt = MAX(0, read_int(stats, "damage_dealt"));
  loaded.hits_taken = MAX(0, read_int(stats, "hits_taken"));
  loaded.damage_taken = MAX(0, read_int(stats, "damage_taken"));
  loaded.deaths = MAX(0, read_int(stats, "deaths"));
  loaded.combat_distance_samples = MAX(0, read_int(stats, "combat_distance_samples"));
  const float avg_dist = MAX(0.f, read_float(stats, "avg_combat_distance_m"));
  if (loaded.combat_distance_samples > 0)
    loaded.combat_distance_sum = avg_dist * static_cast<float>(loaded.combat_distance_samples);
  else if (avg_dist > 0.f)
  {
    // Support hand-edited demo JSON files that only set avg_combat_distance_m without sample count.
    loaded.combat_distance_samples = 20;
    loaded.combat_distance_sum = avg_dist * 20.f;
  }

  if (root.has("silbon_adaptation"))
  {
    const Variant adapt_var = root["silbon_adaptation"];
    if (adapt_var.get_type() == Variant::DICTIONARY)
    {
      const Dictionary adapt = adapt_var;
      if (adapt.has("silbon_attacks_executed"))
      {
        const Variant exec_var = adapt["silbon_attacks_executed"];
        if (exec_var.get_type() == Variant::DICTIONARY)
        {
          const Dictionary exec = exec_var;
          for (int i = 0; i < CombatProfile::SILBON_ATTACK_COUNT; ++i)
            loaded.silbon_attacks_used[i] = MAX(0, read_int(exec, CombatProfile::silbon_attack_key(i)));
        }
      }
    }
  }

  profile = loaded;
  return true;
}

bool write_text_atomic(const String & path, const String & content)
{
  const String temp = path + String(".tmp");
  Ref<FileAccess> file = FileAccess::open(temp, FileAccess::WRITE);
  if (file.is_null())
    return false;
  file->store_string(content);
  file->close();
  if (DirAccess::rename_absolute(temp, path) == OK)
    return true;
  // Fallback direct write if rename across paths fails.
  Ref<FileAccess> direct = FileAccess::open(path, FileAccess::WRITE);
  if (direct.is_null())
    return false;
  direct->store_string(content);
  direct->close();
  return true;
}
}

bool CombatProfileFile::write(const CombatProfile & profile, const String & player_name)
{
  const Dictionary root = serialize_profile(profile, player_name);
  const String json_text = JSON::stringify(root, "  ", false) + String("\n");

  const bool slot_ok = write_text_atomic(slot_profile_path(SaveFile::active_slot()), json_text);
  write_text_atomic(USER_MIRROR_PATH, json_text);
  // Best-effort live showcase copy inside the project folder only when running from the editor
  // (in exported builds res:// is read-only inside the .pck).
  if (running_in_editor())
    write_text_atomic(PROJECT_MIRROR_PATH, json_text);
  return slot_ok;
}

bool CombatProfileFile::read(CombatProfile & profile)
{
  const String path = slot_profile_path(SaveFile::active_slot());
  if (!FileAccess::file_exists(path))
  {
    profile.reset();
    return false;
  }
  const String text = FileAccess::get_file_as_string(path);
  if (deserialize_profile(text, profile))
    return true;

  UtilityFunctions::push_warning("Could not parse combat_profile JSON; starting a fresh profile.");
  profile.reset();
  return false;
}

bool CombatProfileFile::reload_live_json(CombatProfile & profile)
{
  // In editor builds prefer the project-root showcase JSON (easy to edit live during demos);
  // in exported builds res:// is read-only, so always prefer user://combat_profile.json.
  if (running_in_editor() && FileAccess::file_exists(PROJECT_MIRROR_PATH))
  {
    const String text = FileAccess::get_file_as_string(PROJECT_MIRROR_PATH);
    if (deserialize_profile(text, profile))
      return true;
  }
  if (FileAccess::file_exists(USER_MIRROR_PATH))
  {
    const String text = FileAccess::get_file_as_string(USER_MIRROR_PATH);
    if (deserialize_profile(text, profile))
      return true;
  }
  return read(profile);
}

void CombatProfileFile::erase_slot(int slot)
{
  const String path = slot_profile_path(slot);
  if (FileAccess::file_exists(path))
    DirAccess::remove_absolute(path);
}

String CombatProfileFile::showcase_path()
{
  ProjectSettings * ps = ProjectSettings::get_singleton();
  if (running_in_editor() && FileAccess::file_exists(PROJECT_MIRROR_PATH))
    return ps != nullptr ? ps->globalize_path(PROJECT_MIRROR_PATH) : String(PROJECT_MIRROR_PATH);
  return ps != nullptr ? ps->globalize_path(USER_MIRROR_PATH) : String(USER_MIRROR_PATH);
}
