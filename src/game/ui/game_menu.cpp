#include "game_menu.hpp"
#include "facet_plate.hpp"
#include "game_settings.hpp"
#include "item_slot.hpp"
#include "key_button.hpp"
#include "skill_tree_view.hpp"
#include "ui_sounds.hpp"
#include "ui_palette.hpp"
#include <core/progression/bestiary.hpp>
#include <game/common/safe_guard.hpp>
#include <game/player/player_controller.hpp>
#include <game/world/boss_records_file.hpp>

#include <godot_cpp/classes/color_rect.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/method_tweener.hpp>
#include <godot_cpp/classes/property_tweener.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/texture_rect.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/world3d.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/variant/string.hpp>

using namespace godot;

namespace
{
constexpr float SHEET_WIDTH = 640.f;
constexpr float DESIGN_HEIGHT = 1080.f; // Sheet measures are for this height, as in the HUD.
constexpr float SLOT_SIZE = 106.f;
constexpr int NO_ENTRY = -1;

// The plaster sheet comes in from the lower right on a slant and settles almost level.
const Vector2 SHEET_ENTRY(420.f, 260.f);
const Vector2 SHEET_EXIT(360.f, 300.f);
constexpr float SHEET_ENTRY_TILT = 0.2f;
constexpr float SHEET_REST_TILT = -0.022f;
constexpr float SHEET_IN_TIME = 0.34f;
constexpr float SHEET_OUT_TIME = 0.18f;
constexpr float SHEET_FADE_TIME = 0.1f;
constexpr float SHADE_FADE_TIME = 0.25f;
constexpr float HUD_RETURN_TIME = 0.3f;

// Behind a menu that stops the game, the street goes dark and grey: the environment's own
// adjustments, which the tonemap already applies, so it costs nothing.
constexpr float DIM_SATURATION = 0.28f;
constexpr float DIM_BRIGHTNESS = 0.55f;
constexpr float DIM_TIME = 0.25f;
const char * const TITLE_SCENE = "res://scenes/ui/title.tscn";
constexpr int PAUSE_ROWS = 6;
enum PauseRow { ROW_RESUME, ROW_BESTIARY, ROW_RECORDS, ROW_CONTROLS, ROW_OPTIONS, ROW_TO_TITLE };
constexpr int BESTIARY_MAX_VISIBLE = 6;
constexpr int RECORDS_MAX_VISIBLE = 6;
constexpr int RECORD_SORTS = 3;
const char * const RECORD_SORT_NAMES[RECORD_SORTS] = {"puntaje", "tiempo", "menor daño"};
const char * const BESTIARY_SORT_NAMES[BESTIARY_SORTS] = {"dificultad", "zona", "descubiertos", "A-Z"};
constexpr int CONFIRM_ROWS = 2;
constexpr uint64_t PHOTO_CLOSE_GUARD_MSEC = 320;
constexpr float PHOTO_CARD_W = 740.f;
constexpr float PHOTO_CARD_H = 740.f;

constexpr int CHAPEL_ROWS = 4;
enum ChapelRow { ROW_REST, ROW_LEVEL_UP, ROW_INVENTORY, ROW_LEAVE };

constexpr int SHOP_ROWS = 5;
enum ShopRow { ROW_BUY, ROW_SELL, ROW_MACHETE, ROW_SHOP_TALK, ROW_SHOP_LEAVE };

// The machete tree without its root, which is always there.
constexpr int SKILL_ROWS = MacheteSkill::COUNT - 1;

// Where Rows and Detail sit in player.tscn, and how far apart FacetPlate stacks its rows.
constexpr float ROWS_TOP = 188.f;
constexpr float DETAIL_TOP = 596.f;
constexpr float ROW_PITCH = 66.f;
constexpr float DETAIL_GAP = 28.f;
constexpr float TAB_HOVER_SCALE = 1.08f;
constexpr float TAB_HOVER_TIME = 0.14f;
const Color TAB_HOVER_LIGHT(1.3f, 1.3f, 1.25f);
constexpr float TAB_BANDS = 9.f; // How far an active tab's bands hang below its label.

const char * const STAT_NAMES[STAT_COUNT] = {
  "Vida máxima", "Recuperación de stamina", "Regeneración de vida", "Velocidad al correr", "Cadencia de ataque", "Poder de ataque",
};

// Short enough for the head of a holy card; the detail panel gives the full name.
const char * const STAT_TITLES[STAT_COUNT] = {"Vida", "Resuello", "Regeneración", "Carrera", "Cadencia", "Poder"};
const char * const STAT_KEYS[STAT_COUNT] = {"health", "stamina", "regeneration", "speed", "attack_rate", "power"};
const char * const STAT_DETAILS[STAT_COUNT] = {
  "Más vida antes de caer.", "El aliento vuelve más rápido.", "La vida se recupera sola, poco a poco.",
  "Corres más rápido.", "Golpeas más seguido.", "Cada golpe pega más fuerte.",
};
const char * const NUMERALS[] = {"I", "II", "III", "IV", "V"};
const char * const STAT_GROUP_TITLES[STAT_GROUPS] = {"Cuerpo", "Aliento", "Fuerza"};

// The skill board sits left of the sheet, in the same design units.
constexpr float BOARD_MARGIN = 44.f;
constexpr float BOARD_TOP = 70.f;
constexpr float BOARD_BOTTOM = 60.f;
const Vector2 BOARD_ENTRY(-120.f, 0.f);
constexpr float BOARD_IN_TIME = 0.3f;
// With the board open, the sheet is its detail panel: name and text under the status strip.
constexpr float TREE_NAME_TOP = 274.f;
constexpr float TREE_DETAIL_TOP = 326.f;
constexpr float ITEM_NAME_TOP = 548.f;

const char * const SORT_NAMES[INVENTORY_SORTS] = {"recientes", "tipo", "valor"};

// Outfits share the right tab with the machete: both are what the player carries on.
constexpr int INVENTORY_TABS = 3;

ItemKind tab_of(ItemKind kind)
{
  return kind == ItemKind::Outfit ? ItemKind::Weapon : kind;
}

String text(const char * value)
{
  return String::utf8(value);
}

// The second line of a medal's tag: what a click would do, or why it would not.
String tip_status(SkillTreeView::State state, const String & action, int price, const String & locked)
{
  if (state == SkillTreeView::LEARNED)
    return text("Aprendido");
  return state == SkillTreeView::AVAILABLE ? vformat(text("%s: %d lochas"), action, price) : locked;
}

String format_duration(float seconds)
{
  const int total = MAX(0, static_cast<int>(Math::round(seconds)));
  if (total < 60)
    return vformat("%.1f s", seconds);
  return vformat("%dm %02ds", total / 60, total % 60);
}

const char * category_label(BestiaryCategory category)
{
  switch (category)
  {
    case BestiaryCategory::Boss: return "Jefe";
    case BestiaryCategory::Miniboss: return "Minijefe";
    case BestiaryCategory::Enemy: return "Enemigo";
    case BestiaryCategory::Lore:
    default: return "Relato";
  }
}
}

void GameMenu::_bind_methods()
{
  ClassDB::bind_method(D_METHOD("on_viewport_resized"), &GameMenu::on_viewport_resized);
}

void GameMenu::_ready()
{
  // A paused tree still has to hear the menu that resumes it.
  set_process_mode(PROCESS_MODE_ALWAYS);
  sheet = get_node<Control>("Sheet");
  shade = get_node<Control>("Shade");
  title = get_node<Label>("Sheet/Title");
  subtitle = get_node<Label>("Sheet/Subtitle");
  tab_prev = get_node<KeyButton>("Sheet/TabPrev");
  tab_next = get_node<KeyButton>("Sheet/TabNext");
  tab_left = get_node<Label>("Sheet/TabLeft");
  tab_middle = get_node<Label>("Sheet/TabMiddle");
  tab_right = get_node<Label>("Sheet/TabRight");
  tab_left_plate = get_node<FacetPlate>("Sheet/TabLeft/Plate");
  tab_middle_plate = get_node<FacetPlate>("Sheet/TabMiddle/Plate");
  tab_right_plate = get_node<FacetPlate>("Sheet/TabRight/Plate");
  title_icon = get_node<Control>("Sheet/TitleIcon");
  stencil = get_node<Control>("Sheet/Stencil");
  item_name = get_node<Label>("Sheet/ItemName");
  detail = get_node<Label>("Sheet/Detail");
  hints = get_node<KeyButton>("Sheet/Hints");
  hint_back = get_node<KeyButton>("Sheet/HintBack");
  rows = get_node<VBoxContainer>("Sheet/Rows");
  // Tabs answer the mouse before a click: a hand and a small lift.
  for (Label * tab_label : {tab_left, tab_middle, tab_right})
  {
    tab_label->set_mouse_filter(MOUSE_FILTER_PASS);
    tab_label->set_default_cursor_shape(CURSOR_POINTING_HAND);
    tab_label->connect("mouse_entered", callable_mp(this, &GameMenu::hover_tab).bind(tab_label, true));
    tab_label->connect("mouse_exited", callable_mp(this, &GameMenu::hover_tab).bind(tab_label, false));
  }
  board = get_node<SkillTreeView>("Board");
  grid = get_node<GridContainer>("Sheet/Grid");
  for (ItemSlot *& slot : slots)
  {
    slot = memnew(ItemSlot);
    slot->set_custom_minimum_size(Vector2(SLOT_SIZE, SLOT_SIZE));
    slot->set_mouse_filter(MOUSE_FILTER_IGNORE);
    grid->add_child(slot);
  }
  if (Viewport * vp = get_viewport())
    vp->connect("size_changed", callable_mp(this, &GameMenu::on_viewport_resized));
  set_visible(false);
}

