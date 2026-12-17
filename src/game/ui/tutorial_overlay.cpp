#include "tutorial_overlay.hpp"
#include "facet_plate.hpp"
#include "game_settings.hpp"
#include "key_button.hpp"
#include "ui_palette.hpp"
#include "ui_sounds.hpp"

#include <game/player/player_controller.hpp>

#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/property_tweener.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/theme.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/core/math.hpp>

using namespace godot;

namespace
{
constexpr float HUD_BASE_HEIGHT = 1080.f;
constexpr float CARD_WIDTH = 500.f;
constexpr float QUICK_WIDTH = 650.f;
constexpr float MARGIN_X = 30.f;
constexpr float HEADER_INSET_X = 22.f;
constexpr float HEADER_H = 50.f;
constexpr float TASK_H = 46.f;
constexpr float TASK_GAP = 8.f;
constexpr float QUICK_ROW_H = 42.f;
constexpr float QUICK_ROW_GAP = 7.f;
constexpr float FOOTER_BTN_H = 44.f;

constexpr float STEP_ADVANCE_GUARD = 0.25f;
constexpr float TIP_AUTO_HIDE = 10.f;
constexpr float TIP_DONE_HOLD = 1.0f;

const Color DONE_TINT(0.76f, 0.98f, 0.78f, 0.92f);
const Color MINI_PILL_COLOR(1.f, 1.f, 1.f, 0.76f);

String text(const char * utf8)
{
  return String::utf8(utf8);
}

struct StepSpec
{
  const char * title;
  const char * body;
  int task_count;
  const char * task_key[3];
  const char * task_label[3];
};

const StepSpec STEPS[3] = {
  {
    "1/3  ·  COMBATE BÁSICO",
    "Muévete con WASD. Pelea con el ratón y esquiva para evitar golpes.",
    3,
    {"Clic izq.", "Clic der.", "Shift"},
    {"Golpe rápido", "Golpe fuerte", "Esquivar o correr"}
  },
  {
    "2/3  ·  VIDA, FIJAR Y BOLSO",
    "Verde es vida, azul es energía. Fija enemigos y toma café al herirte.",
    3,
    {"Q", "R", "I"},
    {"Fijar o soltar enemigo", "Tomar café (curarte)", "Abrir tu bolso"}
  },
  {
    "3/3  ·  CAPILLAS Y AVENIDA",
    "Acércate a personas, puertas o Capillas y pulsa E para interactuar.",
    2,
    {"E", "H", ""},
    {"Hablar o usar Capilla", "Ver todos los controles", ""}
  }
};
}

void TutorialOverlay::_ready()
{
  set_anchors_and_offsets_preset(PRESET_FULL_RECT);
  set_mouse_filter(MOUSE_FILTER_IGNORE);
  build_ui();
}

