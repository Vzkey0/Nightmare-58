#include "player_controller.hpp"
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

namespace
{
const Vector3 UP(0, 1, 0);
const Vector3 MODEL_FORWARD(0, 0, 1);
const Vector3 MODEL_RIGHT(1, 0, 0);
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
const Color HEALTH_HIGH(0.12f, 0.9f, 0.34f);
const Color HEALTH_MID(1.f, 0.74f, 0.12f);
const Color HEALTH_LOW(1.f, 0.46f, 0.08f);
const Color HEALTH_CRITICAL(0.9f, 0.1f, 0.15f);
const Color STAMINA_READY(0.08f, 0.78f, 0.96f);
const Color STAMINA_WINDED(0.5f, 0.55f, 0.62f);
const Color FIRE_COAT(1.f, 0.38f, 0.05f);
const Color ICE_COAT(0.45f, 0.85f, 1.f);
const Color HOLY_COAT(1.f, 0.92f, 0.62f);
constexpr float COAT_ALPHA = 0.55f;
constexpr float COAT_GLOW = 2.2f;
constexpr float COAT_PULSE = 9.f;     // Radians per second.
constexpr float COAT_WARNING = 0.1f;  // Of the minute left: the coat starts to flicker.
const Color RAGE_FILLING(0.62f, 0.14f, 0.08f);
const Color RAGE_FULL(1.f, 0.3f, 0.08f);
const Color RAGE_BURNING(1.f, 0.08f, 0.05f);
constexpr float RAGE_PULSE = 7.f;
constexpr float LOCHAS_COUNT_TIME = 0.6f;
constexpr float RAGE_ALPHA = 0.28f;
constexpr float RAGE_SHAKE = 0.8f;

constexpr float STEP_VOLUME_WALK = -13.f;
constexpr float STEP_VOLUME_RUN = -7.f;
constexpr float STEP_VOLUME_SPRINT = -3.f;

float damp(float rate, float delta)
{
  return 1.f - Math::exp(-rate * delta);
}

const Color & health_color(float ratio)
{
  if (ratio > 0.6f)
    return HEALTH_HIGH;
  if (ratio > 0.35f)
    return HEALTH_MID;
  return ratio > 0.15f ? HEALTH_LOW : HEALTH_CRITICAL;
}
}

void PlayerController::_bind_methods()
{
  ClassDB::bind_method(D_METHOD("get_run_speed"), &PlayerController::get_run_speed);
  ClassDB::bind_method(D_METHOD("set_run_speed", "value"), &PlayerController::set_run_speed);
  ClassDB::bind_method(D_METHOD("get_mouse_sensitivity"), &PlayerController::get_mouse_sensitivity);
  ClassDB::bind_method(D_METHOD("set_mouse_sensitivity", "value"), &PlayerController::set_mouse_sensitivity);
  ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "run_speed"), "set_run_speed", "get_run_speed");
  ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "mouse_sensitivity"), "set_mouse_sensitivity", "get_mouse_sensitivity");
}

void PlayerController::_enter_tree()
{
  add_to_group("player");
  SaveFile::read(save);
  CombatProfileFile::read(combat_profile);
}

void PlayerController::_ready()
{
  spawn_point = get_global_position();
  model = get_node<Node3D>("Model");
  camera_pivot = get_node<Node3D>("CameraPivot");
  spring_arm = get_node<SpringArm3D>("CameraPivot/SpringArm3D");
  camera = get_node<Camera3D>("CameraPivot/SpringArm3D/Camera3D");
  animator = get_node<AnimationPlayer>("Model/AnimationPlayer");
  hitbox = get_node<ShapeCast3D>("Model/armature_male/Skeleton3D/WeaponBone/Hitbox");
  trail = get_node<WeaponTrail>("WeaponTrail");
  dust = get_node<CPUParticles3D>("Dust");
  swing_sound = get_node<AudioStreamPlayer>("Sounds/Swing");
  heavy_swing_sound = get_node<AudioStreamPlayer>("Sounds/HeavySwing");
  hit_sound = get_node<AudioStreamPlayer>("Sounds/Hit");
  slam_sound = get_node<AudioStreamPlayer>("Sounds/Slam");
  roll_sound = get_node<AudioStreamPlayer>("Sounds/Roll");
  roll_land_sound = get_node<AudioStreamPlayer>("Sounds/RollLand");
  step_sound = get_node<AudioStreamPlayer>("Sounds/Step");
  GameSettings::load();
  hud_panel = get_node<Control>("Hud/Panel");
  death_screen = get_node<Control>("Hud/DeathScreen");
  health_bar = get_node<StatBar>("Hud/Panel/HealthBar");
  stamina_bar = get_node<StatBar>("Hud/Panel/StaminaBar");
  rage_bar = get_node<StatBar>("Hud/Panel/RageBar");
  lock_marker = get_node<Node2D>("Hud/LockMarker");
  lochas_label = get_node<Label>("Hud/LochasLabel");
  level_label = get_node<Label>("Hud/Panel/LevelLabel");
  cup = get_node<Node3D>("Model/armature_male/Skeleton3D/HandItem/Cup");
  candle = get_node<Node3D>("Model/armature_male/Skeleton3D/HandItem/Candle");
  cap = get_node<Node3D>("Model/armature_male/Skeleton3D/HeadItem/Cap");
  machete = Object::cast_to<MeshInstance3D>(model->find_child("machete", true, false));
  weapon_bone = get_node<Node3D>("Model/armature_male/Skeleton3D/WeaponBone");
  body_mesh = Object::cast_to<MeshInstance3D>(model->find_child("protagonist_male", true, false));
  // ponytail: a red glow over the whole body stands in for the Arrechera until it gets its own art.
  rage_material.instantiate();
  rage_material->set_transparency(BaseMaterial3D::TRANSPARENCY_ALPHA);
  rage_material->set_shading_mode(BaseMaterial3D::SHADING_MODE_UNSHADED);
  rage_material->set_feature(BaseMaterial3D::FEATURE_EMISSION, true);
  rage_material->set_emission(RAGE_BURNING);

  rage_aura = VfxHelper::create_sprite_particles(
    VfxHelper::SpriteKind::FlameWisp,
    Color(1.f, 0.24f, 0.12f, 0.82f),
    Color(0.85f, 0.56f, 0.10f, 0.f),
    24,
    0.52f,
    0.85f,
    2.1f,
    1.5f,
    true,
    0.55f);
  rage_aura->set_position(Vector3(0.f, 0.75f, 0.f));
  rage_aura->set_emitting(false);
  add_child(rage_aura);
  // The mesh is skinned at the weapon bone's rest: undoing that rest places it in the bone's frame.
  Skeleton3D * skeleton = get_node<Skeleton3D>("Model/armature_male/Skeleton3D");
  machete_from_bone = skeleton->get_bone_global_rest(skeleton->find_bone("weapon")).affine_inverse() * machete->get_transform();
  // The cap is laid out in the body's axes (up and forward); this undoes the head bone's own turn.
  cap->set_basis(skeleton->get_bone_global_rest(skeleton->find_bone("head")).basis.inverse());
  // ponytail: a glowing overlay stands in for the grease until it gets its own art.
  coat_material.instantiate();
  coat_material->set_transparency(BaseMaterial3D::TRANSPARENCY_ALPHA);
  coat_material->set_shading_mode(BaseMaterial3D::SHADING_MODE_UNSHADED);
  coat_material->set_feature(BaseMaterial3D::FEATURE_EMISSION, true);
  coat_material->set_grow_enabled(true);
  coat_material->set_grow(0.004f);
  item_slot = get_node<ItemSlot>("Hud/Panel/ItemSlot");
  keepsake_slot = get_node<ItemSlot>("Hud/Panel/KeepsakeSlot");
  prompt_label = get_node<KeyButton>("Hud/Prompt");
  toast_label = get_node<Label>("Hud/Toast");
  menu = get_node<GameMenu>("Hud/Menu");
  menu->bind(this);
  tutorial = memnew(TutorialOverlay);
  Node * hud = get_node<Node>("Hud");
  hud->add_child(tutorial);
  hud->move_child(tutorial, menu->get_index());
  profile_overlay = memnew(CombatProfileOverlay);
  hud->add_child(profile_overlay);
  hud->move_child(profile_overlay, menu->get_index());
  dialogue = memnew(DialogueBox);
  CanvasLayer * dialogue_layer = memnew(CanvasLayer);
  dialogue_layer->set_name("DialogueLayer");
  dialogue_layer->set_layer(65); // Above cinematic letterbox layers (57-58), below level transitions (90).
  add_child(dialogue_layer);
  dialogue_layer->add_child(dialogue);
  setup_death_ui();
  base_fov = camera->get_fov();
  base_spring_length = spring_arm->get_length();

  // The scene places the player with a rotation; it moves to the model and the camera.
  facing_yaw = target_yaw = get_rotation().y;
  camera_yaw = facing_yaw + PI;
  set_rotation(Vector3());
  model->set_rotation(Vector3(0, facing_yaw, 0));
  camera_focus = get_global_position() + UP * CAMERA_HEIGHT;

  // Declared as the root motion track only so the bone stays out of the mixed pose.
  const NodePath root_path("armature_male/Skeleton3D:root");
  animator->set_root_motion_track(root_path);
  dodge_animation = animator->get_animation(dodge_clip[0]);
  dodge_root_track = dodge_animation->find_track(root_path, Animation::TYPE_POSITION_3D);
  for (int step = 0; step < ATTACK_CLIPS; ++step)
  {
    attack_animation[step] = animator->get_animation(attack_clip[step]);
    attack_root_track[step] = attack_animation[step]->find_track(root_path, Animation::TYPE_POSITION_3D);
  }
  roll_attack_animation = animator->get_animation(attack_roll_clip);
  roll_attack_root_track = roll_attack_animation->find_track(root_path, Animation::TYPE_POSITION_3D);
  run_attack_animation = animator->get_animation(attack_run_clip);
  run_attack_root_track = run_attack_animation->find_track(root_path, Animation::TYPE_POSITION_3D);
  heavy_attack_animation = animator->get_animation(attack_heavy_clip);
  heavy_attack_root_track = heavy_attack_animation->find_track(root_path, Animation::TYPE_POSITION_3D);

  Ref<AnimationLibrary> clips = animator->get_animation_library("");
  clips->add_animation(dodge_clip[1], dodge_animation);

  play(idle_clip, 0.f);
  Input::get_singleton()->set_mouse_mode(Input::MOUSE_MODE_CAPTURED);

  apply_stats();
  health.restore();
  place_at_saved_chapel();
  refresh_hud();
  // Start zone BGM and ambience automatically based on the active level scene.
  bool allow_core_tutorial = true;
  if (Node * scene = get_tree()->get_current_scene())
  {
    const String scene_name = scene->get_name();
    if (scene_name == "Llano" || scene_name == "CharactersPreview")
      allow_core_tutorial = false;
    if (scene_name == "Llano")
    {
      save.take_pickup(BIT_LLANO_CHAPEL_UNLOCKED);
      MusicManager::stop_ambience(this, 1.0f);
      if (!save.inflation_frozen(Zone::Plain))
        MusicManager::play_zone(this, "res://audio/music/llano_bgm.ogg", -11.f, 1.8f);
      else
        MusicManager::stop_music(this, 0.8f);
    }
    else if (scene_name == "Avenue")
    {
      MusicManager::play_zone(this, "res://audio/music/avenue_bgm.ogg", -11.5f, 1.8f);
      MusicManager::play_ambience(this, "res://audio/music/avenue_rain_ambience.ogg", -13.5f, 1.8f);
    }
  }
  tutorial->bind(this, allow_core_tutorial);
  if (profile_overlay != nullptr)
    profile_overlay->bind(this);
  flush_combat_profile(); // Ensure combat_profile.json exists on disk from the start of the session.
  // Deferred: the scene is still adding its children, and refuses a new one.
  callable_mp(this, &PlayerController::drop_lochas).call_deferred();
}

void PlayerController::_unhandled_input(const Ref<InputEvent> & event)
{
  Input * input = Input::get_singleton();
  const bool captured = input->get_mouse_mode() == Input::MOUSE_MODE_CAPTURED;

  if (cutscene_active || teleporting_chapel || (dialogue != nullptr && dialogue->holds_input()))
    return;

  if (death_phase != DeathPhase::Alive)
    return;

  if (event->is_action_pressed("pause"))
  {
    if (tutorial != nullptr)
      tutorial->set_visible(false);
    menu->open(MenuScreen::Pause);
    return;
  }

  const InputEventMouseMotion * motion = Object::cast_to<InputEventMouseMotion>(*event);
  if (motion == nullptr || !captured)
    return;
  if (locked_target() != nullptr)
  {
    lock_flick += motion->get_relative().x;
    return;
  }
  const float sensitivity = mouse_sensitivity * GameSettings::mouse_scale();
  dialogue_exit_blend = 0.f;
  camera_yaw -= motion->get_relative().x * sensitivity;
  camera_pitch -= motion->get_relative().y * sensitivity;
  if (tutorial != nullptr)
    tutorial->notify_look(motion->get_relative().length() * sensitivity);
}