void GameMenu::on_viewport_resized()
{
  place_sheet();
  if (menu.is_open())
  {
    sheet->set_position(sheet_rest);
    if (board->is_visible())
      board->set_position(board_rest);
  }
  if (photo_open)
    layout_photo_viewer();
}

void GameMenu::open(MenuScreen screen)
{
  if (photo_open)
    close_photo_viewer();
  sheet->set_visible(true);
  shade->set_visible(true);
  menu.close();
  menu.open(screen);
  set_visible(true);
  rested = false;
  // Paused at the chapel too: enemies may be near now that opening it no longer sends them back.
  get_tree()->set_pause(screen != MenuScreen::Inventory);
  Input::get_singleton()->set_mouse_mode(Input::MOUSE_MODE_VISIBLE);
  place_sheet();
  refresh();
  slide_sheet(true);
  dim_world(screen != MenuScreen::Inventory);
  get_node<Control>("../Prompt")->set_visible(false); // The player shows it again once unpaused.
  UiSounds::play(this, "Open");
}

void GameMenu::close()
{
  UiSounds::play(this, "Close");
  menu.close();
  slide_sheet(false);
  dim_world(false);
  board->set_visible(false);
  // The HUD comes back faded in, not switched on, after a tree had hidden it.
  Control * panel = get_node<Control>("../Panel");
  if (!panel->is_visible())
  {
    panel->set_modulate(Color(1.f, 1.f, 1.f, 0.f));
    panel->set_visible(true);
    panel->create_tween()->tween_property(panel, "modulate:a", 1.f, HUD_RETURN_TIME);
  }
  get_tree()->set_pause(false);
  Input::get_singleton()->set_default_cursor_shape(Input::CURSOR_ARROW);
  Input::get_singleton()->set_mouse_mode(Input::MOUSE_MODE_CAPTURED);
  closed_tick = Engine::get_singleton()->get_physics_frames();
}

bool GameMenu::holds_input() const
{
  return menu.is_open() || photo_open || Engine::get_singleton()->get_physics_frames() <= closed_tick + 1;
}

void GameMenu::place_sheet()
{
  const Vector2 window = get_viewport_rect().size;
  const float scale = window.y / DESIGN_HEIGHT;
  sheet->set_scale(Vector2(scale, scale));
  // Turned about its center, which also scales about there: the corner moves by what the pivot loses.
  const Vector2 pivot = Vector2(SHEET_WIDTH, DESIGN_HEIGHT) * 0.5f;
  sheet->set_pivot_offset(pivot);
  sheet_rest = Vector2(window.x - SHEET_WIDTH * scale, 0.f) - pivot * (1.f - scale);

  board->set_scale(Vector2(scale, scale));
  board->set_size(Vector2((window.x - SHEET_WIDTH * scale) / scale - BOARD_MARGIN * 2.f, DESIGN_HEIGHT - BOARD_TOP - BOARD_BOTTOM));
  board_rest = Vector2(BOARD_MARGIN, BOARD_TOP) * scale;
}

bool GameMenu::tree_screen() const
{
  return menu.screen() == MenuScreen::Stats || menu.screen() == MenuScreen::Machete;
}

bool GameMenu::handle_tree_input(const Ref<InputEvent> & event)
{
  if (event->is_action_pressed("ui_left") || event->is_action_pressed("move_left"))
    move_on_tree(Vector2(-1.f, 0.f));
  else if (event->is_action_pressed("ui_right") || event->is_action_pressed("move_right"))
    move_on_tree(Vector2(1.f, 0.f));
  else if (event->is_action_pressed("ui_up") || event->is_action_pressed("move_forward"))
    move_on_tree(Vector2(0.f, -1.f));
  else if (event->is_action_pressed("ui_down") || event->is_action_pressed("move_back"))
    move_on_tree(Vector2(0.f, 1.f));
  else
    return false;
  return true;
}

// Arrows and sticks walk the drawing, not the list: the nearest medal that way.
void GameMenu::move_on_tree(const Vector2 & direction)
{
  const int target = board->toward(direction);
  if (target == menu.cursor())
    return;
  menu.move_cursor(target - menu.cursor(), row_count());
  UiSounds::play(this, "Move");
  refresh();
}

void GameMenu::slide_sheet(bool in)
{
  if (sheet_tween.is_valid())
    sheet_tween->kill();
  const float scale = sheet->get_scale().y;
  sheet_tween = create_tween();
  sheet_tween->set_parallel();
  if (in)
  {
    set_visible(true);
    sheet->set_position(sheet_rest + SHEET_ENTRY * scale);
    sheet->set_rotation(SHEET_ENTRY_TILT);
    sheet->set_modulate(Color(1.f, 1.f, 1.f, 0.f));
    sheet_tween->tween_property(sheet, "position", sheet_rest, SHEET_IN_TIME)->set_trans(Tween::TRANS_BACK)->set_ease(Tween::EASE_OUT);
    sheet_tween->tween_property(sheet, "rotation", SHEET_REST_TILT, SHEET_IN_TIME)->set_trans(Tween::TRANS_BACK)->set_ease(Tween::EASE_OUT);
    sheet_tween->tween_property(sheet, "modulate:a", 1.f, SHEET_FADE_TIME);
    shade->set_modulate(Color(1.f, 1.f, 1.f, 0.f));
    sheet_tween->tween_property(shade, "modulate:a", 1.f, SHADE_FADE_TIME);
    return;
  }
  sheet_tween->tween_property(sheet, "position", sheet_rest + SHEET_EXIT * scale, SHEET_OUT_TIME)->set_trans(Tween::TRANS_QUAD)->set_ease(Tween::EASE_IN);
  sheet_tween->tween_property(sheet, "rotation", SHEET_ENTRY_TILT * 0.7f, SHEET_OUT_TIME)->set_trans(Tween::TRANS_QUAD)->set_ease(Tween::EASE_IN);
  sheet_tween->tween_property(sheet, "modulate:a", 0.f, SHEET_OUT_TIME)->set_trans(Tween::TRANS_QUAD)->set_ease(Tween::EASE_IN);
  sheet_tween->tween_property(shade, "modulate:a", 0.f, SHEET_OUT_TIME);
  sheet_tween->chain()->tween_callback(callable_mp(static_cast<CanvasItem *>(this), &CanvasItem::set_visible).bind(false));
}

void GameMenu::dim_world(bool dim)
{
  const Ref<World3D> world_3d = get_viewport()->find_world_3d();
  const Ref<Environment> found = world_3d.is_valid() ? world_3d->get_environment() : Ref<Environment>();
  if (found.is_null())
    return;
  // Only the levels read from here; a dimmed one is never saved, but a second dim must not stack.
  if (dim && world != found)
  {
    world = found;
    world_saturation = world->get_adjustment_saturation();
    world_brightness = world->get_adjustment_brightness();
    world->set_adjustment_enabled(true);
  }
  if (world.is_null())
    return;
  if (world_tween.is_valid())
    world_tween->kill();
  world_tween = create_tween();
  world_tween->set_parallel();
  world_tween->tween_property(world.ptr(), "adjustment_saturation", dim ? world_saturation * DIM_SATURATION : world_saturation, DIM_TIME);
  world_tween->tween_property(world.ptr(), "adjustment_brightness", dim ? world_brightness * DIM_BRIGHTNESS : world_brightness, DIM_TIME);
  if (!dim)
    world.unref();
}

void GameMenu::go_back()
{
  hint_back->press();
  menu.back();
  if (menu.is_open())
  {
    UiSounds::play(this, "Back");
    refresh();
  }
  else
    close();
}