void TutorialOverlay::build_ui()
{
  const Ref<Theme> street_theme = ResourceLoader::get_singleton()->load("res://ui/street_theme.tres");
  if (street_theme.is_valid())
    set_theme(street_theme);

  root_box = memnew(Control);
  root_box->set_position(Vector2(26.f, 22.f));
  root_box->set_mouse_filter(MOUSE_FILTER_IGNORE);
  add_child(root_box);

  // Small unobtrusive reminder pill shown when the full card is collapsed.
  mini_pill = memnew(KeyButton);
  if (street_theme.is_valid())
    mini_pill->set_theme(street_theme);
  mini_pill->set_position(Vector2(0.f, 0.f));
  mini_pill->set_size(Vector2(220.f, 42.f));
  mini_pill->set_align(0);
  mini_pill->set_mouse_filter(MOUSE_FILTER_IGNORE);
  mini_pill->set_modulate(MINI_PILL_COLOR);
  mini_pill->set_text(text("H  Controles"));
  mini_pill->set_visible(false);
  root_box->add_child(mini_pill);

  // Main card built on the game's plaster sheet.
  card = memnew(Control);
  card->set_position(Vector2(0.f, 0.f));
  card->set_size(Vector2(CARD_WIDTH, 300.f));
  card->set_mouse_filter(MOUSE_FILTER_IGNORE);
  card->set_visible(false);
  root_box->add_child(card);

  card_plate = memnew(FacetPlate);
  card_plate->set_anchors_and_offsets_preset(PRESET_FULL_RECT);
  card_plate->set_mouse_filter(MOUSE_FILTER_IGNORE);
  card_plate->set_style(FacetPlate::STYLE_SHEET);
  card_plate->set_seed(23);
  card->add_child(card_plate);

  // Street-sign header bar.
  header_plate = memnew(FacetPlate);
  header_plate->set_position(Vector2(HEADER_INSET_X, 16.f));
  header_plate->set_size(Vector2(CARD_WIDTH - HEADER_INSET_X * 2.f, HEADER_H));
  header_plate->set_mouse_filter(MOUSE_FILTER_IGNORE);
  header_plate->set_style(FacetPlate::STYLE_HEADER);
  header_plate->set_seed(7);
  card->add_child(header_plate);

  candle_icon = memnew(TextureRect);
  candle_icon->set_texture(Facet::texture("candle"));
  candle_icon->set_expand_mode(TextureRect::EXPAND_IGNORE_SIZE);
  candle_icon->set_texture_filter(TEXTURE_FILTER_LINEAR);
  candle_icon->set_position(Vector2(10.f, 4.f));
  candle_icon->set_size(Vector2(40.f, 40.f));
  candle_icon->set_mouse_filter(MOUSE_FILTER_IGNORE);
  header_plate->add_child(candle_icon);
  Facet::flicker(*candle_icon);

  title_label = memnew(Label);
  title_label->set_theme_type_variation("TitleLabel");
  title_label->add_theme_font_size_override("font_size", 24);
  title_label->set_position(Vector2(54.f, 0.f));
  title_label->set_size(Vector2(CARD_WIDTH - HEADER_INSET_X * 2.f - 68.f, HEADER_H));
  title_label->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
  title_label->set_mouse_filter(MOUSE_FILTER_IGNORE);
  header_plate->add_child(title_label);

  // Plain-language explanation.
  body_label = memnew(Label);
  body_label->set_position(Vector2(MARGIN_X, 76.f));
  body_label->set_size(Vector2(CARD_WIDTH - MARGIN_X * 2.f, 64.f));
  body_label->add_theme_font_size_override("font_size", 21);
  body_label->add_theme_color_override("font_color", UiPalette::INK);
  body_label->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
  body_label->set_mouse_filter(MOUSE_FILTER_IGNORE);
  card->add_child(body_label);

  // Interactive checklist of KeyButtons for CoreStep and Tip modes.
  task_box = memnew(VBoxContainer);
  task_box->set_position(Vector2(MARGIN_X, 146.f));
  task_box->set_size(Vector2(CARD_WIDTH - MARGIN_X * 2.f, TASK_H * 2.f + TASK_GAP));
  task_box->add_theme_constant_override("separation", static_cast<int>(TASK_GAP));
  task_box->set_mouse_filter(MOUSE_FILTER_IGNORE);
  card->add_child(task_box);

  for (int i = 0; i < MAX_TASKS; ++i)
  {
    task_buttons[i] = memnew(KeyButton);
    if (street_theme.is_valid())
      task_buttons[i]->set_theme(street_theme);
    task_buttons[i]->set_custom_minimum_size(Vector2(0.f, TASK_H));
    task_buttons[i]->set_h_size_flags(SIZE_EXPAND_FILL);
    task_buttons[i]->set_align(0);
    task_buttons[i]->set_mouse_filter(MOUSE_FILTER_IGNORE);
    task_box->add_child(task_buttons[i]);
  }

  // Quick-reference 2-column list (only shown in QuickRef mode).
  quick_box = memnew(VBoxContainer);
  quick_box->set_position(Vector2(MARGIN_X, 78.f));
  quick_box->set_size(Vector2(QUICK_WIDTH - MARGIN_X * 2.f, 340.f));
  quick_box->add_theme_constant_override("separation", static_cast<int>(QUICK_ROW_GAP));
  quick_box->set_mouse_filter(MOUSE_FILTER_IGNORE);
  quick_box->set_visible(false);
  card->add_child(quick_box);

  legend_label = memnew(Label);
  legend_label->set_position(Vector2(MARGIN_X, 390.f));
  legend_label->set_size(Vector2(QUICK_WIDTH - MARGIN_X * 2.f, 54.f));
  legend_label->add_theme_font_size_override("font_size", 18);
  legend_label->add_theme_color_override("font_color", UiPalette::INK);
  legend_label->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
  legend_label->set_mouse_filter(MOUSE_FILTER_IGNORE);
  legend_label->set_visible(false);
  card->add_child(legend_label);

  // Celebration strip using the Venezuelan jacket palette (STYLE_SELECTED).
  done_banner = memnew(FacetPlate);
  done_banner->set_position(Vector2(MARGIN_X, 146.f));
  done_banner->set_size(Vector2(CARD_WIDTH - MARGIN_X * 2.f, 46.f));
  done_banner->set_style(FacetPlate::STYLE_SELECTED);
  done_banner->set_seed(11);
  done_banner->set_mouse_filter(MOUSE_FILTER_IGNORE);
  done_banner->set_visible(false);
  card->add_child(done_banner);

  done_label = memnew(Label);
  done_label->set_anchors_and_offsets_preset(PRESET_FULL_RECT);
  done_label->set_theme_type_variation("SignLabel");
  done_label->add_theme_font_size_override("font_size", 22);
  done_label->add_theme_color_override("font_color", UiPalette::ON_PAINT);
  done_label->add_theme_color_override("font_outline_color", UiPalette::INK);
  done_label->add_theme_color_override("font_shadow_color", Color(0.08f, 0.04f, 0.03f, 0.85f));
  done_label->add_theme_constant_override("outline_size", 5);
  done_label->add_theme_constant_override("shadow_offset_x", 2);
  done_label->add_theme_constant_override("shadow_offset_y", 2);
  done_label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
  done_label->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
  done_label->set_mouse_filter(MOUSE_FILTER_IGNORE);
  done_banner->add_child(done_label);

  // Step progress pips (crisp ink-framed bars matching the street palette).
  pips_row = memnew(Control);
  pips_row->set_position(Vector2(MARGIN_X, 250.f));
  pips_row->set_size(Vector2(174.f, 12.f));
  pips_row->set_mouse_filter(MOUSE_FILTER_IGNORE);
  card->add_child(pips_row);

  for (int i = 0; i < CORE_STEPS; ++i)
  {
    ColorRect * frame = memnew(ColorRect);
    frame->set_position(Vector2(i * 28.f, 0.f));
    frame->set_size(Vector2(22.f, 10.f));
    frame->set_color(UiPalette::INK);
    frame->set_mouse_filter(MOUSE_FILTER_IGNORE);
    pips_row->add_child(frame);

    pips[i] = memnew(ColorRect);
    pips[i]->set_position(Vector2(2.f, 2.f));
    pips[i]->set_size(Vector2(18.f, 6.f));
    pips[i]->set_mouse_filter(MOUSE_FILTER_IGNORE);
    frame->add_child(pips[i]);
  }

  // Real KeyButton plaques for Enter (advance/finish) and H (hide/controls).
  enter_button = memnew(KeyButton);
  if (street_theme.is_valid())
    enter_button->set_theme(street_theme);
  enter_button->set_position(Vector2(MARGIN_X, 260.f));
  enter_button->set_size(Vector2(230.f, FOOTER_BTN_H));
  enter_button->set_align(0);
  enter_button->set_mouse_filter(MOUSE_FILTER_IGNORE);
  card->add_child(enter_button);

  hide_button = memnew(KeyButton);
  if (street_theme.is_valid())
    hide_button->set_theme(street_theme);
  hide_button->set_position(Vector2(CARD_WIDTH - MARGIN_X - 230.f, 260.f));
  hide_button->set_size(Vector2(230.f, FOOTER_BTN_H));
  hide_button->set_align(2);
  hide_button->set_mouse_filter(MOUSE_FILTER_IGNORE);
  card->add_child(hide_button);
}

