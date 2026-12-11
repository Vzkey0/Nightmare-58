#include "combat_profile_overlay.hpp"
#include "facet_plate.hpp"
#include "ui_palette.hpp"
#include "ui_sounds.hpp"

#include <game/enemies/silbon_enemy.hpp>
#include <game/player/player_controller.hpp>
#include <game/world/combat_profile_file.hpp>

#include <godot_cpp/classes/font.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/theme.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/core/math.hpp>

using namespace godot;

namespace
{
constexpr float CARD_WIDTH = 472.f;
constexpr float CARD_HEIGHT = 656.f;
constexpr float DESIGN_HEIGHT = 1080.f;
constexpr float REFRESH_INTERVAL = 0.25f;
constexpr float BAR_MAX_WIDTH = 112.f;

String utf8(const char * text)
{
  return String::utf8(text);
}
}

void CombatProfileOverlay::_ready()
{
  set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
  set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  build_ui();
  set_open(false);
}

void CombatProfileOverlay::bind(PlayerController * value)
{
  player = value;
  if (open)
    refresh_view();
}

void CombatProfileOverlay::set_open(bool value)
{
  open = value;
  set_visible(open);
  if (open)
  {
    layout_panel();
    refresh_view();
  }
}

void CombatProfileOverlay::_unhandled_input(const Ref<InputEvent> & event)
{
  if (!event.is_valid() || !event->is_pressed() || event->is_echo())
    return;

  const InputEventKey * key = Object::cast_to<InputEventKey>(*event);
  if (key == nullptr)
    return;

  if (key->get_keycode() == KEY_F9)
  {
    set_open(!open);
    UiSounds::play(this, open ? "Open" : "Back");
    get_viewport()->set_input_as_handled();
  }
  else if (key->get_keycode() == KEY_F10 && open && player != nullptr)
  {
    if (player->reload_combat_profile())
    {
      if (SilbonEnemy * boss = find_silbon())
        boss->sync_adaptive_profile();
      player->show_tutorial_toast(utf8("Perfil JSON recargado · IA actualizada"));
      UiSounds::play(this, "Accept");
    }
    else
    {
      player->show_tutorial_toast(utf8("No se pudo leer combat_profile.json"));
      UiSounds::play(this, "Back");
    }
    refresh_view();
    get_viewport()->set_input_as_handled();
  }
}

void CombatProfileOverlay::_process(double delta)
{
  if (!open)
    return;
  layout_panel();
  refresh_clock += static_cast<float>(delta);
  if (refresh_clock >= REFRESH_INTERVAL)
  {
    refresh_clock = 0.f;
    refresh_view();
  }
}