void PlayerController::_process(double delta)
{
  update_camera(static_cast<float>(delta));
  update_hud(static_cast<float>(delta));
}

void PlayerController::_physics_process(double delta_time)
{
  const float delta = static_cast<float>(delta_time);
  Input * input = Input::get_singleton();

  // The world keeps going behind a menu or dialogue, as in the souls games; only the player stops.
  const bool cutscene_holding = cutscene_active || teleporting_chapel || death_phase != DeathPhase::Alive ||
                                Engine::get_singleton()->get_physics_frames() <= cutscene_closed_frame + 1;
  const bool free_hands = !menu->holds_input() && !dialogue->holds_input() && !cutscene_holding;
  if (nearby_npc != nullptr && nearby_chapel != nullptr)
    refresh_prompt();

  const Vector2 stick = free_hands ? input->get_vector(move_left, move_right, move_forward, move_back) : Vector2();
  Vector3 wish = Vector3(stick.x, 0, stick.y).rotated(UP, camera_yaw);
  bool dialogue_stepping = false;
  if (dialogue_npc != nullptr)
  {
    if (dialogue_repositioning)
    {
      const Vector3 player_pos = get_global_position();
      const Vector3 to_target = (dialogue_stand_target - player_pos).slide(UP);
      const float dist = to_target.length();
      dialogue_reposition_timer -= delta;
      if (dist <= 0.08f || dialogue_reposition_timer <= 0.f)
      {
        dialogue_repositioning = false;
        target_yaw = yaw_towards(dialogue_npc);
      }
      else
      {
        Vector3 dir = to_target / dist;
        // If walking past the NPC from behind, step laterally around their capsule.
        const Vector3 to_npc = (dialogue_npc->get_global_position() - player_pos).slide(UP);
        if (to_npc.length() < 1.15f && to_npc.dot(dir) > 0.25f)
        {
          Vector3 side = UP.cross(dir);
          if (side.length_squared() > 0.001f)
            dir = (dir + side.normalized() * 0.9f).normalized();
        }
        wish = dir;
        dialogue_stepping = true;
      }
    }
    else
      target_yaw = yaw_towards(dialogue_npc);
  }
  const bool wants_to_move = wish.length_squared() > 0.01f;

  // A short grace period, so a small step down does not count as falling.
  const bool on_floor = is_on_floor();
  const bool landed = on_floor && air_time >= COYOTE_TIME;
  air_time = on_floor ? 0.f : air_time + delta;
  const bool grounded = air_time < COYOTE_TIME;

  actions.update_dodge_button(free_hands && input->is_action_pressed(dodge_input), delta);
  if (free_hands)
  {
    if (input->is_action_just_pressed(jump_input))
      actions.press(PlayerAction::Jump);
    if (input->is_action_just_pressed(attack_input))
      actions.press(PlayerAction::Attack);
    if (input->is_action_just_pressed(heavy_attack_input))
      actions.press(PlayerAction::HeavyAttack);
    read_item_input();
  }

  if (!cutscene_active)
    update_lock(delta);
  turns.update(delta);
  update_progress(delta);
  update_coat(delta);
  update_rage(delta);
  update_combat_profile(delta);

  // A higher attack rate runs the swing's own clock faster, so its timing keeps the same shape.
  const bool swinging = actions.stepping_attack() || actions.current() == PlayerAction::AirAttack;
  const float action_delta = swinging ? delta * save.stats().attack_rate() : delta;

  const bool started = actions.update(action_delta, wants_to_move, grounded);
  if (started)
    start_action(wish);

  if (actions.hitting())
    hit_targets();
  update_weapon_effects(action_delta);
  if (actions.current() == PlayerAction::UseItem && actions.hit_ground(delta))
    use_item();
  if (actions.current() == PlayerAction::Throw && actions.hit_ground(delta))
    launch_machete();

  const PlayerAction action = actions.current();
  const bool attacking = actions.stepping_attack();
  if (action != PlayerAction::UseItem)
  {
    cup->set_visible(false);
    candle->set_visible(false);
  }
  const bool stunned = action == PlayerAction::Hurt || action == PlayerAction::Dead;
  if (tutorial != nullptr && free_hands && !stunned)
  {
    if (wants_to_move)
      tutorial->notify_move(delta);
    if (actions.sprinting() && wants_to_move)
      tutorial->notify_sprint(delta);
  }
  const CombatTarget * locked = locked_target();
  const bool strafing = locked != nullptr && !actions.sprinting();

  if (landed)
    step_sound->play();
  if (landed && !started && action == PlayerAction::None && !wants_to_move)
  {
    land_time = LAND_TIME;
    play(land_clip, BLEND_TO_LAND);
    animator->set_speed_scale(1.f);
  }

  Vector3 velocity = get_velocity();
  velocity.y = 0.f;

  if (action == PlayerAction::Dodge || attacking)
    velocity = Vector3(root_motion_step(action_delta)).rotated(UP, facing_yaw) * step_scale / delta;
  else if (action == PlayerAction::UseItem)
  {
    // ponytail: the drink clip's legs stand still, so the feet slide; an upper-body layer would fix it.
    velocity = velocity.move_toward(wish * ITEM_WALK_SPEED, (wants_to_move ? ACCELERATION : DECELERATION) * delta);
    if (locked != nullptr)
      target_yaw = yaw_towards(locked); // Backing off with a coffee keeps the eyes on the enemy.
    else if (wants_to_move)
      target_yaw = Math::atan2(wish.x, wish.z);
  }
  else if ((action == PlayerAction::AirAttack && grounded) || stunned || action == PlayerAction::Throw ||
           action == PlayerAction::Catch)
    velocity = velocity.move_toward(Vector3(), DECELERATION * delta);
  else
  {
    const float scale = save.stats().speed_scale();
    const float top_speed = dialogue_stepping ? DIALOGUE_WALK_SPEED
                                              : (actions.sprinting() ? SPRINT_SPEED * scale : (strafing ? LOCK_SPEED : run_speed * scale));
    if (air_time < COYOTE_TIME && action != PlayerAction::Jump)
      velocity = velocity.move_toward(wish * top_speed, (wants_to_move ? ACCELERATION : DECELERATION) * delta);
    else
      // Keeps a sprint's momentum through the jump instead of braking to run speed.
      velocity = velocity.move_toward(wish * MAX(velocity.length(), run_speed), AIR_CONTROL * delta);
    if (dialogue_stepping)
      target_yaw = yaw_towards(dialogue_npc);
    else if (wants_to_move && action != PlayerAction::AirAttack)
      target_yaw = Math::atan2(wish.x, wish.z);
    if (strafing && action != PlayerAction::AirAttack)
      target_yaw = yaw_towards(locked);
    if (action == PlayerAction::None)
    {
      const bool reversing = wants_to_move && velocity.dot(wish) < REVERSE_DOT * velocity.length() * wish.length();
      update_locomotion_clip(velocity.length(), grounded, wish.length(), reversing, strafing ? strafe_clip_for(velocity) : StringName(), delta);
    }
  }

  const float speed = velocity.length();
  vertical_speed = on_floor && vertical_speed <= 0.f ? 0.f : vertical_speed - GRAVITY * delta;
  velocity.y = vertical_speed;
  set_velocity(velocity);
  set_wall_min_slide_angle(attacking ? ATTACK_SLIDE_ANGLE : WALK_SLIDE_ANGLE);
  move_and_slide();

  turn_model(delta, speed);
}

void PlayerController::start_action(const Vector3 & wish)
{
  if (wish.length_squared() > 0.01f)
    target_yaw = Math::atan2(wish.x, wish.z);

  land_time = 0.f;
  flourish_time = 0.f;
  step_scale = 1.f;
  animator->set_speed_scale(1.f);
  current_clip = StringName(); // An action always starts its clip over, even the one running.
  chain = 1 - chain;
  hitbox->clear_exceptions();

  switch (actions.current())
  {
    case PlayerAction::Dodge:
      play(dodge_clip[chain], BLEND_TO_DODGE);
      motion_animation = dodge_animation;
      motion_track = dodge_root_track;
      kick_dust(get_global_position());
      roll_sound->play();
      combat_profile.record_dodge();
      profile_dirty = true;
      if (tutorial != nullptr)
        tutorial->notify_dodge();
      break;
    case PlayerAction::Attack:
    case PlayerAction::Attack2:
    case PlayerAction::Attack3:
      play(attack_clip[actions.combo_step()], BLEND_TO_ATTACK);
      motion_animation = attack_animation[actions.combo_step()];
      motion_track = attack_root_track[actions.combo_step()];
      bend_towards_target(wish);
      if (actions.current() == PlayerAction::Attack3)
        combat_profile.record_combo_finisher();
      else
        combat_profile.record_light_attack();
      profile_dirty = true;
      if (tutorial != nullptr)
        tutorial->notify_light_attack();
      break;
    case PlayerAction::RollAttack:
      play(attack_roll_clip, BLEND_TO_ATTACK);
      motion_animation = roll_attack_animation;
      motion_track = roll_attack_root_track;
      bend_towards_target(wish);
      combat_profile.record_roll_attack();
      profile_dirty = true;
      if (tutorial != nullptr)
        tutorial->notify_light_attack();
      break;
    case PlayerAction::RunAttack:
      play(attack_run_clip, BLEND_TO_ATTACK);
      motion_animation = run_attack_animation;
      motion_track = run_attack_root_track;
      bend_towards_target(wish);
      combat_profile.record_run_attack();
      profile_dirty = true;
      if (tutorial != nullptr)
        tutorial->notify_light_attack();
      break;
    case PlayerAction::HeavyAttack:
      play(attack_heavy_clip, BLEND_TO_ATTACK);
      motion_animation = heavy_attack_animation;
      motion_track = heavy_attack_root_track;
      bend_towards_target(wish);
      combat_profile.record_heavy_attack();
      profile_dirty = true;
      if (tutorial != nullptr)
        tutorial->notify_heavy_attack();
      break;
    case PlayerAction::UseItem:
      item_in_use = save.quick_slots().current();
      if (item_in_use == ItemCatalog::FIRE_GREASE || item_in_use == ItemCatalog::ICE_GREASE || item_in_use == ItemCatalog::HOLY_WATER)
        play(grease_clip, BLEND_TO_ITEM);
      else
        play(item_in_use == ItemCatalog::CANDLE ? use_candle_clip : drink_clip, BLEND_TO_ITEM);
      cup->set_visible(item_in_use == ItemCatalog::COFFEE);
      candle->set_visible(item_in_use == ItemCatalog::CANDLE);
      save.inventory().remove(item_in_use);
      refresh_hud();
      return;
    case PlayerAction::Throw:
      play(throw_clip, BLEND_TO_ATTACK);
      if (locked_target() != nullptr)
        target_yaw = yaw_towards(locked_target());
      combat_profile.record_machete_throw();
      profile_dirty = true;
      if (tutorial != nullptr)
        tutorial->notify_thrown_machete();
      break;
    case PlayerAction::Jump:
      vertical_speed = JUMP_SPEED;
      air_time = COYOTE_TIME;
      play(jump_clip, BLEND_TO_DODGE);
      combat_profile.record_jump();
      profile_dirty = true;
      if (tutorial != nullptr)
        tutorial->notify_jump();
      break;
    default:
      play(attack_air_clip, BLEND_TO_ATTACK);
      combat_profile.record_air_attack();
      profile_dirty = true;
      if (tutorial != nullptr)
        tutorial->notify_light_attack();
      break;
  }

  if (actions.stepping_attack() || actions.current() == PlayerAction::AirAttack)
    animator->set_speed_scale(save.stats().attack_rate());
}