void GameMenu::_unhandled_input(const Ref<InputEvent> & event)
{
  N58::safe_call("GameMenu::_unhandled_input", [&]() {
    if (photo_open)
    {
      const bool past_guard = Time::get_singleton()->get_ticks_msec() >= photo_opened_msec + PHOTO_CLOSE_GUARD_MSEC;
      const InputEventMouseButton * mouse_btn = Object::cast_to<InputEventMouseButton>(*event);
      if (mouse_btn != nullptr && mouse_btn->is_pressed() && past_guard &&
          (mouse_btn->get_button_index() == MOUSE_BUTTON_LEFT || mouse_btn->get_button_index() == MOUSE_BUTTON_RIGHT))
      {
        if (photo_close_hint != nullptr)
          photo_close_hint->press();
        close_photo_viewer();
        get_viewport()->set_input_as_handled();
        return;
      }
      if (event->is_pressed() && !event->is_echo() && past_guard &&
          (event->is_action_pressed("ui_cancel") || event->is_action_pressed("pause") ||
           event->is_action_pressed("ui_accept") || event->is_action_pressed("interact") ||
           event->is_action_pressed("inventory")))
      {
        if (photo_close_hint != nullptr)
          photo_close_hint->press();
        close_photo_viewer();
        get_viewport()->set_input_as_handled();
        return;
      }
      // Consume all input while examining the photograph so gameplay does not move underneath.
      get_viewport()->set_input_as_handled();
      return;
    }

    if (!menu.is_open())
      return;

    if (handle_mouse(event))
    {
      get_viewport()->set_input_as_handled();
      return;
    }

    if (menu.screen() == MenuScreen::Bestiary && handle_bestiary_input(event))
    {
      get_viewport()->set_input_as_handled();
      return;
    }
    if (menu.screen() == MenuScreen::Records && handle_records_input(event))
    {
      get_viewport()->set_input_as_handled();
      return;
    }

    if (event->is_action_pressed("ui_cancel") || event->is_action_pressed("pause"))
      go_back();
    else if (event->is_action_pressed("inventory"))
      close();
    else if (menu.screen() == MenuScreen::Inventory && handle_inventory_input(event))
      refresh();
    else if (menu.screen() == MenuScreen::Options && handle_options_input(event))
      ;
    else if (tree_screen() && handle_tree_input(event))
      ;
    else if (event->is_action_pressed("ui_accept") || event->is_action_pressed("interact"))
      accept();
    else if (event->is_action_pressed("ui_up") || event->is_action_pressed("move_forward"))
      move_row(-1);
    else if (event->is_action_pressed("ui_down") || event->is_action_pressed("move_back"))
      move_row(1);
    else
      return; // Whatever else was pressed, the player's camera may still want it.

    get_viewport()->set_input_as_handled();
  });
}

bool GameMenu::handle_inventory_input(const Ref<InputEvent> & event)
{
  if (event->is_action_pressed("ui_left") || event->is_action_pressed("move_left"))
    move_in_grid(-1);
  else if (event->is_action_pressed("ui_right") || event->is_action_pressed("move_right"))
    move_in_grid(1);
  else if (event->is_action_pressed("ui_up") || event->is_action_pressed("move_forward"))
    move_in_grid(-GRID_COLUMNS);
  else if (event->is_action_pressed("ui_down") || event->is_action_pressed("move_back"))
    move_in_grid(GRID_COLUMNS);
  else if (event->is_action_pressed("menu_prev"))
    next_tab(-1);
  else if (event->is_action_pressed("menu_next"))
    next_tab(1);
  else if (event->is_action_pressed("use_item"))
  {
    hints->press();
    next_sort();
  }
  else
    return false;
  return true;
}

bool GameMenu::handle_options_input(const Ref<InputEvent> & event)
{
  if (event->is_action_pressed("ui_left") || event->is_action_pressed("move_left"))
    adjust_option(-1);
  else if (event->is_action_pressed("ui_right") || event->is_action_pressed("move_right"))
    adjust_option(1);
  else
    return false;
  return true;
}

void GameMenu::adjust_option(int direction)
{
  UiSounds::play(this, GameSettings::step(menu.cursor(), direction) ? "Adjust" : "Deny");
  FacetPlate::set_row_value(rows, menu.cursor(), GameSettings::row_value(menu.cursor()));
}

// Rows stay alive here, so the one left and the one reached can play their tween.
void GameMenu::move_row(int step)
{
  if (row_count() == 0)
    return;
  const int from = menu.cursor();
  if (menu.screen() == MenuScreen::Inventory || tree_screen() ||
      menu.screen() == MenuScreen::Bestiary || menu.screen() == MenuScreen::Records)
  {
    // Redraw so the selected slot, medal, bestiary entry or record updates its detail panel and scroll window at once.
    menu.move_cursor(step, row_count());
    refresh();
  }
  else
  {
    FacetPlate::select_row(rows, menu.cursor(), false);
    menu.move_cursor(step, row_count());
    FacetPlate::select_row(rows, menu.cursor(), true);
    if (menu.screen() == MenuScreen::Shop || menu.screen() == MenuScreen::ShopBuy || menu.screen() == MenuScreen::ShopSell)
      update_shop_detail();
  }
  if (menu.cursor() != from)
    UiSounds::play(this, "Move");
}

void GameMenu::next_tab(int step)
{
  (step < 0 ? tab_prev : tab_next)->press();
  show_tab(static_cast<ItemKind>((static_cast<int>(tab) + step + INVENTORY_TABS) % INVENTORY_TABS));
}

void GameMenu::show_tab(ItemKind kind)
{
  if (kind != tab)
    UiSounds::play(this, "Tab");
  tab = kind;
}

void GameMenu::next_sort()
{
  sort_mode = static_cast<InventorySort>((static_cast<int>(sort_mode) + 1) % INVENTORY_SORTS);
  UiSounds::play(this, "Tab");
}

bool GameMenu::handle_mouse(const Ref<InputEvent> & event)
{
  const InputEventMouse * mouse = Object::cast_to<InputEventMouse>(*event);
  if (mouse == nullptr)
    return false;

  const Vector2 at = mouse->get_position();
  const int entry = entry_at(at);
  if (entry != NO_ENTRY && entry != menu.cursor())
    move_row(entry - menu.cursor());
  const bool over_tree_action = tree_screen() && rows->get_child_count() > 0 &&
                                Object::cast_to<Control>(rows->get_child(0))->get_global_rect().has_point(at);
  const bool over_hint = hints->is_visible() && !hints->is_disabled() &&
                         hints->get_global_transform().xform(hints->plate_rect()).has_point(at);
  const bool over_back = hint_back->is_visible() &&
                         hint_back->get_global_transform().xform(hint_back->plate_rect()).has_point(at);
  // A hand over anything that answers a click, as on any other button.
  Input::get_singleton()->set_default_cursor_shape(
    (entry != NO_ENTRY || over_tree_action || over_hint || over_back) ? Input::CURSOR_POINTING_HAND : Input::CURSOR_ARROW);

  const InputEventMouseButton * button = Object::cast_to<InputEventMouseButton>(*event);
  if (button == nullptr || !button->is_pressed())
    return true;
  if (button->get_button_index() == MOUSE_BUTTON_WHEEL_UP &&
      (menu.screen() == MenuScreen::Bestiary || menu.screen() == MenuScreen::Records))
  {
    move_row(-1);
    return true;
  }
  if (button->get_button_index() == MOUSE_BUTTON_WHEEL_DOWN &&
      (menu.screen() == MenuScreen::Bestiary || menu.screen() == MenuScreen::Records))
  {
    move_row(1);
    return true;
  }
  if (button->get_button_index() == MOUSE_BUTTON_RIGHT)
    go_back();
  else if (button->get_button_index() == MOUSE_BUTTON_LEFT)
    click(at, entry);
  return true;
}

void GameMenu::click(const Vector2 & at, int entry)
{
  const bool inventory = menu.screen() == MenuScreen::Inventory;
  if (hint_back->is_visible() && hint_back->get_global_transform().xform(hint_back->plate_rect()).has_point(at))
    go_back();
  else if (hints->is_visible() && hints->get_global_transform().xform(hints->plate_rect()).has_point(at))
  {
    if (inventory && hints->get_text().begins_with("R  "))
    {
      hints->press();
      next_sort();
    }
    else if (menu.screen() == MenuScreen::Bestiary)
    {
      hints->press();
      next_bestiary_sort(1);
      return;
    }
    else if (menu.screen() == MenuScreen::Records)
    {
      hints->press();
      next_record_sort(1);
      return;
    }
    else if (menu.screen() != MenuScreen::Options && menu.screen() != MenuScreen::Controls)
    {
      accept();
      return;
    }
  }
  else if (inventory && tab_prev->get_global_rect().has_point(at))
    next_tab(-1);
  else if (inventory && tab_next->get_global_rect().has_point(at))
    next_tab(1);
  else if (inventory && tab_left->get_global_rect().has_point(at))
    show_tab(ItemKind::Consumable);
  else if (inventory && tab_middle->get_global_rect().has_point(at))
    show_tab(ItemKind::Collectible);
  else if (inventory && tab_right->get_global_rect().has_point(at))
    show_tab(ItemKind::Weapon);
  else if (menu.screen() == MenuScreen::Options)
  {
    if (entry == NO_ENTRY)
      return;
    if (GameSettings::is_toggle(entry))
      adjust_option(1);
    else if (const int direction = GameSettings::click_direction(Object::cast_to<Control>(rows->get_child(entry))->get_global_rect(), at.x))
      adjust_option(direction);
    return;
  }
  else if (tree_screen() && rows->get_child_count() > 0 &&
           Object::cast_to<Control>(rows->get_child(0))->get_global_rect().has_point(at))
  {
    accept();
    return;
  }
  else if (entry != NO_ENTRY)
  {
    accept();
    return;
  }
  else
    return;

  if (menu.is_open())
    refresh();
}

int GameMenu::entry_at(const Vector2 & at) const
{
  if (menu.screen() == MenuScreen::Controls)
    return NO_ENTRY;

  if (menu.screen() == MenuScreen::Inventory)
  {
    const int count = row_count();
    for (int i = 0; i < count && i < GRID_SLOTS; ++i)
      if (slots[i]->get_global_rect().has_point(at))
        return i;
    return NO_ENTRY;
  }

  if (tree_screen())
  {
    const int medal = board->entry_at(at);
    return medal < 0 ? NO_ENTRY : medal;
  }

  const int scroll_offset = menu.screen() == MenuScreen::Bestiary ? bestiary_scroll
                          : (menu.screen() == MenuScreen::Records ? records_scroll : 0);
  for (int i = 0; i < rows->get_child_count(); ++i)
    if (Object::cast_to<Control>(rows->get_child(i))->get_global_rect().has_point(at))
      return i + scroll_offset;
  return NO_ENTRY;
}

