#pragma once

#include <godot_cpp/classes/area3d.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/variant/string.hpp>

class PlayerController;

// Interactive level exit: saves the player's current progress, fades to black,
// and transitions cleanly to target_scene.
class LevelTransition : public godot::Area3D
{
  GDCLASS(LevelTransition, godot::Area3D)

protected:
  static void _bind_methods();

public:
  void _ready() override;

  godot::String get_target_scene() const { return target_scene; }
  void set_target_scene(const godot::String & value) { target_scene = value; }
  godot::String get_prompt_text() const { return prompt_text; }
  void set_prompt_text(const godot::String & value) { prompt_text = value; }

  void trigger(PlayerController & player);

private:
  void on_body_entered(godot::Node3D * body);
  void on_body_exited(godot::Node3D * body);
  void finish_transition();

  godot::String target_scene = "res://scenes/levels/llano.tscn";
  godot::String prompt_text = godot::String::utf8("E  Avanzar hacia El Llano");
  bool triggering = false;
};