void PlayerController::bend_towards_target(const Vector3 & wish)
{
  // A locked target wins over the direction pushed and over anyone closer: that blow is aimed at it.
  const CombatTarget * locked = locked_target();
  Vector3 closest;
  float distance = MAGNET_RANGE;
  if (locked != nullptr)
  {
    target_yaw = yaw_towards(locked);
    closest = (locked->get_global_position() - get_global_position()).slide(UP);
    distance = closest.length();
    if (distance >= MAGNET_RANGE)
      return;
  }
  else
  {
    const Vector3 heading = wish.length_squared() > 0.01f ? wish.normalized() : MODEL_FORWARD.rotated(UP, facing_yaw);
    const TypedArray<Node> targets = get_tree()->get_nodes_in_group("targets");
    for (int i = 0; i < targets.size(); ++i)
    {
      const Vector3 offset = (Object::cast_to<Node3D>(targets[i])->get_global_position() - get_global_position()).slide(UP);
      const float length = offset.length();
      if (length < distance && offset.dot(heading) > MAGNET_COS * length)
      {
        closest = offset;
        distance = length;
      }
    }
    if (distance == MAGNET_RANGE)
      return;
  }

  target_yaw = Math::atan2(closest.x, closest.z);
  const float clip_step = motion_animation->position_track_interpolate(motion_track, motion_animation->get_length()).length();
  step_scale = PlayerActions::step_scale(distance - STRIKE_REACH, clip_step);
}

void PlayerController::hit_targets()
{
  // Asked on each tick: an Area3D on an animated bone reports nothing for a swing this fast.
  hitbox->force_shapecast_update();
  const float blow = PlayerActions::timing(actions.current()).damage * blow_scale();
  for (int i = 0; i < hitbox->get_collision_count(); ++i)
  {
    CombatTarget * target = Object::cast_to<CombatTarget>(hitbox->get_collider(i));
    if (target != nullptr)
    {
      const int damage = blow_on(target, blow);
      const Vector3 hit_point = hitbox->get_collision_point(i);
      target->take_hit(damage, get_global_position(), hit_point);
      coat_target(target);
      if (coat.active() || rage.active())
      {
        const Color c0 = weapon_vfx_color();
        const bool is_fire = (coat.active() && coat.kind() == Status::Burn) || rage.active();
        const Vector3 away = (hit_point - get_global_position()).normalized();
        VfxHelper::spawn_hit_impact(this, hit_point, away, c0, 1.35f, is_fire);
        if (coat.active() && coat.kind() == Status::Chill)
          VfxHelper::spawn_sprite_burst(this, hit_point, VfxHelper::SpriteKind::SparkBolt, c0, Color(0.25f, 0.58f, 0.95f, 0.f), 12, 5.0f, 0.42f, 0.42f, -1.5f, true);
        else if (coat.active() && coat.kind() == Status::Holy)
          VfxHelper::spawn_sprite_burst(this, hit_point, VfxHelper::SpriteKind::FlareStar, c0, Color(1.f, 0.82f, 0.32f, 0.f), 10, 3.8f, 0.44f, 0.45f, 0.8f, true);
        VfxHelper::spawn_flash_light(this, hit_point, c0, 3.2f, 6.2f, 0.2f);
      }
      dealt(damage);
      feel_hit(damage);
      hit_sound->play();
    }
    // Skipped until the next action, so one swing hits a target once.
    hitbox->add_exception_rid(hitbox->get_collider_rid(i));
  }
}

void PlayerController::update_weapon_effects(float delta)
{
  const PlayerAction action = actions.current();
  const Color wcol = weapon_vfx_color();
  const Transform3D blade = hitbox->get_global_transform();
  const Vector3 tip = blade.xform(Vector3(0, BLADE_HALF, 0));
  const bool whirling = action == PlayerAction::Attack3 && actions.elapsed() >= WHIRL_START &&
                        actions.elapsed() < PlayerActions::timing(action).hit_end;
  if (whirling || actions.hitting())
  {
    trail->set_tint(wcol);
    trail->add_sample(blade.origin, tip);
  }

  const ActionTiming & timing = PlayerActions::timing(action);
  const float time = actions.elapsed();
  if (time >= timing.hit_start && time - delta < timing.hit_start && timing.hit_end > timing.hit_start)
  {
    (timing.damage >= HEAVY_DAMAGE ? heavy_swing_sound : swing_sound)->play();
    const Vector3 fwd = MODEL_FORWARD.rotated(UP, facing_yaw);
    const Vector3 swing_pos = get_global_position() + Vector3(0.f, 1.08f, 0.f) + fwd * 0.62f;
    switch (action)
    {
      case PlayerAction::Attack:
        VfxHelper::spawn_slash_arc(this, swing_pos, facing_yaw, 0.34f, 1.32f, wcol, VfxHelper::SlashStyle::Blade, 0.22f, false);
        break;
      case PlayerAction::Attack2:
        VfxHelper::spawn_slash_arc(this, swing_pos, facing_yaw, -0.34f, 1.36f, wcol, VfxHelper::SlashStyle::Blade, 0.22f, true);
        break;
      case PlayerAction::Attack3:
        VfxHelper::spawn_slash_arc(this, swing_pos, facing_yaw, 0.08f, 1.68f, wcol, VfxHelper::SlashStyle::HeavyBlade, 0.28f, false);
        break;
      case PlayerAction::HeavyAttack:
        VfxHelper::spawn_slash_arc(this, swing_pos + fwd * 0.15f, facing_yaw, 0.18f, 1.85f, wcol, VfxHelper::SlashStyle::HeavyBlade, 0.30f, false);
        break;
      case PlayerAction::RunAttack:
        VfxHelper::spawn_slash_arc(this, swing_pos, facing_yaw, 0.f, 1.55f, wcol, VfxHelper::SlashStyle::LungePierce, 0.24f, false);
        break;
      case PlayerAction::RollAttack:
        VfxHelper::spawn_slash_arc(this, swing_pos - Vector3(0.f, 0.18f, 0.f), facing_yaw, -0.14f, 1.44f, wcol, VfxHelper::SlashStyle::Blade, 0.22f, true);
        break;
      case PlayerAction::AirAttack:
        VfxHelper::spawn_slash_arc(this, swing_pos, facing_yaw, 1.15f, 1.62f, wcol, VfxHelper::SlashStyle::HeavyBlade, 0.26f, false);
        break;
      default:
        break;
    }
  }
  if (action == PlayerAction::Attack3 && time >= WHIRL_START && time - delta < WHIRL_START)
    heavy_swing_sound->play();

  if (!actions.hit_ground(delta) || action == PlayerAction::UseItem || action == PlayerAction::Throw)
    return;
  if (action == PlayerAction::Dodge)
  {
    kick_dust(get_global_position());
    roll_land_sound->play();
    return;
  }
  const Vector3 slam_at(tip.x, get_global_position().y, tip.z);
  kick_dust(slam_at);
  slam_sound->play();
  VfxHelper::spawn_ground_slam(this, slam_at, wcol, Color(0.56f, 0.50f, 0.44f, 0.70f), 3.3f, 0.40f);
  camera_shake = MIN(camera_shake + SLAM_SHAKE, 1.f);
  camera_kick = 1.f;
}

void PlayerController::kick_dust(const Vector3 & where)
{
  dust->set_global_position(where);
  dust->restart();
  VfxHelper::spawn_sprite_burst(
    this,
    where + Vector3(0.f, 0.12f, 0.f),
    VfxHelper::SpriteKind::SmokePuff,
    Color(0.64f, 0.58f, 0.50f, 0.52f),
    Color(0.32f, 0.28f, 0.25f, 0.f),
    8,
    2.2f,
    0.46f,
    0.55f,
    -0.8f,
    false);
}

void PlayerController::feel_hit(int damage)
{
  camera_shake = MIN(camera_shake + damage * SHAKE_PER_DAMAGE, 1.f);

  Engine::get_singleton()->set_time_scale(HITSTOP_TIME_SCALE);
  Ref<SceneTreeTimer> timer = get_tree()->create_timer(damage * HITSTOP_PER_DAMAGE, true, false, true);
  timer->connect("timeout", callable_mp(this, &PlayerController::end_hitstop));
}

void PlayerController::end_hitstop()
{
  Engine::get_singleton()->set_time_scale(1.0);
}

void PlayerController::take_hit(int raw_damage, const Vector3 & attacker)
{
  if (actions.invulnerable() || cutscene_active)
    return;
  const int damage = Math::round(raw_damage * rage.damage_taken_scale());
  if (save.has_skill(MacheteSkill::RAGE))
    rage.take(damage);

  const Vector3 away = (get_global_position() - attacker).slide(UP).normalized();
  target_yaw = Math::atan2(-away.x, -away.z);
  set_velocity(away * HURT_PUSH);
  land_time = 0.f;
  flourish_time = 0.f;
  animator->set_speed_scale(1.f);
  feel_hit(damage);
  hit_sound->play();
  MusicManager::play_sfx(this, "res://audio/sfx/player_hurt.ogg", -4.f, 0.92f, 1.08f);
  const Vector3 hit_center = get_global_position() + Vector3(0.f, 1.1f, 0.f);
  VfxHelper::spawn_hit_impact(this, hit_center, away, Color(0.95f, 0.14f, 0.16f, 0.96f), 1.25f, false);
  VfxHelper::spawn_sprite_burst(this, hit_center, VfxHelper::SpriteKind::SmokeWisp, Color(0.75f, 0.10f, 0.12f, 0.72f), Color(0.24f, 0.03f, 0.04f, 0.f), 12, 3.8f, 0.46f, 0.46f, -3.5f, false);
  VfxHelper::spawn_flash_light(this, hit_center, Color(0.95f, 0.18f, 0.16f), 2.4f, 4.8f, 0.18f);

  health.damage(damage);
  combat_profile.record_hit_taken(damage);
  profile_dirty = true;
  if (health.dead())
  {
    combat_profile.record_death();
    flush_combat_profile();
    MusicManager::play_sfx(this, "res://audio/sfx/player_death.ogg", -2.5f, 0.98f, 1.02f);
    actions.die();
    release_lock();
    death_phase = DeathPhase::WaitingRevive;
    death_timer = 0.f;
    if (tutorial != nullptr)
      tutorial->set_visible(false);
    Input::get_singleton()->set_mouse_mode(Input::MOUSE_MODE_VISIBLE);
    coat.clear();
    rage.reset();
    feast_time = 0.f;
    sweet_time = 0.f;
    drop_thrown_machete();
    current_clip = StringName();
    play(death_clip, BLEND_TO_DEATH);
    clear_dropped_lochas();
    const Vector3 where = get_global_position();
    save.die(where.x, where.y, where.z);
    SaveFile::write(save);
    refresh_hud();
    return;
  }
  actions.hurt();
  current_clip = StringName();
  play(hurt_clip, BLEND_TO_DODGE);
}

void PlayerController::setup_death_ui()
{
  Node * hud = get_node<Node>("Hud");
  Ref<Theme> street_theme = ResourceLoader::get_singleton()->load("res://ui/street_theme.tres");

  if (death_screen != nullptr)
  {
    death_screen->set_mouse_filter(Control::MOUSE_FILTER_STOP);
    if (Control * title = death_screen->get_node_or_null("Text") != nullptr ? death_screen->get_node<Control>("Text") : nullptr)
      title->set_offset(SIDE_BOTTOM, -88.f);

    revive_button = memnew(Control);
    revive_button->set_name("ReviveButton");
    revive_button->set_anchors_preset(Control::PRESET_CENTER);
    revive_button->set_offset(SIDE_LEFT, -185.f);
    revive_button->set_offset(SIDE_RIGHT, 185.f);
    revive_button->set_offset(SIDE_TOP, 52.f);
    revive_button->set_offset(SIDE_BOTTOM, 108.f);
    revive_button->set_pivot_offset(Vector2(185.f, 28.f));
    revive_button->set_mouse_filter(Control::MOUSE_FILTER_STOP);
    revive_button->set_default_cursor_shape(Control::CURSOR_POINTING_HAND);
    revive_button->connect("gui_input", callable_mp(this, &PlayerController::on_revive_gui_input));
    revive_button->connect("mouse_entered", callable_mp(this, &PlayerController::on_revive_hover).bind(true));
    revive_button->connect("mouse_exited", callable_mp(this, &PlayerController::on_revive_hover).bind(false));
    death_screen->add_child(revive_button);

    FacetPlate * plate = memnew(FacetPlate);
    plate->set_name("Plate");
    plate->set_anchors_preset(Control::PRESET_FULL_RECT);
    plate->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
    plate->set_style(FacetPlate::STYLE_STRIP);
    plate->set_self_modulate(Color(0.58f, 0.24f, 0.22f, 0.94f));
    revive_button->add_child(plate);

    Label * label = memnew(Label);
    label->set_anchors_preset(Control::PRESET_FULL_RECT);
    label->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
    if (street_theme.is_valid())
      label->set_theme(street_theme);
    label->set_theme_type_variation("SignLabel");
    label->add_theme_font_size_override("font_size", 24);
    label->add_theme_color_override("font_color", UiPalette::PLASTER);
    label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
    label->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
    label->set_text(String::utf8("Revivir en la última capilla"));
    revive_button->add_child(label);
  }

  ColorRect * blackout = memnew(ColorRect);
  blackout->set_name("RespawnBlackout");
  blackout->set_anchors_preset(Control::PRESET_FULL_RECT);
  blackout->set_mouse_filter(Control::MOUSE_FILTER_STOP);
  blackout->set_color(Color(0.f, 0.f, 0.f, 0.f));
  blackout->set_visible(false);
  hud->add_child(blackout);
  respawn_blackout = blackout;
}