// A grid stops at its edges: wrapping around a half-full row lands on an unrelated slot.
void GameMenu::move_in_grid(int step)
{
  const int count = row_count();
  const int target = menu.cursor() + step;
  if (target < 0 || target >= count)
    return;
  menu.move_cursor(step, count);
  UiSounds::play(this, "Move");
}

Designar::DynArray<ItemStack> GameMenu::tab_stacks() const
{
  const ItemCatalog & catalog = ItemCatalog::instance();
  const Designar::DynArray<ItemStack> stacks = player->progress().inventory().sorted(sort_mode);
  Designar::DynArray<ItemStack> shown;
  for (int i = 0; i < static_cast<int>(stacks.size()); ++i)
    if (tab_of(catalog[stacks[i].item].kind) == tab)
      shown.append(stacks[i]);
  return shown;
}

int GameMenu::row_count() const
{
  switch (menu.screen())
  {
    case MenuScreen::Chapel:
      return player->has_chapel_teleport() ? CHAPEL_ROWS + 1 : CHAPEL_ROWS;
    case MenuScreen::Stats:
      return STAT_COUNT * PlayerStats::MAX_LEVEL;
    case MenuScreen::Pause:
      return PAUSE_ROWS;
    case MenuScreen::Bestiary:
      return Bestiary::catalog().size();
    case MenuScreen::Records:
      return cached_records.count();
    case MenuScreen::Options:
      return GameSettings::ROWS;
    case MenuScreen::Controls:
      return 0;
    case MenuScreen::Confirm:
      return CONFIRM_ROWS;
    case MenuScreen::Shop:
      return SHOP_ROWS;
    case MenuScreen::ShopBuy:
      return static_cast<int>(player->progress().shop_stock().size());
    case MenuScreen::ShopSell:
      return static_cast<int>(sellable().size());
    case MenuScreen::Machete:
      return SKILL_ROWS;
    default:
      return static_cast<int>(tab_stacks().size());
  }
}

void GameMenu::accept()
{
  if (menu.screen() == MenuScreen::Controls || menu.screen() == MenuScreen::Bestiary || menu.screen() == MenuScreen::Records)
    return;
  hints->press();
  switch (menu.screen())
  {
    case MenuScreen::Chapel:
    {
      const bool can_teleport = player->has_chapel_teleport();
      const int leave_row = can_teleport ? CHAPEL_ROWS : ROW_LEAVE;
      if (menu.cursor() == leave_row)
      {
        close();
        return;
      }
      if (can_teleport && menu.cursor() == ROW_LEAVE)
      {
        UiSounds::play(this, "Accept");
        menu.close();
        dim_world(false);
        board->set_visible(false);
        set_visible(false);
        player->teleport_from_chapel();
        return;
      }
      if (menu.cursor() == ROW_REST)
      {
        rest();
        break;
      }
      menu.open(menu.cursor() == ROW_LEVEL_UP ? MenuScreen::Stats : MenuScreen::Inventory);
      UiSounds::play(this, "Accept");
      break;
    }
    case MenuScreen::Stats:
      accept_stat();
      return;
    case MenuScreen::Pause:
      accept_pause();
      return;
    case MenuScreen::Options:
      if (GameSettings::is_toggle(menu.cursor()))
        adjust_option(1);
      return;
    case MenuScreen::Controls:
      return;
    case MenuScreen::Confirm:
      accept_confirm();
      return;
    case MenuScreen::Shop:
      accept_shop();
      return;
    case MenuScreen::ShopBuy:
      if (row_count() > 0)
        UiSounds::play(this, player->buy(player->progress().shop_stock()[menu.cursor()]) ? "Accept" : "Deny");
      break;
    case MenuScreen::ShopSell:
      if (row_count() > 0)
        UiSounds::play(this, player->sell(sellable()[menu.cursor()].item) ? "Accept" : "Deny");
      break;
    case MenuScreen::Machete:
      accept_skill();
      return;
    case MenuScreen::Inventory:
      if (row_count() > 0)
      {
        const ItemId chosen = tab_stacks()[menu.cursor()].item;
        const ItemKind kind = ItemCatalog::instance()[chosen].kind;
        if (chosen == ItemCatalog::PHOTO)
        {
          open_photo_viewer();
          return;
        }
        if (kind == ItemKind::Outfit)
          UiSounds::play(this, player->wear(chosen) ? "Accept" : "Deny");
        else if (PlayerProgress::is_keepsake(chosen))
          UiSounds::play(this, player->carry(chosen) ? "Accept" : "Deny");
        else if (kind == ItemKind::Consumable)
          UiSounds::play(this, player->select_quick_item(chosen) ? "Accept" : "Deny");
      }
      break;
    default:
      break;
  }
  refresh();
}

void GameMenu::accept_shop()
{
  if (menu.cursor() == ROW_SHOP_LEAVE)
  {
    close();
    return;
  }
  if (menu.cursor() == ROW_SHOP_TALK)
  {
    close();
    player->talk_to_merchant();
    return;
  }
  const MenuScreen screens[] = {MenuScreen::ShopBuy, MenuScreen::ShopSell, MenuScreen::Machete};
  menu.open(screens[menu.cursor()]);
  UiSounds::play(this, "Accept");
  refresh();
}

Designar::DynArray<ItemStack> GameMenu::sellable() const
{
  const ItemCatalog & catalog = ItemCatalog::instance();
  const Designar::DynArray<ItemStack> stacks = player->progress().inventory().sorted(InventorySort::Value);
  Designar::DynArray<ItemStack> shown;
  for (int i = 0; i < static_cast<int>(stacks.size()); ++i)
    if (catalog[stacks[i].item].kind == ItemKind::Collectible && stacks[i].item != ItemCatalog::PHOTO)
      shown.append(stacks[i]);
  return shown;
}

// Once per visit: each rest is a day of inflation, so a second press must not cost another.
void GameMenu::rest()
{
  UiSounds::play(this, rested ? "Deny" : "Accept");
  if (!rested)
    player->rest();
  rested = true;
}

void GameMenu::refresh()
{
  hints->set_visible(true);
  hints->set_disabled(false);
  subtitle->set_text(String());
  for (int i = rows->get_child_count() - 1; i >= 0; --i)
  {
    Node * row = rows->get_child(i);
    rows->remove_child(row);
    row->queue_free();
  }

  const bool inventory = menu.screen() == MenuScreen::Inventory;
  rows->set_visible(!inventory);
  grid->set_visible(inventory);
  show_tabs(inventory);
  title_icon->set_visible(menu.screen() == MenuScreen::Chapel);
  const bool tree = tree_screen();
  if (tree && !board->is_visible())
  {
    // Slides in from the left, opposite the sheet.
    if (board_tween.is_valid())
      board_tween->kill();
    board->set_position(board_rest + BOARD_ENTRY * board->get_scale().y);
    board->set_modulate(Color(1.f, 1.f, 1.f, 0.f));
    board_tween = create_tween();
    board_tween->set_parallel();
    board_tween->tween_property(board, "position", board_rest, BOARD_IN_TIME)->set_trans(Tween::TRANS_BACK)->set_ease(Tween::EASE_OUT);
    board_tween->tween_property(board, "modulate:a", 1.f, BOARD_IN_TIME * 0.5f);
  }
  board->set_visible(tree);
  // The board covers the corner of the bars, so they step aside while it is up.
  get_node<Control>("../Panel")->set_visible(!tree);
  stencil->set_visible(menu.screen() == MenuScreen::Pause || menu.screen() == MenuScreen::Options || menu.screen() == MenuScreen::Confirm);
  item_name->set_text(String());

  switch (menu.screen())
  {
    case MenuScreen::Chapel:
      show_chapel();
      break;
    case MenuScreen::Stats:
      show_stats();
      break;
    case MenuScreen::Pause:
      show_pause();
      break;
    case MenuScreen::Bestiary:
      show_bestiary();
      break;
    case MenuScreen::Records:
      show_records();
      break;
    case MenuScreen::Options:
      show_options();
      break;
    case MenuScreen::Controls:
      show_controls();
      break;
    case MenuScreen::Confirm:
      show_confirm();
      break;
    case MenuScreen::Shop:
      show_shop();
      break;
    case MenuScreen::ShopBuy:
      show_shop_buy();
      break;
    case MenuScreen::ShopSell:
      show_shop_sell();
      break;
    case MenuScreen::Machete:
      show_machete();
      break;
    default:
      show_inventory();
      break;
  }
  place_detail();
}

