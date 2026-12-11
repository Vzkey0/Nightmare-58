#include "boss_arena_trigger.hpp"
#include "music_manager.hpp"
#include "vfx_helper.hpp"
#include <game/enemies/silbon_enemy.hpp>
#include <game/player/player_controller.hpp>
#include <game/ui/ui_palette.hpp>

#include <godot_cpp/classes/audio_server.hpp>
#include <godot_cpp/classes/audio_stream_ogg_vorbis.hpp>
#include <godot_cpp/classes/box_container.hpp>
#include <godot_cpp/classes/center_container.hpp>
#include <godot_cpp/classes/font.hpp>
#include <godot_cpp/classes/font_variation.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event_joypad_button.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/polygon2d.hpp>
#include <godot_cpp/classes/property_tweener.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/style_box_flat.hpp>
#include <godot_cpp/classes/tween.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

namespace
{
const Vector3 UP(0.f, 1.f, 0.f);
const char * const WHISTLE_PATH = "res://audio/opening/whistle.ogg";
const char * const SILBON_MUSIC_PATH = "res://audio/music/boss_silbon.ogg";
const char * const SILBON_ENRAGE_SFX = "res://audio/sfx/silbon_enrage.ogg";
const char * const BARRIER_SEAL_SFX = "res://audio/sfx/barrier_seal.ogg";
const char * const SACK_RATTLE_SFX = "res://audio/sfx/sack_rattle.ogg";
const char * const CINEMATIC_RISER_SFX = "res://audio/sfx/cinematic_riser.ogg";
const char * const TITLE_BOOM_SFX = "res://audio/sfx/title_boom.ogg";
const char * const SILBON_STEP_SFX = "res://audio/sfx/silbon_step.ogg";
const char * const COLD_GUST_SFX = "res://audio/sfx/cold_gust.ogg";

constexpr float SHOT_SILENCE_END = 2.25f;
constexpr float SHOT_DECOY_END = 4.85f;
constexpr float SHOT_REVEAL_END = 7.85f;
constexpr float SHOT_ROAR_END = 10.35f;
constexpr float SHOT_HANDOFF_END = 11.15f;

constexpr float SILENCE_STEP_AT = 1.25f;  // Distant step + rattle inside Silence.
constexpr float DECOY_RATTLE_AT = 1.15f;  // Closer bone rattle + cold gust in DecoyWhistle.
constexpr float TITLE_CARD_AT = 0.72f;    // Monumental title boom inside Reveal.
constexpr float ROAR_KNEEL_AT = 0.22f;    // Kneel tremor at start of enrage clip.
constexpr float ROAR_IMPACT_AT = 1.24f;   // Exact apex of enrage clip (frame 38 @ 30fps = 1.25s).

constexpr float SKIP_HOLD_TIME = 0.72f;
constexpr float SKIP_DECAY = 3.2f;
constexpr float SKIP_HINT_INITIAL = 4.0f;
constexpr float RING_RADIUS = 13.f;
constexpr float RING_WIDTH = 3.f;
constexpr float BAR_RATIO = 0.115f;

// Sets RIGHT/BOTTOM before LEFT/TOP (with push_opposite_anchor=true) so Godot never clamps
// LEFT/TOP to 0 when expanding a freshly constructed Control.
void set_anchored_box(Control * control, float left, float top, float right, float bottom,
                      float off_l, float off_t, float off_r, float off_b)
{
  control->set_anchor_and_offset(SIDE_RIGHT, right, off_r, true);
  control->set_anchor_and_offset(SIDE_BOTTOM, bottom, off_b, true);
  control->set_anchor_and_offset(SIDE_LEFT, left, off_l, true);
  control->set_anchor_and_offset(SIDE_TOP, top, off_t, true);
}

float damp(float rate, float delta)
{
  return 1.f - Math::exp(-rate * delta);
}

String utf8(const char * text)
{
  return String::utf8(text);
}
}

void BossArenaTrigger::_bind_methods()
{
  ClassDB::bind_method(D_METHOD("get_boss_path"), &BossArenaTrigger::get_boss_path);
  ClassDB::bind_method(D_METHOD("set_boss_path", "value"), &BossArenaTrigger::set_boss_path);
  ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "boss_path"), "set_boss_path", "get_boss_path");

  ClassDB::bind_method(D_METHOD("get_barrier_path"), &BossArenaTrigger::get_barrier_path);
  ClassDB::bind_method(D_METHOD("set_barrier_path", "value"), &BossArenaTrigger::set_barrier_path);
  ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "barrier_path"), "set_barrier_path", "get_barrier_path");

  ClassDB::bind_method(D_METHOD("get_ambient_path"), &BossArenaTrigger::get_ambient_path);
  ClassDB::bind_method(D_METHOD("set_ambient_path", "value"), &BossArenaTrigger::set_ambient_path);
  ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "ambient_path"), "set_ambient_path", "get_ambient_path");

  ClassDB::bind_method(D_METHOD("get_silence_duration"), &BossArenaTrigger::get_silence_duration);
  ClassDB::bind_method(D_METHOD("set_silence_duration", "value"), &BossArenaTrigger::set_silence_duration);
  ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "silence_duration"), "set_silence_duration", "get_silence_duration");
}

void BossArenaTrigger::_ready()
{
  player = Object::cast_to<PlayerController>(get_tree()->get_first_node_in_group("player"));
  if (player != nullptr)
    player_respawns = player->respawn_count();

  if (!boss_path.is_empty())
  {
    SilbonEnemy * found = Object::cast_to<SilbonEnemy>(get_node_or_null(boss_path));
    boss_id = found != nullptr ? found->get_instance_id() : 0;
  }
  if (!barrier_path.is_empty())
  {
    barrier = Object::cast_to<Node3D>(get_node_or_null(barrier_path));
    if (barrier != nullptr)
      barrier_shape = Object::cast_to<CollisionShape3D>(barrier->find_child("*", true, false));
  }
  if (!ambient_path.is_empty())
    ambient = Object::cast_to<AudioStreamPlayer>(get_node_or_null(ambient_path));

  set_barrier_closed(false);
  connect("body_entered", callable_mp(this, &BossArenaTrigger::on_body_entered));
}