void TutorialOverlay::bind(PlayerController * value, bool allow_core_tutorial)
{
  player = value;
  core_allowed = allow_core_tutorial;
  tutorial_enabled = GameSettings::show_tutorial();
  user_minimized = false;
  mode = Mode::Hidden;
  active_tip = TipKind::None;
  step = 0;
  for (int i = 0; i < MAX_TASKS; ++i)
    task_done[i] = false;
  task_count = 0;
  step_open_age = 0.f;
  tip_timer = 0.f;
  tip_completed = false;

  if (player == nullptr)
    return;

  if (tutorial_enabled && core_allowed && !player->progress().pickup_taken(BIT_TUTORIAL_DONE))
    show_core_step(0, true);
}

void TutorialOverlay::tick(float delta, bool hud_busy, bool player_dead)
{
  if (root_box == nullptr)
    return;

  const float scale = get_viewport()->get_visible_rect().size.y / HUD_BASE_HEIGHT;
  root_box->set_scale(Vector2(scale, scale));

  // React immediately if the player toggled "Guía de ayuda" inside Options.
  const bool setting_on = GameSettings::show_tutorial();
  if (setting_on != tutorial_enabled)
  {
    tutorial_enabled = setting_on;
    if (!tutorial_enabled)
    {
      if (mode != Mode::QuickRef)
        hide_card(true);
    }
    else if (mode == Mode::Hidden && core_allowed && player != nullptr && !player->progress().pickup_taken(BIT_TUTORIAL_DONE))
    {
      user_minimized = false;
      show_core_step(step, false);
    }
  }

  const bool visible_allowed = !hud_busy && !player_dead;
  set_visible(visible_allowed);
  if (!visible_allowed)
    return;

  // Advance timers only while actively playing (not paused or in dialogue).
  if (mode == Mode::CoreStep)
    step_open_age += delta;
  else if (mode == Mode::Tip && tip_timer > 0.f)
  {
    tip_timer -= delta;
    if (tip_timer <= 0.f)
      hide_card(true);
  }

  refresh_mini_pill(visible_allowed);
}

