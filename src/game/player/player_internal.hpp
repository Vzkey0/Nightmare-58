#pragma once

#include "player_controller.hpp"
#include <core/world/world_tree.hpp>
#include <game/common/safe_guard.hpp>
#include <game/enemies/combat_target.hpp>
#include <game/ui/combat_profile_overlay.hpp>
#include <game/ui/dialogue_box.hpp>
#include <game/ui/game_menu.hpp>
#include <game/ui/stat_bar.hpp>
#include <game/ui/tutorial_overlay.hpp>
#include <game/weapons/weapon_trail.hpp>
#include <game/world/chapel.hpp>
#include <game/world/combat_profile_file.hpp>
#include <game/npcs/dialogue_npc.hpp>
#include <game/world/level_transition.hpp>
#include <game/world/lost_lochas.hpp>
#include <game/npcs/merchant.hpp>
#include <game/world/shortcut_gate.hpp>
#include <game/weapons/thrown_machete.hpp>
#include <game/ui/game_settings.hpp>
#include <game/ui/item_slot.hpp>
#include <game/ui/facet_plate.hpp>
#include <game/ui/ui_palette.hpp>
#include <game/ui/ui_sounds.hpp>
#include <game/world/music_manager.hpp>
#include <game/world/save_file.hpp>
#include <game/world/vfx_helper.hpp>

#include <godot_cpp/classes/animation_library.hpp>
#include <godot_cpp/classes/canvas_layer.hpp>
#include <godot_cpp/classes/color_rect.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/font.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/classes/physics_direct_space_state3d.hpp>
#include <godot_cpp/classes/packed_scene.hpp>
#include <godot_cpp/classes/physics_ray_query_parameters3d.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/scene_tree_timer.hpp>
#include <godot_cpp/classes/skeleton3d.hpp>
#include <godot_cpp/classes/theme.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/callback_tweener.hpp>
#include <godot_cpp/classes/interval_tweener.hpp>
#include <godot_cpp/classes/method_tweener.hpp>
#include <godot_cpp/classes/property_tweener.hpp>
#include <godot_cpp/classes/world3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

