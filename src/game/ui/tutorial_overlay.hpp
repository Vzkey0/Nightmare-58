#pragma once

#include <godot_cpp/classes/color_rect.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/texture_rect.hpp>
#include <godot_cpp/classes/tween.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/variant/string.hpp>

class FacetPlate;
class KeyButton;
class PlayerController;

// Step-by-step interactive tutorial, contextual first-time tips, and an always-available
// quick-controls card. Built strictly with the game's existing FacetPlate, KeyButton,
// UiPalette, UiSounds, and street_theme.tres.
class TutorialOverlay : public godot::Control
{
  GDCLASS(TutorialOverlay, godot::Control)

protected:
  static void _bind_methods() {}

public:
  // Reserved PlayerProgress pickup bits (below MAX_PICKUPS = 256, clear of scene pickups/NPCs).
  static constexpr int BIT_TUTORIAL_DONE = 220;
  static constexpr int BIT_TIP_HEAL = 221;
  static constexpr int BIT_TIP_CHAPEL = 222;
  static constexpr int BIT_TIP_MERCHANT = 223;
  static constexpr int BIT_TIP_THROW = 224;
  static constexpr int BIT_TIP_RAGE = 225;
  static constexpr int BIT_TIP_DEATH_MARK = 226;
  static constexpr int BIT_TIP_GREASE = 228;

  void _ready() override;
  void _unhandled_input(const godot::Ref<godot::InputEvent> & event) override;

  void bind(PlayerController * value, bool allow_core_tutorial);
  void tick(float delta, bool hud_busy, bool player_dead);

  // Events reported by PlayerController as the player performs actions.
  void notify_move(float delta);
  void notify_look(float radians);
  void notify_dodge();
  void notify_sprint(float delta);
  void notify_jump();
  void notify_light_attack();
  void notify_heavy_attack();
  void notify_lock_on();
  void notify_next_item();
  void notify_inventory_opened();
  void notify_interact();
  void notify_used_coffee();
  void notify_used_grease();
  void notify_chapel_opened();
  void notify_merchant_opened();
  void notify_thrown_machete();
  void notify_rage_activated();
  void notify_recovered_lochas();

  // Contextual state checked each tick so tips fire at the exact right moment.
  void check_context(float health_ratio, int coffee_count, bool near_chapel, bool near_merchant, bool has_throw, bool has_rage, bool has_death_mark, bool has_grease);

  bool is_core_active() const { return mode == Mode::CoreStep; }

private:
  enum class Mode { Hidden, CoreStep, Tip, QuickRef };
  enum class TipKind { None, Heal, Chapel, Merchant, Throw, Rage, DeathMark, Grease };

  static constexpr int CORE_STEPS = 3;
  static constexpr int MAX_TASKS = 3;

  void build_ui();
  void show_core_step(int index, bool reset_tasks = true);
  bool show_tip(TipKind kind);
  void show_quick_ref();
  void hide_card(bool silent);
  void complete_task(int task_index);
  void finish_core_step();
  void advance_core_step();
  void finish_tip(bool play_sound);
  void animate_card_in();
  void resize_card();
  void refresh_mini_pill(bool visible_allowed);
  void refresh_pips();
  void clear_quick_rows();
  void add_quick_row(const godot::String & left_text, const godot::String & right_text);
  void set_task_button(int index, const godot::String & pending_text, bool done);
  bool all_tasks_done() const;

  PlayerController * player = nullptr;
  Mode mode = Mode::Hidden;
  TipKind active_tip = TipKind::None;
  bool tutorial_enabled = true;
  bool user_minimized = false;
  bool core_allowed = true;

  int step = 0;
  bool task_done[MAX_TASKS] = {false, false, false};
  int task_count = 0;
  godot::String task_action[MAX_TASKS];

  float step_open_age = 0.f;
  float tip_timer = 0.f;
  bool tip_completed = false;

  // UI nodes (all built from existing game components)
  godot::Control * root_box = nullptr;
  godot::Control * card = nullptr;
  FacetPlate * card_plate = nullptr;
  FacetPlate * header_plate = nullptr;
  godot::TextureRect * candle_icon = nullptr;
  godot::Label * title_label = nullptr;
  godot::Label * body_label = nullptr;
  godot::VBoxContainer * task_box = nullptr;
  KeyButton * task_buttons[MAX_TASKS] = {nullptr, nullptr, nullptr};
  godot::VBoxContainer * quick_box = nullptr;
  godot::Label * legend_label = nullptr;
  FacetPlate * done_banner = nullptr;
  godot::Label * done_label = nullptr;
  godot::Control * pips_row = nullptr;
  godot::ColorRect * pips[CORE_STEPS] = {};
  KeyButton * enter_button = nullptr;
  KeyButton * hide_button = nullptr;
  KeyButton * mini_pill = nullptr;
  godot::Ref<godot::Tween> card_tween;
};