void BossArenaTrigger::_exit_tree()
{
  set_silence(false);
  cleanup_intro_nodes();
}

SilbonEnemy * BossArenaTrigger::resolve_boss() const
{
  return boss_id != 0 ? Object::cast_to<SilbonEnemy>(ObjectDB::get_instance(boss_id)) : nullptr;
}

void BossArenaTrigger::_unhandled_input(const Ref<InputEvent> & event)
{
  if (intro_stage == IntroStage::None || !event.is_valid())
    return;
  if ((Object::cast_to<InputEventKey>(*event) != nullptr ||
       Object::cast_to<InputEventJoypadButton>(*event) != nullptr ||
       Object::cast_to<InputEventMouseButton>(*event) != nullptr) && event->is_pressed())
    skip_hint_timer = 3.2f;
}

void BossArenaTrigger::_process(double delta_time)
{
  if (intro_stage == IntroStage::None)
    return;
  update_intro_cinematic(static_cast<float>(delta_time));
}

void BossArenaTrigger::_physics_process(double delta_time)
{
  if (player == nullptr)
    return;

  if (player_respawns != player->respawn_count())
  {
    reset_arena();
    return;
  }

  if (!engaged || intro_stage != IntroStage::None)
    return;

  SilbonEnemy * boss = resolve_boss();
  // Release the arena barrier once El Silbón falls.
  if (boss == nullptr || boss->is_down())
  {
    set_silence(false);
    set_barrier_closed(false);
    engaged = false;
    cleared = true;
    return;
  }

  if (!boss_started)
  {
    silence_timer -= static_cast<float>(delta_time);
    if (silence_timer <= 0.f)
    {
      set_silence(false);
      boss_started = true;
      boss->trigger_encounter();
    }
  }
}

void BossArenaTrigger::on_body_entered(Node3D * body)
{
  if (engaged || cleared || body != player || player == nullptr || player->is_dead())
    return;
  SilbonEnemy * boss = resolve_boss();
  if (boss == nullptr || boss->is_down())
    return;

  engaged = true;
  if (boss->is_triggered())
  {
    boss_started = true;
    silence_timer = 0.f;
    set_barrier_closed(true);
    return;
  }

  if (ambient != nullptr && ambient->is_playing())
    ambient->stop();

  MusicManager::stop_music(this, 0.22f);
  set_barrier_closed(true);

  if (!intro_seen)
  {
    begin_intro_cinematic(boss);
    return;
  }

  // Subsequent retries jump cleanly into the brief silence beat and straight into battle.
  boss_started = false;
  silence_timer = MAX(silence_duration, 0.f);
  set_silence(silence_timer > 0.f);
}

void BossArenaTrigger::begin_intro_cinematic(SilbonEnemy * boss)
{
  intro_seen = true;
  boss_started = false;
  intro_stage = IntroStage::Silence;
  intro_clock = 0.f;
  stage_clock = 0.f;
  skip_hold = 0.f;
  skip_hint_timer = SKIP_HINT_INITIAL;
  shake_amount = 0.f;
  silence_step_fired = false;
  decoy_rattle_fired = false;
  title_shown = false;
  roar_kneel_fired = false;
  roar_fired = false;
  music_started = false;
  bars_retracting = false;

  intro_player_pos = player->get_global_position();
  intro_boss_pos = boss->get_global_position();

  player->set_cutscene_active(true);
  player->face_towards(intro_boss_pos);
  player->flush_combat_profile();
  boss->sync_adaptive_profile();
  boss->prepare_cinematic_pose(intro_player_pos);

  // Seal sound + chilling gust as the barrier shuts behind the protagonist.
  MusicManager::play_sfx(this, BARRIER_SEAL_SFX, -2.0f, 0.96f, 1.03f);
  MusicManager::play_sfx(this, COLD_GUST_SFX, -7.5f, 0.94f, 1.04f);

  // Cold spectral mist flare + sealing shockwave at the barrier behind the protagonist.
  if (barrier != nullptr)
  {
    const Vector3 bpos = barrier->get_global_position();
    VfxHelper::spawn_shockwave(this, bpos, Color(0.72f, 0.86f, 1.f, 0.78f), 0.8f, 5.4f, 0.68f);
    VfxHelper::spawn_sprite_burst(this, bpos + Vector3(0.f, 1.6f, 0.f), VfxHelper::SpriteKind::SmokeWisp, Color(0.76f, 0.88f, 1.f, 0.65f), Color(0.24f, 0.34f, 0.56f, 0.f), 28, 3.6f, 0.85f, 1.35f, 0.35f, true, true, 2.6f);
  }

  cine_camera = memnew(Camera3D);
  cine_camera->set_physics_interpolation_mode(Node::PHYSICS_INTERPOLATION_MODE_OFF);
  add_child(cine_camera);

  Camera3D * pcam = player->player_camera();
  if (pcam != nullptr)
  {
    const Transform3D start_xform = pcam->get_global_transform();
    cam_eye = start_xform.origin;
    cam_target = start_xform.origin - start_xform.basis.get_column(2) * 8.f;
    cam_fov = pcam->get_fov();
    cine_camera->set_fov(cam_fov);
    cine_camera->set_global_transform(start_xform);
  }
  else
  {
    cam_eye = intro_player_pos + Vector3(1.5f, 1.8f, 3.0f);
    cam_target = intro_boss_pos + Vector3(0.f, 2.0f, 0.f);
    cam_fov = 60.f;
    cine_camera->set_fov(cam_fov);
  }
  cine_camera->make_current();

  reveal_light = memnew(OmniLight3D);
  reveal_light->set_color(Color(0.72f, 0.84f, 1.f));
  reveal_light->set_param(Light3D::PARAM_ENERGY, 0.f);
  reveal_light->set_param(Light3D::PARAM_RANGE, 14.f);
  reveal_light->set_param(Light3D::PARAM_SPECULAR, 0.f);
  add_child(reveal_light);
  reveal_light->set_global_position(intro_boss_pos + Vector3(-1.4f, 2.5f, 2.4f));

  whistle_player = memnew(AudioStreamPlayer);
  Ref<AudioStream> stream;
  if (ResourceLoader::get_singleton()->exists(WHISTLE_PATH))
    stream = ResourceLoader::get_singleton()->load(WHISTLE_PATH);
  if (!stream.is_valid())
    stream = AudioStreamOggVorbis::load_from_file(WHISTLE_PATH);
  if (stream.is_valid())
    whistle_player->set_stream(stream);
  add_child(whistle_player);

  build_intro_overlay();
  set_caption(utf8("El viento se detiene. Ni un grillo. Solo el llano."));
}