namespace PlayerInternal
{
inline const Vector3 UP(0, 1, 0);
inline const Vector3 MODEL_FORWARD(0, 0, 1);
inline const Vector3 MODEL_RIGHT(1, 0, 0);
constexpr float PI = static_cast<float>(Math::PI);

constexpr float GRAVITY = 18.f;
constexpr float JUMP_SPEED = 6.3f; // About 1.1 m high.
constexpr float AIR_CONTROL = 6.f;
constexpr float COYOTE_TIME = 0.1f;
constexpr float LAND_TIME = 0.4f;
constexpr float SPRINT_SPEED = 6.8f; // Must match the sprint clip in animate_protagonist.py.
constexpr float WALK_SPEED = 1.9f;   // Same, for the walk clip.
constexpr float ACCELERATION = 20.f;
constexpr float DECELERATION = 26.f;
constexpr float RUN_THRESHOLD = 0.4f;
constexpr float MIN_STRIDE_SPEED = 0.55f;
constexpr float MAX_WALK_STRIDE = 1.7f; // A half push walks faster than the clip's own speed.
constexpr float MIN_PUSH = 0.1f;
constexpr float FULL_PUSH = 0.7f;   // Below this, a stick walks instead of running.
constexpr float BRAKE_SPEED = 0.6f; // Share of the run speed that needs a stop or a turn clip.
constexpr float REVERSE_DOT = -0.3f;
constexpr float ITEM_WALK_SPEED = 1.f; // A slow shuffle while drinking or using any item.
constexpr float WALK_SLIDE_ANGLE = 0.26f; // Godot's default.
constexpr float ATTACK_SLIDE_ANGLE = 1.2f; // An attack's step stops at a target instead of rounding it.

constexpr float TURN_RATE = 11.f;
constexpr float ACTION_TURN_RATE = 34.f;
constexpr float ACTION_TURN_TIME = 0.12f;
constexpr float LEAN_PER_TURN = 0.05f;
constexpr float TILT_PER_ACCELERATION = 0.012f;
constexpr float MAX_LEAN = 0.14f;
constexpr float LEAN_RATE = 9.f;

constexpr float BLEND_TO_RUN = 0.14f;
constexpr float BLEND_TO_IDLE = 0.22f;
constexpr float BLEND_TO_DODGE = 0.05f;
constexpr float BLEND_TO_ITEM = 0.11f;
constexpr float BLEND_TO_DEATH = 0.10f;
constexpr float BLEND_TO_ATTACK = 0.08f;
constexpr float BLEND_TO_FALL = 0.22f;
constexpr float BLEND_TO_LAND = 0.06f;
constexpr float BRAKE_DUST_COOLDOWN = 0.35f;

constexpr float MAGNET_RANGE = 4.5f;
constexpr float MAGNET_COS = 0.25f;  // About 75 degrees to each side of the input.
constexpr float STRIKE_REACH = 1.1f; // How far from a target a blow should end its step.

constexpr float CAMERA_HEIGHT = 1.5f;
constexpr float CAMERA_FOLLOW = 11.f;
constexpr float CAMERA_STICK_SPEED = 2.8f;
constexpr float CAMERA_MIN_PITCH = -1.05f;
constexpr float CAMERA_MAX_PITCH = 0.6f;
constexpr float DIALOGUE_STAND_DISTANCE = 1.95f;
constexpr float DIALOGUE_WALK_SPEED = 3.2f;
constexpr float DIALOGUE_REPOSITION_TIMEOUT = 0.9f;
constexpr float DIALOGUE_CAMERA_FOLLOW = 7.5f;
constexpr float DIALOGUE_FOCUS_HEIGHT = 1.38f;
constexpr float DIALOGUE_SPRING_LENGTH = 2.05f;
constexpr float DIALOGUE_FOV = 48.f;
constexpr float DIALOGUE_SIDE_ANGLE = 0.72f; // ~41 deg off the player-NPC axis so neither character occludes the other.
constexpr float DIALOGUE_PITCH = -0.06f;
constexpr float DIALOGUE_EXIT_TIME = 0.45f;

constexpr float HITSTOP_PER_DAMAGE = 0.0027f;
constexpr float HITSTOP_TIME_SCALE = 0.02f; // Not 0: the shake divides by it to stay in real time.
constexpr float SHAKE_PER_DAMAGE = 0.03f;
constexpr float SHAKE_SIZE = 0.13f;
constexpr float SHAKE_FADE = 3.5f;
constexpr float SLAM_SHAKE = 0.7f;
constexpr float KICK_FOV = 6.f;
constexpr float KICK_FADE = 5.f;

constexpr float BLADE_HALF = 0.475f; // Half of the Hitbox capsule in player.tscn.
constexpr float WHIRL_START = 0.12f; // The third blow's overhead spin, before its hit window.

constexpr int HEAVY_DAMAGE = 24; // From here on, a blow uses the heavy swing sound.

constexpr float HURT_PUSH = 4.f;
constexpr float DEATH_FADE = 0.55f;
constexpr float BLACKOUT_FADE_IN = 0.18f;
constexpr float BLACKOUT_HOLD = 2.0f;
constexpr float BLACKOUT_FADE_OUT = 0.45f;
constexpr float CHAPEL_TELEPORT_FADE = 0.55f;
constexpr int AVENUE_CHAPEL_ID = 0;
constexpr int LLANO_CHAPEL_ID = 1;
constexpr int BIT_LLANO_CHAPEL_UNLOCKED = 227;
const char * const AVENUE_SCENE_PATH = "res://scenes/levels/avenue.tscn";
const char * const LLANO_SCENE_PATH = "res://scenes/levels/llano.tscn";

constexpr int COFFEE_HEAL = 45;
constexpr float HALLACA_TIME = 20.f;
constexpr float HALLACA_REGEN = 3.f; // Health per second after the full heal.
constexpr float PAPELON_TIME = 30.f;
constexpr float PAPELON_BREATH = 1.5f;
constexpr float HOLY_DAMAGE = 1.25f; // Against the "unholy" group: skeletons and the legends.
constexpr float TOAST_TIME = 2.5f;
constexpr float TOAST_IN_TIME = 0.18f;
constexpr float TOAST_OUT_TIME = 0.35f;
constexpr float TOAST_HOLD_TIME = TOAST_TIME - TOAST_IN_TIME - TOAST_OUT_TIME;

constexpr float LOCK_SPEED = 2.2f; // Must match LOCK_SPEED in animate_protagonist.py.
constexpr float LOCK_RANGE = 12.f;
constexpr float LOCK_BREAK_RANGE = 16.f;
constexpr float LOCK_VIEW_ANGLE = 1.05f;
constexpr float LOCK_HIDDEN_TIME = 1.f;
constexpr float LOCK_CAMERA_FOLLOW = 9.f;
constexpr float LOCK_CAMERA_PITCH = -0.2f; // Over the shoulder, so the player stays in view.
constexpr float LOCK_MIN_CAMERA_GAP = 0.8f; // Closer than this, the direction spins too fast.
constexpr float LOCK_PITCH_MIN_GAP = 4.f;   // Up close, the camera would stare at the floor.
constexpr float LOCK_FLICK = 140.f; // Pixels.
constexpr float LOCK_FLICK_FADE = 8.f;
constexpr float LOCK_STICK_FLICK = 0.75f;
constexpr float LOCK_STICK_REST = 0.3f;
constexpr uint32_t LEVEL_MASK = 1;

constexpr float HUD_BASE_HEIGHT = 1080.f; // The HUD's sizes in player.tscn are for this height.
inline const Color HEALTH_HIGH(0.12f, 0.9f, 0.34f);
inline const Color HEALTH_MID(1.f, 0.74f, 0.12f);
inline const Color HEALTH_LOW(1.f, 0.46f, 0.08f);
inline const Color HEALTH_CRITICAL(0.9f, 0.1f, 0.15f);
inline const Color STAMINA_READY(0.08f, 0.78f, 0.96f);
inline const Color STAMINA_WINDED(0.5f, 0.55f, 0.62f);
inline const Color FIRE_COAT(1.f, 0.38f, 0.05f);
inline const Color ICE_COAT(0.45f, 0.85f, 1.f);
inline const Color HOLY_COAT(1.f, 0.92f, 0.62f);
constexpr float COAT_ALPHA = 0.55f;
constexpr float COAT_GLOW = 2.2f;
constexpr float COAT_PULSE = 9.f;     // Radians per second.
constexpr float COAT_WARNING = 0.1f;  // Of the minute left: the coat starts to flicker.
inline const Color RAGE_FILLING(0.62f, 0.14f, 0.08f);
inline const Color RAGE_FULL(1.f, 0.3f, 0.08f);
inline const Color RAGE_BURNING(1.f, 0.08f, 0.05f);
constexpr float RAGE_PULSE = 7.f;
constexpr float LOCHAS_COUNT_TIME = 0.6f;
constexpr float RAGE_ALPHA = 0.28f;
constexpr float RAGE_SHAKE = 0.8f;

constexpr float STEP_VOLUME_WALK = -13.f;
constexpr float STEP_VOLUME_RUN = -7.f;
constexpr float STEP_VOLUME_SPRINT = -3.f;

inline float damp(float rate, float delta)
{
  return 1.f - Math::exp(-rate * delta);
}

inline const Color & health_color(float ratio)
{
  if (ratio > 0.6f)
    return HEALTH_HIGH;
  if (ratio > 0.35f)
    return HEALTH_MID;
  return ratio > 0.15f ? HEALTH_LOW : HEALTH_CRITICAL;
}
}
