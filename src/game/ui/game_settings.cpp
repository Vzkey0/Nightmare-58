#include "game_settings.hpp"

#include <godot_cpp/classes/audio_server.hpp>
#include <godot_cpp/classes/config_file.hpp>
#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

namespace
{
const char * const PATH = "user://settings.cfg";
const char * const SECTION = "game";
constexpr int MAX_NOTCH = 10;
constexpr int DEFAULT_SENSITIVITY = 4; // The notch that means the player's own mouse_sensitivity.
constexpr float VALUE_START = 0.66f;     // Shares of a row's width.
constexpr float VALUE_MIDDLE = 0.85f;

enum SettingsRow { ROW_VOLUME, ROW_SENSITIVITY, ROW_DISPLAY, ROW_TUTORIAL };

int volume = MAX_NOTCH;
int sensitivity = DEFAULT_SENSITIVITY;
bool fullscreen = false;
bool tutorial_hints = true;
bool loaded = false;

void apply_volume()
{
  AudioServer::get_singleton()->set_bus_volume_db(0, UtilityFunctions::linear_to_db(volume / static_cast<float>(MAX_NOTCH)));
}

void apply_display()
{
  DisplayServer * ds = DisplayServer::get_singleton();
  if (ds == nullptr)
    return;
  const DisplayServer::WindowMode mode = ds->window_get_mode();
  const bool currently_fs = mode == DisplayServer::WINDOW_MODE_FULLSCREEN ||
                            mode == DisplayServer::WINDOW_MODE_EXCLUSIVE_FULLSCREEN;
  if (currently_fs != fullscreen)
    ds->window_set_mode(fullscreen ? DisplayServer::WINDOW_MODE_FULLSCREEN : DisplayServer::WINDOW_MODE_WINDOWED);
}

void write()
{
  Ref<ConfigFile> file;
  file.instantiate();
  file->set_value(SECTION, "volume", volume);
  file->set_value(SECTION, "sensitivity", sensitivity);
  file->set_value(SECTION, "fullscreen", fullscreen);
  file->set_value(SECTION, "tutorial_hints", tutorial_hints);
  file->save(PATH);
}
}

void GameSettings::load()
{
  if (loaded)
    return;
  loaded = true;

  Ref<ConfigFile> file;
  file.instantiate();
  if (file->load(PATH) == OK)
  {
    volume = CLAMP(static_cast<int>(file->get_value(SECTION, "volume", volume)), 0, MAX_NOTCH);
    sensitivity = CLAMP(static_cast<int>(file->get_value(SECTION, "sensitivity", sensitivity)), 1, MAX_NOTCH);
    fullscreen = static_cast<bool>(file->get_value(SECTION, "fullscreen", fullscreen));
    tutorial_hints = static_cast<bool>(file->get_value(SECTION, "tutorial_hints", tutorial_hints));
  }
  apply_volume();
  apply_display();
}

float GameSettings::mouse_scale()
{
  return sensitivity / static_cast<float>(DEFAULT_SENSITIVITY);
}

bool GameSettings::show_tutorial()
{
  return tutorial_hints;
}

bool GameSettings::is_toggle(int row)
{
  return row == ROW_DISPLAY || row == ROW_TUTORIAL;
}

bool GameSettings::step(int row, int direction)
{
  if (row == ROW_DISPLAY)
  {
    fullscreen = !fullscreen;
    apply_display();
    write();
    return true;
  }
  if (row == ROW_TUTORIAL)
  {
    tutorial_hints = !tutorial_hints;
    write();
    return true;
  }
  int & value = row == ROW_VOLUME ? volume : sensitivity;
  const int moved = CLAMP(value + direction, row == ROW_VOLUME ? 0 : 1, MAX_NOTCH);
  if (moved == value)
    return false;
  value = moved;
  if (row == ROW_VOLUME)
    apply_volume();
  write();
  return true;
}

int GameSettings::click_direction(const Rect2 & row, float x)
{
  const float share = (x - row.position.x) / row.size.x;
  if (share < VALUE_START)
    return 0;
  return share < VALUE_MIDDLE ? -1 : 1;
}

String GameSettings::row_name(int row)
{
  if (row == ROW_VOLUME)
    return "Volumen";
  if (row == ROW_SENSITIVITY)
    return "Sensibilidad";
  if (row == ROW_DISPLAY)
    return "Pantalla";
  return String::utf8("Guía de ayuda");
}

String GameSettings::row_value(int row)
{
  if (row == ROW_DISPLAY)
    return String::utf8(fullscreen ? "<  Completa  >" : "<  Ventana  >");
  if (row == ROW_TUTORIAL)
    return String::utf8(tutorial_hints ? "<  Sí  >" : "<  No  >");
  return vformat("<  %d / %d  >", row == ROW_VOLUME ? volume : sensitivity, MAX_NOTCH);
}