void BossArenaTrigger::build_intro_overlay()
{
  cine_layer = memnew(CanvasLayer);
  cine_layer->set_layer(57);
  add_child(cine_layer);

  // 2.39:1 letterbox bars sliding in from top & bottom.
  top_bar = memnew(ColorRect);
  set_anchored_box(top_bar, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 0.f);
  top_bar->set_color(Color(0.02f, 0.015f, 0.02f, 1.f));
  top_bar->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  cine_layer->add_child(top_bar);

  ColorRect * top_trim = memnew(ColorRect);
  set_anchored_box(top_trim, 0.f, 1.f, 1.f, 1.f, 0.f, -1.f, 0.f, 0.f);
  top_trim->set_color(Color(0.95f, 0.72f, 0.30f, 0.24f));
  top_trim->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  top_bar->add_child(top_trim);

  bottom_bar = memnew(ColorRect);
  set_anchored_box(bottom_bar, 0.f, 1.f, 1.f, 1.f, 0.f, 0.f, 0.f, 0.f);
  bottom_bar->set_color(Color(0.02f, 0.015f, 0.02f, 1.f));
  bottom_bar->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  cine_layer->add_child(bottom_bar);

  ColorRect * bottom_trim = memnew(ColorRect);
  set_anchored_box(bottom_trim, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f);
  bottom_trim->set_color(Color(0.95f, 0.72f, 0.30f, 0.24f));
  bottom_trim->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  bottom_bar->add_child(bottom_trim);

  Ref<Tween> bar_tween = create_tween()->set_parallel(true);
  bar_tween->tween_property(top_bar, NodePath("anchor_bottom"), BAR_RATIO, 0.55)
    ->set_trans(Tween::TRANS_CUBIC)
    ->set_ease(Tween::EASE_OUT);
  bar_tween->tween_property(bottom_bar, NodePath("anchor_top"), 1.f - BAR_RATIO, 0.55)
    ->set_trans(Tween::TRANS_CUBIC)
    ->set_ease(Tween::EASE_OUT);

  Ref<Font> cinzel = ResourceLoader::get_singleton()->load("res://fonts/Cinzel.ttf");
  Ref<Font> oswald = ResourceLoader::get_singleton()->load("res://fonts/Oswald.ttf");
  Ref<Font> inter = ResourceLoader::get_singleton()->load("res://fonts/Inter.ttf");

  // Atmospheric whisper/caption centered strictly inside the lower letterbox bar.
  CenterContainer * caption_wrap = memnew(CenterContainer);
  set_anchored_box(caption_wrap, 0.10f, 1.f - BAR_RATIO, 0.90f, 1.f, 0.f, 8.f, 0.f, -8.f);
  caption_wrap->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  cine_layer->add_child(caption_wrap);

  Ref<StyleBoxFlat> pill_style;
  pill_style.instantiate();
  pill_style->set_bg_color(Color(0.05f, 0.03f, 0.04f, 0.68f));
  pill_style->set_border_color(Color(0.95f, 0.72f, 0.30f, 0.34f));
  pill_style->set_border_width(SIDE_TOP, 1);
  pill_style->set_border_width(SIDE_BOTTOM, 1);
  pill_style->set_corner_radius_all(4);
  pill_style->set_content_margin(SIDE_LEFT, 24.f);
  pill_style->set_content_margin(SIDE_RIGHT, 24.f);
  pill_style->set_content_margin(SIDE_TOP, 7.f);
  pill_style->set_content_margin(SIDE_BOTTOM, 7.f);

  caption_pill = memnew(PanelContainer);
  caption_pill->add_theme_stylebox_override("panel", pill_style);
  caption_pill->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  caption_pill->set_modulate(Color(1.f, 1.f, 1.f, 0.f));
  caption_wrap->add_child(caption_pill);

  caption_label = memnew(Label);
  caption_label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
  caption_label->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
  caption_label->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  if (inter.is_valid())
    caption_label->add_theme_font_override("font", inter);
  caption_label->add_theme_font_size_override("font_size", 21);
  caption_label->add_theme_color_override("font_color", Color(0.96f, 0.92f, 0.84f, 0.96f));
  caption_label->add_theme_color_override("font_outline_color", UiPalette::INK);
  caption_label->add_theme_color_override("font_shadow_color", Color(0.02f, 0.01f, 0.01f, 0.9f));
  caption_label->add_theme_constant_override("outline_size", 4);
  caption_label->add_theme_constant_override("shadow_offset_x", 2);
  caption_label->add_theme_constant_override("shadow_offset_y", 2);
  caption_pill->add_child(caption_label);

  // Monumental boss title card revealed during Shot 3, centered above the lower bar.
  title_card = memnew(Control);
  set_anchored_box(title_card, 0.5f, 0.66f, 0.5f, 0.66f, -380.f, -64.f, 380.f, 70.f);
  title_card->set_pivot_offset(Vector2(380.f, 67.f));
  title_card->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  title_card->set_modulate(Color(1.f, 1.f, 1.f, 0.f));
  title_card->set_visible(false);
  cine_layer->add_child(title_card);

  Polygon2D * backdrop = memnew(Polygon2D);
  backdrop->set_color(Color(0.05f, 0.025f, 0.035f, 0.72f));
  PackedVector2Array bg_pts;
  bg_pts.push_back(Vector2(0.f, 67.f));
  bg_pts.push_back(Vector2(90.f, 8.f));
  bg_pts.push_back(Vector2(670.f, 8.f));
  bg_pts.push_back(Vector2(760.f, 67.f));
  bg_pts.push_back(Vector2(670.f, 126.f));
  bg_pts.push_back(Vector2(90.f, 126.f));
  backdrop->set_polygon(bg_pts);
  title_card->add_child(backdrop);

  Polygon2D * gold_rule = memnew(Polygon2D);
  gold_rule->set_color(Color(0.95f, 0.72f, 0.30f, 0.94f));
  PackedVector2Array rule_pts;
  rule_pts.push_back(Vector2(66.f, 86.f));
  rule_pts.push_back(Vector2(364.f, 84.5f));
  rule_pts.push_back(Vector2(380.f, 79.f));
  rule_pts.push_back(Vector2(396.f, 84.5f));
  rule_pts.push_back(Vector2(694.f, 86.f));
  rule_pts.push_back(Vector2(396.f, 87.5f));
  rule_pts.push_back(Vector2(380.f, 93.f));
  rule_pts.push_back(Vector2(364.f, 87.5f));
  gold_rule->set_polygon(rule_pts);
  title_card->add_child(gold_rule);

  Ref<FontVariation> boss_font;
  boss_font.instantiate();
  if (cinzel.is_valid())
    boss_font->set_base_font(cinzel);
  boss_font->set_spacing(TextServer::SPACING_GLYPH, 10);

  Ref<FontVariation> sub_font;
  sub_font.instantiate();
  if (oswald.is_valid())
    sub_font->set_base_font(oswald);
  sub_font->set_spacing(TextServer::SPACING_GLYPH, 5);

  Label * boss_title = memnew(Label);
  boss_title->set_position(Vector2(0.f, 12.f));
  boss_title->set_size(Vector2(760.f, 68.f));
  boss_title->set_text(utf8("EL SILBÓN"));
  boss_title->set_uppercase(true);
  boss_title->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
  boss_title->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
  boss_title->add_theme_font_override("font", boss_font);
  boss_title->add_theme_font_size_override("font_size", 56);
  boss_title->add_theme_color_override("font_color", Color(0.99f, 0.94f, 0.80f));
  boss_title->add_theme_color_override("font_outline_color", UiPalette::INK);
  boss_title->add_theme_color_override("font_shadow_color", Color(0.02f, 0.01f, 0.01f, 0.95f));
  boss_title->add_theme_constant_override("outline_size", 10);
  boss_title->add_theme_constant_override("shadow_offset_x", 4);
  boss_title->add_theme_constant_override("shadow_offset_y", 5);
  title_card->add_child(boss_title);

  Label * boss_sub = memnew(Label);
  boss_sub->set_position(Vector2(0.f, 94.f));
  boss_sub->set_size(Vector2(760.f, 28.f));
  boss_sub->set_text(utf8("EL LADRÓN DE LA MÚSICA  ·  LEYENDA DEL LLANO"));
  boss_sub->set_uppercase(true);
  boss_sub->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
  boss_sub->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
  boss_sub->add_theme_font_override("font", sub_font);
  boss_sub->add_theme_font_size_override("font_size", 17);
  boss_sub->add_theme_color_override("font_color", UiPalette::CANDLE);
  boss_sub->add_theme_color_override("font_outline_color", UiPalette::INK);
  boss_sub->add_theme_constant_override("outline_size", 4);
  title_card->add_child(boss_sub);

  // Hold-to-skip indicator at bottom-right inside the lower letterbox bar.
  skip_root = memnew(HBoxContainer);
  set_anchored_box(skip_root, 1.f, 1.f - BAR_RATIO * 0.5f, 1.f, 1.f - BAR_RATIO * 0.5f, -256.f, -18.f, -26.f, 18.f);
  skip_root->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  cine_layer->add_child(skip_root);

  skip_ring = memnew(Control);
  skip_ring->set_custom_minimum_size(Vector2(34.f, 34.f));
  skip_ring->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  skip_ring->connect("draw", callable_mp(this, &BossArenaTrigger::draw_skip_ring));
  skip_root->add_child(skip_ring);

  Label * skip_label = memnew(Label);
  skip_label->set_text(utf8("Mantén E para saltar"));
  skip_label->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
  skip_label->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  if (oswald.is_valid())
    skip_label->add_theme_font_override("font", oswald);
  skip_label->add_theme_font_size_override("font_size", 18);
  skip_label->add_theme_color_override("font_color", Color(0.95f, 0.91f, 0.82f, 0.82f));
  skip_root->add_child(skip_label);
}