void TutorialOverlay::_unhandled_input(const Ref<InputEvent> & event)
{
  if (!is_visible() || player == nullptr || player->is_dead() || player->is_cutscene_active())
    return;
  if (!event->is_pressed() || event->is_echo())
    return;

  const InputEventKey * key_event = Object::cast_to<InputEventKey>(*event);
  if (key_event == nullptr)
    return;

  const Key key = key_event->get_physical_keycode();
  if (key == KEY_H)
  {
    get_viewport()->set_input_as_handled();
    if (hide_button != nullptr && hide_button->is_visible())
      hide_button->press();
    if (mode == Mode::QuickRef)
    {
      UiSounds::play(this, "Close");
      if (tutorial_enabled && core_allowed && !user_minimized && !player->progress().pickup_taken(BIT_TUTORIAL_DONE))
        show_core_step(step, false);
      else
        hide_card(true);
    }
    else if (mode == Mode::CoreStep)
    {
      // Step 3/3 asks the player to press H to view the full controls reference.
      if (step == 2 && !task_done[1])
      {
        task_done[1] = true;
        UiSounds::play(this, "Open");
        show_quick_ref();
      }
      else if (step + 1 >= CORE_STEPS && all_tasks_done())
      {
        UiSounds::play(this, "Accept");
        advance_core_step();
      }
      else
      {
        user_minimized = true;
        hide_card(false);
      }
    }
    else if (mode == Mode::Tip)
    {
      hide_card(false);
    }
    else
    {
      // Collapsed: if core tutorial is unfinished and user minimized it, reopen tutorial; otherwise open QuickRef.
      if (tutorial_enabled && core_allowed && user_minimized && !player->progress().pickup_taken(BIT_TUTORIAL_DONE))
      {
        user_minimized = false;
        UiSounds::play(this, "Open");
        show_core_step(step, false);
      }
      else
      {
        UiSounds::play(this, "Open");
        show_quick_ref();
      }
    }
    return;
  }

  // Player explicitly advances each tutorial card with Enter only (never Tab, never auto-skips).
  if ((key == KEY_ENTER || key == KEY_KP_ENTER) && mode == Mode::CoreStep && step_open_age >= STEP_ADVANCE_GUARD)
  {
    get_viewport()->set_input_as_handled();
    if (enter_button != nullptr && enter_button->is_visible())
      enter_button->press();
    UiSounds::play(this, "Accept");
    advance_core_step();
  }
}

void TutorialOverlay::set_task_button(int index, const String & pending_text, bool done)
{
  if (index < 0 || index >= MAX_TASKS)
    return;
  KeyButton * button = task_buttons[index];
  button->set_visible(true);
  if (done)
  {
    button->set_text(vformat("OK  %s", task_action[index]));
    button->set_modulate(DONE_TINT);
  }
  else
  {
    button->set_text(pending_text);
    button->set_modulate(Color(1.f, 1.f, 1.f, 1.f));
  }
}

bool TutorialOverlay::all_tasks_done() const
{
  if (task_count <= 0)
    return false;
  for (int i = 0; i < task_count; ++i)
    if (!task_done[i])
      return false;
  return true;
}

void TutorialOverlay::show_core_step(int index, bool reset_tasks)
{
  if (index < 0 || index >= CORE_STEPS)
    return;
  const bool changing_step = (index != step);
  mode = Mode::CoreStep;
  active_tip = TipKind::None;
  step = index;
  step_open_age = 0.f;

  const StepSpec & spec = STEPS[index];
  task_count = spec.task_count;
  title_label->set_text(text(spec.title));
  body_label->set_text(text(spec.body));
  body_label->set_visible(true);
  task_box->set_visible(true);
  quick_box->set_visible(false);
  legend_label->set_visible(false);
  pips_row->set_visible(true);

  const bool clear_tasks = reset_tasks || changing_step;
  for (int i = 0; i < MAX_TASKS; ++i)
  {
    if (clear_tasks)
      task_done[i] = false;
    if (i < task_count)
    {
      task_action[i] = text(spec.task_label[i]);
      set_task_button(i, vformat("%s  %s", text(spec.task_key[i]), task_action[i]), task_done[i]);
    }
    else
    {
      task_done[i] = false;
      task_action[i] = String();
      task_buttons[i]->set_visible(false);
    }
  }

  const bool last = (index + 1 >= CORE_STEPS);
  const bool completed = all_tasks_done();
  done_banner->set_visible(completed);
  if (completed)
    done_label->set_text(last ? text("¡LISTO! PULSA ENTER PARA CERRAR") : text("¡BIEN! PULSA ENTER PARA SEGUIR"));

  enter_button->set_visible(true);
  enter_button->set_text(last ? text("Enter  Terminar") : text("Enter  Siguiente"));
  hide_button->set_visible(true);
  if (last && !task_done[1])
    hide_button->set_text(text("H  Controles"));
  else
    hide_button->set_text(text("H  Ocultar"));

  refresh_pips();
  resize_card();
  card->set_visible(true);
  mini_pill->set_visible(false);
  animate_card_in();
}