// The description sits right under the list, or where the grid ends when there is no list.
void GameMenu::place_detail()
{
  if (tree_screen())
  {
    item_name->set_position(Vector2(item_name->get_position().x, TREE_NAME_TOP));
    detail->set_position(Vector2(detail->get_position().x, TREE_DETAIL_TOP));
    detail->set_size(Vector2(detail->get_size().x, MAX(120.f, 960.f - TREE_DETAIL_TOP)));
    return;
  }
  const bool has_heading = !item_name->get_text().is_empty();
  if (rows->is_visible())
  {
    const float below_rows = ROWS_TOP + rows->get_child_count() * ROW_PITCH + DETAIL_GAP;
    if (has_heading)
    {
      item_name->set_position(Vector2(item_name->get_position().x, below_rows));
      const float detail_y = below_rows + 44.f;
      detail->set_position(Vector2(detail->get_position().x, detail_y));
      detail->set_size(Vector2(detail->get_size().x, MAX(100.f, 960.f - detail_y)));
    }
    else
    {
      item_name->set_position(Vector2(item_name->get_position().x, ITEM_NAME_TOP));
      detail->set_position(Vector2(detail->get_position().x, below_rows));
      detail->set_size(Vector2(detail->get_size().x, MAX(100.f, 960.f - below_rows)));
    }
    return;
  }
  item_name->set_position(Vector2(item_name->get_position().x, ITEM_NAME_TOP));
  detail->set_position(Vector2(detail->get_position().x, DETAIL_TOP));
  detail->set_size(Vector2(detail->get_size().x, MAX(120.f, 960.f - DETAIL_TOP)));
}

void GameMenu::show_tabs(bool visible)
{
  tab_left->set_visible(visible);
  tab_middle->set_visible(visible);
  tab_right->set_visible(visible);
  tab_prev->set_visible(visible);
  tab_next->set_visible(visible);
  tab_left->set_text("Consumibles");
  tab_middle->set_text("Coleccionables");
  tab_right->set_text("Equipo");
  paint_tab(tab_left, tab_left_plate, tab == ItemKind::Consumable);
  paint_tab(tab_middle, tab_middle_plate, tab == ItemKind::Collectible);
  paint_tab(tab_right, tab_right_plate, tab == ItemKind::Weapon);
}

void GameMenu::paint_tab(Label * label, FacetPlate * plate, bool active)
{
  const bool was_active = plate->get_style() == FacetPlate::STYLE_SELECTED;
  plate->set_style(active ? FacetPlate::STYLE_SELECTED : FacetPlate::STYLE_STRIP);
  plate->set_offset(SIDE_BOTTOM, 0.f);
  label->add_theme_color_override("font_color", UiPalette::ON_PAINT);
  label->add_theme_color_override("font_outline_color", UiPalette::INK);
  label->add_theme_constant_override("outline_size", active ? 5 : 0);
  if (active && !was_active)
  {
    label->set_pivot_offset(label->get_size() * 0.5f);
    Facet::pop(*label, 1.f);
  }
}

void GameMenu::hover_tab(Label * label, bool on)
{
  label->set_pivot_offset(label->get_size() * 0.5f);
  const float lift = on ? TAB_HOVER_SCALE : 1.f;
  label->create_tween()->tween_property(label, "scale", Vector2(lift, lift), TAB_HOVER_TIME)->set_trans(Tween::TRANS_BACK)->set_ease(Tween::EASE_OUT);
  // The painted strip catches the light too, so the lift reads on a small tab.
  label->get_node<CanvasItem>("Plate")->set_self_modulate(on ? TAB_HOVER_LIGHT : Color(1.f, 1.f, 1.f));
  if (on)
    UiSounds::play(this, "Move");
}

void GameMenu::add_row(const String & value, bool selected, const String & right, bool locked)
{
  FacetPlate::add_row(rows, value, selected, right, locked);
}

void GameMenu::accept_pause()
{
  if (menu.cursor() == ROW_RESUME)
  {
    close();
    return;
  }
  UiSounds::play(this, "Accept");
  if (menu.cursor() == ROW_BESTIARY)
  {
    bestiary_scroll = 0;
    menu.open(MenuScreen::Bestiary);
  }
  else if (menu.cursor() == ROW_RECORDS)
  {
    records_scroll = 0;
    BossRecordsFile::read(cached_records);
    menu.open(MenuScreen::Records);
  }
  else if (menu.cursor() == ROW_CONTROLS)
    menu.open(MenuScreen::Controls);
  else if (menu.cursor() == ROW_OPTIONS)
    menu.open(MenuScreen::Options);
  else
    menu.open(MenuScreen::Confirm);
  refresh();
}

void GameMenu::accept_confirm()
{
  if (menu.cursor() == 0)
  {
    go_back();
    return;
  }
  UiSounds::play(this, "Accept");
  leave_to_title();
}

// Everything that matters was saved when it happened, so there is nothing to write here.
void GameMenu::leave_to_title()
{
  menu.close();
  get_tree()->set_pause(false);
  // Deferred: changing now takes this node out of the tree while it still handles the key.
  get_tree()->call_deferred("change_scene_to_file", TITLE_SCENE);
}

void GameMenu::show_pause()
{
  title->set_text("Pausa");
  detail->set_text(String());
  add_row("Continuar", menu.cursor() == ROW_RESUME);
  add_row("Bestiario", menu.cursor() == ROW_BESTIARY);
  add_row(text("Récords"), menu.cursor() == ROW_RECORDS);
  add_row("Controles", menu.cursor() == ROW_CONTROLS);
  add_row("Opciones", menu.cursor() == ROW_OPTIONS);
  add_row("Salir al inicio", menu.cursor() == ROW_TO_TITLE);
  hints->set_text("E  aceptar");
  hint_back->set_text("Esc  continuar");
}

void GameMenu::next_bestiary_sort(int step)
{
  bestiary_sort = static_cast<BestiarySort>((static_cast<int>(bestiary_sort) + step + BESTIARY_SORTS) % BESTIARY_SORTS);
  bestiary_scroll = 0;
  UiSounds::play(this, "Tab");
  refresh();
}

void GameMenu::next_record_sort(int step)
{
  record_sort = static_cast<RecordSort>((static_cast<int>(record_sort) + step + RECORD_SORTS) % RECORD_SORTS);
  records_scroll = 0;
  UiSounds::play(this, "Tab");
  refresh();
}

Designar::DynArray<int> GameMenu::sorted_bestiary() const
{
  const Bestiary & bestiary = Bestiary::catalog();
  Designar::DynArray<bool> unlocked;
  for (int i = 0; i < bestiary.size(); ++i)
    unlocked.append(player != nullptr ? player->is_bestiary_unlocked(i) : !bestiary.is_beast(i));
  return bestiary.sorted(bestiary_sort, unlocked);
}

bool GameMenu::handle_bestiary_input(const Ref<InputEvent> & event)
{
  if (event->is_action_pressed("use_item") || event->is_action_pressed("menu_next"))
  {
    hints->press();
    next_bestiary_sort(1);
    return true;
  }
  if (event->is_action_pressed("menu_prev"))
  {
    hints->press();
    next_bestiary_sort(-1);
    return true;
  }
  return false;
}

bool GameMenu::handle_records_input(const Ref<InputEvent> & event)
{
  if (event->is_action_pressed("use_item") || event->is_action_pressed("menu_next"))
  {
    hints->press();
    next_record_sort(1);
    return true;
  }
  if (event->is_action_pressed("menu_prev"))
  {
    hints->press();
    next_record_sort(-1);
    return true;
  }
  return false;
}

void GameMenu::show_bestiary()
{
  const Bestiary & bestiary = Bestiary::catalog();
  const Designar::DynArray<int> order = sorted_bestiary();
  const int total = static_cast<int>(order.size());
  menu.keep_cursor_within(total);

  if (menu.cursor() < bestiary_scroll)
    bestiary_scroll = menu.cursor();
  else if (menu.cursor() >= bestiary_scroll + BESTIARY_MAX_VISIBLE)
    bestiary_scroll = menu.cursor() - BESTIARY_MAX_VISIBLE + 1;
  const int max_scroll = MAX(0, total - BESTIARY_MAX_VISIBLE);
  bestiary_scroll = CLAMP(bestiary_scroll, 0, max_scroll);

  int unlocked_beasts = 0;
  for (int i = 0; i < bestiary.size(); ++i)
    if (bestiary.is_beast(i) && player != nullptr && player->is_bestiary_unlocked(i))
      ++unlocked_beasts;

  title->set_text("Bestiario");
  subtitle->set_text(vformat(
    text("Orden: %s  ·  Descubiertas: %d/%d"),
    text(BESTIARY_SORT_NAMES[static_cast<int>(bestiary_sort)]),
    unlocked_beasts,
    bestiary.beast_count()));

  const int visible_end = MIN(total, bestiary_scroll + BESTIARY_MAX_VISIBLE);
  for (int i = bestiary_scroll; i < visible_end; ++i)
  {
    const int entry_id = order[static_cast<Designar::nat_t>(i)];
    const BestiaryEntry & e = bestiary[entry_id];
    const bool unlocked = player != nullptr ? player->is_bestiary_unlocked(entry_id) : !bestiary.is_beast(entry_id);
    if (!unlocked)
    {
      add_row("???", menu.cursor() == i, "?", true);
    }
    else
    {
      String tag;
      if (e.category == BestiaryCategory::Boss)
        tag = vformat(text("Jefe · %d HP"), e.max_health);
      else if (e.category == BestiaryCategory::Miniboss)
        tag = vformat(text("Minijefe · %d HP"), e.max_health);
      else if (e.max_health > 0)
        tag = vformat("%d HP", e.max_health);
      else
        tag = text("Relato");
      add_row(text(e.name), menu.cursor() == i, tag, false);
    }
  }

  if (total > 0)
  {
    const int cur_id = order[static_cast<Designar::nat_t>(menu.cursor())];
    const BestiaryEntry & cur = bestiary[cur_id];
    const bool cur_unlocked = player != nullptr ? player->is_bestiary_unlocked(cur_id) : !bestiary.is_beast(cur_id);
    if (!cur_unlocked)
    {
      item_name->set_text(text("Criatura desconocida"));
      detail->set_text(vformat(
        text("Tipo: %s\nDerrota a esta criatura en combate para desbloquear su ficha en el bestiario."),
        text(category_label(cur.category))));
    }
    else
    {
      String info = vformat(text("Zona: %s\n"), text(cur.zone));
      if (cur.max_health > 0)
        info += vformat(text("Vida: %d  ·  Recompensa: %d lochas\n"), cur.max_health, cur.reward_lochas);
      info += vformat(text("Clave: %s\n%s"), text(cur.weakness), text(cur.lore));
      detail->set_text(info);
    }
  }
  hints->set_text(vformat(text("R  orden: %s"), text(BESTIARY_SORT_NAMES[static_cast<int>(bestiary_sort)])));
  hint_back->set_text("Esc  volver");
}