void BossArenaTrigger::set_caption(const String & text)
{
  if (caption_label == nullptr || caption_pill == nullptr)
    return;
  if (caption_tween.is_valid() && caption_tween->is_valid())
    caption_tween->kill();

  if (text.is_empty())
  {
    caption_tween = create_tween();
    caption_tween->tween_property(caption_pill, NodePath("modulate:a"), 0.f, 0.35)
      ->set_trans(Tween::TRANS_SINE)
      ->set_ease(Tween::EASE_IN);
    return;
  }

  caption_label->set_text(text);
  caption_pill->set_modulate(Color(1.f, 1.f, 1.f, 0.f));
  caption_tween = create_tween();
  caption_tween->tween_property(caption_pill, NodePath("modulate:a"), 1.f, 0.42)
    ->set_trans(Tween::TRANS_SINE)
    ->set_ease(Tween::EASE_OUT);
}

void BossArenaTrigger::show_title_card(bool visible)
{
  if (title_card == nullptr)
    return;
  const float base_scale = get_viewport() != nullptr
    ? CLAMP(get_viewport()->get_visible_rect().size.y / 1080.f, 0.65f, 1.35f)
    : 1.f;
  if (visible)
  {
    title_card->set_visible(true);
    title_card->set_scale(Vector2(base_scale * 1.09f, base_scale * 1.09f));
    title_card->set_modulate(Color(1.f, 1.f, 1.f, 0.f));
    Ref<Tween> tween = create_tween()->set_parallel(true);
    tween->tween_property(title_card, NodePath("modulate:a"), 1.f, 0.55)
      ->set_trans(Tween::TRANS_CUBIC)
      ->set_ease(Tween::EASE_OUT);
    tween->tween_property(title_card, NodePath("scale"), Vector2(base_scale, base_scale), 0.75)
      ->set_trans(Tween::TRANS_CUBIC)
      ->set_ease(Tween::EASE_OUT);
  }
  else
  {
    Ref<Tween> tween = create_tween();
    tween->tween_property(title_card, NodePath("modulate:a"), 0.f, 0.4)
      ->set_trans(Tween::TRANS_SINE)
      ->set_ease(Tween::EASE_IN);
  }
}

