#include "music_manager.hpp"

#include <godot_cpp/classes/audio_stream_ogg_vorbis.hpp>
#include <godot_cpp/classes/callback_tweener.hpp>
#include <godot_cpp/classes/property_tweener.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

namespace
{
constexpr float SILENT_DB = -48.f;
constexpr float AMBIENCE_BOSS_DUCK_DB = -7.f;
}

void MusicManager::_bind_methods()
{
  ClassDB::bind_method(D_METHOD("stop_player_if_silent", "player"), &MusicManager::stop_player_if_silent);
}

void MusicManager::_ready()
{
  set_process_mode(PROCESS_MODE_ALWAYS);

  music_a = memnew(AudioStreamPlayer);
  music_a->set_name("MusicA");
  music_a->set_volume_db(SILENT_DB);
  add_child(music_a);

  music_b = memnew(AudioStreamPlayer);
  music_b->set_name("MusicB");
  music_b->set_volume_db(SILENT_DB);
  add_child(music_b);

  ambience = memnew(AudioStreamPlayer);
  ambience->set_name("Ambience");
  ambience->set_volume_db(SILENT_DB);
  add_child(ambience);

  for (int i = 0; i < SFX_POOL_SIZE; ++i)
  {
    sfx_pool[i] = memnew(AudioStreamPlayer);
    sfx_pool[i]->set_name(vformat("Sfx%d", i));
    add_child(sfx_pool[i]);
  }
}

MusicManager * MusicManager::instance(Node * from)
{
  if (from == nullptr || !from->is_inside_tree())
    return nullptr;
  SceneTree * tree = from->get_tree();
  if (tree == nullptr || tree->get_root() == nullptr)
    return nullptr;
  return Object::cast_to<MusicManager>(tree->get_root()->get_node_or_null(NodePath("MusicManager")));
}

void MusicManager::play_zone(Node * from, const String & path, float volume_db, float fade_sec)
{
  if (MusicManager * mgr = instance(from))
    mgr->play_zone_impl(path, volume_db, fade_sec);
}

void MusicManager::stop_music(Node * from, float fade_sec)
{
  if (MusicManager * mgr = instance(from))
    mgr->stop_music_impl(fade_sec);
}

void MusicManager::play_ambience(Node * from, const String & path, float volume_db, float fade_sec)
{
  if (MusicManager * mgr = instance(from))
    mgr->play_ambience_impl(path, volume_db, fade_sec);
}

void MusicManager::stop_ambience(Node * from, float fade_sec)
{
  if (MusicManager * mgr = instance(from))
    mgr->stop_ambience_impl(fade_sec);
}

void MusicManager::start_boss(Node * from, const String & path, float volume_db, float fade_sec)
{
  if (MusicManager * mgr = instance(from))
    mgr->start_boss_impl(path, volume_db, fade_sec);
}

void MusicManager::end_boss(Node * from, bool restore_zone, float fade_sec)
{
  if (MusicManager * mgr = instance(from))
    mgr->end_boss_impl(restore_zone, fade_sec);
}

void MusicManager::set_boss_intensity(Node * from, float pitch_scale, float volume_boost_db)
{
  if (MusicManager * mgr = instance(from))
    mgr->set_boss_intensity_impl(pitch_scale, volume_boost_db);
}

void MusicManager::play_sfx(Node * from, const String & path, float volume_db, float pitch_min, float pitch_max)
{
  if (MusicManager * mgr = instance(from))
    mgr->play_sfx_impl(path, volume_db, pitch_min, pitch_max);
}

Ref<AudioStream> MusicManager::load_stream(const String & path, bool loop)
{
  if (path.is_empty())
    return Ref<AudioStream>();

  const String key = (loop ? "L:" : "S:") + path;
  const std::string std_key(key.utf8().get_data());
  if (const Ref<AudioStream> * cached = stream_cache.search(std_key))
    return *cached;

  Ref<AudioStream> stream;
  if (ResourceLoader::get_singleton()->exists(path))
    stream = ResourceLoader::get_singleton()->load(path);
  if (!stream.is_valid())
    stream = AudioStreamOggVorbis::load_from_file(path);

  if (stream.is_valid())
  {
    Ref<AudioStreamOggVorbis> ogg = stream;
    if (ogg.is_valid())
      ogg->set_loop(loop);
    stream_cache.insert(std_key, stream);
  }
  return stream;
}

void MusicManager::stop_player_if_silent(AudioStreamPlayer * player)
{
  if (player != nullptr && player->get_volume_db() <= SILENT_DB + 1.f)
    player->stop();
}

void MusicManager::crossfade_to(const String & path, float volume_db, float fade_sec, float pitch_scale)
{
  AudioStreamPlayer * active = using_a ? music_a : music_b;
  AudioStreamPlayer * incoming = using_a ? music_b : music_a;

  if (path == current_path && active->is_playing())
  {
    if (music_tween.is_valid())
      music_tween->kill();
    music_tween = create_tween()->set_parallel(true);
    music_tween->tween_property(active, NodePath("volume_db"), volume_db, MAX(fade_sec, 0.05f));
    music_tween->tween_property(active, NodePath("pitch_scale"), pitch_scale, MAX(fade_sec, 0.05f));
    return;
  }

  Ref<AudioStream> stream = load_stream(path, true);
  if (!stream.is_valid())
    return;

  if (music_tween.is_valid())
    music_tween->kill();

  using_a = !using_a;
  current_path = path;

  incoming->stop();
  incoming->set_stream(stream);
  incoming->set_pitch_scale(pitch_scale);
  incoming->set_volume_db(SILENT_DB);
  incoming->play();

  const float dur = MAX(fade_sec, 0.05f);
  music_tween = create_tween()->set_parallel(true);
  music_tween->tween_property(incoming, NodePath("volume_db"), volume_db, dur)
    ->set_trans(Tween::TRANS_SINE)
    ->set_ease(Tween::EASE_OUT);

  if (active->is_playing())
  {
    music_tween->tween_property(active, NodePath("volume_db"), SILENT_DB, dur)
      ->set_trans(Tween::TRANS_SINE)
      ->set_ease(Tween::EASE_IN);
    music_tween->chain()->tween_callback(callable_mp(this, &MusicManager::stop_player_if_silent).bind(active));
  }
}