void GameMenu::show_records()
{
  const Designar::DynArray<BossRecord> list = cached_records.sorted(record_sort);
  const int total = static_cast<int>(list.size());
  menu.keep_cursor_within(total);

  if (menu.cursor() < records_scroll)
    records_scroll = menu.cursor();
  else if (menu.cursor() >= records_scroll + RECORDS_MAX_VISIBLE)
    records_scroll = menu.cursor() - RECORDS_MAX_VISIBLE + 1;
  const int max_scroll = MAX(0, total - RECORDS_MAX_VISIBLE);
  records_scroll = CLAMP(records_scroll, 0, max_scroll);

  title->set_text(text("Récords de jefes"));
  const char * count_word = total == 1 ? "registro" : "registros";
  subtitle->set_text(vformat(text("Orden: %s  ·  %d %s"), text(RECORD_SORT_NAMES[static_cast<int>(record_sort)]), total, text(count_word)));

  if (total == 0)
  {
    detail->set_text(text("Aún no has derrotado a ningún jefe. Vence a Güino o a El Silbón para registrar tu marca."));
  }
  else
  {
    const int visible_end = MIN(total, records_scroll + RECORDS_MAX_VISIBLE);
    for (int i = records_scroll; i < visible_end; ++i)
    {
      const BossRecord & r = list[static_cast<Designar::nat_t>(i)];
      const String label = vformat("#%d  %s", i + 1, text(r.boss_id.c_str()));
      const String metric = record_sort == RecordSort::Fastest
        ? format_duration(r.duration_sec)
        : (record_sort == RecordSort::LeastDamage ? vformat(text("%d daño"), r.damage_taken) : vformat("%d pts", r.score));
      add_row(label, menu.cursor() == i, metric);
    }
    const BossRecord & cur = list[static_cast<Designar::nat_t>(menu.cursor())];
    const int global_rank = cached_records.rank_of(cur);
    String stats = vformat(
      text("Posición: #%d de %d  ·  Puntaje: %d pts\nTiempo: %s  ·  Daño recibido: %d\nMuertes: %d"),
      global_rank, total, cur.score, format_duration(cur.duration_sec), cur.damage_taken, cur.deaths);
    if (cur.damage_taken == 0)
      stats += text("\n¡Combate sin recibir daño!");
    detail->set_text(stats);
  }
  hints->set_text(vformat(text("R  orden: %s"), text(RECORD_SORT_NAMES[static_cast<int>(record_sort)])));
  hint_back->set_text("Esc  volver");
}

void GameMenu::show_options()
{
  title->set_text("Opciones");
  detail->set_text(String());
  for (int row = 0; row < GameSettings::ROWS; ++row)
    add_row(GameSettings::row_name(row), menu.cursor() == row, GameSettings::row_value(row));
  hints->set_text("A / D  ajustar");
  hint_back->set_text("Esc  volver");
}

void GameMenu::show_controls()
{
  title->set_text("Controles");
  subtitle->set_text(text("Teclado y ratón"));
  add_row(text("Moverse"), false, "WASD");
  add_row(text("Esquivar / Correr"), false, "Shift");
  add_row(text("Saltar"), false, "Espacio");
  add_row(text("Golpe rápido / fuerte"), false, "Clic izq. / der.");
  add_row(text("Fijar enemigo"), false, "Q");
  add_row(text("Hablar / Capilla"), false, "E");
  add_row(text("Usar objeto / Cambiar"), false, "R  /  F");
  add_row(text("Abrir bolso"), false, "I");
  add_row(text("Ver guía rápida"), false, "H");
  if (player != nullptr)
  {
    const bool has_throw = player->progress().has_skill(MacheteSkill::THROW);
    const bool has_rage = player->progress().has_skill(MacheteSkill::RAGE);
    if (has_throw && has_rage)
      add_row(text("Machete / Arrechera"), false, "G  /  V");
    else if (has_throw)
      add_row(text("Lanzar machete"), false, "G");
    else if (has_rage)
      add_row(text("Activar Arrechera"), false, "V");
  }
  detail->set_text(text("Esc: pausa  ·  En menús también puedes usar el ratón."));
  hints->set_visible(false);
  hint_back->set_text("Esc  volver");
}

void GameMenu::show_confirm()
{
  title->set_text(text("¿Salir al inicio?"));
  detail->set_text(text("Tu progreso guardado se mantiene."));
  add_row(text("Seguir jugando"), menu.cursor() == 0);
  add_row(text("Salir al inicio"), menu.cursor() == 1);
  hints->set_text("E  elegir");
  hint_back->set_text("Esc  volver");
}

void GameMenu::show_chapel()
{
  const PlayerProgress & progress = player->progress();
  const Zone zone = player->chapel_zone();
  const int rate = progress.exchange_rate(zone);
  title->set_text("Capilla");
  subtitle->set_text(vformat(text("Día %d  ·  tasa ×%d,%02d"), progress.day(), rate / 100, rate % 100));
  if (!rested)
    detail->set_text(text("El lugar sigue a salvo."));
  else if (progress.devalued_today(zone))
    detail->set_text(text("Pasó un día. La locha perdió valor."));
  else
    detail->set_text(text("Pasó un día. Los enemigos volvieron a su sitio."));
  const bool can_teleport = player->has_chapel_teleport();
  const int leave_row = can_teleport ? CHAPEL_ROWS : ROW_LEAVE;
  add_row("Descansar", menu.cursor() == ROW_REST);
  add_row("Subir de nivel", menu.cursor() == ROW_LEVEL_UP);
  add_row("Inventario", menu.cursor() == ROW_INVENTORY);
  if (can_teleport)
    add_row(player->chapel_teleport_label(), menu.cursor() == ROW_LEAVE);
  add_row("Salir", menu.cursor() == leave_row);
  hints->set_text("E  aceptar");
  hint_back->set_text("Esc  salir");
}

// Three branches from the hero; each lead stat forks into its own levels and a second stat.
void GameMenu::show_stats()
{
  const PlayerProgress & progress = player->progress();
  const PlayerStats & stats = progress.stats();
  const Designar::DynArray<SkillSlot> slots = PlayerStats::tree().layout();
  Designar::DynArray<SkillTreeView::Entry> entries;
  for (Designar::nat_t i = 1; i < slots.size(); ++i)
  {
    const Stat stat = PlayerStats::stat_of(slots[i].id);
    const int level = PlayerStats::level_of(slots[i].id);
    const int reached = stats.level(stat);
    const bool next = level == reached + 1 && stats.opened(stat);
    const SkillTreeView::State state = level <= reached ? SkillTreeView::LEARNED : (next ? SkillTreeView::AVAILABLE : SkillTreeView::LOCKED);
    const int index = static_cast<int>(stat);
    // The first medal of a stat carries its icon and name; the rest only their rank.
    const String name = level == 1 ? text(STAT_TITLES[index]) : String();
    SkillTreeView::Entry entry{slots[i], name, text(NUMERALS[level - 1]), level == 1 ? Facet::skill_icon(STAT_KEYS[index]) : Ref<Texture2D>(), state};
    entry.tip = vformat("%s  %s\n", text(STAT_NAMES[index]), text(NUMERALS[level - 1])) + tip_status(state, text("Subir"), progress.stat_cost(player->chapel_zone()), stats.opened(stat) ? text("Sube antes el nivel de arriba") : text("Se abre con el primer nivel"));
    entries.append(entry);
  }
  PackedStringArray titles;
  for (int group = 0; group < STAT_GROUPS; ++group)
    titles.push_back(text(STAT_GROUP_TITLES[group]));
  const SkillTreeView::Entry hero{slots[0], vformat(text("Nivel %d"), stats.total_levels()), vformat("%d", stats.total_levels()), Ref<Texture2D>(), SkillTreeView::LEARNED};
  board->show_tree(hero, entries, titles, menu.cursor());

  const SkillTreeView::Entry & chosen = entries[menu.cursor()];
  const Stat stat = PlayerStats::stat_of(chosen.slot.id);
  const int index = static_cast<int>(stat);
  title->set_text("Subir de nivel");
  item_name->set_text(vformat("%s  %s", text(STAT_NAMES[index]), text(NUMERALS[PlayerStats::level_of(chosen.slot.id) - 1])));
  show_skill_status(chosen.state, text("Subir"), progress.stat_cost(player->chapel_zone()));
  String needs;
  if (chosen.state == SkillTreeView::LOCKED)
    needs = stats.opened(stat) ? text("Sube antes el nivel de arriba.\n") : text("Se abre con el primer nivel de la rama.\n");
  detail->set_text(text(STAT_DETAILS[index]) + "\n" + needs + text("Cada nivel cuesta más que el anterior, en cualquier rama.\n") + vformat(text("Tienes: %d lochas"), progress.lochas()));
  hints->set_text("E  subir");
  hint_back->set_text("Esc  volver");
}

