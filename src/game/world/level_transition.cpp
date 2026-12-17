#include "level_transition.hpp"
#include <game/player/player_controller.hpp>
#include <game/ui/tutorial_overlay.hpp>
#include <game/ui/ui_sounds.hpp>

#include <godot_cpp/classes/canvas_layer.hpp>
#include <godot_cpp/classes/color_rect.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/property_tweener.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/tween.hpp>
#include <godot_cpp/core/class_db.hpp>

using namespace godot;

namespace
{
constexpr float FADE_TIME = 0.55f;
}

void LevelTransition::_bind_methods()
{
  ClassDB::bind_method(D_METHOD("get_target_scene"), &LevelTransition::get_target_scene);
  ClassDB::bind_method(D_METHOD("set_target_scene", "value"), &LevelTransition::set_target_scene);
  ADD_PROPERTY(PropertyInfo(Variant::STRING, "target_scene", PROPERTY_HINT_FILE, "*.tscn"), "set_target_scene", "get_target_scene");

  ClassDB::bind_method(D_METHOD("get_prompt_text"), &LevelTransition::get_prompt_text);
  ClassDB::bind_method(D_METHOD("set_prompt_text", "value"), &LevelTransition::set_prompt_text);
  ADD_PROPERTY(PropertyInfo(Variant::STRING, "prompt_text"), "set_prompt_text", "get_prompt_text");
}

void LevelTransition::_ready()
{
  connect("body_entered", callable_mp(this, &LevelTransition::on_body_entered));
  connect("body_exited", callable_mp(this, &LevelTransition::on_body_exited));
}

void LevelTransition::trigger(PlayerController & player)
{
  if (triggering || target_scene.is_empty())
    return;
  triggering = true;

  player.set_nearby_transition(nullptr);
  player.remember(TutorialOverlay::BIT_TUTORIAL_DONE);
  player.save_progress();
  Engine::get_singleton()->set_time_scale(1.0);
  UiSounds::play(this, "Accept");

  CanvasLayer * overlay = memnew(CanvasLayer);
  overlay->set_layer(90);
  add_child(overlay);

  ColorRect * fade = memnew(ColorRect);
  fade->set_anchors_preset(Control::PRESET_FULL_RECT);
  fade->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  fade->set_color(Color(0.f, 0.f, 0.f, 0.f));
  overlay->add_child(fade);

  Ref<Tween> tween = create_tween();
  tween->tween_property(fade, NodePath("color:a"), 1.f, FADE_TIME);
  tween->tween_callback(callable_mp(this, &LevelTransition::finish_transition));
}

void LevelTransition::finish_transition()
{
  get_tree()->call_deferred("change_scene_to_file", target_scene);
}

void LevelTransition::on_body_entered(Node3D * body)
{
  PlayerController * player = Object::cast_to<PlayerController>(body);
  if (player != nullptr && !triggering)
    player->set_nearby_transition(this);
}

void LevelTransition::on_body_exited(Node3D * body)
{
  PlayerController * player = Object::cast_to<PlayerController>(body);
  if (player != nullptr)
    player->set_nearby_transition(nullptr);
}