void PlayerController::on_revive_gui_input(const Ref<InputEvent> & event)
{
  const InputEventMouseButton * click = Object::cast_to<InputEventMouseButton>(*event);
  if (click != nullptr && click->is_pressed() && click->get_button_index() == MOUSE_BUTTON_LEFT)
  {
    begin_revive();
    get_viewport()->set_input_as_handled();
  }
}

void PlayerController::on_revive_hover(bool hovering)
{
  if (revive_button == nullptr || death_phase != DeathPhase::WaitingRevive)
    return;
  const float scale = hovering ? 1.045f : 1.f;
  revive_button->create_tween()->tween_property(revive_button, "scale", Vector2(scale, scale), 0.12f)
    ->set_trans(Tween::TRANS_BACK)->set_ease(Tween::EASE_OUT);
  if (CanvasItem * plate = revive_button->get_node_or_null("Plate") != nullptr ? revive_button->get_node<CanvasItem>("Plate") : nullptr)
    plate->set_self_modulate(hovering ? Color(0.84f, 0.30f, 0.25f, 1.f) : Color(0.58f, 0.24f, 0.22f, 0.94f));
  if (hovering)
    UiSounds::play(this, "Move");
}

void PlayerController::begin_revive()
{
  if (death_phase != DeathPhase::WaitingRevive || death_timer < DEATH_FADE)
    return;
  UiSounds::play(this, "Accept");
  death_phase = DeathPhase::Blackout;
  death_timer = 0.f;
  Input::get_singleton()->set_mouse_mode(Input::MOUSE_MODE_CAPTURED);
  if (respawn_blackout != nullptr)
  {
    respawn_blackout->set_visible(true);
    Object::cast_to<ColorRect>(respawn_blackout)->set_color(Color(0.f, 0.f, 0.f, 0.f));
  }
}

void PlayerController::respawn()
{
  set_global_position(spawn_point);
  set_velocity(Vector3());
  camera_focus = spawn_point + UP * CAMERA_HEIGHT;
  if (camera_pivot != nullptr)
  {
    camera_pivot->set_global_position(camera_focus);
    camera_pivot->reset_physics_interpolation();
  }
  reset_physics_interpolation();
  health.restore();
  actions.revive();
  ++respawns;
  play(idle_clip, BLEND_TO_IDLE);
  save.refill_coffee();
  SaveFile::write(save);
  drop_lochas(); // Only now: at the place of death it would hand them straight back.
  refresh_hud();
}

void PlayerController::earn(int lochas)
{
  save.earn(save.bounty(lochas));
  SaveFile::write(save);
  refresh_hud();
}

void PlayerController::pick_up(const String & item_key, int amount, int pickup_id)
{
  const ItemId item = ItemCatalog::instance().find(item_key.utf8().get_data());
  if (item == NO_ITEM)
  {
    UtilityFunctions::push_warning("A pickup names an unknown item: ", item_key);
    return;
  }
  const int kept = save.collect(item, amount);
  save.take_pickup(pickup_id);
  SaveFile::write(save);
  refresh_hud();
  MusicManager::play_sfx(this, "res://audio/sfx/loot_pickup.ogg", -4.5f, 0.96f, 1.06f);
  VfxHelper::spawn_burst(this, get_global_position() + Vector3(0.f, 0.9f, 0.f), Color(1.f, 0.9f, 0.48f, 0.95f), Color(1.f, 0.72f, 0.2f, 0.f), 18, 3.2f, 0.07f, 0.55f, 1.2f, true);
  const String name = String::utf8(ItemCatalog::instance()[item].name);
  show_toast(kept > 0 ? vformat("%s  x%d", name, kept) : vformat(String::utf8("%s al máximo"), name));
}

bool PlayerController::prefer_npc_over_chapel() const
{
  if (nearby_npc == nullptr)
    return false;
  if (nearby_chapel == nullptr)
    return true;
  const Vector3 pos = get_global_position();
  const float npc_dist = (nearby_npc->get_global_position() - pos).slide(UP).length_squared();
  const float chapel_dist = (nearby_chapel->respawn_point() - pos).slide(UP).length_squared();
  return npc_dist < chapel_dist;
}

void PlayerController::refresh_prompt()
{
  if (prefer_npc_over_chapel())
    prompt_label->set_text(nearby_npc->get_prompt_text());
  else if (nearby_chapel != nullptr)
    prompt_label->set_text("E  Capilla");
  else if (nearby_merchant != nullptr)
    prompt_label->set_text("E  Bachaquero");
  else if (nearby_gate != nullptr)
    prompt_label->set_text(nearby_gate->openable_by(this) ? String::utf8("E  Abrir portón") : String::utf8("Cerrado por el otro lado"));
  else if (nearby_transition != nullptr)
    prompt_label->set_text(nearby_transition->get_prompt_text());
  else
    prompt_label->set_text("");
}

void PlayerController::set_nearby_chapel(Chapel * chapel)
{
  nearby_chapel = chapel;
  if (chapel != nullptr && chapel->get_chapel_id() == LLANO_CHAPEL_ID)
    save.take_pickup(BIT_LLANO_CHAPEL_UNLOCKED);
  refresh_prompt();
}

void PlayerController::set_nearby_npc(DialogueNpc * npc)
{
  nearby_npc = npc;
  refresh_prompt();
}

void PlayerController::set_nearby_merchant(Merchant * merchant)
{
  nearby_merchant = merchant;
  refresh_prompt();
}

void PlayerController::set_nearby_gate(ShortcutGate * gate)
{
  nearby_gate = gate;
  refresh_prompt();
}

void PlayerController::set_nearby_transition(LevelTransition * transition)
{
  nearby_transition = transition;
  refresh_prompt();
}

void PlayerController::save_progress()
{
  SaveFile::write(save);
  flush_combat_profile();
}

void PlayerController::flush_combat_profile()
{
  CombatProfileFile::write(combat_profile, String::utf8(save.player_name().c_str()));
  profile_dirty = false;
  profile_flush_timer = 0.f;
}

bool PlayerController::reload_combat_profile()
{
  if (!CombatProfileFile::reload_live_json(combat_profile))
    return false;
  flush_combat_profile(); // Re-write recomputed analysis & adaptive bonuses back to JSON.
  return true;
}

void PlayerController::update_combat_profile(float delta)
{
  if (!health.dead() && !cutscene_active)
  {
    profile_sample_timer += delta;
    if (profile_sample_timer >= 0.45f)
    {
      profile_sample_timer = 0.f;
      const CombatTarget * locked = locked_target();
      float nearest = 18.f;
      if (locked != nullptr && !locked->is_down())
      {
        nearest = (locked->get_global_position() - get_global_position()).slide(UP).length();
      }
      else if (get_tree() != nullptr)
      {
        const TypedArray<Node> targets = get_tree()->get_nodes_in_group("targets");
        const Vector3 here = get_global_position();
        for (int i = 0; i < targets.size(); ++i)
        {
          const CombatTarget * target = Object::cast_to<CombatTarget>(targets[i]);
          if (target == nullptr || target->is_down())
            continue;
          const float d = (target->get_global_position() - here).slide(UP).length();
          if (d < nearest)
            nearest = d;
        }
      }
      if (nearest < 18.f)
      {
        combat_profile.record_combat_distance(nearest);
        profile_dirty = true;
      }
    }
  }

  if (profile_dirty)
  {
    profile_flush_timer += delta;
    if (profile_flush_timer >= 2.5f)
      flush_combat_profile();
  }
}

void PlayerController::begin_dialogue_camera(Node3D * npc)
{
  release_lock();
  dialogue_npc = npc;
  dialogue_npc_speaks = true;
  saved_camera_yaw = camera_yaw;
  saved_camera_pitch = camera_pitch;
  dialogue_exit_blend = 0.f;
  dialogue_repositioning = false;
  if (npc != nullptr)
  {
    target_yaw = yaw_towards(npc);
    const Vector3 npc_pos = npc->get_global_position();
    Vector3 npc_fwd = npc->get_global_basis().get_column(2).slide(UP);
    if (npc_fwd.length_squared() < 0.001f)
      npc_fwd = (get_global_position() - npc_pos).slide(UP);
    if (npc_fwd.length_squared() > 0.001f)
    {
      dialogue_stand_target = npc_pos + npc_fwd.normalized() * DIALOGUE_STAND_DISTANCE;
      dialogue_repositioning = true;
      dialogue_reposition_timer = DIALOGUE_REPOSITION_TIMEOUT;
    }
  }
}

void PlayerController::end_dialogue_camera()
{
  if (dialogue_npc != nullptr)
    dialogue_exit_blend = DIALOGUE_EXIT_TIME;
  dialogue_npc = nullptr;
  dialogue_repositioning = false;
}

void PlayerController::talk_to_npc()
{
  if (nearby_npc == nullptr || dialogue == nullptr)
    return;
  constexpr int PRIEST_INTRO_ID = 200;
  DialogueNpc * npc = nearby_npc;
  const String pname = String::utf8(save.player_name().c_str());
  begin_dialogue_camera(npc);

  std::vector<DialogueLine> lines;
  if (!save.pickup_taken(PRIEST_INTRO_ID))
  {
    lines = {
      {String::utf8("Padre"), String::utf8("Pasa, hijo. Aquí no entran. Mientras quede una vela encendida, la capilla aguanta."), true},
      {"P", String::utf8("En la avenida... escuché un silbido antes de chocar."), false},
      {String::utf8("Padre"), String::utf8("El Silbón. Antes era un cuento para que los muchachos no salieran tarde. Ya no."), true},
      {String::utf8("Padre"), String::utf8("Dicen que mató a su propio padre y que carga los huesos en un saco a la espalda. Se alimenta de la culpa... y de la tristeza que dejó este país vacío."), true},
      {String::utf8("Padre"), String::utf8("Desde que se apagó la música en las calles, anda suelto hacia el llano. Si lo escuchas cerca, todavía está lejos; si casi no se oye, corre."), true},
      {"P", String::utf8("Necesito cruzar. Mi mamá vive del otro lado."), false},
      {String::utf8("Padre"), String::utf8("Entonces descansa en el altar cuando te haga falta y cuida esa rabia. Dios te acompañe, muchacho."), true},
    };
    dialogue->start(
      lines,
      pname,
      [this, npc](bool speaking)
      {
        dialogue_npc_speaks = speaking;
        npc->set_talking(speaking);
      },
      [this]()
      {
        end_dialogue_camera();
        remember(PRIEST_INTRO_ID);
      });
  }
  else
  {
    lines = {
      {String::utf8("Padre"), String::utf8("Si ves huesos regados más adelante, no te confíes. El silencio siempre llega antes que él."), true},
      {String::utf8("Padre"), String::utf8("La capilla sigue abierta. Vuelve cuando necesites aire."), true},
    };
    dialogue->start(
      lines,
      pname,
      [this, npc](bool speaking)
      {
        dialogue_npc_speaks = speaking;
        npc->set_talking(speaking);
      },
      [this]() { end_dialogue_camera(); });
  }
}

void PlayerController::start_merchant_intro()
{
  if (nearby_merchant == nullptr || dialogue == nullptr)
    return;
  constexpr int MERCHANT_INTRO_ID = 201;
  Merchant * merchant = nearby_merchant;
  const String pname = String::utf8(save.player_name().c_str());
  begin_dialogue_camera(merchant);
  const std::vector<DialogueLine> lines = {
    {String::utf8("Bachaquero"), String::utf8("¡Epa, mano! Pensé que ya no quedaba gente viva por esta avenida. Y con machete nuevo y todo."), true},
    {String::utf8("Bachaquero"), String::utf8("¿Traes lochas? Eso sí me sirve. Billetes ni me los saques, que ya no sirven ni para prender un fogón."), true},
    {String::utf8("Bachaquero"), String::utf8("Tengo café para que no te mueras en la esquina, y cosas que no pierden valor. Si te quieres afilar ese machete, también resuelvo."), true},
    {String::utf8("Bachaquero"), String::utf8("Eso sí, te aviso de una vez: compra hoy. Cada vez que te echas a dormir en esa capilla, todo amanece más caro. Aquí nadie fía."), true},
  };
  dialogue->start(
    lines,
    pname,
    [this, merchant](bool speaking)
    {
      dialogue_npc_speaks = speaking;
      merchant->set_talking(speaking);
    },
    [this]()
    {
      end_dialogue_camera();
      remember(MERCHANT_INTRO_ID);
      if (nearby_merchant != nullptr)
        menu->open(MenuScreen::Shop);
    });
}