bool TutorialOverlay::show_tip(TipKind kind)
{
  if (!tutorial_enabled || mode == Mode::QuickRef || mode == Mode::CoreStep)
    return false;

  int bit = -1;
  const char * title = "";
  const char * body = "";
  const char * key = "";
  const char * action = "";
  const char * key2 = "";
  const char * action2 = "";

  switch (kind)
  {
    case TipKind::Heal:
      bit = BIT_TIP_HEAL;
      title = "CONSEJO  ·  ¡CÚRATE!";
      body = "Te quitaron vida (barra verde). Toma un café para recuperar fuerzas.";
      key = "R";
      action = "Tomar café";
      break;
    case TipKind::Chapel:
      bit = BIT_TIP_CHAPEL;
      title = "CAPILLA  ·  LUGAR SEGURO";
      body = "Aquí guardas, te curas y subes nivel. Ojo: descansar pasa 1 día y suben los precios.";
      key = "E";
      action = "Usar la Capilla";
      break;
    case TipKind::Merchant:
      bit = BIT_TIP_MERCHANT;
      title = "EL BACHAQUERO";
      body = "Compra objetos, vende tesoros o aprende técnicas de machete con tus lochas.";
      key = "E";
      action = "Hablar con el Bachaquero";
      break;
    case TipKind::Throw:
      bit = BIT_TIP_THROW;
      title = "NUEVA TÉCNICA";
      body = "¡Aprendiste a lanzar el machete! Tíralo a distancia y atrápalo al volver.";
      key = "G";
      action = "Lanzar machete";
      break;
    case TipKind::Rage:
      bit = BIT_TIP_RAGE;
      title = "¡ARRECHERA!";
      body = "Golpea enemigos para llenar la barra roja. Cuando brille, actívala para pegar durísimo.";
      key = "V";
      action = "Activar Arrechera";
      break;
    case TipKind::DeathMark:
      bit = BIT_TIP_DEATH_MARK;
      title = "TUS LOCHAS CAÍDAS";
      body = "Dejaste tus lochas donde caíste. Vuelve a ese lugar para recuperarlas antes de morir otra vez.";
      key = "";
      action = "";
      break;
    case TipKind::Grease:
      bit = BIT_TIP_GREASE;
      title = "ENGRASAR EL MACHETE";
      body = "Elige la grasa en tu acceso rápido (abajo a la izq.) y úntala en la hoja durante 1 minuto.";
      key = "F";
      action = "Cambiar a la grasa";
      key2 = "R";
      action2 = "Untar en el machete";
      break;
    default:
      return false;
  }

  if (player == nullptr || player->progress().pickup_taken(bit))
    return false;

  player->remember(bit);
  mode = Mode::Tip;
  active_tip = kind;
  tip_completed = false;
  tip_timer = TIP_AUTO_HIDE;

  title_label->set_text(text(title));
  body_label->set_text(text(body));
  body_label->set_visible(true);
  quick_box->set_visible(false);
  legend_label->set_visible(false);
  done_banner->set_visible(false);
  pips_row->set_visible(false);
  enter_button->set_visible(false);
  hide_button->set_visible(true);
  hide_button->set_text(text("H  Cerrar consejo"));

  for (int i = 0; i < MAX_TASKS; ++i)
    task_done[i] = false;
  if (key[0] != '\0')
  {
    task_count = key2[0] != '\0' ? 2 : 1;
    task_action[0] = text(action);
    task_box->set_visible(true);
    set_task_button(0, vformat("%s  %s", text(key), task_action[0]), false);
    if (task_count == 2)
    {
      task_action[1] = text(action2);
      set_task_button(1, vformat("%s  %s", text(key2), task_action[1]), false);
    }
    if (kind == TipKind::Grease)
    {
      const ItemId cur = player->progress().quick_slots().current();
      if (cur == ItemCatalog::FIRE_GREASE || cur == ItemCatalog::ICE_GREASE || cur == ItemCatalog::HOLY_WATER)
      {
        task_done[0] = true;
        set_task_button(0, String(), true);
      }
    }
    for (int i = task_count; i < MAX_TASKS; ++i)
      task_buttons[i]->set_visible(false);
  }
  else
  {
    task_count = 0;
    task_box->set_visible(false);
  }

  resize_card();
  card->set_visible(true);
  mini_pill->set_visible(false);
  UiSounds::play(this, "Open");
  animate_card_in();
  return true;
}

void TutorialOverlay::clear_quick_rows()
{
  while (quick_box->get_child_count() > 0)
  {
    Node * child = quick_box->get_child(0);
    quick_box->remove_child(child);
    child->queue_free();
  }
}

