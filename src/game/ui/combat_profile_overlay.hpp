#pragma once

#include <godot_cpp/classes/color_rect.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/variant/string.hpp>

#include <core/ai/combat_profile.hpp>

class FacetPlate;
class PlayerController;
class SilbonEnemy;

// Live presentation & telemetry inspector toggled with F9 (and F10 to reload live JSON edits).
// Strictly non-blocking (MOUSE_FILTER_IGNORE) so it can stay open during combat while showing
// real-time player stats, detected weakness, and El Silbón's DeSiGNAR FixedHeap attack weights.
class CombatProfileOverlay : public godot::Control
{
  GDCLASS(CombatProfileOverlay, godot::Control)

protected:
  static void _bind_methods() {}

public:
  void _ready() override;
  void _process(double delta) override;
  void _unhandled_input(const godot::Ref<godot::InputEvent> & event) override;

  void bind(PlayerController * value);
  bool is_open() const { return open; }
  void set_open(bool value);

private:
  void build_ui();
  void layout_panel();
  void refresh_view();
  SilbonEnemy * find_silbon() const;

  PlayerController * player = nullptr;
  bool open = false;
  float refresh_clock = 0.f;

  godot::Control * card = nullptr;
  FacetPlate * card_plate = nullptr;
  godot::Label * style_label = nullptr;
  godot::Label * weakness_label = nullptr;
  godot::Label * stats_left = nullptr;
  godot::Label * stats_right = nullptr;
  godot::Label * boss_header = nullptr;
  godot::Label * attack_names[CombatProfile::SILBON_ATTACK_COUNT] = {};
  godot::ColorRect * attack_bars[CombatProfile::SILBON_ATTACK_COUNT] = {};
  godot::Label * attack_values[CombatProfile::SILBON_ATTACK_COUNT] = {};
  godot::Label * path_label = nullptr;
  godot::Label * footer_label = nullptr;
};