void PlayerController::talk_to_merchant()
{
  if (nearby_merchant == nullptr || dialogue == nullptr)
    return;
  Merchant * merchant = nearby_merchant;
  const String pname = String::utf8(save.player_name().c_str());
  begin_dialogue_camera(merchant);
  static const char * const CHAT_LINES[] = {
    "Aprovéchalo hoy, mano, que mañana cuesta el doble.",
    "Si consigues algo viejo que todavía valga la pena —un disco, un dominó—, tráemelo. Eso no se devalúa.",
  };
  const char * text = CHAT_LINES[merchant_chat_index % 2];
  ++merchant_chat_index;
  const std::vector<DialogueLine> lines = {
    {String::utf8("Bachaquero"), String::utf8(text), true},
  };
  dialogue->start(
    lines,
    pname,
    [this, merchant](bool speaking)
    {
      dialogue_npc_speaks = speaking;
      merchant->set_talking(speaking);
    },
    [this]() { end_dialogue_camera(); });
}

void PlayerController::remember(int id)
{
  save.take_pickup(id);
  SaveFile::write(save);
}

Zone PlayerController::merchant_zone() const
{
  return nearby_merchant != nullptr ? nearby_merchant->zone_kind() : Zone::Avenue;
}

bool PlayerController::buy(ItemId item)
{
  if (!save.buy(item, merchant_zone()))
    return false;
  SaveFile::write(save);
  refresh_hud();
  return true;
}

bool PlayerController::learn(int skill)
{
  if (!save.learn(skill, merchant_zone()))
    return false;
  SaveFile::write(save);
  refresh_hud();
  return true;
}

bool PlayerController::wear(ItemId item)
{
  if (!save.wear(item))
    return false;
  SaveFile::write(save);
  refresh_hud();
  return true;
}

bool PlayerController::carry(ItemId item)
{
  if (!save.carry(item))
    return false;
  SaveFile::write(save);
  refresh_hud();
  return true;
}

bool PlayerController::sell(ItemId item)
{
  if (!save.sell(item, merchant_zone()))
    return false;
  SaveFile::write(save);
  refresh_hud();
  return true;
}

void PlayerController::rest()
{
  save.rest(nearby_chapel->get_chapel_id());
  drop_thrown_machete(); // revive() below puts the machete back in the hand.
  spawn_point = nearby_chapel->respawn_point();
  health.restore();
  actions.revive();
  ++respawns;
  SaveFile::write(save);
  flush_combat_profile();
  refresh_hud();
  MusicManager::play_sfx(this, "res://audio/sfx/chapel_rest.ogg", -3.f, 0.98f, 1.02f);
  const Vector3 here = get_global_position();
  VfxHelper::spawn_spectral_pillar(this, here, Color(1.f, 0.92f, 0.56f, 0.92f), Color(0.96f, 0.68f, 0.24f, 0.78f), 1.45f, 6.2f, 1.35f, false);
  VfxHelper::spawn_sprite_burst(this, here + Vector3(0.f, 0.4f, 0.f), VfxHelper::SpriteKind::SoftGlow, Color(1.f, 0.92f, 0.55f, 0.95f), Color(1.f, 0.68f, 0.22f, 0.f), 28, 2.8f, 0.36f, 1.2f, 1.3f, true, true, 1.1f);
}

bool PlayerController::has_chapel_teleport() const
{
  if (nearby_chapel == nullptr)
    return false;
  const int id = nearby_chapel->get_chapel_id();
  if (id == LLANO_CHAPEL_ID)
    return true;
  return id == AVENUE_CHAPEL_ID && save.pickup_taken(BIT_LLANO_CHAPEL_UNLOCKED);
}

String PlayerController::chapel_teleport_label() const
{
  if (nearby_chapel != nullptr && nearby_chapel->get_chapel_id() == LLANO_CHAPEL_ID)
    return String::utf8("Volver a la capilla anterior");
  return String::utf8("Viajar a la capilla de El Llano");
}

void PlayerController::teleport_from_chapel()
{
  if (teleporting_chapel || !has_chapel_teleport())
    return;
  teleporting_chapel = true;

  const bool from_llano = nearby_chapel->get_chapel_id() == LLANO_CHAPEL_ID;
  const int target_chapel = from_llano ? AVENUE_CHAPEL_ID : LLANO_CHAPEL_ID;
  const String target_scene = from_llano ? AVENUE_SCENE_PATH : LLANO_SCENE_PATH;

  save.take_pickup(BIT_LLANO_CHAPEL_UNLOCKED);
  save.set_chapel(target_chapel);
  SaveFile::write(save);
  flush_combat_profile();

  get_tree()->set_pause(false);
  Engine::get_singleton()->set_time_scale(1.0);
  Input::get_singleton()->set_default_cursor_shape(Input::CURSOR_ARROW);
  Input::get_singleton()->set_mouse_mode(Input::MOUSE_MODE_CAPTURED);
  MusicManager::play_sfx(this, "res://audio/sfx/chapel_rest.ogg", -3.f, 1.05f, 1.12f);

  if (respawn_blackout != nullptr)
  {
    ColorRect * blackout = Object::cast_to<ColorRect>(respawn_blackout);
    blackout->set_visible(true);
    blackout->set_color(Color(0.f, 0.f, 0.f, 0.f));
    Ref<Tween> tween = create_tween();
    tween->tween_property(blackout, NodePath("color:a"), 1.f, CHAPEL_TELEPORT_FADE);
    tween->tween_callback(callable_mp(this, &PlayerController::finish_chapel_teleport).bind(target_scene));
  }
  else
    finish_chapel_teleport(target_scene);
}

void PlayerController::finish_chapel_teleport(const String & target_scene)
{
  get_tree()->call_deferred("change_scene_to_file", target_scene);
}

void PlayerController::recover_lochas()
{
  clear_dropped_lochas();
  const int recovered = save.recover();
  SaveFile::write(save);
  refresh_hud();
  MusicManager::play_sfx(this, "res://audio/sfx/loot_pickup.ogg", -3.5f, 0.94f, 1.02f);
  VfxHelper::spawn_burst(this, get_global_position() + Vector3(0.f, 0.8f, 0.f), Color(1.f, 0.88f, 0.42f, 0.95f), Color(1.f, 0.62f, 0.15f, 0.f), 26, 3.8f, 0.08f, 0.7f, 1.4f, true);
  show_toast(vformat("%d lochas recuperadas", recovered));
  if (tutorial != nullptr)
    tutorial->notify_recovered_lochas();
}

bool PlayerController::raise_stat(Stat stat)
{
  if (!save.raise(stat, chapel_zone()))
    return false;
  apply_stats();
  SaveFile::write(save);
  refresh_hud();
  return true;
}

Zone PlayerController::chapel_zone() const
{
  return nearby_chapel != nullptr ? nearby_chapel->zone_kind() : Zone::Avenue;
}

void PlayerController::freeze_inflation(Zone zone)
{
  save.freeze_inflation(zone);
  SaveFile::write(save);
}

void PlayerController::set_cutscene_active(bool active)
{
  if (cutscene_active == active)
    return;
  cutscene_active = active;
  if (active)
  {
    release_lock();
    drop_thrown_machete();
    set_velocity(Vector3());
    end_hitstop();
    camera_shake = 0.f;
    camera_kick = 0.f;
    land_time = 0.f;
    flourish_time = 0.f;
    lean = 0.f;
    tilt = 0.f;
    if (cup != nullptr)
      cup->set_visible(false);
    if (candle != nullptr)
      candle->set_visible(false);
    if (!health.dead())
    {
      actions.cancel();
      if (animator != nullptr)
      {
        animator->set_speed_scale(1.f);
        play(idle_clip, BLEND_TO_IDLE);
      }
    }
  }
  else
  {
    cutscene_closed_frame = Engine::get_singleton()->get_physics_frames();
    if (camera != nullptr)
      camera->make_current();
    Input::get_singleton()->set_mouse_mode(Input::MOUSE_MODE_CAPTURED);
    refresh_hud();
  }
}

void PlayerController::face_towards(const Vector3 & world_point)
{
  const Vector3 offset = (world_point - get_global_position()).slide(UP);
  if (offset.length_squared() > 0.001f)
    target_yaw = Math::atan2(offset.x, offset.z);
}

void PlayerController::align_camera_towards(const Vector3 & world_point)
{
  const Vector3 offset = (world_point - get_global_position()).slide(UP);
  if (offset.length_squared() > 0.001f)
    camera_yaw = Math::atan2(-offset.x, -offset.z);
  camera_pitch = -0.18f;
  camera_focus = get_global_position() + UP * CAMERA_HEIGHT;
  dialogue_exit_blend = 0.f;
  if (camera_pivot != nullptr)
  {
    camera_pivot->set_global_position(camera_focus);
    camera_pivot->set_rotation(Vector3(camera_pitch, camera_yaw, 0.f));
    camera_pivot->reset_physics_interpolation();
  }
  if (spring_arm != nullptr)
    spring_arm->set_length(base_spring_length);
  if (camera != nullptr)
    camera->set_fov(base_fov);
}

void PlayerController::apply_stats()
{
  health.set_maximum(save.stats().max_health());
}

void PlayerController::place_at_saved_chapel()
{
  const TypedArray<Node> chapels = get_tree()->get_nodes_in_group("chapels");
  for (int i = 0; i < chapels.size(); ++i)
  {
    const Chapel * chapel = Object::cast_to<Chapel>(chapels[i]);
    if (chapel->get_chapel_id() != save.chapel())
      continue;
    spawn_point = chapel->respawn_point();
    set_global_position(spawn_point);
    camera_focus = spawn_point + UP * CAMERA_HEIGHT;
    return;
  }
}

void PlayerController::drop_lochas()
{
  if (!save.has_death_mark())
    return;

  const Ref<PackedScene> scene = ResourceLoader::get_singleton()->load("res://scenes/world/lost_lochas.tscn");
  dropped_lochas = Object::cast_to<LostLochas>(scene->instantiate());
  const DeathMark & mark = save.death_mark();
  get_parent()->add_child(dropped_lochas);
  dropped_lochas->set_global_position(Vector3(mark.x, mark.y, mark.z));
}

void PlayerController::clear_dropped_lochas()
{
  if (dropped_lochas == nullptr)
    return;
  dropped_lochas->queue_free();
  dropped_lochas = nullptr;
}

void PlayerController::read_item_input()
{
  Input * input = Input::get_singleton();
  const bool alive = !health.dead();

  if (input->is_action_just_pressed(next_item_input))
  {
    save.quick_slots().next(save.inventory());
    refresh_hud();
    if (tutorial != nullptr)
      tutorial->notify_next_item();
  }
  if (input->is_action_just_pressed(throw_input) && save.has_skill(MacheteSkill::THROW) && !actions.weapon_away())
    actions.press(PlayerAction::Throw);
  if (input->is_action_just_pressed(rage_input) && save.has_skill(MacheteSkill::RAGE) && alive && rage.activate())
  {
    combat_profile.record_rage_activation();
    profile_dirty = true;
    show_toast(String::utf8("¡Arrechera!"));
    camera_shake = MIN(camera_shake + RAGE_SHAKE, 1.f);
    camera_kick = 1.f;
    slam_sound->play();
    MusicManager::play_sfx(this, "res://audio/sfx/rage_activate.ogg", -2.f, 0.98f, 1.03f);
    const Vector3 here = get_global_position();
    VfxHelper::spawn_spectral_pillar(this, here, Color(1.f, 0.36f, 0.14f, 0.96f), Color(0.96f, 0.10f, 0.08f, 0.86f), 1.45f, 5.8f, 1.15f, true);
    VfxHelper::spawn_sonic_rings(this, here, Color(1.f, 0.26f, 0.12f, 0.92f), 5.4f, 2, 0.56f);
    if (tutorial != nullptr)
      tutorial->notify_rage_activated();
  }
  if (input->is_action_just_pressed(inventory_input))
  {
    menu->open(MenuScreen::Inventory);
    if (tutorial != nullptr)
      tutorial->notify_inventory_opened();
  }
  if (input->is_action_just_pressed(interact_input) && tutorial != nullptr && alive)
    tutorial->notify_interact();
  if (input->is_action_just_pressed(interact_input) && prompt_label->get_text().begins_with("E  "))
    prompt_label->press();
  if (input->is_action_just_pressed(interact_input) && prefer_npc_over_chapel() && alive)
    talk_to_npc();
  else if (input->is_action_just_pressed(interact_input) && nearby_chapel != nullptr && alive)
  {
    menu->open(MenuScreen::Chapel);
    if (tutorial != nullptr)
      tutorial->notify_chapel_opened();
  }
  else if (input->is_action_just_pressed(interact_input) && nearby_merchant != nullptr && alive)
  {
    constexpr int MERCHANT_INTRO_ID = 201;
    if (!save.pickup_taken(MERCHANT_INTRO_ID))
      start_merchant_intro();
    else
      menu->open(MenuScreen::Shop);
    if (tutorial != nullptr)
      tutorial->notify_merchant_opened();
  }
  else if (input->is_action_just_pressed(interact_input) && nearby_gate != nullptr && alive)
    nearby_gate->open(*this);
  else if (input->is_action_just_pressed(interact_input) && nearby_transition != nullptr && alive)
    nearby_transition->trigger(*this);

  const ItemId item = save.quick_slots().current();
  if (input->is_action_just_pressed(use_item_input) && item != NO_ITEM && save.inventory().count(item) > 0)
    actions.press(PlayerAction::UseItem);
}