void TutorialOverlay::add_quick_row(const String & left_text, const String & right_text)
{
  const Ref<Theme> street_theme = get_theme();
  HBoxContainer * row = memnew(HBoxContainer);
  row->add_theme_constant_override("separation", 10);
  row->set_mouse_filter(MOUSE_FILTER_IGNORE);
  quick_box->add_child(row);

  for (const String & entry : {left_text, right_text})
  {
    KeyButton * button = memnew(KeyButton);
    if (street_theme.is_valid())
      button->set_theme(street_theme);
    button->set_custom_minimum_size(Vector2(0.f, QUICK_ROW_H));
    button->set_h_size_flags(SIZE_EXPAND_FILL);
    button->set_align(0);
    button->set_mouse_filter(MOUSE_FILTER_IGNORE);
    button->set_text(entry);
    row->add_child(button);
  }
}

void TutorialOverlay::show_quick_ref()
{
  mode = Mode::QuickRef;
  active_tip = TipKind::None;
  title_label->set_text(text("CONTROLES RÁPIDOS"));
  body_label->set_visible(false);
  task_box->set_visible(false);
  done_banner->set_visible(false);
  pips_row->set_visible(false);

  clear_quick_rows();
  add_quick_row(text("WASD  Caminar"), text("Ratón  Girar cámara"));
  add_quick_row(text("Shift  Esquivar / Correr"), text("Espacio  Saltar"));
  add_quick_row(text("Clic izq.  Golpe rápido"), text("Clic der.  Golpe fuerte"));
  add_quick_row(text("Q  Fijar enemigo"), text("E  Hablar / Capilla"));
  add_quick_row(text("R  Usar objeto / grasa"), text("F  Cambiar objeto"));
  add_quick_row(text("I  Abrir bolso"), text("Esc  Pausa y opciones"));

  if (player != nullptr && (player->progress().has_skill(MacheteSkill::THROW) || player->progress().has_skill(MacheteSkill::RAGE)))
  {
    const String left = player->progress().has_skill(MacheteSkill::THROW) ? text("G  Lanzar machete") : String();
    const String right = player->progress().has_skill(MacheteSkill::RAGE) ? text("V  Activar Arrechera") : String();
    add_quick_row(left, right);
  }

  quick_box->set_visible(true);
  legend_label->set_text(text("Barra verde: tu vida  ·  Barra azul: tu energía\nCapilla (E): cura, guarda y sube nivel (pasa 1 día y suben los precios)"));
  legend_label->set_visible(true);
  const bool returns_to_guide = tutorial_enabled && core_allowed && !user_minimized &&
                                player != nullptr && !player->progress().pickup_taken(BIT_TUTORIAL_DONE);
  enter_button->set_visible(false);
  hide_button->set_visible(true);
  hide_button->set_text(returns_to_guide ? text("H  Volver a la guía") : text("H  Cerrar controles"));

  resize_card();
  card->set_visible(true);
  mini_pill->set_visible(false);
  animate_card_in();
}

void TutorialOverlay::hide_card(bool silent)
{
  if (!silent && card->is_visible())
    UiSounds::play(this, "Close");
  mode = Mode::Hidden;
  active_tip = TipKind::None;
  step_open_age = 0.f;
  tip_timer = 0.f;
  card->set_visible(false);
}

void TutorialOverlay::complete_task(int task_index)
{
  if (mode != Mode::CoreStep)
    return;
  if (task_index < 0 || task_index >= task_count || task_done[task_index])
    return;

  task_done[task_index] = true;
  set_task_button(task_index, String(), true);
  task_buttons[task_index]->press();

  bool all_done = true;
  for (int i = 0; i < task_count; ++i)
    all_done = all_done && task_done[i];

  if (all_done)
    finish_core_step();
  else
    UiSounds::play(this, "Move");
}

void TutorialOverlay::finish_core_step()
{
  UiSounds::play(this, "Accept");
  const bool last = (step + 1 >= CORE_STEPS);
  done_label->set_text(last ? text("¡LISTO! PULSA ENTER PARA CERRAR") : text("¡BIEN! PULSA ENTER PARA SEGUIR"));
  done_banner->set_visible(true);
  done_banner->set_pivot_offset(done_banner->get_size() * 0.5f);
  Facet::pop(*done_banner, 1.f);
  refresh_pips();
  resize_card();
}

void TutorialOverlay::advance_core_step()
{
  step_open_age = 0.f;
  if (step + 1 < CORE_STEPS)
  {
    show_core_step(step + 1);
    return;
  }

  if (player != nullptr)
  {
    player->remember(BIT_TUTORIAL_DONE);
    player->show_tutorial_toast(text("¡Listo! Pulsa H cuando quieras ver los controles"));
  }
  hide_card(true);
}

void TutorialOverlay::finish_tip(bool play_sound)
{
  if (mode != Mode::Tip || tip_completed)
    return;
  tip_completed = true;
  for (int i = 0; i < task_count; ++i)
  {
    task_done[i] = true;
    set_task_button(i, String(), true);
    task_buttons[i]->press();
  }
  if (play_sound)
    UiSounds::play(this, "Accept");
  tip_timer = TIP_DONE_HOLD;
}

