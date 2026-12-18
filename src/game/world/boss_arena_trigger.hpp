#pragma once

#include <godot_cpp/classes/area3d.hpp>
#include <godot_cpp/classes/audio_stream_player.hpp>
#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/canvas_layer.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/color_rect.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/omni_light3d.hpp>
#include <godot_cpp/classes/panel_container.hpp>
#include <godot_cpp/classes/tween.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/vector3.hpp>

class PlayerController;
class SilbonEnemy;

// Crossing the threshold of El Llano's arena seals the entrance barrier, cuts all sound
// into dead silence (per docs/lore.md), and plays a 4-shot entrance cinematic for El Silbón
// (silence -> loud decoy whistle -> faint near whistle & silhouette reveal -> roar + boss music).
// Holding interact/pause skips the intro; subsequent retries skip straight to the brief silence beat.
class BossArenaTrigger : public godot::Area3D
{
  GDCLASS(BossArenaTrigger, godot::Area3D)

protected:
  static void _bind_methods();

public:
  void _ready() override;
  void _exit_tree() override;
  void _process(double delta) override;
  void _physics_process(double delta) override;
  void _unhandled_input(const godot::Ref<godot::InputEvent> & event) override;

  godot::NodePath get_boss_path() const { return boss_path; }
  void set_boss_path(const godot::NodePath & value) { boss_path = value; }

  godot::NodePath get_barrier_path() const { return barrier_path; }
  void set_barrier_path(const godot::NodePath & value) { barrier_path = value; }

  godot::NodePath get_ambient_path() const { return ambient_path; }
  void set_ambient_path(const godot::NodePath & value) { ambient_path = value; }

  float get_silence_duration() const { return silence_duration; }
  void set_silence_duration(float value) { silence_duration = value; }

private:
  enum class IntroStage { None, Silence, DecoyWhistle, Reveal, Roar, Handoff };

  void on_body_entered(godot::Node3D * body);
  SilbonEnemy * resolve_boss() const;
  void set_barrier_closed(bool closed);
  void set_silence(bool active);
  void reset_arena();

  void begin_intro_cinematic(SilbonEnemy * boss);
  void build_intro_overlay();
  void set_caption(const godot::String & text);
  void show_title_card(bool visible);
  void play_whistle_sample(float volume_db, float pitch_scale);
  void update_intro_cinematic(float delta);
  void finish_intro_cinematic(bool skipped);
  void cleanup_intro_nodes();
  void draw_skip_ring();
  godot::Vector3 clamp_in_front_of_barrier(const godot::Vector3 & eye, const godot::Vector3 & to_boss, float clearance = 0.78f) const;

  godot::NodePath boss_path;
  godot::NodePath barrier_path;
  godot::NodePath ambient_path;
  float silence_duration = 1.6f;

  PlayerController * player = nullptr;
  uint64_t boss_id = 0;
  godot::Node3D * barrier = nullptr;
  godot::CollisionShape3D * barrier_shape = nullptr;
  godot::AudioStreamPlayer * ambient = nullptr;

  bool engaged = false;
  bool boss_started = false;
  bool cleared = false;
  bool muted_master = false;
  bool intro_seen = false;
  float silence_timer = 0.f;
  int player_respawns = 0;

  // Entrance cinematic runtime state.
  IntroStage intro_stage = IntroStage::None;
  float intro_clock = 0.f;
  float stage_clock = 0.f;
  float skip_hold = 0.f;
  float skip_hint_timer = 0.f;
  float shake_amount = 0.f;
  bool silence_step_fired = false;
  bool decoy_rattle_fired = false;
  bool title_shown = false;
  bool roar_kneel_fired = false;
  bool roar_fired = false;
  bool music_started = false;
  bool bars_retracting = false;

  godot::Camera3D * cine_camera = nullptr;
  godot::OmniLight3D * reveal_light = nullptr;
  godot::AudioStreamPlayer * whistle_player = nullptr;
  godot::CanvasLayer * cine_layer = nullptr;
  godot::ColorRect * top_bar = nullptr;
  godot::ColorRect * bottom_bar = nullptr;
  godot::PanelContainer * caption_pill = nullptr;
  godot::Label * caption_label = nullptr;
  godot::Ref<godot::Tween> caption_tween;
  godot::Control * title_card = nullptr;
  godot::Control * skip_root = nullptr;
  godot::Control * skip_ring = nullptr;

  godot::Vector3 intro_player_pos;
  godot::Vector3 intro_boss_pos;
  godot::Vector3 cam_eye;
  godot::Vector3 cam_target;
  float cam_fov = 65.f;
  godot::Vector3 handoff_start_eye;
  godot::Vector3 handoff_start_target;
  float handoff_start_fov = 52.f;
};
