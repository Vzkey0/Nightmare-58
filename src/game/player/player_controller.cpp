#include "player_internal.hpp"

using namespace godot;
using namespace PlayerInternal;

// PlayerController: lifecycle, physics loop, locomotion, animations, and camera.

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
  quick_item_label = memnew(Label);
  quick_item_label->set_name("QuickItemLabel");
  quick_item_label->set_position(Vector2(166.f, -44.f));
  quick_item_label->set_size(Vector2(450.f, 28.f));
  quick_item_label->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
  quick_item_label->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  if (Ref<Font> oswald = ResourceLoader::get_singleton()->load("res://fonts/Oswald.ttf"); oswald.is_valid())
    quick_item_label->add_theme_font_override("font", oswald);
  quick_item_label->add_theme_font_size_override("font_size", 18);
  quick_item_label->add_theme_color_override("font_color", UiPalette::ON_PAINT);
  quick_item_label->add_theme_color_override("font_outline_color", UiPalette::INK);
  quick_item_label->add_theme_color_override("font_shadow_color", Color(0.f, 0.f, 0.f, 0.65f));
  quick_item_label->add_theme_constant_override("outline_size", 5);
  quick_item_label->add_theme_constant_override("shadow_offset_x", 2);
  quick_item_label->add_theme_constant_override("shadow_offset_y", 2);
  hud_panel->add_child(quick_item_label);
  prompt_label = get_node<KeyButton>("Hud/Prompt");
  toast_label = get_node<Label>("Hud/Toast");
  menu = get_node<GameMenu>("Hud/Menu");
  menu->bind(this);
  tutorial = memnew(TutorialOverlay);
  tutorial->set_name("Tutorial");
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
  bool save_dirty = false;
  if (Node * scene = get_tree()->get_current_scene())
  {
    const String scene_name = scene->get_name();
    if (scene_name == "Llano" || scene_name == "CharactersPreview")
      allow_core_tutorial = false;
    if (scene_name == "Llano")
    {
      if (!save.pickup_taken(BIT_LLANO_CHAPEL_UNLOCKED))
      {
        save.take_pickup(BIT_LLANO_CHAPEL_UNLOCKED);
        save_dirty = true;
      }
      if (!save.pickup_taken(TutorialOverlay::BIT_TUTORIAL_DONE))
      {
        save.take_pickup(TutorialOverlay::BIT_TUTORIAL_DONE);
        save_dirty = true;
      }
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
  // Never replay the opening tutorial once the player has reached a chapel, El Llano, or beaten a boss.
  const bool past_intro = save.pickup_taken(BIT_LLANO_CHAPEL_UNLOCKED) ||
                          save.chapel() != PlayerProgress::NO_CHAPEL ||
                          save.day() > 0 ||
                          save.inflation_frozen(Zone::Avenue) ||
                          save.inflation_frozen(Zone::Plain);
  if (past_intro)
  {
    allow_core_tutorial = false;
    if (!save.pickup_taken(TutorialOverlay::BIT_TUTORIAL_DONE))
    {
      save.take_pickup(TutorialOverlay::BIT_TUTORIAL_DONE);
      save_dirty = true;
    }
    if ((save.chapel() != PlayerProgress::NO_CHAPEL || save.pickup_taken(BIT_LLANO_CHAPEL_UNLOCKED)) &&
        !save.pickup_taken(TutorialOverlay::BIT_TIP_CHAPEL))
    {
      save.take_pickup(TutorialOverlay::BIT_TIP_CHAPEL);
      save_dirty = true;
    }
  }
  if (save_dirty)
    SaveFile::write(save);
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
    update_lock(delta, free_hands);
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