void GameMenu::accept_stat()
{
  const int node = PlayerStats::tree().layout()[menu.cursor() + 1].id;
  const Stat stat = PlayerStats::stat_of(node);
  const int level = PlayerStats::level_of(node);
  // Only the next level of a branch can be bought, whichever medal of it is picked.
  const bool raised = level == player->progress().stats().level(stat) + 1 && player->raise_stat(stat);
  UiSounds::play(this, raised ? "Accept" : "Deny");
  refresh();
  if (raised)
    board->celebrate(menu.cursor());
}

// The strip under the title: what this medal is, and its price when it can be bought.
void GameMenu::show_skill_status(int state, const String & action, int price)
{
  hints->set_disabled(state != SkillTreeView::AVAILABLE);
  if (state == SkillTreeView::LEARNED)
    add_row(text("Aprendido"), false);
  else if (state == SkillTreeView::AVAILABLE)
    add_row(action, true, vformat(text("%d lochas"), price));
  else
    add_row(text("Bloqueado"), false, text("—"));
}

void GameMenu::show_inventory()
{
  const ItemCatalog & catalog = ItemCatalog::instance();
  const Designar::DynArray<ItemStack> stacks = tab_stacks();
  const int count = static_cast<int>(stacks.size());
  menu.keep_cursor_within(count);

  title->set_text("Inventario");
  const ItemId in_hand_item = player->progress().quick_slots().current();
  for (int i = 0; i < GRID_SLOTS; ++i)
  {
    const bool filled = i < count;
    const bool marked = filled && (player->progress().worn() == stacks[i].item ||
                                   player->progress().keepsake() == stacks[i].item ||
                                   (catalog[stacks[i].item].kind == ItemKind::Consumable && in_hand_item == stacks[i].item));
    slots[i]->show_item(filled ? stacks[i].item : NO_ITEM, filled ? stacks[i].count : 0, filled && i == menu.cursor(), marked);
  }
  if (count > 0)
  {
    const ItemId chosen = stacks[menu.cursor()].item;
    const Item & item = catalog[chosen];
    const bool worn = player->progress().worn() == chosen;
    const bool carried = player->progress().keepsake() == chosen;
    const bool in_hand = item.kind == ItemKind::Consumable && in_hand_item == chosen;
    item_name->set_text(worn ? text(item.name) + text("  ·  puesta")
                        : carried ? text(item.name) + text("  ·  recuerdo")
                        : in_hand ? text(item.name) + text("  ·  en mano")
                        : text(item.name));
    detail->set_text(text(item.description));
    if (chosen == ItemCatalog::PHOTO)
    {
      hints->set_text(text("E  abrir foto"));
      hint_back->set_text("Esc  volver");
      return;
    }
    if (item.kind == ItemKind::Outfit)
    {
      hints->set_text(text(worn ? "E  quitar" : "E  poner"));
      hint_back->set_text("Esc  volver");
      return;
    }
    if (PlayerProgress::is_keepsake(chosen))
    {
      hints->set_text(text(carried ? "E  guardar" : "E  llevar de recuerdo"));
      hint_back->set_text("Esc  volver");
      return;
    }
    if (item.kind == ItemKind::Consumable && !in_hand)
    {
      hints->set_text(text("E  poner en mano"));
      hint_back->set_text("Esc  volver");
      return;
    }
  }
  else
    detail->set_text(text("No llevas nada aquí."));
  hints->set_text(vformat("R  ordenar: %s", text(SORT_NAMES[static_cast<int>(sort_mode)])));
  hint_back->set_text("Esc  volver");
}

String GameMenu::shop_rate() const
{
  const PlayerProgress & progress = player->progress();
  const int rate = progress.exchange_rate(player->merchant_zone());
  return vformat(text("Tasa ×%d,%02d  ·  %d lochas"), rate / 100, rate % 100, progress.lochas());
}

void GameMenu::update_shop_detail()
{
  const PlayerProgress & progress = player->progress();
  const ItemCatalog & catalog = ItemCatalog::instance();
  const Zone zone = player->merchant_zone();

  if (menu.screen() == MenuScreen::Shop)
  {
    static const char * const SHOP_ROW_HINTS[SHOP_ROWS] = {
      "Compra consumibles, grasas para el machete y equipo.",
      "Vende coleccionables al valor real de la tasa del día.",
      "Afila tu hoja y aprende nuevas técnicas de machete.",
      "Escucha qué cuenta el Bachaquero sobre la avenida.",
      "Volver a la calle.",
    };
    const int idx = CLAMP(menu.cursor(), 0, SHOP_ROWS - 1);
    String body = text(SHOP_ROW_HINTS[idx]);
    if (progress.markup() > 0)
      body += vformat(text("\n\n\"Cada vez que te mueres, yo subo.\"\nRecargo actual: +%d%%"), progress.markup());
    else
      body += text("\n\n\"Lo que tengo no pierde valor, pana.\"");
    item_name->set_text(String());
    detail->set_text(body);
  }
  else if (menu.screen() == MenuScreen::ShopBuy)
  {
    const Designar::DynArray<ItemId> stock = progress.shop_stock();
    const int count = static_cast<int>(stock.size());
    if (count <= 0)
    {
      item_name->set_text(String());
      detail->set_text(text("No queda nada más por comprar."));
      hints->set_disabled(true);
    }
    else
    {
      const int idx = CLAMP(menu.cursor(), 0, count - 1);
      const ItemId id = stock[idx];
      const Item & item = catalog[id];
      const int price = progress.shop_price(item.value, zone);
      const int owned = progress.inventory().count(id);
      const bool can_afford = progress.lochas() >= price;
      item_name->set_text(text(item.name));
      String info = text(item.description);
      info += vformat(text("\n\nEn tu bolso: %d"), owned);
      if (!can_afford)
        info += vformat(text("\nTe faltan %d lochas."), price - progress.lochas());
      detail->set_text(info);
      hints->set_disabled(!can_afford);
    }
  }
  else if (menu.screen() == MenuScreen::ShopSell)
  {
    const Designar::DynArray<ItemStack> stacks = sellable();
    const int count = static_cast<int>(stacks.size());
    if (count <= 0)
    {
      item_name->set_text(String());
      detail->set_text(text("No tienes recuerdos ni coleccionables para vender."));
      hints->set_disabled(true);
    }
    else
    {
      const int idx = CLAMP(menu.cursor(), 0, count - 1);
      const ItemId id = stacks[idx].item;
      const Item & item = catalog[id];
      const bool carried = progress.keepsake() == id;
      item_name->set_text(carried ? text(item.name) + text("  ·  equipado") : text(item.name));
      String info = text(item.description);
      if (carried)
        info += text("\n\nLo llevas equipado como recuerdo.");
      info += text("\nPaga más mientras más sube la tasa.");
      detail->set_text(info);
      hints->set_disabled(false);
    }
  }
  place_detail();
}

void GameMenu::show_shop()
{
  title->set_text("Bachaquero");
  subtitle->set_text(shop_rate());
  add_row("Comprar", menu.cursor() == ROW_BUY);
  add_row("Vender", menu.cursor() == ROW_SELL);
  add_row("Machete", menu.cursor() == ROW_MACHETE);
  add_row("Hablar", menu.cursor() == ROW_SHOP_TALK);
  add_row("Salir", menu.cursor() == ROW_SHOP_LEAVE);
  update_shop_detail();
  hints->set_text("E  aceptar");
  hint_back->set_text("Esc  salir");
}

void GameMenu::show_shop_buy()
{
  const PlayerProgress & progress = player->progress();
  const ItemCatalog & catalog = ItemCatalog::instance();
  const Designar::DynArray<ItemId> stock = progress.shop_stock();
  const int count = static_cast<int>(stock.size());
  const Zone zone = player->merchant_zone();
  menu.keep_cursor_within(count);
  title->set_text("Comprar");
  subtitle->set_text(shop_rate());
  for (int i = 0; i < count; ++i)
  {
    const Item & item = catalog[stock[i]];
    add_row(text(item.name), menu.cursor() == i, vformat(text("%d lochas"), progress.shop_price(item.value, zone)));
  }
  update_shop_detail();
  hints->set_text("E  comprar");
  hint_back->set_text("Esc  volver");
}

