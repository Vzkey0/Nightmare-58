#include "boss_arena_trigger.hpp"
#include <game/enemies/silbon_enemy.hpp>
#include <game/player/player_controller.hpp>

#include <godot_cpp/classes/audio_server.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>

using namespace godot;

void BossArenaTrigger::_bind_methods()
{
  ClassDB::bind_method(D_METHOD("get_boss_path"), &BossArenaTrigger::get_boss_path);
  ClassDB::bind_method(D_METHOD("set_boss_path", "value"), &BossArenaTrigger::set_boss_path);
  ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "boss_path"), "set_boss_path", "get_boss_path");

  ClassDB::bind_method(D_METHOD("get_barrier_path"), &BossArenaTrigger::get_barrier_path);
  ClassDB::bind_method(D_METHOD("set_barrier_path", "value"), &BossArenaTrigger::set_barrier_path);
  ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "barrier_path"), "set_barrier_path", "get_barrier_path");

  ClassDB::bind_method(D_METHOD("get_ambient_path"), &BossArenaTrigger::get_ambient_path);
  ClassDB::bind_method(D_METHOD("set_ambient_path", "value"), &BossArenaTrigger::set_ambient_path);
  ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "ambient_path"), "set_ambient_path", "get_ambient_path");

  ClassDB::bind_method(D_METHOD("get_silence_duration"), &BossArenaTrigger::get_silence_duration);
  ClassDB::bind_method(D_METHOD("set_silence_duration", "value"), &BossArenaTrigger::set_silence_duration);
  ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "silence_duration"), "set_silence_duration", "get_silence_duration");
}

void BossArenaTrigger::_ready()
{
  player = Object::cast_to<PlayerController>(get_tree()->get_first_node_in_group("player"));
  if (player != nullptr)
    player_respawns = player->respawn_count();

  if (!boss_path.is_empty())
  {
    SilbonEnemy * found = Object::cast_to<SilbonEnemy>(get_node_or_null(boss_path));
    boss_id = found != nullptr ? found->get_instance_id() : 0;
  }
  if (!barrier_path.is_empty())
  {
    barrier = Object::cast_to<Node3D>(get_node_or_null(barrier_path));
    if (barrier != nullptr)
      barrier_shape = Object::cast_to<CollisionShape3D>(barrier->find_child("*", true, false));
  }
  if (!ambient_path.is_empty())
    ambient = Object::cast_to<AudioStreamPlayer>(get_node_or_null(ambient_path));

  set_barrier_closed(false);
  connect("body_entered", callable_mp(this, &BossArenaTrigger::on_body_entered));
}

void BossArenaTrigger::_exit_tree()
{
  set_silence(false);
}

SilbonEnemy * BossArenaTrigger::resolve_boss() const
{
  return boss_id != 0 ? Object::cast_to<SilbonEnemy>(ObjectDB::get_instance(boss_id)) : nullptr;
}

void BossArenaTrigger::_physics_process(double delta_time)
{
  if (player == nullptr)
    return;

  if (player_respawns != player->respawn_count())
  {
    reset_arena();
    return;
  }

  if (!engaged)
    return;

  SilbonEnemy * boss = resolve_boss();
  // Release the arena barrier once El Silbón falls.
  if (boss == nullptr || boss->is_down())
  {
    set_silence(false);
    set_barrier_closed(false);
    engaged = false;
    cleared = true;
    return;
  }

  if (!boss_started)
  {
    silence_timer -= static_cast<float>(delta_time);
    if (silence_timer <= 0.f)
    {
      set_silence(false);
      boss_started = true;
      boss->trigger_encounter();
    }
  }
}

void BossArenaTrigger::on_body_entered(Node3D * body)
{
  if (engaged || cleared || body != player || player == nullptr || player->is_dead())
    return;
  SilbonEnemy * boss = resolve_boss();
  if (boss == nullptr || boss->is_down())
    return;

  engaged = true;
  if (boss->is_triggered())
  {
    boss_started = true;
    silence_timer = 0.f;
    set_barrier_closed(true);
    return;
  }

  boss_started = false;
  silence_timer = MAX(silence_duration, 0.f);

  if (ambient != nullptr && ambient->is_playing())
    ambient->stop();

  set_barrier_closed(true);
  set_silence(silence_timer > 0.f);
}

void BossArenaTrigger::set_barrier_closed(bool closed)
{
  if (barrier != nullptr)
    barrier->set_visible(closed);
  if (barrier_shape != nullptr)
    barrier_shape->set_deferred("disabled", !closed);
}

void BossArenaTrigger::set_silence(bool active)
{
  if (muted_master == active)
    return;
  muted_master = active;
  AudioServer * audio = AudioServer::get_singleton();
  if (audio != nullptr && audio->get_bus_count() > 0)
    audio->set_bus_mute(0, active);
}

void BossArenaTrigger::reset_arena()
{
  player_respawns = player->respawn_count();
  set_silence(false);
  set_barrier_closed(false);
  engaged = false;
  boss_started = false;
  silence_timer = 0.f;

  // Re-fetch boss if still alive in the tree; if beaten, it freed itself.
  boss_id = 0;
  if (!boss_path.is_empty())
  {
    SilbonEnemy * found = Object::cast_to<SilbonEnemy>(get_node_or_null(boss_path));
    boss_id = found != nullptr ? found->get_instance_id() : 0;
  }
  SilbonEnemy * boss = resolve_boss();
  cleared = (boss == nullptr || boss->is_down());

  if (ambient != nullptr && !ambient->is_playing())
    ambient->play();
}
