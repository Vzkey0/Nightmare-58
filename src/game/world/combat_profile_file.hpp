#pragma once

#include <godot_cpp/variant/string.hpp>

class CombatProfile;

// Persists the player's CombatProfile as a human-readable, pretty-printed JSON file
// per active save slot (user://combat_profile_slot_<N>.json) and mirrors the latest
// snapshot to user://combat_profile.json and res://combat_profile.json (when writable)
// so it can be opened and showcased live during presentations.
namespace CombatProfileFile
{
bool write(const CombatProfile & profile, const godot::String & player_name = godot::String());
bool read(CombatProfile & profile);
bool reload_live_json(CombatProfile & profile);
void erase_slot(int slot);

// Absolute OS path to the human-readable JSON file the presenter can open directly.
godot::String showcase_path();
}