void PlayerController::use_item()
{
  if (item_in_use == ItemCatalog::COFFEE)
  {
    health.heal(COFFEE_HEAL);
    combat_profile.record_coffee_heal();
    profile_dirty = true;
    if (tutorial != nullptr)
      tutorial->notify_used_coffee();
    MusicManager::play_sfx(this, "res://audio/sfx/coffee_drink.ogg", -3.5f, 0.96f, 1.04f);
    VfxHelper::spawn_sprite_burst(this, get_global_position() + Vector3(0.f, 0.5f, 0.f), VfxHelper::SpriteKind::SoftGlow, Color(0.55f, 0.98f, 0.58f, 0.95f), Color(1.f, 0.88f, 0.42f, 0.f), 22, 2.6f, 0.36f, 0.85f, 1.3f, true, true, 0.75f);
    VfxHelper::spawn_shockwave(this, get_global_position(), Color(0.52f, 0.95f, 0.55f, 0.65f), 0.3f, 2.2f, 0.45f);
    VfxHelper::spawn_flash_light(this, get_global_position() + Vector3(0.f, 1.2f, 0.f), Color(0.85f, 0.95f, 0.55f), 2.4f, 5.5f, 0.42f);
  }
  else if (item_in_use == ItemCatalog::CANDLE)
  {
    MusicManager::play_sfx(this, "res://audio/sfx/candle_use.ogg", -3.f, 0.98f, 1.02f);
    VfxHelper::spawn_spectral_pillar(this, get_global_position(), Color(1.f, 0.88f, 0.45f, 0.92f), Color(1.f, 0.48f, 0.16f, 0.8f), 1.15f, 5.2f, 0.95f, true);
    set_global_position(spawn_point);
    set_velocity(Vector3());
    camera_focus = spawn_point + UP * CAMERA_HEIGHT;
    if (camera_pivot != nullptr)
    {
      camera_pivot->set_global_position(camera_focus);
      camera_pivot->reset_physics_interpolation();
    }
    reset_physics_interpolation();
    release_lock();
    SaveFile::write(save);
    VfxHelper::spawn_spectral_pillar(this, spawn_point, Color(1.f, 0.88f, 0.45f, 0.92f), Color(1.f, 0.48f, 0.16f, 0.8f), 1.15f, 5.2f, 0.95f, true);
  }
  else if (item_in_use == ItemCatalog::FIRE_GREASE || item_in_use == ItemCatalog::ICE_GREASE || item_in_use == ItemCatalog::HOLY_WATER)
  {
    const Status kind = item_in_use == ItemCatalog::FIRE_GREASE ? Status::Burn
                      : item_in_use == ItemCatalog::ICE_GREASE ? Status::Chill : Status::Holy;
    coat.apply(kind); // Replaces whatever coat was on: one at a time.
    SaveFile::write(save);
    const Vector3 blade_pos = weapon_bone != nullptr ? weapon_bone->get_global_position() : get_global_position() + Vector3(0.f, 1.1f, 0.f);
    if (kind == Status::Burn)
    {
      MusicManager::play_sfx(this, "res://audio/sfx/grease_fire.ogg", -3.f, 0.96f, 1.04f);
      VfxHelper::spawn_sprite_burst(this, blade_pos, VfxHelper::SpriteKind::FlameBurst, Color(1.f, 0.56f, 0.12f, 0.96f), Color(0.85f, 0.14f, 0.04f, 0.f), 22, 3.8f, 0.48f, 0.62f, 1.6f, true);
      VfxHelper::spawn_shockwave(this, get_global_position(), Color(1.f, 0.46f, 0.10f, 0.72f), 0.35f, 2.6f, 0.4f);
      VfxHelper::spawn_flash_light(this, blade_pos, Color(1.f, 0.5f, 0.12f), 3.0f, 6.0f, 0.38f);
    }
    else if (kind == Status::Chill)
    {
      MusicManager::play_sfx(this, "res://audio/sfx/grease_ice.ogg", -3.f, 0.96f, 1.04f);
      VfxHelper::spawn_sprite_burst(this, blade_pos, VfxHelper::SpriteKind::SparkBolt, Color(0.62f, 0.94f, 1.f, 0.96f), Color(0.24f, 0.52f, 0.92f, 0.f), 22, 3.8f, 0.48f, 0.62f, -0.8f, true);
      VfxHelper::spawn_shockwave(this, get_global_position(), Color(0.50f, 0.88f, 1.f, 0.72f), 0.35f, 2.6f, 0.4f);
      VfxHelper::spawn_flash_light(this, blade_pos, Color(0.55f, 0.88f, 1.f), 3.0f, 6.0f, 0.38f);
    }
    else
    {
      MusicManager::play_sfx(this, "res://audio/sfx/chapel_rest.ogg", -4.f, 1.15f, 1.22f);
      VfxHelper::spawn_sprite_burst(this, blade_pos, VfxHelper::SpriteKind::FlareStar, Color(1.f, 0.95f, 0.62f, 0.96f), Color(1.f, 0.82f, 0.32f, 0.f), 20, 3.2f, 0.44f, 0.68f, 1.1f, true);
      VfxHelper::spawn_shockwave(this, get_global_position(), Color(1.f, 0.92f, 0.58f, 0.75f), 0.35f, 2.8f, 0.44f);
      VfxHelper::spawn_flash_light(this, blade_pos, Color(1.f, 0.92f, 0.58f), 3.0f, 6.2f, 0.38f);
    }
  }
  else if (item_in_use == ItemCatalog::HALLACA)
  {
    health.restore();
    feast_time = HALLACA_TIME;
    SaveFile::write(save);
    MusicManager::play_sfx(this, "res://audio/sfx/coffee_drink.ogg", -3.f, 0.9f, 0.96f);
    VfxHelper::spawn_burst(this, get_global_position() + Vector3(0.f, 0.6f, 0.f), Color(1.f, 0.82f, 0.32f, 0.95f), Color(0.45f, 0.95f, 0.45f, 0.f), 28, 3.2f, 0.09f, 0.85f, 1.2f, true);
    VfxHelper::spawn_flash_light(this, get_global_position() + Vector3(0.f, 1.2f, 0.f), Color(1.f, 0.82f, 0.35f), 2.8f, 6.f, 0.45f);
  }
  else if (item_in_use == ItemCatalog::PAPELON)
  {
    actions.refill_stamina();
    sweet_time = PAPELON_TIME;
    SaveFile::write(save);
    MusicManager::play_sfx(this, "res://audio/sfx/coffee_drink.ogg", -3.5f, 1.05f, 1.12f);
    VfxHelper::spawn_burst(this, get_global_position() + Vector3(0.f, 0.6f, 0.f), Color(0.95f, 0.78f, 0.35f, 0.95f), Color(0.42f, 0.88f, 1.f, 0.f), 22, 3.0f, 0.08f, 0.75f, 1.3f, true);
  }
  item_in_use = NO_ITEM;
}

void PlayerController::launch_machete()
{
  // At the locked target's chest, or straight ahead at the height of the hand.
  const CombatTarget * locked = locked_target();
  const Vector3 from = weapon_bone->get_global_position();
  const Vector3 direction = locked != nullptr ? locked->aim_point() - from
                                              : MODEL_FORWARD.rotated(UP, facing_yaw);
  thrown = memnew(ThrownMachete);
  get_parent()->add_child(thrown);
  thrown->launch(this, machete, machete_from_bone, hitbox, weapon_bone, direction);
  machete->set_visible(false);
  actions.release_weapon();
  heavy_swing_sound->play();
  MusicManager::play_sfx(this, "res://audio/sfx/machete_throw.ogg", -3.5f, 0.96f, 1.06f);
}

void PlayerController::throw_hit(CombatTarget * target, const Vector3 & point)
{
  const int damage = blow_on(target, ThrownWeapon::DAMAGE * blow_scale() * save.throw_scale());
  target->take_hit(damage, get_global_position(), point);
  coat_target(target);
  if (coat.active() || rage.active())
  {
    const Color c0 = weapon_vfx_color();
    const bool is_fire = (coat.active() && coat.kind() == Status::Burn) || rage.active();
    VfxHelper::spawn_hit_impact(this, point, (point - get_global_position()).normalized(), c0, 1.3f, is_fire);
  }
  dealt(damage);
  // No hitstop: the blow lands away from the player, who is not the one feeling it.
  camera_shake = MIN(camera_shake + damage * SHAKE_PER_DAMAGE * 0.5f, 1.f);
  hit_sound->play();
}

void PlayerController::catch_machete()
{
  thrown = nullptr;
  machete->set_visible(true);
  MusicManager::play_sfx(this, "res://audio/sfx/machete_catch.ogg", -4.f, 0.95f, 1.05f);
  if (!actions.catch_weapon())
    return;
  current_clip = StringName();
  play(catch_clip, BLEND_TO_DODGE);
  animator->set_speed_scale(1.f);
  swing_sound->play();
}

// On death the machete is simply back in the hand: the flight would outlive the player.
void PlayerController::drop_thrown_machete()
{
  if (thrown != nullptr)
    thrown->queue_free();
  thrown = nullptr;
  machete->set_visible(true);
}

// Every bonus a blow carries, from the chapel, the bachaquero and the Arrechera.
float PlayerController::blow_scale() const
{
  return save.stats().damage_scale() * save.machete_damage_scale() * save.outfit_damage_scale() * rage.damage_dealt_scale();
}

int PlayerController::blow_on(const CombatTarget * target, float damage) const
{
  const bool blessed = coat.active() && coat.kind() == Status::Holy && target->is_in_group("unholy");
  return Math::round(blessed ? damage * HOLY_DAMAGE : damage);
}

void PlayerController::coat_target(CombatTarget * target) const
{
  if (coat.active() && coat.kind() != Status::Holy)
    target->apply_status(coat.kind());
}

void PlayerController::dealt(int damage)
{
  combat_profile.record_hit_landed(damage);
  profile_dirty = true;
  if (save.has_skill(MacheteSkill::RAGE))
    rage.deal(damage);
}

Color PlayerController::weapon_vfx_color() const
{
  if (coat.active())
  {
    if (coat.kind() == Status::Burn)
      return Color(1.f, 0.48f, 0.10f, 0.95f);
    if (coat.kind() == Status::Chill)
      return Color(0.48f, 0.88f, 1.f, 0.95f);
    return Color(1.f, 0.92f, 0.56f, 0.95f);
  }
  if (rage.active())
    return Color(1.f, 0.20f, 0.14f, 0.96f);
  return Color(1.f, 0.88f, 0.62f, 0.88f);
}

void PlayerController::update_rage(float delta)
{
  rage.update(delta);
  if (rage_aura != nullptr)
    rage_aura->set_emitting(rage.active() && !health.dead());
  if (body_mesh == nullptr)
    return;
  if (!rage.active())
  {
    body_mesh->set_material_overlay(Ref<Material>());
    return;
  }
  const float clock = static_cast<float>(Time::get_singleton()->get_ticks_msec()) * 0.001f;
  const float pulse = 0.6f + 0.4f * Math::sin(clock * RAGE_PULSE);
  rage_material->set_albedo(Color(RAGE_BURNING.r, RAGE_BURNING.g, RAGE_BURNING.b, RAGE_ALPHA * pulse));
  rage_material->set_emission_energy_multiplier(1.5f * pulse);
  body_mesh->set_material_overlay(rage_material);
}