void MusicManager::play_zone_impl(const String & path, float volume_db, float fade_sec)
{
  zone_path = path;
  zone_volume_db = volume_db;
  boss_active = false;
  crossfade_to(path, volume_db, fade_sec, 1.f);
}

void MusicManager::stop_music_impl(float fade_sec)
{
  boss_active = false;
  current_path = String();
  if (music_tween.is_valid())
    music_tween->kill();

  const float dur = MAX(fade_sec, 0.05f);
  music_tween = create_tween()->set_parallel(true);
  if (music_a->is_playing())
  {
    music_tween->tween_property(music_a, NodePath("volume_db"), SILENT_DB, dur);
    music_tween->chain()->tween_callback(callable_mp(this, &MusicManager::stop_player_if_silent).bind(music_a));
  }
  if (music_b->is_playing())
  {
    music_tween->tween_property(music_b, NodePath("volume_db"), SILENT_DB, dur);
    music_tween->chain()->tween_callback(callable_mp(this, &MusicManager::stop_player_if_silent).bind(music_b));
  }
}

void MusicManager::play_ambience_impl(const String & path, float volume_db, float fade_sec)
{
  ambience_base_db = volume_db;
  const float target_db = boss_active ? (volume_db + AMBIENCE_BOSS_DUCK_DB) : volume_db;

  if (path == ambience_path && ambience->is_playing())
  {
    if (ambience_tween.is_valid())
      ambience_tween->kill();
    ambience_tween = create_tween();
    ambience_tween->tween_property(ambience, NodePath("volume_db"), target_db, MAX(fade_sec, 0.05f));
    return;
  }

  Ref<AudioStream> stream = load_stream(path, true);
  if (!stream.is_valid())
    return;

  ambience_path = path;
  ambience->stop();
  ambience->set_stream(stream);
  ambience->set_volume_db(SILENT_DB);
  ambience->play();

  if (ambience_tween.is_valid())
    ambience_tween->kill();
  ambience_tween = create_tween();
  ambience_tween->tween_property(ambience, NodePath("volume_db"), target_db, MAX(fade_sec, 0.05f))
    ->set_trans(Tween::TRANS_SINE)
    ->set_ease(Tween::EASE_OUT);
}

void MusicManager::stop_ambience_impl(float fade_sec)
{
  ambience_path = String();
  if (!ambience->is_playing())
    return;
  if (ambience_tween.is_valid())
    ambience_tween->kill();
  ambience_tween = create_tween();
  ambience_tween->tween_property(ambience, NodePath("volume_db"), SILENT_DB, MAX(fade_sec, 0.05f));
  ambience_tween->tween_callback(callable_mp(this, &MusicManager::stop_player_if_silent).bind(ambience));
}

void MusicManager::start_boss_impl(const String & path, float volume_db, float fade_sec)
{
  boss_active = true;
  boss_base_db = volume_db;
  crossfade_to(path, volume_db, fade_sec, 1.f);

  if (ambience->is_playing())
  {
    if (ambience_tween.is_valid())
      ambience_tween->kill();
    ambience_tween = create_tween();
    ambience_tween->tween_property(ambience, NodePath("volume_db"), ambience_base_db + AMBIENCE_BOSS_DUCK_DB, 0.8);
  }
}

void MusicManager::end_boss_impl(bool restore_zone, float fade_sec)
{
  if (!boss_active)
    return;
  boss_active = false;

  if (ambience->is_playing())
  {
    if (ambience_tween.is_valid())
      ambience_tween->kill();
    ambience_tween = create_tween();
    ambience_tween->tween_property(ambience, NodePath("volume_db"), ambience_base_db, 1.4);
  }

  if (restore_zone && !zone_path.is_empty())
    crossfade_to(zone_path, zone_volume_db, fade_sec, 1.f);
  else
    stop_music_impl(fade_sec);
}

void MusicManager::set_boss_intensity_impl(float pitch_scale, float volume_boost_db)
{
  if (!boss_active)
    return;
  AudioStreamPlayer * active = using_a ? music_a : music_b;
  if (active == nullptr || !active->is_playing())
    return;
  Ref<Tween> t = create_tween()->set_parallel(true);
  t->tween_property(active, NodePath("pitch_scale"), pitch_scale, 0.9);
  t->tween_property(active, NodePath("volume_db"), boss_base_db + volume_boost_db, 0.9);
}

void MusicManager::play_sfx_impl(const String & path, float volume_db, float pitch_min, float pitch_max)
{
  Ref<AudioStream> stream = load_stream(path, false);
  if (!stream.is_valid())
    return;

  AudioStreamPlayer * slot = sfx_pool[sfx_cursor];
  sfx_cursor = (sfx_cursor + 1) % SFX_POOL_SIZE;
  slot->stop();
  slot->set_stream(stream);
  slot->set_volume_db(volume_db);
  slot->set_pitch_scale(UtilityFunctions::randf_range(pitch_min, pitch_max));
  slot->play();
}