void BossArenaTrigger::play_whistle_sample(float volume_db, float pitch_scale)
{
  if (whistle_player == nullptr || !whistle_player->get_stream().is_valid())
    return;
  whistle_player->stop();
  whistle_player->set_volume_db(volume_db);
  whistle_player->set_pitch_scale(pitch_scale);
  whistle_player->play();
}

void BossArenaTrigger::draw_skip_ring()
{
  if (skip_ring == nullptr)
    return;
  const Vector2 center = skip_ring->get_size() * 0.5f;
  skip_ring->draw_arc(center, RING_RADIUS, 0.f, static_cast<float>(Math::TAU), 28, Color(0.95f, 0.91f, 0.82f, 0.25f), RING_WIDTH, true);
  if (skip_hold > 0.f)
  {
    const float frac = CLAMP(skip_hold / SKIP_HOLD_TIME, 0.f, 1.f);
    skip_ring->draw_arc(
      center,
      RING_RADIUS,
      -static_cast<float>(Math::PI) * 0.5f,
      -static_cast<float>(Math::PI) * 0.5f + static_cast<float>(Math::TAU) * frac,
      28,
      UiPalette::CANDLE,
      RING_WIDTH,
      true);
  }
}

void BossArenaTrigger::update_intro_cinematic(float delta)
{
  SilbonEnemy * boss = resolve_boss();
  if (player == nullptr || player->is_dead() || boss == nullptr || boss->is_down())
  {
    finish_intro_cinematic(true);
    return;
  }

  // Skip handling (hold interact, jump, or pause/cancel).
  Input * input = Input::get_singleton();
  const bool holding_skip = input->is_action_pressed("interact") || input->is_action_pressed("pause") ||
                            input->is_action_pressed("ui_cancel") || input->is_action_pressed("jump");
  if (holding_skip)
    skip_hold += delta;
  else
    skip_hold = MAX(0.f, skip_hold - delta * SKIP_DECAY);

  skip_hint_timer = MAX(0.f, skip_hint_timer - delta);
  if (skip_root != nullptr)
    skip_root->set_visible(skip_hint_timer > 0.f || skip_hold > 0.f);
  if (skip_ring != nullptr)
    skip_ring->queue_redraw();

  if (skip_hold >= SKIP_HOLD_TIME)
  {
    finish_intro_cinematic(true);
    return;
  }

  intro_clock += delta;
  stage_clock += delta;

  Vector3 to_boss = (intro_boss_pos - intro_player_pos).slide(UP);
  if (to_boss.length_squared() < 0.05f)
    to_boss = Vector3(0.f, 0.f, -1.f);
  else
    to_boss = to_boss.normalized();
  const Vector3 right = to_boss.cross(UP).normalized();

  // Stage transitions.
  if (intro_stage == IntroStage::Silence && intro_clock >= SHOT_SILENCE_END)
  {
    intro_stage = IntroStage::DecoyWhistle;
    stage_clock = 0.f;
    // Lore: loud whistle = far away (deceptive echo across the empty clearing).
    play_whistle_sample(-1.5f, 1.04f);
    MusicManager::play_sfx(this, CINEMATIC_RISER_SFX, -7.5f, 0.98f, 1.02f);
    set_caption(utf8("[Un silbido retumba... demasiado cerca.]"));
  }
  else if (intro_stage == IntroStage::DecoyWhistle && intro_clock >= SHOT_DECOY_END)
  {
    intro_stage = IntroStage::Reveal;
    stage_clock = 0.f;
    // Cut directly to dramatic low-angle shot at El Silbón's boots/sack, craning up to his hat & eyes.
    cam_eye = intro_boss_pos - to_boss * 5.4f - right * 2.15f + UP * 0.78f;
    cam_target = intro_boss_pos + UP * 1.05f;
    cam_fov = 41.f;

    boss->play_cinematic_clip("whistle", 0.1f);
    boss->set_cinematic_eye_flare(true, 9.5f);
    // Lore: whisper-quiet whistle = he is right on top of you.
    play_whistle_sample(-17.5f, 0.91f);
    set_caption(utf8("[...y luego, apenas un susurro helado.]"));

    // Cold mist creeping around his boots as the camera cranes upward.
    VfxHelper::spawn_sprite_burst(this, intro_boss_pos + Vector3(0.f, 0.35f, 0.f), VfxHelper::SpriteKind::SmokeWisp, Color(0.76f, 0.88f, 1.f, 0.62f), Color(0.22f, 0.30f, 0.50f, 0.f), 24, 2.2f, 0.78f, 1.45f, 0.22f, true, true, 1.1f);
    VfxHelper::spawn_ground_telegraph(this, intro_boss_pos, Color(0.72f, 0.86f, 1.f, 0.55f), 3.4f, 1.5f);

    if (reveal_light != nullptr)
    {
      Ref<Tween> lt = create_tween();
      lt->tween_property(reveal_light, NodePath("light_energy"), 2.8f, 0.95)
        ->set_trans(Tween::TRANS_SINE)
        ->set_ease(Tween::EASE_OUT);
    }
  }
  else if (intro_stage == IntroStage::Reveal && intro_clock >= SHOT_REVEAL_END)
  {
    intro_stage = IntroStage::Roar;
    stage_clock = 0.f;
    roar_kneel_fired = false;
    roar_fired = false;
    // Dynamic wide showdown framing ahead of El Silbón.
    cam_eye = intro_boss_pos - to_boss * 6.9f + right * 2.0f + UP * 1.95f;
    cam_target = intro_boss_pos + UP * 2.1f;
    cam_fov = 44.f;

    boss->play_cinematic_clip("enrage", 0.08f);
    boss->set_cinematic_eye_flare(true, 11.5f);
    set_caption(String());
    show_title_card(false);
  }
  else if (intro_stage == IntroStage::Roar && intro_clock >= SHOT_ROAR_END)
  {
    intro_stage = IntroStage::Handoff;
    stage_clock = 0.f;
    // Align the gameplay camera behind the protagonist facing El Silbón so Handoff glides into a clean battle frame.
    if (player != nullptr)
      player->align_camera_towards(intro_boss_pos);
    handoff_start_eye = cam_eye;
    handoff_start_target = cam_target;
    handoff_start_fov = cam_fov;

    if (!bars_retracting && top_bar != nullptr && bottom_bar != nullptr)
    {
      bars_retracting = true;
      Ref<Tween> bar_tween = create_tween()->set_parallel(true);
      bar_tween->tween_property(top_bar, NodePath("anchor_bottom"), 0.f, 0.6)
        ->set_trans(Tween::TRANS_CUBIC)
        ->set_ease(Tween::EASE_IN_OUT);
      bar_tween->tween_property(bottom_bar, NodePath("anchor_top"), 1.f, 0.6)
        ->set_trans(Tween::TRANS_CUBIC)
        ->set_ease(Tween::EASE_IN_OUT);
    }
    if (reveal_light != nullptr)
    {
      Ref<Tween> lt = create_tween();
      lt->tween_property(reveal_light, NodePath("light_energy"), 0.f, 0.55);
    }
  }
  else if (intro_stage == IntroStage::Handoff && intro_clock >= SHOT_HANDOFF_END)
  {
    finish_intro_cinematic(false);
    return;
  }

  // Mid-stage beats.
  if (intro_stage == IntroStage::Silence && !silence_step_fired && stage_clock >= SILENCE_STEP_AT)
  {
    silence_step_fired = true;
    MusicManager::play_sfx(this, SILBON_STEP_SFX, -11.0f, 0.86f, 0.92f);
    MusicManager::play_sfx(this, SACK_RATTLE_SFX, -13.5f, 0.94f, 1.02f);
  }

  if (intro_stage == IntroStage::DecoyWhistle && !decoy_rattle_fired && stage_clock >= DECOY_RATTLE_AT)
  {
    decoy_rattle_fired = true;
    MusicManager::play_sfx(this, SACK_RATTLE_SFX, -7.0f, 0.95f, 1.04f);
    MusicManager::play_sfx(this, COLD_GUST_SFX, -6.5f, 0.92f, 1.02f);
    VfxHelper::spawn_sprite_burst(this, intro_boss_pos + Vector3(0.f, 1.1f, 0.f), VfxHelper::SpriteKind::SmokeWisp, Color(0.72f, 0.86f, 1.f, 0.52f), Color(0.20f, 0.28f, 0.44f, 0.f), 20, 2.8f, 0.72f, 1.25f, 0.25f, true, true, 1.0f);
  }

  if (intro_stage == IntroStage::Reveal && !title_shown && stage_clock >= TITLE_CARD_AT)
  {
    title_shown = true;
    shake_amount = MAX(shake_amount, 0.08f);
    MusicManager::play_sfx(this, TITLE_BOOM_SFX, -1.5f, 0.98f, 1.02f);
    MusicManager::play_sfx(this, SACK_RATTLE_SFX, -8.5f, 0.94f, 1.04f);
    VfxHelper::spawn_sonic_rings(this, intro_boss_pos, Color(0.76f, 0.88f, 1.f, 0.68f), 5.2f, 2, 0.72f);
    show_title_card(true);
    if (player != nullptr)
    {
      const CombatAnalysis analysis = player->combat_profile_data().analyze();
      if (analysis.confidence >= 0.35f && analysis.intro_whisper[0] != '\0')
        set_caption(utf8(analysis.intro_whisper));
    }
  }

  // Beat 4a: Heavy kneel tremor as El Silbón hunches down with the bone sack.
  if (intro_stage == IntroStage::Roar && !roar_kneel_fired && stage_clock >= ROAR_KNEEL_AT)
  {
    roar_kneel_fired = true;
    shake_amount = MAX(shake_amount, 0.09f);
    MusicManager::play_sfx(this, SILBON_STEP_SFX, -3.5f, 0.84f, 0.92f);
    MusicManager::play_sfx(this, SACK_RATTLE_SFX, -4.5f, 0.92f, 1.02f);
    VfxHelper::spawn_sprite_burst(this, intro_boss_pos + Vector3(0.f, 0.25f, 0.f), VfxHelper::SpriteKind::SmokePuff, Color(0.68f, 0.74f, 0.84f, 0.68f), Color(0.22f, 0.24f, 0.30f, 0.f), 18, 3.8f, 0.65f, 0.75f, -1.8f, false, true, 1.1f);
    VfxHelper::spawn_ground_telegraph(this, intro_boss_pos, Color(0.78f, 0.90f, 1.f, 0.72f), 4.6f, 0.98f);
  }

  // Beat 4b: Explosive roar apex synced to frame 38 (1.25s) of enrage.
  if (intro_stage == IntroStage::Roar && !roar_fired && stage_clock >= ROAR_IMPACT_AT)
  {
    roar_fired = true;
    shake_amount = 0.28f;
    cam_fov += 5.5f; // Dramatic punch-out on the roar blast.
    MusicManager::play_sfx(this, SILBON_ENRAGE_SFX, 0.0f, 0.96f, 1.02f);
    MusicManager::start_boss(this, SILBON_MUSIC_PATH, -6.0f, 0.35f);
    music_started = true;

    VfxHelper::spawn_spectral_pillar(this, intro_boss_pos, Color(0.88f, 0.95f, 1.f, 0.98f), Color(0.45f, 0.68f, 1.f, 0.86f), 2.2f, 9.2f, 1.55f, false);
    VfxHelper::spawn_sonic_rings(this, intro_boss_pos, Color(0.82f, 0.92f, 1.f, 0.95f), 9.8f, 4, 0.88f);
    VfxHelper::spawn_ground_slam(this, intro_boss_pos, Color(0.76f, 0.90f, 1.f, 0.92f), Color(0.42f, 0.48f, 0.60f, 0.72f), 6.2f, 0.62f);
    if (reveal_light != nullptr)
    {
      reveal_light->set_param(Light3D::PARAM_ENERGY, 4.8f);
      Ref<Tween> lt = create_tween();
      lt->tween_property(reveal_light, NodePath("light_energy"), 1.6f, 0.65)
        ->set_trans(Tween::TRANS_CUBIC)
        ->set_ease(Tween::EASE_OUT);
    }
  }

  // Camera choreography per stage.
  Vector3 desired_eye = cam_eye;
  Vector3 desired_target = cam_target;
  float desired_fov = cam_fov;
  float rate = 2.6f;

  switch (intro_stage)
  {
    case IntroStage::Silence:
    {
      const float t = CLAMP(stage_clock / SHOT_SILENCE_END, 0.f, 1.f);
      desired_eye = intro_player_pos - to_boss * (2.5f + t * 0.5f) + right * (1.35f - t * 0.35f) + UP * 1.65f;
      desired_target = intro_player_pos.lerp(intro_boss_pos, 0.55f) + UP * 1.75f;
      desired_fov = Math::lerp(62.f, 52.f, t);
      rate = 2.8f;
      break;
    }
    case IntroStage::DecoyWhistle:
    {
      const float t = CLAMP(stage_clock / (SHOT_DECOY_END - SHOT_SILENCE_END), 0.f, 1.f);
      desired_eye = intro_player_pos + to_boss * Math::lerp(5.5f, 10.5f, t) + right * Math::lerp(4.0f, -1.6f, t) + UP * 2.35f;
      desired_target = intro_boss_pos + UP * 2.15f;
      desired_fov = Math::lerp(50.f, 41.f, t);
      rate = 2.2f;
      break;
    }
    case IntroStage::Reveal:
    {
      const float t = CLAMP(stage_clock / (SHOT_REVEAL_END - SHOT_DECOY_END), 0.f, 1.f);
      const float smooth = t * t * (3.f - 2.f * t);
      desired_eye = intro_boss_pos - to_boss * Math::lerp(5.4f, 4.6f, smooth) - right * Math::lerp(2.15f, 1.30f, smooth) + UP * Math::lerp(0.82f, 2.42f, smooth);
      desired_target = intro_boss_pos + UP * Math::lerp(1.05f, 2.90f, smooth);
      desired_fov = Math::lerp(41.f, 33.f, smooth);
      rate = 3.2f;
      break;
    }
    case IntroStage::Roar:
    {
      const float dur = SHOT_ROAR_END - SHOT_REVEAL_END;
      const float t = CLAMP(stage_clock / dur, 0.f, 1.f);
      if (!roar_fired)
      {
        // Tense push-in while El Silbón crouches and gathers his howl.
        const float kt = CLAMP(stage_clock / ROAR_IMPACT_AT, 0.f, 1.f);
        desired_eye = intro_boss_pos - to_boss * Math::lerp(6.8f, 5.4f, kt) + right * Math::lerp(2.0f, 1.4f, kt) + UP * Math::lerp(1.95f, 1.55f, kt);
        desired_target = intro_boss_pos + UP * Math::lerp(2.05f, 1.65f, kt);
        desired_fov = Math::lerp(44.f, 39.f, kt);
        rate = 3.6f;
      }
      else
      {
        // Wide recoil pull-back as El Silbón towers to full height and unleashes the roar.
        const float rt = CLAMP((stage_clock - ROAR_IMPACT_AT) / MAX(dur - ROAR_IMPACT_AT, 0.1f), 0.f, 1.f);
        desired_eye = intro_boss_pos - to_boss * Math::lerp(6.4f, 7.1f, rt) + right * Math::lerp(1.3f, 0.9f, rt) + UP * Math::lerp(2.05f, 2.35f, rt);
        desired_target = intro_boss_pos + UP * Math::lerp(2.45f, 2.25f, rt);
        desired_fov = Math::lerp(52.f, 56.f, rt);
        rate = 5.2f;
      }
      break;
    }
    case IntroStage::Handoff:
    {
      const float t = CLAMP(stage_clock / (SHOT_HANDOFF_END - SHOT_ROAR_END), 0.f, 1.f);
      const float smooth = t * t * (3.f - 2.f * t);
      Vector3 end_eye = intro_player_pos - to_boss * 3.4f + UP * 2.0f;
      Vector3 end_target = intro_boss_pos + UP * 1.6f;
      float end_fov = 65.f;
      Camera3D * pcam = player->player_camera();
      if (pcam != nullptr)
      {
        const Transform3D xf = pcam->get_global_transform();
        end_eye = xf.origin;
        end_target = xf.origin - xf.basis.get_column(2) * 8.f;
        end_fov = pcam->get_fov();
      }
      cam_eye = handoff_start_eye.lerp(end_eye, smooth);
      cam_target = handoff_start_target.lerp(end_target, smooth);
      cam_fov = Math::lerp(handoff_start_fov, end_fov, smooth);
      if (cine_camera != nullptr)
      {
        cine_camera->set_fov(cam_fov);
        if (cam_eye.distance_squared_to(cam_target) > 0.04f)
          cine_camera->look_at_from_position(cam_eye, cam_target, UP);
      }
      return;
    }
    default:
      break;
  }

  const float blend = damp(rate, delta);
  cam_eye = cam_eye.lerp(desired_eye, blend);
  cam_target = cam_target.lerp(desired_target, blend);
  cam_fov = Math::lerp(cam_fov, desired_fov, blend);

  shake_amount = MAX(0.f, shake_amount - delta * 0.42f);
  Vector3 jitter;
  if (shake_amount > 0.001f)
  {
    jitter = Vector3(
      UtilityFunctions::randf_range(-shake_amount, shake_amount),
      UtilityFunctions::randf_range(-shake_amount, shake_amount),
      0.f);
  }

  if (cine_camera != nullptr)
  {
    cine_camera->set_fov(cam_fov);
    if (cam_eye.distance_squared_to(cam_target) > 0.04f)
      cine_camera->look_at_from_position(cam_eye + jitter, cam_target, UP);
  }
}