void CombatProfileOverlay::build_ui()
{
  Ref<Theme> street_theme = ResourceLoader::get_singleton()->load("res://ui/street_theme.tres");
  Ref<Font> oswald = ResourceLoader::get_singleton()->load("res://fonts/Oswald.ttf");
  Ref<Font> inter = ResourceLoader::get_singleton()->load("res://fonts/Inter.ttf");

  card = memnew(Control);
  card->set_size(Vector2(CARD_WIDTH, CARD_HEIGHT));
  card->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  if (street_theme.is_valid())
    card->set_theme(street_theme);
  add_child(card);

  card_plate = memnew(FacetPlate);
  card_plate->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
  card_plate->set_style(FacetPlate::STYLE_SHEET);
  card_plate->set_seed(91);
  card_plate->set_self_modulate(Color(1.f, 1.f, 1.f, 0.94f));
  card_plate->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  card->add_child(card_plate);

  // Header sign matching TutorialOverlay & GameMenu.
  Control * header_box = memnew(Control);
  header_box->set_position(Vector2(18.f, 16.f));
  header_box->set_size(Vector2(CARD_WIDTH - 36.f, 44.f));
  header_box->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  card->add_child(header_box);

  FacetPlate * header_plate = memnew(FacetPlate);
  header_plate->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
  header_plate->set_style(FacetPlate::STYLE_HEADER);
  header_plate->set_seed(14);
  header_plate->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  header_box->add_child(header_plate);

  Label * title = memnew(Label);
  title->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
  title->set_offset(SIDE_LEFT, 16.f);
  title->set_offset(SIDE_RIGHT, -14.f);
  title->set_text(utf8("PERFIL DE COMBATE  ·  IA ADAPTATIVA"));
  title->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
  title->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  if (oswald.is_valid())
    title->add_theme_font_override("font", oswald);
  title->add_theme_font_size_override("font_size", 21);
  title->add_theme_color_override("font_color", UiPalette::PLASTER);
  header_box->add_child(title);

  // Style & weakness plaque.
  Control * style_tag = memnew(Control);
  style_tag->set_position(Vector2(20.f, 70.f));
  style_tag->set_size(Vector2(CARD_WIDTH - 40.f, 102.f));
  style_tag->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  card->add_child(style_tag);

  FacetPlate * style_plate = memnew(FacetPlate);
  style_plate->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
  style_plate->set_style(FacetPlate::STYLE_TAG);
  style_plate->set_seed(33);
  style_plate->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  style_tag->add_child(style_plate);

  style_label = memnew(Label);
  style_label->set_position(Vector2(14.f, 8.f));
  style_label->set_size(Vector2(CARD_WIDTH - 68.f, 28.f));
  style_label->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  if (oswald.is_valid())
    style_label->add_theme_font_override("font", oswald);
  style_label->add_theme_font_size_override("font_size", 20);
  style_label->add_theme_color_override("font_color", UiPalette::TERRACOTTA);
  style_tag->add_child(style_label);

  weakness_label = memnew(Label);
  weakness_label->set_position(Vector2(14.f, 36.f));
  weakness_label->set_size(Vector2(CARD_WIDTH - 68.f, 62.f));
  weakness_label->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
  weakness_label->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  if (inter.is_valid())
    weakness_label->add_theme_font_override("font", inter);
  weakness_label->add_theme_font_size_override("font_size", 13);
  weakness_label->add_theme_color_override("font_color", UiPalette::INK);
  style_tag->add_child(weakness_label);

  // Two-column player combat telemetry section.
  Label * stats_heading = memnew(Label);
  stats_heading->set_position(Vector2(24.f, 180.f));
  stats_heading->set_size(Vector2(CARD_WIDTH - 48.f, 24.f));
  stats_heading->set_text(utf8("REGISTRO DEL JUGADOR (JSON LOCAL)"));
  stats_heading->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  if (oswald.is_valid())
    stats_heading->add_theme_font_override("font", oswald);
  stats_heading->add_theme_font_size_override("font_size", 16);
  stats_heading->add_theme_color_override("font_color", UiPalette::WALL_DARK);
  card->add_child(stats_heading);

  ColorRect * rule1 = memnew(ColorRect);
  rule1->set_position(Vector2(24.f, 206.f));
  rule1->set_size(Vector2(CARD_WIDTH - 48.f, 2.f));
  rule1->set_color(Color(UiPalette::TERRACOTTA, 0.55f));
  rule1->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  card->add_child(rule1);

  stats_left = memnew(Label);
  stats_left->set_position(Vector2(24.f, 212.f));
  stats_left->set_size(Vector2(212.f, 126.f));
  stats_left->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  if (inter.is_valid())
    stats_left->add_theme_font_override("font", inter);
  stats_left->add_theme_font_size_override("font_size", 14);
  stats_left->add_theme_color_override("font_color", UiPalette::INK);
  card->add_child(stats_left);

  stats_right = memnew(Label);
  stats_right->set_position(Vector2(242.f, 212.f));
  stats_right->set_size(Vector2(212.f, 126.f));
  stats_right->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  if (inter.is_valid())
    stats_right->add_theme_font_override("font", inter);
  stats_right->add_theme_font_size_override("font_size", 14);
  stats_right->add_theme_color_override("font_color", UiPalette::INK);
  card->add_child(stats_right);

  // El Silbón FixedHeap weights section.
  boss_header = memnew(Label);
  boss_header->set_position(Vector2(24.f, 344.f));
  boss_header->set_size(Vector2(CARD_WIDTH - 48.f, 24.f));
  boss_header->set_text(utf8("EL SILBÓN · PESOS DEL FIXEDHEAP (DESIGNAR)"));
  boss_header->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  if (oswald.is_valid())
    boss_header->add_theme_font_override("font", oswald);
  boss_header->add_theme_font_size_override("font_size", 16);
  boss_header->add_theme_color_override("font_color", UiPalette::TERRACOTTA);
  card->add_child(boss_header);

  ColorRect * rule2 = memnew(ColorRect);
  rule2->set_position(Vector2(24.f, 370.f));
  rule2->set_size(Vector2(CARD_WIDTH - 48.f, 2.f));
  rule2->set_color(Color(UiPalette::TERRACOTTA, 0.55f));
  rule2->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  card->add_child(rule2);

  for (int i = 0; i < CombatProfile::SILBON_ATTACK_COUNT; ++i)
  {
    const float y = 378.f + static_cast<float>(i) * 28.f;

    Label * name = memnew(Label);
    name->set_position(Vector2(24.f, y));
    name->set_size(Vector2(138.f, 24.f));
    name->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
    name->set_text(utf8(CombatProfile::silbon_attack_label(i)));
    name->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
    if (inter.is_valid())
      name->add_theme_font_override("font", inter);
    name->add_theme_font_size_override("font_size", 14);
    name->add_theme_color_override("font_color", UiPalette::INK);
    card->add_child(name);
    attack_names[i] = name;

    ColorRect * track = memnew(ColorRect);
    track->set_position(Vector2(166.f, y + 6.f));
    track->set_size(Vector2(BAR_MAX_WIDTH, 12.f));
    track->set_color(Color(0.18f, 0.14f, 0.12f, 0.16f));
    track->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
    card->add_child(track);

    ColorRect * bar = memnew(ColorRect);
    bar->set_position(Vector2(166.f, y + 6.f));
    bar->set_size(Vector2(0.f, 12.f));
    bar->set_color(UiPalette::TERRACOTTA);
    bar->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
    card->add_child(bar);
    attack_bars[i] = bar;

    Label * val = memnew(Label);
    val->set_position(Vector2(284.f, y));
    val->set_size(Vector2(168.f, 24.f));
    val->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_RIGHT);
    val->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
    val->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
    if (inter.is_valid())
      val->add_theme_font_override("font", inter);
    val->add_theme_font_size_override("font_size", 13);
    val->add_theme_color_override("font_color", UiPalette::INK);
    card->add_child(val);
    attack_values[i] = val;
  }

  path_label = memnew(Label);
  path_label->set_position(Vector2(24.f, 582.f));
  path_label->set_size(Vector2(CARD_WIDTH - 48.f, 34.f));
  path_label->set_autowrap_mode(TextServer::AUTOWRAP_ARBITRARY);
  path_label->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  if (inter.is_valid())
    path_label->add_theme_font_override("font", inter);
  path_label->add_theme_font_size_override("font_size", 11);
  path_label->add_theme_color_override("font_color", Color(0.28f, 0.24f, 0.20f, 0.88f));
  card->add_child(path_label);

  footer_label = memnew(Label);
  footer_label->set_position(Vector2(24.f, 616.f));
  footer_label->set_size(Vector2(CARD_WIDTH - 48.f, 26.f));
  footer_label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
  footer_label->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
  footer_label->set_text(utf8("F10: Recargar JSON en vivo  ·  F9: Ocultar"));
  footer_label->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  if (oswald.is_valid())
    footer_label->add_theme_font_override("font", oswald);
  footer_label->add_theme_font_size_override("font_size", 14);
  footer_label->add_theme_color_override("font_color", UiPalette::PLASTER);
  card->add_child(footer_label);
}

