#pragma once

#include <godot_cpp/classes/audio_stream.hpp>
#include <godot_cpp/classes/audio_stream_player.hpp>
#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/canvas_layer.hpp>
#include <godot_cpp/classes/color_rect.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/directional_light3d.hpp>
#include <godot_cpp/classes/environment.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/omni_light3d.hpp>
#include <godot_cpp/classes/procedural_sky_material.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/classes/world_environment.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/string.hpp>

class PlayerController;
class SilbonEnemy;
class KeyButton;

// Orchestrates the Chapter 1 victory sequence when El Silbón falls in El Llano:
// lifts the oppressive fog toward a warm amber dawn, fades in distant Venezuelan
// cuatro/gaita music, frames a short camera & protagonist monologue faithful to
// docs/lore.md, reveals the mother's clue ahead, and presents a clean prototype closure.
class SilbonVictorySequence : public godot::Node3D
{
  GDCLASS(SilbonVictorySequence, godot::Node3D)

protected:
  static void _bind_methods();

public:
  void _ready() override;
  void _process(double delta) override;
  void _unhandled_input(const godot::Ref<godot::InputEvent> & event) override;

  godot::NodePath get_boss_path() const { return boss_path; }
  void set_boss_path(const godot::NodePath & value) { boss_path = value; }

  godot::NodePath get_environment_path() const { return environment_path; }
  void set_environment_path(const godot::NodePath & value) { environment_path = value; }

  godot::NodePath get_moon_light_path() const { return moon_light_path; }
  void set_moon_light_path(const godot::NodePath & value) { moon_light_path = value; }

  godot::NodePath get_rim_light_path() const { return rim_light_path; }
  void set_rim_light_path(const godot::NodePath & value) { rim_light_path = value; }

  godot::NodePath get_clue_path() const { return clue_path; }
  void set_clue_path(const godot::NodePath & value) { clue_path = value; }

  godot::String get_music_path() const { return music_path; }
  void set_music_path(const godot::String & value) { music_path = value; }

  bool is_playing() const { return stage != Stage::Idle && stage != Stage::Finished; }
  bool is_closure_open() const { return stage == Stage::Closure; }
  void choose_continue();
  void choose_title();

private:
  enum class Stage { Idle, DeathBeat, Monologue, Closure, Leaving, Finished };

  void on_boss_defeated();
  void prepare_environment();
  void apply_warm_atmosphere(bool instant);
  void start_distant_music(bool instant);
  void reveal_mother_clue(bool instant);
  void set_clue_active(bool active);
  void show_victory_banner(int reward);
  void begin_monologue();
  void on_monologue_line(int line_index);
  void show_closure_panel();
  void build_closure_ui();
  void place_closure_stage();
  void select_closure_row(int next);
  void update_closure_hints();
  void accept_closure();
  void go_to_title();
  void update_camera_targets(float delta);

  godot::NodePath boss_path;
  godot::NodePath environment_path;
  godot::NodePath moon_light_path;
  godot::NodePath rim_light_path;
  godot::NodePath clue_path;
  godot::String music_path = "res://audio/llano/distant_gaita.ogg";

  PlayerController * player = nullptr;
  godot::WorldEnvironment * world_env = nullptr;
  godot::Ref<godot::Environment> env;
  godot::Ref<godot::ProceduralSkyMaterial> sky_mat;
  godot::DirectionalLight3D * moon_light = nullptr;
  godot::DirectionalLight3D * rim_light = nullptr;
  godot::Node3D * clue_node = nullptr;
  godot::OmniLight3D * clue_light = nullptr;

  godot::AudioStreamPlayer * music_player = nullptr;
  godot::Camera3D * cine_camera = nullptr;
  godot::CanvasLayer * ui_layer = nullptr;
  godot::ColorRect * top_bar = nullptr;
  godot::ColorRect * bottom_bar = nullptr;
  godot::Control * banner_root = nullptr;
  godot::Control * closure_shade = nullptr;
  godot::Control * closure_sheet = nullptr;
  godot::VBoxContainer * closure_rows = nullptr;
  godot::Label * closure_summary = nullptr;
  KeyButton * closure_hint_accept = nullptr;
  KeyButton * closure_hint_back = nullptr;
  godot::ColorRect * fade_rect = nullptr;

  Stage stage = Stage::Idle;
  int closure_cursor = 0;
  int reward_earned = 600;
  float stage_timer = 0.f;
  float vista_clock = 0.f;
  bool look_at_clue = false;
  float closure_slide_left = 0.f;
  godot::Vector2 sheet_rest;

  godot::Vector3 boss_pos;
  godot::Vector3 player_pos;
  godot::Vector3 clue_pos;
  godot::Vector3 cam_eye;
  godot::Vector3 cam_target;
  godot::Vector3 desired_eye;
  godot::Vector3 desired_target;
};