void BossArenaTrigger::finish_intro_cinematic(bool skipped)
{
  if (intro_stage == IntroStage::None)
    return;
  intro_stage = IntroStage::None;
  cleanup_intro_nodes();

  if (player != nullptr && !player->is_dead())
  {
    if (skipped)
      player->align_camera_towards(intro_boss_pos);
    player->set_cutscene_active(false);
    SilbonEnemy * boss = resolve_boss();
    if (boss != nullptr && !boss->is_down())
    {
      boss_started = true;
      if (skipped && !music_started)
      {
        VfxHelper::spawn_shockwave(this, boss->get_global_position(), Color(0.76f, 0.88f, 1.f, 0.78f), 0.5f, 6.2f, 0.55f);
        MusicManager::play_sfx(this, SILBON_ENRAGE_SFX, -1.5f, 0.96f, 1.04f);
      }
      boss->start_battle_from_intro(music_started, skipped);
    }
  }
}

void BossArenaTrigger::cleanup_intro_nodes()
{
  if (whistle_player != nullptr)
  {
    whistle_player->stop();
    whistle_player->queue_free();
    whistle_player = nullptr;
  }
  if (reveal_light != nullptr)
  {
    reveal_light->queue_free();
    reveal_light = nullptr;
  }
  if (cine_camera != nullptr)
  {
    cine_camera->queue_free();
    cine_camera = nullptr;
  }
  if (caption_tween.is_valid() && caption_tween->is_valid())
    caption_tween->kill();
  caption_tween.unref();

  if (cine_layer != nullptr)
  {
    cine_layer->queue_free();
    cine_layer = nullptr;
    top_bar = nullptr;
    bottom_bar = nullptr;
    caption_pill = nullptr;
    caption_label = nullptr;
    title_card = nullptr;
    skip_root = nullptr;
    skip_ring = nullptr;
  }
}