void CombatProfileOverlay::layout_panel()
{
  if (card == nullptr || get_viewport() == nullptr)
    return;
  const Vector2 win = get_viewport()->get_visible_rect().size;
  if (win.y <= 0.f)
    return;
  const float scale = CLAMP(win.y / DESIGN_HEIGHT, 0.65f, 1.25f);
  card->set_scale(Vector2(scale, scale));
  card->set_position(Vector2(win.x - (CARD_WIDTH + 22.f) * scale, 92.f * scale));
}

SilbonEnemy * CombatProfileOverlay::find_silbon() const
{
  if (get_tree() == nullptr)
    return nullptr;
  const TypedArray<Node> targets = get_tree()->get_nodes_in_group("targets");
  for (int i = 0; i < targets.size(); ++i)
  {
    if (SilbonEnemy * boss = Object::cast_to<SilbonEnemy>(targets[i]))
      return boss;
  }
  return nullptr;
}

void CombatProfileOverlay::refresh_view()
{
  if (player == nullptr)
    return;

  const CombatProfile & p = player->combat_profile_data();
  const CombatAnalysis a = p.analyze();
  const int conf_pct = static_cast<int>(Math::round(a.confidence * 100.f));

  if (style_label != nullptr)
    style_label->set_text(vformat(utf8("Estilo: %s  (%d%%)"), utf8(a.style_label), conf_pct));

  if (weakness_label != nullptr)
    weakness_label->set_text(vformat(utf8("%s\nContraataque: %s"), utf8(a.weakness_summary), utf8(a.counter_strategy)));

  if (stats_left != nullptr)
  {
    stats_left->set_text(vformat(
      utf8("Ligeros: %d  (Combo 3: %d)\nPesados: %d\nRodar/Correr: %d / %d\nLanzamientos: %d\nEsquives: %d"),
      p.light_attacks, p.combo_finishers, p.heavy_attacks, p.roll_attacks, p.run_attacks, p.machete_throws, p.dodges));
  }
  if (stats_right != nullptr)
  {
    stats_right->set_text(vformat(
      utf8("Saltos: %d  ·  Café: %d\nDist. media: %.1f m\nGolpes dados: %d\nGolpes recibidos: %d\nMuertes: %d"),
      p.jumps, p.coffee_heals, p.avg_combat_distance(), p.hits_landed, p.hits_taken, p.deaths));
  }

  SilbonEnemy * boss = find_silbon();
  if (boss_header != nullptr)
  {
    if (boss != nullptr)
      boss_header->set_text(vformat(utf8("EL SILBÓN · FASE %d · DIST %.1f m (FIXEDHEAP)"), boss->current_phase(), boss->target_distance()));
    else
      boss_header->set_text(utf8("EL SILBÓN · PESOS ADAPTATIVOS (FIXEDHEAP)"));
  }

  for (int i = 0; i < CombatProfile::SILBON_ATTACK_COUNT; ++i)
  {
    const float bonus = a.attack_bonuses[i];
    const int used = p.silbon_attacks_used[i];
    if (attack_bars[i] != nullptr)
    {
      const float norm = CLAMP(Math::abs(bonus) / CombatProfile::MAX_ADAPTIVE_BONUS, 0.f, 1.f);
      attack_bars[i]->set_size(Vector2(norm * BAR_MAX_WIDTH, 12.f));
      if (bonus >= 10.f)
        attack_bars[i]->set_color(Color(0.84f, 0.22f, 0.14f, 0.95f));
      else if (bonus > 0.f)
        attack_bars[i]->set_color(Color(0.88f, 0.56f, 0.14f, 0.92f));
      else if (bonus < 0.f)
        attack_bars[i]->set_color(Color(0.32f, 0.48f, 0.52f, 0.80f));
      else
        attack_bars[i]->set_color(Color(0.45f, 0.40f, 0.35f, 0.45f));
    }
    if (attack_values[i] != nullptr)
    {
      const String sign = bonus > 0.f ? "+" : "";
      if (boss != nullptr)
      {
        const EnemyAction act = CombatProfile::silbon_attack_at(i);
        const float live_score = boss->brain().priority_for(act, boss->target_distance());
        attack_values[i]->set_text(vformat(utf8("%s%.1f  |  %.0f pts  (x%d)"), sign, bonus, live_score, used));
      }
      else
      {
        attack_values[i]->set_text(vformat(utf8("%s%.1f pts  (usado x%d)"), sign, bonus, used));
      }
    }
  }

  if (path_label != nullptr)
    path_label->set_text(vformat(utf8("JSON: %s"), CombatProfileFile::showcase_path()));
}