void PlayerController::update_coat(float delta)
{
  coat.update(delta);
  if (machete == nullptr)
    return;
  if (!coat.active())
  {
    machete->set_material_overlay(Ref<Material>());
    return;
  }
  const Color & color = coat.kind() == Status::Burn ? FIRE_COAT : coat.kind() == Status::Chill ? ICE_COAT : HOLY_COAT;
  // A slow pulse while it lasts, and a flicker in its last seconds.
  const float clock = static_cast<float>(Time::get_singleton()->get_ticks_msec()) * 0.001f;
  const float pulse = 0.75f + 0.25f * Math::sin(clock * COAT_PULSE);
  const bool fading = coat.ratio() < COAT_WARNING;
  const float shown = fading && Math::sin(clock * COAT_PULSE * 3.f) < 0.f ? 0.25f : 1.f;
  coat_material->set_albedo(Color(color.r, color.g, color.b, COAT_ALPHA * pulse * shown));
  coat_material->set_emission(color);
  coat_material->set_emission_energy_multiplier(COAT_GLOW * pulse);
  machete->set_material_overlay(coat_material);
}

void PlayerController::update_progress(float delta)
{
  if (health.dead())
    return;

  feast_time = MAX(feast_time - delta, 0.f);
  sweet_time = MAX(sweet_time - delta, 0.f);
  actions.set_stamina_regen(save.stamina_regen_scale() * (sweet_time > 0.f ? PAPELON_BREATH : 1.f));

  regen_carry += (save.stats().regen_per_second() + (feast_time > 0.f ? HALLACA_REGEN : 0.f)) * delta;
  const int whole = static_cast<int>(regen_carry);
  if (whole > 0)
  {
    regen_carry -= whole;
    health.heal(whole);
  }
}

CombatTarget * PlayerController::locked_target() const
{
  return Object::cast_to<CombatTarget>(ObjectDB::get_instance(lock_id));
}

float PlayerController::yaw_towards(const Node3D * node) const
{
  const Vector3 offset = node->get_global_position() - get_global_position();
  return Math::atan2(offset.x, offset.z);
}

bool PlayerController::sees(const CombatTarget * target) const
{
  const Vector3 from = get_global_position() + UP * CAMERA_HEIGHT;
  const Vector3 to = target->aim_point();
  const Dictionary hit = get_world_3d()->get_direct_space_state()->intersect_ray(PhysicsRayQueryParameters3D::create(from, to, LEVEL_MASK));
  return hit.is_empty() || static_cast<uint64_t>(hit["collider_id"]) == target->get_instance_id();
}

float PlayerController::view_side(const CombatTarget * target) const
{
  const Vector3 offset = (target->get_global_position() - camera_focus).slide(UP);
  return Math::wrapf(Math::atan2(-offset.x, -offset.z) - camera_yaw, -PI, PI);
}

void PlayerController::gather_lock_candidates()
{
  lock_candidates.clear();
  const TypedArray<Node> targets = get_tree()->get_nodes_in_group("targets");
  for (int i = 0; i < targets.size(); ++i)
  {
    const CombatTarget * target = Object::cast_to<CombatTarget>(targets[i]);
    if (target == nullptr || target->is_down())
      continue;
    const float distance = target->get_global_position().distance_to(camera_focus);
    const float side = view_side(target);
    if (distance < LOCK_RANGE && Math::abs(side) < LOCK_VIEW_ANGLE)
      lock_candidates.add(LockCandidate{i, distance, side});
  }
  lock_candidates.sort();
}

void PlayerController::lock_nearest()
{
  gather_lock_candidates();
  const TypedArray<Node> targets = get_tree()->get_nodes_in_group("targets");
  for (int i = 0; i < lock_candidates.size(); ++i)
  {
    CombatTarget * target = Object::cast_to<CombatTarget>(targets[lock_candidates[i].id]);
    if (sees(target))
    {
      lock_onto(target);
      return;
    }
  }
}

void PlayerController::lock_onto(CombatTarget * target)
{
  release_lock();
  lock_id = target->get_instance_id();
  target->set_targeted(true);
}

void PlayerController::switch_lock(int direction)
{
  gather_lock_candidates();
  const int next = lock_candidates.next_to(view_side(locked_target()), direction);
  if (next == LockOnList::NONE)
    return;
  const TypedArray<Node> targets = get_tree()->get_nodes_in_group("targets");
  CombatTarget * target = Object::cast_to<CombatTarget>(targets[next]);
  if (sees(target))
    lock_onto(target);
}

void PlayerController::release_lock()
{
  CombatTarget * target = locked_target();
  if (target != nullptr)
    target->set_targeted(false);
  lock_id = 0;
  lock_hidden_time = 0.f;
  lock_flick = 0.f;
}

void PlayerController::update_lock(float delta)
{
  Input * input = Input::get_singleton();
  if (input->is_action_just_pressed(lock_input) && actions.current() != PlayerAction::Dead)
  {
    if (locked_target() != nullptr)
      release_lock();
    else
      lock_nearest();
    if (tutorial != nullptr)
      tutorial->notify_lock_on();
  }

  const CombatTarget * target = locked_target();
  if (target == nullptr)
    return;

  lock_hidden_time = sees(target) ? 0.f : lock_hidden_time + delta;
  if (target->is_down() || lock_hidden_time > LOCK_HIDDEN_TIME ||
      target->get_global_position().distance_to(get_global_position()) > LOCK_BREAK_RANGE)
  {
    release_lock();
    return;
  }

  const float stick = input->get_axis(camera_left, camera_right);
  const bool stick_flicked = stick_centered && Math::abs(stick) > LOCK_STICK_FLICK;
  stick_centered = Math::abs(stick) < LOCK_STICK_REST || (stick_centered && !stick_flicked);
  lock_flick = Math::lerp(lock_flick, 0.f, damp(LOCK_FLICK_FADE, delta));
  if (stick_flicked || Math::abs(lock_flick) > LOCK_FLICK)
  {
    const float push = stick_flicked ? stick : lock_flick;
    lock_flick = 0.f;
    switch_lock(push > 0.f ? -1 : 1);
  }
}

void PlayerController::update_hud(float delta)
{
  const float scale = get_viewport()->get_visible_rect().size.y / HUD_BASE_HEIGHT;
  hud_panel->set_scale(Vector2(scale, scale));

  const bool dead = health.dead() || death_phase != DeathPhase::Alive;
  if (death_phase == DeathPhase::WaitingRevive)
  {
    death_timer += delta;
    death_screen->set_visible(true);
    const float appear = MIN(death_timer / DEATH_FADE, 1.f);
    death_screen->set_modulate(Color(1.f, 1.f, 1.f, appear));
  }
  else if (death_phase == DeathPhase::Blackout)
  {
    death_timer += delta;
    const float fade_in = MIN(death_timer / BLACKOUT_FADE_IN, 1.f);
    if (respawn_blackout != nullptr)
    {
      respawn_blackout->set_visible(true);
      Object::cast_to<ColorRect>(respawn_blackout)->set_color(Color(0.f, 0.f, 0.f, fade_in));
    }
    if (death_timer >= BLACKOUT_FADE_IN)
      death_screen->set_visible(false);
    if (death_timer >= BLACKOUT_FADE_IN + BLACKOUT_HOLD)
    {
      respawn();
      death_phase = DeathPhase::FadeIn;
      death_timer = 0.f;
    }
  }
  else if (death_phase == DeathPhase::FadeIn)
  {
    death_timer += delta;
    const float alpha = MAX(1.f - death_timer / BLACKOUT_FADE_OUT, 0.f);
    if (respawn_blackout != nullptr)
      Object::cast_to<ColorRect>(respawn_blackout)->set_color(Color(0.f, 0.f, 0.f, alpha));
    if (death_timer >= BLACKOUT_FADE_OUT)
    {
      if (respawn_blackout != nullptr)
        respawn_blackout->set_visible(false);
      death_phase = DeathPhase::Alive;
      death_timer = 0.f;
    }
  }
  else
  {
    death_screen->set_visible(false);
    if (respawn_blackout != nullptr && !teleporting_chapel)
      respawn_blackout->set_visible(false);
  }

  health_trail.update(health.ratio(), delta);
  health_bar->set_values(health.ratio(), health_trail.value());
  health_bar->set_fill_color(health_color(health.ratio()));
  stamina_bar->set_values(actions.stamina_ratio(), 0.f);
  stamina_bar->set_fill_color(actions.winded() ? STAMINA_WINDED : STAMINA_READY);
  // Shown once learned. Full, it throbs to say it is ready; burning, it glows as it drains.
  rage_bar->set_visible(save.has_skill(MacheteSkill::RAGE));
  if (rage_bar->is_visible())
  {
    const float clock = static_cast<float>(Time::get_singleton()->get_ticks_msec()) * 0.001f;
    const float throb = 0.5f + 0.5f * Math::sin(clock * RAGE_PULSE);
    rage_bar->set_values(rage.ratio(), 0.f);
    if (rage.active())
      rage_bar->set_fill_color(RAGE_BURNING.lerp(Color(1, 1, 1), 0.25f * throb));
    else
      rage_bar->set_fill_color(rage.full() ? RAGE_FULL.lerp(Color(1, 0.9f, 0.5f), throb) : RAGE_FILLING);
  }

  const bool in_dialogue = dialogue->is_open() || cutscene_active;
  const bool hud_busy = menu->is_open() || in_dialogue;
  if (!menu->is_open())
    hud_panel->set_visible(!in_dialogue);
  prompt_label->set_visible(!hud_busy);
  lochas_label->set_visible(!hud_busy);
  if (tutorial != nullptr)
  {
    tutorial->tick(delta, hud_busy, dead);
    if (!hud_busy && !dead)
    {
      tutorial->check_context(
        health.ratio(),
        save.inventory().count(ItemCatalog::COFFEE),
        nearby_chapel != nullptr,
        nearby_merchant != nullptr,
        save.has_skill(MacheteSkill::THROW),
        save.has_skill(MacheteSkill::RAGE),
        save.has_death_mark());
    }
  }
  if (toast_time > 0.f)
  {
    toast_time = MAX(toast_time - delta, 0.f);
    if (in_dialogue || toast_time <= 0.f)
      toast_label->set_visible(false);
    else if (toast_tween.is_valid() && toast_tween->is_running())
      toast_label->set_visible(true);
  }

  const CombatTarget * target = locked_target();
  const Vector3 aim = target != nullptr ? target->aim_point() : Vector3();
  lock_marker->set_visible(target != nullptr && !camera->is_position_behind(aim));
  if (lock_marker->is_visible())
    lock_marker->set_position(camera->unproject_position(aim));
}

// Only on change: building these strings on each frame would reserve memory for nothing.
void PlayerController::refresh_hud()
{
  if (save.endless())
    lochas_label->set_text(String::utf8("∞"));
  else if (lochas_target < 0)
    show_lochas(lochas_target = save.lochas());
  else if (save.lochas() != lochas_target)
  {
    // The count rolls to its new value, and the plaque jumps once to say it changed.
    lochas_target = save.lochas();
    if (lochas_tween.is_valid())
      lochas_tween->kill();
    lochas_tween = create_tween();
    lochas_tween->tween_method(callable_mp(this, &PlayerController::show_lochas), lochas_shown, static_cast<float>(lochas_target), LOCHAS_COUNT_TIME)->set_trans(Tween::TRANS_CUBIC)->set_ease(Tween::EASE_OUT);
    lochas_label->set_pivot_offset(lochas_label->get_size() * 0.5f);
    Facet::pop(*lochas_label, 1.f);
  }
  int level = 1;
  for (int stat = 0; stat < STAT_COUNT; ++stat)
    level += save.stats().level(static_cast<Stat>(stat));
  level_label->set_text(vformat("NV %d", level));
  cap->set_visible(save.worn() == ItemCatalog::CAP);
  const ItemId item = save.quick_slots().current();
  item_slot->show_item(item, item == NO_ITEM ? 0 : save.inventory().count(item), false);
  keepsake_slot->set_visible(save.keepsake() != NO_ITEM);
  keepsake_slot->show_item(save.keepsake(), -1, false);
}

void PlayerController::show_lochas(float value)
{
  lochas_shown = value;
  lochas_label->set_text(String::num_int64(static_cast<int64_t>(Math::round(value))));
}