void BossArenaTrigger::set_barrier_closed(bool closed)
{
  if (barrier != nullptr)
    barrier->set_visible(closed);
  if (barrier_shape != nullptr)
    barrier_shape->set_deferred("disabled", !closed);
}

void BossArenaTrigger::set_silence(bool active)
{
  if (muted_master == active)
    return;
  muted_master = active;
  AudioServer * audio = AudioServer::get_singleton();
  if (audio != nullptr && audio->get_bus_count() > 0)
    audio->set_bus_mute(0, active);
}

void BossArenaTrigger::reset_arena()
{
  player_respawns = player->respawn_count();
  if (intro_stage != IntroStage::None)
  {
    intro_stage = IntroStage::None;
    cleanup_intro_nodes();
    if (player != nullptr)
      player->set_cutscene_active(false);
  }
  set_silence(false);
  set_barrier_closed(false);
  engaged = false;
  boss_started = false;
  silence_timer = 0.f;

  // Re-fetch boss if still alive in the tree; if beaten, it freed itself.
  boss_id = 0;
  if (!boss_path.is_empty())
  {
    SilbonEnemy * found = Object::cast_to<SilbonEnemy>(get_node_or_null(boss_path));
    boss_id = found != nullptr ? found->get_instance_id() : 0;
  }
  SilbonEnemy * boss = resolve_boss();
  cleared = (boss == nullptr || boss->is_down());

  if (ambient != nullptr && !ambient->is_playing())
    ambient->play();
  if (!cleared)
    MusicManager::end_boss(this, true, 1.2f);
}