void TutorialOverlay::refresh_pips()
{
  for (int i = 0; i < CORE_STEPS; ++i)
  {
    const bool completed = i < step || (i == step && done_banner->is_visible());
    const bool current = (i == step && !done_banner->is_visible());
    if (completed)
      pips[i]->set_color(UiPalette::JACKET_YELLOW);
    else if (current)
      pips[i]->set_color(UiPalette::WALL);
    else
      pips[i]->set_color(UiPalette::PLASTER_SHADE);
  }
}

void TutorialOverlay::resize_card()
{
  const float width = (mode == Mode::QuickRef) ? QUICK_WIDTH : CARD_WIDTH;
  const float inner_w = width - MARGIN_X * 2.f;

  header_plate->set_size(Vector2(width - HEADER_INSET_X * 2.f, HEADER_H));
  title_label->set_size(Vector2(width - HEADER_INSET_X * 2.f - 68.f, HEADER_H));

  float y = 76.f;
  if (mode == Mode::QuickRef)
  {
    const int rows = quick_box->get_child_count();
    const float list_h = rows * QUICK_ROW_H + MAX(rows - 1, 0) * QUICK_ROW_GAP;
    quick_box->set_position(Vector2(MARGIN_X, y));
    quick_box->set_size(Vector2(inner_w, list_h));
    y += list_h + 14.f;

    legend_label->set_position(Vector2(MARGIN_X, y));
    legend_label->set_size(Vector2(inner_w, 52.f));
    y += 56.f;
  }
  else
  {
    body_label->set_position(Vector2(MARGIN_X, y));
    body_label->set_size(Vector2(inner_w, 0.f));
    const int lines = MAX(body_label->get_line_count(), 1);
    const float body_h = MAX(body_label->get_minimum_size().y, lines * 28.f);
    body_label->set_size(Vector2(inner_w, body_h));
    y += body_h + 12.f;

    if (task_count > 0)
    {
      const float box_h = task_count * TASK_H + (task_count - 1) * TASK_GAP;
      task_box->set_position(Vector2(MARGIN_X, y));
      task_box->set_size(Vector2(inner_w, box_h));
      y += box_h + 12.f;
    }

    if (done_banner->is_visible())
    {
      done_banner->set_position(Vector2(MARGIN_X, y));
      done_banner->set_size(Vector2(inner_w, 44.f));
      y += 52.f;
    }
  }

  // Progress pips sit cleanly above the footer KeyButton plaques.
  if (pips_row->is_visible())
  {
    pips_row->set_position(Vector2(MARGIN_X, y + 2.f));
    y += 18.f;
  }

  const float footer_y = y + 4.f;
  const float half_w = inner_w * 0.5f;
  enter_button->set_position(Vector2(MARGIN_X, footer_y));
  enter_button->set_size(Vector2(half_w + 18.f, FOOTER_BTN_H));
  hide_button->set_position(Vector2(MARGIN_X + inner_w - (half_w + 18.f), footer_y));
  hide_button->set_size(Vector2(half_w + 18.f, FOOTER_BTN_H));

  const float card_h = Math::ceil((footer_y + FOOTER_BTN_H + 14.f) / 0.90f);
  card->set_size(Vector2(width, card_h));
  card_plate->set_size(Vector2(width, card_h));
  card_plate->queue_redraw();
}

void TutorialOverlay::animate_card_in()
{
  if (card_tween.is_valid())
    card_tween->kill();
  card->set_position(Vector2(-18.f, 0.f));
  card->set_modulate(Color(1.f, 1.f, 1.f, 0.f));
  card_tween = create_tween()->set_parallel(true);
  card_tween->tween_property(card, "position:x", 0.f, 0.22f)->set_trans(Tween::TRANS_CUBIC)->set_ease(Tween::EASE_OUT);
  card_tween->tween_property(card, "modulate:a", 1.f, 0.18f);
}

void TutorialOverlay::refresh_mini_pill(bool visible_allowed)
{
  const bool show_pill = visible_allowed && mode == Mode::Hidden && tutorial_enabled;
  if (mini_pill->is_visible() != show_pill)
    mini_pill->set_visible(show_pill);
  if (!show_pill)
    return;

  const bool core_pending = core_allowed && player != nullptr && !player->progress().pickup_taken(BIT_TUTORIAL_DONE);
  mini_pill->set_text(core_pending ? text("H  Ver guía") : text("H  Controles"));
}

// --- Action notifications from PlayerController (optional live practice feedback; never auto-skips) ---

void TutorialOverlay::notify_move(float) {}

void TutorialOverlay::notify_look(float) {}

void TutorialOverlay::notify_dodge()
{
  if (mode == Mode::CoreStep && step == 0)
    complete_task(2);
}

