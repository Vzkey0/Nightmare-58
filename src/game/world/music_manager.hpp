#pragma once

#include <string>

#include <map.hpp>

#include <godot_cpp/classes/audio_stream.hpp>
#include <godot_cpp/classes/audio_stream_player.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/tween.hpp>
#include <godot_cpp/variant/string.hpp>

// Global autoload (res://scenes/world/music_manager.tscn) managing smooth crossfading BGM,
// environmental ambience, dynamic boss music overrides, and a lightweight pooled one-shot SFX player.
class MusicManager : public godot::Node
{
  GDCLASS(MusicManager, godot::Node)

protected:
  static void _bind_methods();

public:
  void _ready() override;

  // Static convenience API usable from any C++ node in the scene tree.
  static MusicManager * instance(godot::Node * from);
  static void play_zone(godot::Node * from, const godot::String & path, float volume_db = -10.f, float fade_sec = 1.6f);
  static void stop_music(godot::Node * from, float fade_sec = 1.0f);
  static void play_ambience(godot::Node * from, const godot::String & path, float volume_db = -14.f, float fade_sec = 1.5f);
  static void stop_ambience(godot::Node * from, float fade_sec = 1.0f);
  static void start_boss(godot::Node * from, const godot::String & path, float volume_db = -6.5f, float fade_sec = 0.65f);
  static void end_boss(godot::Node * from, bool restore_zone = true, float fade_sec = 1.6f);
  static void set_boss_intensity(godot::Node * from, float pitch_scale, float volume_boost_db = 0.f);
  static void play_sfx(godot::Node * from, const godot::String & path, float volume_db = -4.f, float pitch_min = 0.94f, float pitch_max = 1.06f);

  void play_zone_impl(const godot::String & path, float volume_db, float fade_sec);
  void stop_music_impl(float fade_sec);
  void play_ambience_impl(const godot::String & path, float volume_db, float fade_sec);
  void stop_ambience_impl(float fade_sec);
  void start_boss_impl(const godot::String & path, float volume_db, float fade_sec);
  void end_boss_impl(bool restore_zone, float fade_sec);
  void set_boss_intensity_impl(float pitch_scale, float volume_boost_db);
  void play_sfx_impl(const godot::String & path, float volume_db, float pitch_min, float pitch_max);

private:
  godot::Ref<godot::AudioStream> load_stream(const godot::String & path, bool loop);
  void crossfade_to(const godot::String & path, float volume_db, float fade_sec, float pitch_scale = 1.f);
  void stop_player_if_silent(godot::AudioStreamPlayer * player);

  static constexpr int SFX_POOL_SIZE = 10;

  godot::AudioStreamPlayer * music_a = nullptr;
  godot::AudioStreamPlayer * music_b = nullptr;
  godot::AudioStreamPlayer * ambience = nullptr;
  godot::AudioStreamPlayer * sfx_pool[SFX_POOL_SIZE] = {};
  int sfx_cursor = 0;

  bool using_a = true;
  bool boss_active = false;
  godot::String current_path;
  godot::String zone_path;
  float zone_volume_db = -10.f;
  float boss_base_db = -6.5f;
  godot::String ambience_path;
  float ambience_base_db = -14.f;

  godot::Ref<godot::Tween> music_tween;
  godot::Ref<godot::Tween> ambience_tween;
  // J-023: audio streams cached by path in DeSiGNAR HashMap (O(1) average, zero Godot HashMap).
  Designar::HashMap<std::string, godot::Ref<godot::AudioStream>> stream_cache;
};