void PlayerController::show_toast(const String & text)
{
  toast_label->set_text(text);
  toast_label->set_pivot_offset(toast_label->get_size() * 0.5f);
  toast_label->set_scale(Vector2(0.92f, 0.92f));
  toast_label->set_modulate(Color(1.f, 1.f, 1.f, 0.f));
  toast_label->set_visible(!(dialogue->is_open() || cutscene_active));
  toast_time = TOAST_TIME;

  if (toast_tween.is_valid())
    toast_tween->kill();
  toast_tween = create_tween();
  toast_tween->set_parallel(true);
  toast_tween->tween_property(toast_label, "modulate:a", 1.f, TOAST_IN_TIME)
      ->set_trans(Tween::TRANS_CUBIC)
      ->set_ease(Tween::EASE_OUT);
  toast_tween->tween_property(toast_label, "scale", Vector2(1.f, 1.f), TOAST_IN_TIME)
      ->set_trans(Tween::TRANS_BACK)
      ->set_ease(Tween::EASE_OUT);
  toast_tween->set_parallel(false);
  toast_tween->tween_interval(TOAST_HOLD_TIME);
  toast_tween->set_parallel(true);
  toast_tween->tween_property(toast_label, "modulate:a", 0.f, TOAST_OUT_TIME)
      ->set_trans(Tween::TRANS_CUBIC)
      ->set_ease(Tween::EASE_IN);
  toast_tween->tween_property(toast_label, "scale", Vector2(0.96f, 0.96f), TOAST_OUT_TIME)
      ->set_trans(Tween::TRANS_CUBIC)
      ->set_ease(Tween::EASE_IN);
  toast_tween->set_parallel(false);
  toast_tween->tween_callback(Callable(toast_label, "set_visible").bind(false));
}

Vector3 PlayerController::root_motion_step(float delta) const
{
  // Reading the curve on each tick instead of the mixer's per-render-frame delta: a tick
  // holds two or three render frames, and that uneven share made the dodge shake.
  // Steps ahead of the clock, so the action already moves on the tick it starts.
  const float now = actions.elapsed();
  return motion_animation->position_track_interpolate(motion_track, now + delta) -
         motion_animation->position_track_interpolate(motion_track, now);
}

void PlayerController::start_flourish(const StringName & clip, float time)
{
  (void)clip;
  flourish_time = time;
}

void PlayerController::update_locomotion_clip(float speed, bool grounded, float push, bool reversing, const StringName & strafe, float delta)
{
  if (!grounded)
  {
    flourish_time = 0.f;
    play(fall_clip, BLEND_TO_FALL);
    animator->set_speed_scale(1.f);
    return;
  }

  const bool moving = push > MIN_PUSH;
  land_time = MAX(land_time - delta, 0.f);
  if (land_time > 0.f && !moving)
    return;

  const bool strafing = !strafe.is_empty();
  const bool striding = is_stride(current_clip);
  const bool fast = speed > run_speed * BRAKE_SPEED;
  flourish_time = MAX(flourish_time - delta, 0.f);
  // Keep tactile brake/turn dust & footstep audio while crossfading directly between
  // UAL locomotion clips (skipping mismatched legacy procedural start/stop/turn clips).
  if (flourish_time <= 0.f && fast && striding && (!moving || reversing))
  {
    flourish_time = BRAKE_DUST_COOLDOWN;
    kick_dust(get_global_position());
    step_sound->play();
  }

  const bool running = speed > RUN_THRESHOLD;
  const bool sprinting = !strafing && speed > (run_speed + SPRINT_SPEED) * 0.5f;
  const bool walking = strafing || (moving ? push < FULL_PUSH : speed < (run_speed + WALK_SPEED) * 0.5f);
  const StringName & stride = strafing ? strafe : (sprinting ? sprint_clip : (walking ? walk_clip : run_clip));
  const StringName & clip = !running ? idle_clip : stride;
  const float clip_speed = sprinting ? SPRINT_SPEED : (clip == walk_clip ? WALK_SPEED : (strafing ? LOCK_SPEED : run_speed));

  // The stride clips share a phase, so the feet stay in step when one blends into another.
  const bool keep_phase = striding && is_stride(clip) && clip != current_clip;
  const double phase = keep_phase ? animator->get_current_animation_position() / animator->get_current_animation_length() : 0.0;
  play(clip, running ? BLEND_TO_RUN : BLEND_TO_IDLE);
  if (keep_phase)
    animator->seek(phase * animator->get_current_animation_length());

  // A slower stride under a light stick push keeps the feet in step with the ground.
  animator->set_speed_scale(running ? CLAMP(speed / clip_speed, MIN_STRIDE_SPEED, walking ? MAX_WALK_STRIDE : save.stats().speed_scale()) : 1.f);

  if (!is_stride(clip))
    return;
  // Each foot lands at the start of its half of the clip.
  const int half = static_cast<int>(animator->get_current_animation_position() / animator->get_current_animation_length() * 2.0);
  if (half != stride_half)
  {
    stride_half = half;
    step_sound->set_volume_db(sprinting ? STEP_VOLUME_SPRINT : (walking ? STEP_VOLUME_WALK : STEP_VOLUME_RUN));
    step_sound->play();
  }
}

const StringName & PlayerController::strafe_clip_for(const Vector3 & velocity) const
{
  // ponytail: picks the main one of four directions, so a diagonal slides a little. An
  // AnimationTree would blend them, if that ever shows.
  const Vector3 local = velocity.rotated(UP, -facing_yaw);
  if (Math::abs(local.z) >= Math::abs(local.x))
    return local.z >= 0.f ? walk_clip : walk_back_clip;
  return local.x > 0.f ? strafe_left_clip : strafe_right_clip;
}

bool PlayerController::is_stride(const StringName & clip) const
{
  return clip == walk_clip || clip == run_clip || clip == sprint_clip || clip == walk_back_clip ||
         clip == strafe_left_clip || clip == strafe_right_clip;
}

void PlayerController::play(const StringName & clip, float blend)
{
  if (clip != current_clip)
  {
    animator->play(clip, blend);
    animator->seek(0.0); // play() alone resumes a clip that is already running.
    current_clip = clip;
  }
}

void PlayerController::turn_model(float delta, float speed)
{
  const PlayerAction action = actions.current();
  const bool acting = action != PlayerAction::None && action != PlayerAction::Jump;
  // A heavy blow keeps tracking its locked target through the windup, so a step aside does not dodge it.
  const CombatTarget * locked = locked_target();
  const bool tracking = action == PlayerAction::HeavyAttack && locked != nullptr &&
                        actions.elapsed() < PlayerActions::timing(action).hit_start;
  if (tracking)
    target_yaw = yaw_towards(locked);
  // An item is used on the move, so the body keeps turning at walking pace.
  const bool using_item = action == PlayerAction::UseItem;
  const bool committed = acting && !tracking && !using_item && actions.elapsed() > ACTION_TURN_TIME;
  const float rate = acting && !using_item ? ACTION_TURN_RATE : TURN_RATE;

  const float previous = facing_yaw;
  if (!committed)
    facing_yaw = Math::lerp_angle(facing_yaw, target_yaw, damp(rate, delta));
  const float turn = Math::wrapf(facing_yaw - previous, -PI, PI) / delta;

  // Leaning into turns and speed changes sells the weight without extra clips.
  const float wanted_lean = acting ? 0.f : -turn * LEAN_PER_TURN * MIN(speed / run_speed, 1.f);
  const float wanted_tilt = acting ? 0.f : (speed - previous_speed) / delta * TILT_PER_ACCELERATION;
  lean = Math::lerp(lean, CLAMP(wanted_lean, -MAX_LEAN, MAX_LEAN), damp(LEAN_RATE, delta));
  tilt = Math::lerp(tilt, CLAMP(wanted_tilt, -MAX_LEAN, MAX_LEAN), damp(LEAN_RATE, delta));
  previous_speed = speed;

  model->set_basis(Basis(UP, facing_yaw) * Basis(MODEL_FORWARD, lean) * Basis(MODEL_RIGHT, tilt));
}

void PlayerController::update_camera(float delta)
{
  if (dialogue_npc != nullptr)
  {
    const Vector3 player_pos = get_global_transform_interpolated().origin;
    const Vector3 npc_pos = dialogue_npc->get_global_position();
    Vector3 to_npc = (npc_pos - player_pos).slide(UP);
    if (to_npc.length_squared() < 0.001f)
      to_npc = MODEL_FORWARD.rotated(UP, facing_yaw);
    else
      to_npc = to_npc.normalized();
    const Vector3 side = UP.cross(to_npc).normalized();

    // Shot-reverse-shot on the same side of the 180-degree line:
    // NPC speaking -> camera on player's side looking at NPC's face with both in frame.
    // Player speaking -> camera on NPC's side looking back at player's face with both in frame.
    const float c = Math::cos(DIALOGUE_SIDE_ANGLE);
    const float s = Math::sin(DIALOGUE_SIDE_ANGLE);
    const Vector3 speaker_pos = dialogue_npc_speaks ? npc_pos : player_pos;
    const Vector3 listener_pos = dialogue_npc_speaks ? player_pos : npc_pos;
    const Vector3 focus = speaker_pos.lerp(listener_pos, 0.24f) + UP * DIALOGUE_FOCUS_HEIGHT;
    const Vector3 cam_dir = (dialogue_npc_speaks ? (-to_npc * c + side * s) : (to_npc * c + side * s)).normalized();
    const float target_cam_yaw = Math::atan2(cam_dir.x, cam_dir.z);

    const float blend = damp(DIALOGUE_CAMERA_FOLLOW, delta);
    camera_focus = camera_focus.lerp(focus, blend);
    camera_yaw = Math::lerp_angle(camera_yaw, target_cam_yaw, blend);
    camera_pitch = Math::lerp(camera_pitch, DIALOGUE_PITCH, blend);
    spring_arm->set_length(Math::lerp(spring_arm->get_length(), DIALOGUE_SPRING_LENGTH, blend));
    camera->set_fov(Math::lerp(camera->get_fov(), DIALOGUE_FOV, blend));
    camera_pivot->set_global_position(camera_focus);
    camera_pivot->set_rotation(Vector3(camera_pitch, camera_yaw, 0));
    camera->set_h_offset(0.f);
    camera->set_v_offset(0.f);
    return;
  }

  const CombatTarget * locked = locked_target();
  if (locked == nullptr)
  {
    const Vector2 look = Input::get_singleton()->get_vector(camera_left, camera_right, camera_up, camera_down);
    if (look.length_squared() > 0.01f)
    {
      dialogue_exit_blend = 0.f;
      if (tutorial != nullptr)
        tutorial->notify_look(look.length() * CAMERA_STICK_SPEED * delta);
    }
    camera_yaw -= look.x * CAMERA_STICK_SPEED * delta;
    camera_pitch -= look.y * CAMERA_STICK_SPEED * delta;
    if (dialogue_exit_blend > 0.f)
    {
      dialogue_exit_blend = MAX(0.f, dialogue_exit_blend - delta);
      const float back = damp(DIALOGUE_CAMERA_FOLLOW, delta);
      camera_yaw = Math::lerp_angle(camera_yaw, saved_camera_yaw, back);
      camera_pitch = Math::lerp(camera_pitch, saved_camera_pitch, back);
    }
  }
  camera_pitch = CLAMP(camera_pitch, CAMERA_MIN_PITCH, CAMERA_MAX_PITCH);

  const Vector3 focus = get_global_transform_interpolated().origin + UP * CAMERA_HEIGHT;
  camera_focus = camera_focus.lerp(focus, damp(CAMERA_FOLLOW, delta));
  spring_arm->set_length(Math::lerp(spring_arm->get_length(), base_spring_length, damp(DIALOGUE_CAMERA_FOLLOW, delta)));
  if (locked != nullptr)
  {
    const Vector3 offset = locked->aim_point() - camera_focus;
    const float gap = offset.slide(UP).length();
    if (gap > LOCK_MIN_CAMERA_GAP)
      camera_yaw = Math::lerp_angle(camera_yaw, Math::atan2(-offset.x, -offset.z), damp(LOCK_CAMERA_FOLLOW, delta));
    camera_pitch = Math::lerp(camera_pitch, Math::atan2(offset.y, MAX(gap, LOCK_PITCH_MIN_GAP)) + LOCK_CAMERA_PITCH, damp(LOCK_CAMERA_FOLLOW, delta));
  }
  camera_pivot->set_global_position(camera_focus);
  camera_pivot->set_rotation(Vector3(camera_pitch, camera_yaw, 0));

  // In real time: the shake has to keep going through a hitstop.
  const float real_delta = delta / static_cast<float>(Engine::get_singleton()->get_time_scale());
  camera_shake = MAX(camera_shake - SHAKE_FADE * real_delta, 0.f);
  camera_kick = MAX(camera_kick - KICK_FADE * real_delta, 0.f);
  const float wanted_fov = base_fov - camera_kick * camera_kick * KICK_FOV;
  camera->set_fov(Math::lerp(camera->get_fov(), wanted_fov, damp(DIALOGUE_CAMERA_FOLLOW, delta)));
  const float reach = camera_shake * camera_shake * SHAKE_SIZE;
  camera->set_h_offset(UtilityFunctions::randf_range(-reach, reach));
  camera->set_v_offset(UtilityFunctions::randf_range(-reach, reach));
}