void TutorialOverlay::notify_sprint(float)
{
  if (mode == Mode::CoreStep && step == 0)
    complete_task(2);
}

void TutorialOverlay::notify_jump() {}

void TutorialOverlay::notify_light_attack()
{
  if (mode == Mode::CoreStep && step == 0)
    complete_task(0);
}

void TutorialOverlay::notify_heavy_attack()
{
  if (mode == Mode::CoreStep && step == 0)
    complete_task(1);
}

void TutorialOverlay::notify_lock_on()
{
  if (mode == Mode::CoreStep && step == 1)
    complete_task(0);
}

void TutorialOverlay::notify_next_item()
{
  if (mode == Mode::Tip && active_tip == TipKind::Grease && player != nullptr && !task_done[0])
  {
    const ItemId cur = player->progress().quick_slots().current();
    if (cur == ItemCatalog::FIRE_GREASE || cur == ItemCatalog::ICE_GREASE || cur == ItemCatalog::HOLY_WATER)
    {
      task_done[0] = true;
      set_task_button(0, String(), true);
      task_buttons[0]->press();
      UiSounds::play(this, "Move");
    }
  }
}

void TutorialOverlay::notify_inventory_opened()
{
  if (mode == Mode::CoreStep && step == 1)
    complete_task(2);
}

void TutorialOverlay::notify_interact()
{
  if (mode == Mode::CoreStep && step == 2)
    complete_task(0);
}

void TutorialOverlay::notify_used_coffee()
{
  if (mode == Mode::CoreStep && step == 1)
    complete_task(1);
  if (player != nullptr && !player->progress().pickup_taken(BIT_TIP_HEAL))
    player->remember(BIT_TIP_HEAL);
  if (mode == Mode::Tip && active_tip == TipKind::Heal)
    finish_tip(true);
}

void TutorialOverlay::notify_used_grease()
{
  if (player != nullptr && !player->progress().pickup_taken(BIT_TIP_GREASE))
    player->remember(BIT_TIP_GREASE);
  if (mode == Mode::Tip && active_tip == TipKind::Grease)
    finish_tip(true);
}

void TutorialOverlay::notify_chapel_opened()
{
  if (mode == Mode::CoreStep && step == 2)
    complete_task(0);
  if (player != nullptr && !player->progress().pickup_taken(BIT_TIP_CHAPEL))
    player->remember(BIT_TIP_CHAPEL);
  if (mode == Mode::Tip && active_tip == TipKind::Chapel)
    finish_tip(false);
}

void TutorialOverlay::notify_merchant_opened()
{
  if (mode == Mode::CoreStep && step == 2)
    complete_task(0);
  if (player != nullptr && !player->progress().pickup_taken(BIT_TIP_MERCHANT))
    player->remember(BIT_TIP_MERCHANT);
  if (mode == Mode::Tip && active_tip == TipKind::Merchant)
    finish_tip(false);
}

void TutorialOverlay::notify_thrown_machete()
{
  if (player != nullptr && !player->progress().pickup_taken(BIT_TIP_THROW))
    player->remember(BIT_TIP_THROW);
  if (mode == Mode::Tip && active_tip == TipKind::Throw)
    finish_tip(true);
}

void TutorialOverlay::notify_rage_activated()
{
  if (player != nullptr && !player->progress().pickup_taken(BIT_TIP_RAGE))
    player->remember(BIT_TIP_RAGE);
  if (mode == Mode::Tip && active_tip == TipKind::Rage)
    finish_tip(true);
}

void TutorialOverlay::notify_recovered_lochas()
{
  if (player != nullptr && !player->progress().pickup_taken(BIT_TIP_DEATH_MARK))
    player->remember(BIT_TIP_DEATH_MARK);
  if (mode == Mode::Tip && active_tip == TipKind::DeathMark)
    finish_tip(true);
}

void TutorialOverlay::check_context(
  float health_ratio,
  int coffee_count,
  bool near_chapel,
  bool near_merchant,
  bool has_throw,
  bool has_rage,
  bool has_death_mark,
  bool has_grease)
{
  if (!tutorial_enabled || player == nullptr || mode != Mode::Hidden)
    return;

  // Contextual tips fire once per save at the exact moment they matter most.
  // Only stop checking if a tip actually opened; already-seen tips must not block later ones.
  if (health_ratio < 0.75f && coffee_count > 0 && show_tip(TipKind::Heal))
    return;
  if (near_chapel && show_tip(TipKind::Chapel))
    return;
  if (near_merchant && show_tip(TipKind::Merchant))
    return;
  if (has_death_mark && show_tip(TipKind::DeathMark))
    return;
  if (has_grease && show_tip(TipKind::Grease))
    return;
  if (has_throw && show_tip(TipKind::Throw))
    return;
  if (has_rage && show_tip(TipKind::Rage))
    return;
}