void GameMenu::show_shop_sell()
{
  const PlayerProgress & progress = player->progress();
  const ItemCatalog & catalog = ItemCatalog::instance();
  const Designar::DynArray<ItemStack> stacks = sellable();
  const int count = static_cast<int>(stacks.size());
  const Zone zone = player->merchant_zone();
  menu.keep_cursor_within(count);
  title->set_text("Vender");
  subtitle->set_text(shop_rate());
  for (int i = 0; i < count; ++i)
  {
    const Item & item = catalog[stacks[i].item];
    add_row(vformat("%s  x%d", text(item.name), stacks[i].count), menu.cursor() == i, vformat(text("%d lochas"), progress.sell_price(stacks[i].item, zone)));
  }
  update_shop_detail();
  hints->set_text("E  vender");
  hint_back->set_text("Esc  volver");
}

void GameMenu::show_machete()
{
  const PlayerProgress & progress = player->progress();
  const Zone zone = player->merchant_zone();
  const Designar::DynArray<SkillSlot> slots = progress.machete_tree().layout();
  Designar::DynArray<SkillTreeView::Entry> entries;
  PackedStringArray titles;
  for (Designar::nat_t i = 1; i < slots.size(); ++i)
  {
    const MacheteSkillInfo & info = machete_skill(slots[i].id);
    if (slots[i].depth == 1)
      titles.push_back(text(info.name));
    const SkillTreeView::State state = slots[i].unlocked ? SkillTreeView::LEARNED : (progress.has_skill(info.parent) ? SkillTreeView::AVAILABLE : SkillTreeView::LOCKED);
    // Without an icon a medal shows its depth as a rank, as on the Filo chain.
    SkillTreeView::Entry entry{slots[i], text(info.name), text(NUMERALS[slots[i].depth - 1]), Facet::skill_icon(info.key), state};
    entry.tip = text(info.name) + "\n" + tip_status(state, text("Aprender"), progress.skill_price(slots[i].id, zone), vformat(text("Necesitas %s"), text(machete_skill(info.parent).name)));
    entries.append(entry);
  }
  const SkillTreeView::Entry machete{slots[0], text(machete_skill(MacheteSkill::MACHETE).name), String(), Facet::skill_icon("machete"), SkillTreeView::LEARNED};
  board->show_tree(machete, entries, titles, menu.cursor());

  const SkillTreeView::Entry & chosen = entries[menu.cursor()];
  const MacheteSkillInfo & info = machete_skill(chosen.slot.id);
  title->set_text(text("Machete"));
  subtitle->set_text(shop_rate());
  item_name->set_text(text(info.name));
  show_skill_status(chosen.state, text("Aprender"), progress.skill_price(chosen.slot.id, zone));
  const String needs = chosen.state == SkillTreeView::LOCKED ? vformat(text("Necesitas %s.\n"), text(machete_skill(info.parent).name)) : String();
  detail->set_text(text(info.description) + "\n" + needs);
  hints->set_text("E  aprender");
  hint_back->set_text("Esc  volver");
}

void GameMenu::build_photo_viewer()
{
  if (photo_overlay != nullptr)
    return;

  photo_overlay = memnew(Control);
  photo_overlay->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
  photo_overlay->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  photo_overlay->set_visible(false);
  add_child(photo_overlay);

  ColorRect * backdrop = memnew(ColorRect);
  backdrop->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
  backdrop->set_color(Color(0.04f, 0.025f, 0.02f, 0.88f));
  backdrop->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  photo_overlay->add_child(backdrop);

  photo_card = memnew(Control);
  photo_card->set_size(Vector2(PHOTO_CARD_W, PHOTO_CARD_H));
  photo_card->set_pivot_offset(Vector2(PHOTO_CARD_W * 0.5f, PHOTO_CARD_H * 0.5f));
  photo_card->set_rotation(-0.022f);
  photo_card->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  photo_overlay->add_child(photo_card);

  FacetPlate * paper = memnew(FacetPlate);
  paper->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
  paper->set_style(FacetPlate::STYLE_TAG);
  paper->set_seed(58);
  paper->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  photo_card->add_child(paper);

  ColorRect * frame_ink = memnew(ColorRect);
  frame_ink->set_position(Vector2(44.f, 36.f));
  frame_ink->set_size(Vector2(652.f, 492.f));
  frame_ink->set_color(UiPalette::INK);
  frame_ink->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  photo_card->add_child(frame_ink);

  TextureRect * portrait = memnew(TextureRect);
  portrait->set_position(Vector2(50.f, 42.f));
  portrait->set_size(Vector2(640.f, 480.f));
  Ref<Texture2D> photo_tex = ResourceLoader::get_singleton()->load("res://ui/icons/family_photo_full.png");
  if (!photo_tex.is_valid())
    photo_tex = ResourceLoader::get_singleton()->load("res://ui/icons/family_photo.png");
  portrait->set_texture(photo_tex);
  portrait->set_expand_mode(TextureRect::EXPAND_IGNORE_SIZE);
  portrait->set_stretch_mode(TextureRect::STRETCH_KEEP_ASPECT_COVERED);
  portrait->set_texture_filter(CanvasItem::TEXTURE_FILTER_LINEAR_WITH_MIPMAPS);
  portrait->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  photo_card->add_child(portrait);

  Label * photo_title = memnew(Label);
  photo_title->set_position(Vector2(46.f, 540.f));
  photo_title->set_size(Vector2(648.f, 36.f));
  photo_title->set_theme_type_variation("SignLabel");
  photo_title->add_theme_font_size_override("font_size", 28);
  photo_title->add_theme_color_override("font_color", UiPalette::TERRACOTTA);
  photo_title->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
  photo_title->set_text(text("FOTO DE MAMÁ"));
  photo_title->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  photo_card->add_child(photo_title);

  Label * caption = memnew(Label);
  caption->set_position(Vector2(50.f, 580.f));
  caption->set_size(Vector2(640.f, 134.f));
  caption->add_theme_font_size_override("font_size", 20);
  caption->add_theme_color_override("font_color", UiPalette::INK);
  caption->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
  caption->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
  caption->set_text(text("«Hijo, si vuelves y ya no estoy en casa, no te quedes en la ciudad.\nSeguí hacia el sur, más allá del llano, donde todavía queda familia.\nCuídate del silencio en la noche.»"));
  caption->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  photo_card->add_child(caption);

  photo_close_hint = memnew(KeyButton);
  photo_close_hint->set_size(Vector2(280.f, 46.f));
  photo_close_hint->set_align(1);
  photo_close_hint->set_text(text("Esc  Cerrar foto"));
  photo_overlay->add_child(photo_close_hint);
}

void GameMenu::layout_photo_viewer()
{
  if (photo_card == nullptr || get_viewport() == nullptr)
    return;
  const Vector2 win = get_viewport_rect().size;
  const float scale = CLAMP(MIN(win.y / 960.f, (win.x * 0.90f) / PHOTO_CARD_W), 0.55f, 1.15f);
  photo_card->set_scale(Vector2(scale, scale));
  photo_card->set_position(Vector2(win.x * 0.5f - PHOTO_CARD_W * 0.5f, win.y * 0.46f - PHOTO_CARD_H * 0.5f));
  if (photo_close_hint != nullptr)
  {
    photo_close_hint->set_scale(Vector2(scale, scale));
    photo_close_hint->set_position(Vector2(win.x * 0.5f - 140.f * scale, win.y * 0.46f + (PHOTO_CARD_H * 0.5f + 22.f) * scale));
  }
}

void GameMenu::open_photo_viewer()
{
  build_photo_viewer();
  if (sheet_tween.is_valid())
    sheet_tween->kill();
  photo_standalone = !menu.is_open();
  photo_open = true;
  photo_opened_msec = Time::get_singleton()->get_ticks_msec();

  set_visible(true);
  set_modulate(Color(1.f, 1.f, 1.f, 1.f));
  if (photo_standalone)
  {
    sheet->set_visible(false);
    shade->set_visible(false);
    board->set_visible(false);
    get_tree()->set_pause(true);
    Input::get_singleton()->set_mouse_mode(Input::MOUSE_MODE_VISIBLE);
    dim_world(true);
    if (Control * prompt = get_node<Control>("../Prompt"))
      prompt->set_visible(false);
  }
  layout_photo_viewer();
  photo_overlay->set_visible(true);
  photo_overlay->set_modulate(Color(1.f, 1.f, 1.f, 0.f));
  Ref<Tween> tween = create_tween();
  tween->tween_property(photo_overlay, "modulate:a", 1.f, 0.25f)->set_trans(Tween::TRANS_CUBIC)->set_ease(Tween::EASE_OUT);
  UiSounds::play(this, "Open");
}

void GameMenu::close_photo_viewer()
{
  if (!photo_open)
    return;
  photo_open = false;
  UiSounds::play(this, "Close");
  if (photo_overlay != nullptr)
    photo_overlay->set_visible(false);

  if (photo_standalone)
  {
    photo_standalone = false;
    sheet->set_visible(true);
    shade->set_visible(true);
    set_visible(false);
    dim_world(false);
    get_tree()->set_pause(false);
    Input::get_singleton()->set_default_cursor_shape(Input::CURSOR_ARROW);
    Input::get_singleton()->set_mouse_mode(Input::MOUSE_MODE_CAPTURED);
    closed_tick = Engine::get_singleton()->get_physics_frames();
  }
}

void GameMenu::accept_skill()
{
  const int id = player->progress().machete_tree().layout()[menu.cursor() + 1].id;
  const bool learned = player->learn(id);
  UiSounds::play(this, learned ? "Accept" : "Deny");
  refresh();
  if (learned)
    board->celebrate(menu.cursor());
}
