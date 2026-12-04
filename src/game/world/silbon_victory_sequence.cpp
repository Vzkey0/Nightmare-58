#include "silbon_victory_sequence.hpp"

#include <game/enemies/silbon_enemy.hpp>
#include <game/player/player_controller.hpp>
#include <game/ui/dialogue_box.hpp>
#include <game/ui/facet_plate.hpp>
#include <game/ui/key_button.hpp>
#include <game/ui/ui_palette.hpp>
#include <game/ui/ui_sounds.hpp>

#include <core/progression/inflation.hpp>

#include <godot_cpp/classes/area3d.hpp>
#include <godot_cpp/classes/audio_stream_ogg_vorbis.hpp>
#include <godot_cpp/classes/box_container.hpp>
#include <godot_cpp/classes/cpu_particles3d.hpp>
#include <godot_cpp/classes/font.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event_mouse.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/property_tweener.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/sky.hpp>
#include <godot_cpp/classes/theme.hpp>
#include <godot_cpp/classes/tween.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>

using namespace godot;

namespace
{
const char * const TITLE_SCENE = "res://scenes/ui/title.tscn";
const Vector3 UP(0.f, 1.f, 0.f);
const Vector2 STAGE_SIZE(1920.f, 1080.f);

// Serene pre-dawn / warm dusk palette after El Silbón falls and music returns to El Llano.
const Color WARM_SKY_TOP(0.08f, 0.09f, 0.19f);
const Color WARM_SKY_HORIZON(0.42f, 0.27f, 0.19f);
const Color WARM_GROUND_BOTTOM(0.05f, 0.04f, 0.04f);
const Color WARM_GROUND_HORIZON(0.29f, 0.19f, 0.14f);
const Color WARM_AMBIENT(0.88f, 0.77f, 0.63f);
constexpr float WARM_AMBIENT_ENERGY = 0.72f;
const Color WARM_FOG(0.36f, 0.27f, 0.20f);
constexpr float WARM_FOG_DENSITY = 0.0052f;
const Color WARM_MOON(0.98f, 0.87f, 0.69f);
constexpr float WARM_MOON_ENERGY = 0.96f;
const Color WARM_RIM(0.96f, 0.72f, 0.44f);
constexpr float WARM_RIM_ENERGY = 0.38f;

constexpr float ATMOSPHERE_SHIFT_TIME = 5.0f;
constexpr float DEATH_BEAT_DURATION = 4.1f;
constexpr float MUSIC_START_DB = -28.f;
constexpr float MUSIC_CINEMATIC_DB = -7.5f;
constexpr float MUSIC_EXPLORE_DB = -10.5f;
constexpr float CLUE_LIGHT_ENERGY = 2.4f;
constexpr float CAM_DAMP_RATE = 3.2f;
constexpr float FADE_TO_TITLE_TIME = 0.55f;
constexpr int ROW_CONTINUE = 0;
constexpr int ROW_TITLE = 1;
constexpr int CLOSURE_ROWS = 2;

float damp(float rate, float delta)
{
  return 1.f - Math::exp(-rate * delta);
}

String utf8(const char * text)
{
  return String::utf8(text);
}
}

void SilbonVictorySequence::_bind_methods()
{
  ClassDB::bind_method(D_METHOD("get_boss_path"), &SilbonVictorySequence::get_boss_path);
  ClassDB::bind_method(D_METHOD("set_boss_path", "value"), &SilbonVictorySequence::set_boss_path);
  ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "boss_path"), "set_boss_path", "get_boss_path");

  ClassDB::bind_method(D_METHOD("get_environment_path"), &SilbonVictorySequence::get_environment_path);
  ClassDB::bind_method(D_METHOD("set_environment_path", "value"), &SilbonVictorySequence::set_environment_path);
  ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "environment_path"), "set_environment_path", "get_environment_path");

  ClassDB::bind_method(D_METHOD("get_moon_light_path"), &SilbonVictorySequence::get_moon_light_path);
  ClassDB::bind_method(D_METHOD("set_moon_light_path", "value"), &SilbonVictorySequence::set_moon_light_path);
  ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "moon_light_path"), "set_moon_light_path", "get_moon_light_path");

  ClassDB::bind_method(D_METHOD("get_rim_light_path"), &SilbonVictorySequence::get_rim_light_path);
  ClassDB::bind_method(D_METHOD("set_rim_light_path", "value"), &SilbonVictorySequence::set_rim_light_path);
  ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "rim_light_path"), "set_rim_light_path", "get_rim_light_path");

  ClassDB::bind_method(D_METHOD("get_clue_path"), &SilbonVictorySequence::get_clue_path);
  ClassDB::bind_method(D_METHOD("set_clue_path", "value"), &SilbonVictorySequence::set_clue_path);
  ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "clue_path"), "set_clue_path", "get_clue_path");

  ClassDB::bind_method(D_METHOD("get_music_path"), &SilbonVictorySequence::get_music_path);
  ClassDB::bind_method(D_METHOD("set_music_path", "value"), &SilbonVictorySequence::set_music_path);
  ADD_PROPERTY(PropertyInfo(Variant::STRING, "music_path"), "set_music_path", "get_music_path");

  ClassDB::bind_method(D_METHOD("is_playing"), &SilbonVictorySequence::is_playing);
  ClassDB::bind_method(D_METHOD("is_closure_open"), &SilbonVictorySequence::is_closure_open);
  ClassDB::bind_method(D_METHOD("choose_continue"), &SilbonVictorySequence::choose_continue);
  ClassDB::bind_method(D_METHOD("choose_title"), &SilbonVictorySequence::choose_title);
}

void SilbonVictorySequence::_ready()
{
  player = Object::cast_to<PlayerController>(get_tree()->get_first_node_in_group("player"));
  if (!environment_path.is_empty())
    world_env = Object::cast_to<WorldEnvironment>(get_node_or_null(environment_path));
  if (!moon_light_path.is_empty())
    moon_light = Object::cast_to<DirectionalLight3D>(get_node_or_null(moon_light_path));
  if (!rim_light_path.is_empty())
    rim_light = Object::cast_to<DirectionalLight3D>(get_node_or_null(rim_light_path));
  if (!clue_path.is_empty())
  {
    clue_node = Object::cast_to<Node3D>(get_node_or_null(clue_path));
    if (clue_node != nullptr)
    {
      clue_pos = clue_node->get_global_position();
      clue_light = Object::cast_to<OmniLight3D>(clue_node->find_child("ClueLight", true, false));
    }
  }

  prepare_environment();

  music_player = memnew(AudioStreamPlayer);
  music_player->set_volume_db(MUSIC_START_DB);
  if (!music_path.is_empty())
  {
    Ref<AudioStream> stream;
    if (ResourceLoader::get_singleton()->exists(music_path))
      stream = ResourceLoader::get_singleton()->load(music_path);
    if (!stream.is_valid())
      stream = AudioStreamOggVorbis::load_from_file(music_path);
    if (stream.is_valid())
    {
      Ref<AudioStreamOggVorbis> ogg = stream;
      if (ogg.is_valid())
        ogg->set_loop(true);
      music_player->set_stream(stream);
    }
  }
  add_child(music_player);

  // If the player returns to El Llano after already beating El Silbón, keep the liberated atmosphere.
  if (player != nullptr && player->progress().inflation_frozen(Zone::Plain))
  {
    stage = Stage::Finished;
    apply_warm_atmosphere(true);
    start_distant_music(true);
    reveal_mother_clue(true);
    return;
  }

  set_clue_active(false);

  if (!boss_path.is_empty())
  {
    SilbonEnemy * boss = Object::cast_to<SilbonEnemy>(get_node_or_null(boss_path));
    if (boss != nullptr)
      boss->connect("defeated", callable_mp(this, &SilbonVictorySequence::on_boss_defeated));
  }
}

void SilbonVictorySequence::prepare_environment()
{
  if (world_env == nullptr || !world_env->get_environment().is_valid())
    return;

  // Duplicate environment & sky material so runtime victory tweens never mutate scene subresources.
  env = world_env->get_environment()->duplicate();
  world_env->set_environment(env);

  Ref<Sky> sky = env->get_sky();
  if (sky.is_valid())
  {
    Ref<Sky> sky_copy = sky->duplicate();
    Ref<ProceduralSkyMaterial> mat = sky_copy->get_material();
    if (mat.is_valid())
    {
      sky_mat = mat->duplicate();
      sky_copy->set_material(sky_mat);
    }
    env->set_sky(sky_copy);
  }
}

void SilbonVictorySequence::on_boss_defeated()
{
  if (stage != Stage::Idle || player == nullptr || player->is_dead())
    return;

  SilbonEnemy * boss = !boss_path.is_empty() ? Object::cast_to<SilbonEnemy>(get_node_or_null(boss_path)) : nullptr;
  boss_pos = boss != nullptr ? boss->get_global_position() : (player->get_global_position() + Vector3(0.f, 0.f, -4.f));
  reward_earned = boss != nullptr ? boss->reward_lochas() : 600;
  player_pos = player->get_global_position();
  if (clue_node != nullptr)
    clue_pos = clue_node->get_global_position();
  else
    clue_pos = Vector3(0.f, 0.2f, -99.f);

  stage = Stage::DeathBeat;
  stage_timer = 0.f;
  vista_clock = 0.f;
  look_at_clue = false;

  player->set_cutscene_active(true);
  player->face_towards(boss_pos);

  // Clear stray non-boss enemies in El Llano once El Silbón falls so peace returns cleanly.
  const TypedArray<Node> targets = get_tree()->get_nodes_in_group("targets");
  for (int i = 0; i < targets.size(); ++i)
  {
    Node * other = Object::cast_to<Node>(targets[i]);
    if (other != nullptr && other != boss)
      other->queue_free();
  }

  // Spawn cinematic camera at the player camera's exact pose for a seamless handoff.
  cine_camera = memnew(Camera3D);
  cine_camera->set_physics_interpolation_mode(Node::PHYSICS_INTERPOLATION_MODE_OFF);
  cine_camera->set_fov(58.f);
  add_child(cine_camera);
  Camera3D * pcam = player->player_camera();
  if (pcam != nullptr)
  {
    const Transform3D start_xform = pcam->get_global_transform();
    cam_eye = start_xform.origin;
    cam_target = start_xform.origin - start_xform.basis.get_column(2) * 5.f;
    cine_camera->set_fov(pcam->get_fov());
    cine_camera->set_global_transform(start_xform);
  }
  else
  {
    cam_eye = player_pos + Vector3(3.f, 2.5f, 5.f);
    cam_target = boss_pos + Vector3(0.f, 1.4f, 0.f);
  }
  cine_camera->make_current();

  apply_warm_atmosphere(false);
  start_distant_music(false);
  reveal_mother_clue(false);
  show_victory_banner(reward_earned);
}

void SilbonVictorySequence::apply_warm_atmosphere(bool instant)
{
  if (instant)
  {
    if (env.is_valid())
    {
      env->set_ambient_light_color(WARM_AMBIENT);
      env->set_ambient_light_energy(WARM_AMBIENT_ENERGY);
      env->set_fog_light_color(WARM_FOG);
      env->set_fog_density(WARM_FOG_DENSITY);
    }
    if (sky_mat.is_valid())
    {
      sky_mat->set_sky_top_color(WARM_SKY_TOP);
      sky_mat->set_sky_horizon_color(WARM_SKY_HORIZON);
      sky_mat->set_ground_bottom_color(WARM_GROUND_BOTTOM);
      sky_mat->set_ground_horizon_color(WARM_GROUND_HORIZON);
    }
    if (moon_light != nullptr)
    {
      moon_light->set_color(WARM_MOON);
      moon_light->set_param(Light3D::PARAM_ENERGY, WARM_MOON_ENERGY);
    }
    if (rim_light != nullptr)
    {
      rim_light->set_color(WARM_RIM);
      rim_light->set_param(Light3D::PARAM_ENERGY, WARM_RIM_ENERGY);
    }
    return;
  }

  Ref<Tween> tween = create_tween();
  tween->set_parallel(true);
  if (env.is_valid())
  {
    tween->tween_property(env.ptr(), NodePath("ambient_light_color"), WARM_AMBIENT, ATMOSPHERE_SHIFT_TIME);
    tween->tween_property(env.ptr(), NodePath("ambient_light_energy"), WARM_AMBIENT_ENERGY, ATMOSPHERE_SHIFT_TIME);
    tween->tween_property(env.ptr(), NodePath("fog_light_color"), WARM_FOG, ATMOSPHERE_SHIFT_TIME);
    tween->tween_property(env.ptr(), NodePath("fog_density"), WARM_FOG_DENSITY, ATMOSPHERE_SHIFT_TIME);
  }
  if (sky_mat.is_valid())
  {
    tween->tween_property(sky_mat.ptr(), NodePath("sky_top_color"), WARM_SKY_TOP, ATMOSPHERE_SHIFT_TIME);
    tween->tween_property(sky_mat.ptr(), NodePath("sky_horizon_color"), WARM_SKY_HORIZON, ATMOSPHERE_SHIFT_TIME);
    tween->tween_property(sky_mat.ptr(), NodePath("ground_bottom_color"), WARM_GROUND_BOTTOM, ATMOSPHERE_SHIFT_TIME);
    tween->tween_property(sky_mat.ptr(), NodePath("ground_horizon_color"), WARM_GROUND_HORIZON, ATMOSPHERE_SHIFT_TIME);
  }
  if (moon_light != nullptr)
  {
    tween->tween_property(moon_light, NodePath("light_color"), WARM_MOON, ATMOSPHERE_SHIFT_TIME);
    tween->tween_property(moon_light, NodePath("light_energy"), WARM_MOON_ENERGY, ATMOSPHERE_SHIFT_TIME);
  }
  if (rim_light != nullptr)
  {
    tween->tween_property(rim_light, NodePath("light_color"), WARM_RIM, ATMOSPHERE_SHIFT_TIME);
    tween->tween_property(rim_light, NodePath("light_energy"), WARM_RIM_ENERGY, ATMOSPHERE_SHIFT_TIME);
  }
}

void SilbonVictorySequence::start_distant_music(bool instant)
{
  if (music_player == nullptr || !music_player->get_stream().is_valid())
    return;

  if (instant)
  {
    music_player->set_volume_db(MUSIC_EXPLORE_DB);
    if (!music_player->is_playing())
      music_player->play();
    return;
  }

  music_player->set_volume_db(MUSIC_START_DB);
  music_player->play();
  Ref<Tween> tween = create_tween();
  tween->tween_property(music_player, NodePath("volume_db"), MUSIC_CINEMATIC_DB, 4.5)
    ->set_trans(Tween::TRANS_SINE)
    ->set_ease(Tween::EASE_OUT);
}

void SilbonVictorySequence::set_clue_active(bool active)
{
  if (clue_node == nullptr)
    return;
  clue_node->set_visible(active);

  TypedArray<Node> areas = clue_node->find_children("*", "Area3D", true, false);
  for (int i = 0; i < areas.size(); ++i)
  {
    Area3D * area = Object::cast_to<Area3D>(areas[i]);
    if (area != nullptr)
    {
      area->set_deferred("monitoring", active);
      area->set_deferred("monitorable", active);
    }
  }
  TypedArray<Node> particles = clue_node->find_children("*", "CPUParticles3D", true, false);
  for (int i = 0; i < particles.size(); ++i)
  {
    CPUParticles3D * p = Object::cast_to<CPUParticles3D>(particles[i]);
    if (p != nullptr)
      p->set_emitting(active);
  }
  if (clue_light != nullptr)
    clue_light->set_param(Light3D::PARAM_ENERGY, active ? CLUE_LIGHT_ENERGY : 0.f);
}

void SilbonVictorySequence::reveal_mother_clue(bool instant)
{
  if (clue_node == nullptr)
    return;
  set_clue_active(true);
  if (!instant && clue_light != nullptr)
  {
    clue_light->set_param(Light3D::PARAM_ENERGY, 0.f);
    Ref<Tween> tween = create_tween();
    tween->tween_property(clue_light, NodePath("light_energy"), CLUE_LIGHT_ENERGY, 3.2)
      ->set_delay(0.8)
      ->set_trans(Tween::TRANS_SINE)
      ->set_ease(Tween::EASE_OUT);
  }
}

void SilbonVictorySequence::show_victory_banner(int reward)
{
  if (ui_layer == nullptr)
  {
    ui_layer = memnew(CanvasLayer);
    ui_layer->set_layer(58);
    add_child(ui_layer);
  }

  banner_root = memnew(Control);
  banner_root->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
  banner_root->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  banner_root->set_modulate(Color(1.f, 1.f, 1.f, 0.f));
  ui_layer->add_child(banner_root);

  Control * card = memnew(Control);
  card->set_anchor_and_offset(SIDE_LEFT, 0.5f, -340.f);
  card->set_anchor_and_offset(SIDE_RIGHT, 0.5f, 340.f);
  card->set_anchor_and_offset(SIDE_TOP, 0.14f, 0.f);
  card->set_anchor_and_offset(SIDE_BOTTOM, 0.14f, 118.f);
  card->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  banner_root->add_child(card);

  FacetPlate * plate = memnew(FacetPlate);
  plate->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
  plate->set_style(FacetPlate::STYLE_HEADER);
  plate->set_seed(58);
  plate->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  card->add_child(plate);

  Ref<Font> cinzel = ResourceLoader::get_singleton()->load("res://fonts/Cinzel.ttf");
  Ref<Font> oswald = ResourceLoader::get_singleton()->load("res://fonts/Oswald.ttf");

  VBoxContainer * box = memnew(VBoxContainer);
  box->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
  box->set_alignment(BoxContainer::ALIGNMENT_CENTER);
  box->add_theme_constant_override("separation", 6);
  box->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  card->add_child(box);

  Label * title = memnew(Label);
  title->set_text(utf8("EL SILBÓN DERROTADO"));
  title->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
  if (cinzel.is_valid())
    title->add_theme_font_override("font", cinzel);
  title->add_theme_font_size_override("font_size", 36);
  title->add_theme_color_override("font_color", UiPalette::JACKET_YELLOW);
  title->add_theme_color_override("font_outline_color", UiPalette::INK);
  title->add_theme_constant_override("outline_size", 6);
  box->add_child(title);

  Label * sub = memnew(Label);
  sub->set_text(vformat(utf8("Inflación frenada en El Llano  ·  +%d lochas"), reward));
  sub->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
  if (oswald.is_valid())
    sub->add_theme_font_override("font", oswald);
  sub->add_theme_font_size_override("font_size", 20);
  sub->add_theme_color_override("font_color", UiPalette::ON_PAINT);
  sub->add_theme_color_override("font_outline_color", UiPalette::INK);
  sub->add_theme_constant_override("outline_size", 4);
  box->add_child(sub);

  Ref<Tween> tween = create_tween();
  tween->tween_property(banner_root, NodePath("modulate:a"), 1.f, 0.7)
    ->set_delay(0.35)
    ->set_trans(Tween::TRANS_CUBIC)
    ->set_ease(Tween::EASE_OUT);
  tween->tween_property(banner_root, NodePath("modulate:a"), 0.f, 0.65)
    ->set_delay(2.35)
    ->set_trans(Tween::TRANS_SINE)
    ->set_ease(Tween::EASE_IN);
}

void SilbonVictorySequence::begin_monologue()
{
  stage = Stage::Monologue;
  stage_timer = 0.f;
  look_at_clue = false;

  if (banner_root != nullptr)
    banner_root->set_visible(false);

  if (player == nullptr || player->dialogue_box() == nullptr)
  {
    show_closure_panel();
    return;
  }

  player_pos = player->get_global_position();
  player->face_towards(clue_pos);

  const String pname = String::utf8(player->progress().player_name().c_str());
  const std::vector<DialogueLine> lines = {
    {String(), utf8("A lo lejos, por primera vez en años, vuelve a sonar un cuatro y una gaita navideña."), false, true},
    {"P", utf8("¿Eso es... un cuatro? Una gaita... como las de diciembre antes de que todo se apagara."), false, false},
    {"P", utf8("El Silbón no solo acechaba el llano. Se había tragado la música de toda esta tierra... y al caer, se la devolvió al pueblo."), false, false},
    {"P", utf8("Volví buscando a mi mamá, cargado con la culpa de haberme ido. Pero ya no puedo caminar solo por ella."), false, false},
    {"P", utf8("Si cada leyenda se llevó una parte de nuestra alegría, acabar con ellas es la única forma de devolvérsela a nuestra gente."), false, false},
    {"P", utf8("Espera... ¿qué brilla allá adelante, al borde del llano? Esa foto... mamá pasó por aquí. Su rastro sigue más allá de estas tierras."), false, false},
  };

  player->dialogue_box()->start(
    lines,
    pname,
    nullptr,
    [this]() { show_closure_panel(); },
    [this](int line_index) { on_monologue_line(line_index); });
}

void SilbonVictorySequence::on_monologue_line(int line_index)
{
  if (line_index >= 5)
  {
    look_at_clue = true;
    if (player != nullptr)
      player->face_towards(clue_pos);
  }
}

void SilbonVictorySequence::show_closure_panel()
{
  if (stage == Stage::Closure || stage == Stage::Leaving)
    return;
  stage = Stage::Closure;
  closure_cursor = ROW_CONTINUE;

  if (music_player != nullptr && music_player->is_playing())
  {
    Ref<Tween> mt = create_tween();
    mt->tween_property(music_player, NodePath("volume_db"), MUSIC_EXPLORE_DB, 1.5);
  }

  build_closure_ui();
  place_closure_stage();
  Input::get_singleton()->set_mouse_mode(Input::MOUSE_MODE_VISIBLE);
}

void SilbonVictorySequence::build_closure_ui()
{
  if (ui_layer == nullptr)
  {
    ui_layer = memnew(CanvasLayer);
    ui_layer->set_layer(58);
    add_child(ui_layer);
  }

  if (closure_stage != nullptr)
  {
    closure_stage->set_visible(true);
    return;
  }

  // Subtle dark tint so the plaster sheet reads cleanly against the warm horizon.
  ColorRect * shade = memnew(ColorRect);
  shade->set_name("ClosureShade");
  shade->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
  shade->set_color(Color(0.05f, 0.04f, 0.04f, 0.42f));
  shade->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  ui_layer->add_child(shade);

  closure_stage = memnew(Control);
  closure_stage->set_size(STAGE_SIZE);
  closure_stage->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  ui_layer->add_child(closure_stage);

  Ref<Theme> street_theme = ResourceLoader::get_singleton()->load("res://ui/street_theme.tres");
  Ref<Font> cinzel = ResourceLoader::get_singleton()->load("res://fonts/Cinzel.ttf");
  Ref<Font> oswald = ResourceLoader::get_singleton()->load("res://fonts/Oswald.ttf");
  Ref<Font> inter = ResourceLoader::get_singleton()->load("res://fonts/Inter.ttf");

  closure_sheet = memnew(Control);
  closure_sheet->set_position(Vector2(610.f, 185.f));
  closure_sheet->set_size(Vector2(700.f, 700.f));
  closure_sheet->set_pivot_offset(Vector2(350.f, 350.f));
  closure_sheet->set_rotation(-0.014f);
  if (street_theme.is_valid())
    closure_sheet->set_theme(street_theme);
  closure_stage->add_child(closure_sheet);

  FacetPlate * bg = memnew(FacetPlate);
  bg->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
  bg->set_style(FacetPlate::STYLE_SHEET);
  bg->set_seed(580);
  bg->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  closure_sheet->add_child(bg);

  Label * heading = memnew(Label);
  heading->set_position(Vector2(48.f, 44.f));
  heading->set_size(Vector2(604.f, 60.f));
  heading->set_text(utf8("CAPÍTULO 1 COMPLETADO"));
  heading->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
  if (cinzel.is_valid())
    heading->add_theme_font_override("font", cinzel);
  heading->add_theme_font_size_override("font_size", 42);
  heading->add_theme_color_override("font_color", UiPalette::INK);
  closure_sheet->add_child(heading);

  Label * subtitle = memnew(Label);
  subtitle->set_position(Vector2(48.f, 108.f));
  subtitle->set_size(Vector2(604.f, 36.f));
  subtitle->set_text(utf8("Fin del prototipo jugable  ·  La música volvió al Llano"));
  subtitle->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
  if (oswald.is_valid())
    subtitle->add_theme_font_override("font", oswald);
  subtitle->add_theme_font_size_override("font_size", 22);
  subtitle->add_theme_color_override("font_color", UiPalette::TERRACOTTA);
  closure_sheet->add_child(subtitle);

  closure_summary = memnew(Label);
  closure_summary->set_position(Vector2(64.f, 168.f));
  closure_summary->set_size(Vector2(572.f, 224.f));
  closure_summary->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
  if (inter.is_valid())
    closure_summary->add_theme_font_override("font", inter);
  closure_summary->add_theme_font_size_override("font_size", 21);
  closure_summary->add_theme_color_override("font_color", UiPalette::INK);
  closure_summary->set_text(vformat(
    utf8("• El Silbón ha caído: recibiste %d lochas y la inflación quedó frenada en El Llano.\n\n"
         "• Con su derrota, el cuatro y la gaita navideña vuelven a escucharse a lo lejos.\n\n"
         "• La pista de tu madre brilla al norte de la arena. Tu viaje contra las leyendas apenas comienza."),
    reward_earned));
  closure_sheet->add_child(closure_summary);

  closure_rows = memnew(VBoxContainer);
  closure_rows->set_position(Vector2(90.f, 428.f));
  closure_rows->set_size(Vector2(520.f, 150.f));
  closure_rows->add_theme_constant_override("separation", 14);
  closure_sheet->add_child(closure_rows);

  FacetPlate::add_row(closure_rows, utf8("Continuar explorando"), true, utf8("Recoger la pista"));
  FacetPlate::add_row(closure_rows, utf8("Volver al título"), false);

  HBoxContainer * hints = memnew(HBoxContainer);
  hints->set_position(Vector2(140.f, 608.f));
  hints->set_size(Vector2(420.f, 46.f));
  hints->set_alignment(BoxContainer::ALIGNMENT_CENTER);
  hints->add_theme_constant_override("separation", 28);
  hints->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  closure_sheet->add_child(hints);

  const char * const hint_labels[2] = {"E  Elegir", "Esc  Explorar"};
  for (const char * text : hint_labels)
  {
    KeyButton * btn = memnew(KeyButton);
    hints->add_child(btn);
    btn->set_text(utf8(text));
    btn->set_custom_minimum_size(Vector2(btn->plate_rect().size.x, 46.f));
    btn->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
  }

  // Slide in cleanly like GameMenu/TitleScreen.
  const Vector2 rest = closure_sheet->get_position();
  closure_sheet->set_position(rest + Vector2(0.f, 80.f));
  closure_sheet->set_modulate(Color(1.f, 1.f, 1.f, 0.f));
  Ref<Tween> tween = create_tween()->set_parallel(true);
  tween->tween_property(closure_sheet, NodePath("position"), rest, 0.45)
    ->set_trans(Tween::TRANS_BACK)
    ->set_ease(Tween::EASE_OUT);
  tween->tween_property(closure_sheet, NodePath("modulate:a"), 1.f, 0.28);
}

void SilbonVictorySequence::place_closure_stage()
{
  if (closure_stage == nullptr || get_viewport() == nullptr)
    return;
  const Vector2 win = get_viewport()->get_visible_rect().size;
  if (win.y <= 0.f)
    return;
  const float scale = win.y / STAGE_SIZE.y;
  closure_stage->set_scale(Vector2(scale, scale));
  closure_stage->set_position(Vector2((win.x - STAGE_SIZE.x * scale) * 0.5f, 0.f));
}

void SilbonVictorySequence::select_closure_row(int next)
{
  next = (next + CLOSURE_ROWS) % CLOSURE_ROWS;
  if (next == closure_cursor || closure_rows == nullptr)
    return;
  FacetPlate::select_row(closure_rows, closure_cursor, false);
  closure_cursor = next;
  FacetPlate::select_row(closure_rows, closure_cursor, true);
  UiSounds::play(this, "Move");
}

void SilbonVictorySequence::accept_closure()
{
  UiSounds::play(this, "Accept");
  if (closure_cursor == ROW_CONTINUE)
    choose_continue();
  else
    choose_title();
}

void SilbonVictorySequence::choose_continue()
{
  if (stage != Stage::Closure)
    return;
  stage = Stage::Finished;

  if (ui_layer != nullptr)
  {
    ui_layer->queue_free();
    ui_layer = nullptr;
    banner_root = nullptr;
    closure_stage = nullptr;
    closure_sheet = nullptr;
    closure_rows = nullptr;
    closure_summary = nullptr;
    fade_rect = nullptr;
  }
  if (cine_camera != nullptr)
  {
    cine_camera->queue_free();
    cine_camera = nullptr;
  }
  Input::get_singleton()->set_default_cursor_shape(Input::CURSOR_ARROW);
  if (player != nullptr)
    player->set_cutscene_active(false);
}

void SilbonVictorySequence::choose_title()
{
  if (stage != Stage::Closure)
    return;
  stage = Stage::Leaving;
  Input::get_singleton()->set_default_cursor_shape(Input::CURSOR_ARROW);

  if (player != nullptr)
    player->save_progress();

  if (ui_layer != nullptr)
  {
    fade_rect = memnew(ColorRect);
    fade_rect->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
    fade_rect->set_color(Color(0.f, 0.f, 0.f, 0.f));
    ui_layer->add_child(fade_rect);

    Ref<Tween> tween = create_tween();
    tween->tween_property(fade_rect, NodePath("color:a"), 1.f, FADE_TO_TITLE_TIME);
    tween->tween_callback(callable_mp(this, &SilbonVictorySequence::go_to_title));
  }
  else
  {
    go_to_title();
  }
}

void SilbonVictorySequence::go_to_title()
{
  get_tree()->call_deferred("change_scene_to_file", TITLE_SCENE);
}

void SilbonVictorySequence::_unhandled_input(const Ref<InputEvent> & event)
{
  if (stage != Stage::Closure || !event.is_valid())
    return;

  // Mouse hover and click on closure rows.
  const InputEventMouse * mouse = Object::cast_to<InputEventMouse>(*event);
  if (mouse != nullptr && closure_rows != nullptr)
  {
    int hovered = -1;
    for (int i = 0; i < closure_rows->get_child_count(); ++i)
    {
      Control * row = Object::cast_to<Control>(closure_rows->get_child(i));
      if (row != nullptr && row->get_global_rect().has_point(mouse->get_position()))
      {
        hovered = i;
        break;
      }
    }
    if (hovered >= 0 && hovered != closure_cursor)
      select_closure_row(hovered);
    Input::get_singleton()->set_default_cursor_shape(hovered >= 0 ? Input::CURSOR_POINTING_HAND : Input::CURSOR_ARROW);

    const InputEventMouseButton * button = Object::cast_to<InputEventMouseButton>(*event);
    if (button != nullptr && button->is_pressed() && button->get_button_index() == MOUSE_BUTTON_LEFT && hovered >= 0)
    {
      get_viewport()->set_input_as_handled();
      accept_closure();
    }
    return;
  }

  if (!event->is_pressed() || event->is_echo())
    return;

  if (event->is_action_pressed("ui_up") || event->is_action_pressed("move_forward"))
  {
    get_viewport()->set_input_as_handled();
    select_closure_row(closure_cursor - 1);
  }
  else if (event->is_action_pressed("ui_down") || event->is_action_pressed("move_back"))
  {
    get_viewport()->set_input_as_handled();
    select_closure_row(closure_cursor + 1);
  }
  else if (event->is_action_pressed("interact") || event->is_action_pressed("ui_accept"))
  {
    get_viewport()->set_input_as_handled();
    accept_closure();
  }
  else if (event->is_action_pressed("pause") || event->is_action_pressed("ui_cancel"))
  {
    get_viewport()->set_input_as_handled();
    UiSounds::play(this, "Back");
    choose_continue();
  }
}

void SilbonVictorySequence::_process(double delta_time)
{
  const float delta = static_cast<float>(delta_time);
  if (stage == Stage::Idle || stage == Stage::Finished)
    return;

  stage_timer += delta;
  vista_clock += delta;

  if (stage == Stage::DeathBeat && stage_timer >= DEATH_BEAT_DURATION)
    begin_monologue();

  if (stage == Stage::Closure)
    place_closure_stage();

  update_camera_targets(delta);
}

void SilbonVictorySequence::update_camera_targets(float delta)
{
  if (cine_camera == nullptr)
    return;

  if (player != nullptr)
    player_pos = player->get_global_position();

  Vector3 to_boss = (boss_pos - player_pos).slide(UP);
  if (to_boss.length_squared() < 0.05f)
    to_boss = Vector3(0.f, 0.f, -1.f);
  else
    to_boss = to_boss.normalized();
  const Vector3 right_boss = to_boss.cross(UP).normalized();

  Vector3 to_clue = (clue_pos - player_pos).slide(UP);
  if (to_clue.length_squared() < 0.05f)
    to_clue = Vector3(0.f, 0.f, -1.f);
  else
    to_clue = to_clue.normalized();
  const Vector3 right_clue = to_clue.cross(UP).normalized();

  if (stage == Stage::DeathBeat)
  {
    // Wide dramatic side-3/4 frame watching El Silbón drop the sack and collapse.
    const float orbit = Math::sin(stage_timer * 0.35f) * 0.9f;
    const Vector3 mid = player_pos.lerp(boss_pos, 0.62f);
    desired_eye = mid - to_boss * 4.4f + right_boss * (4.2f + orbit) + UP * 2.4f;
    desired_target = boss_pos + UP * 1.15f;
  }
  else if (stage == Stage::Monologue && !look_at_clue)
  {
    // Calm 3/4 portrait of the protagonist looking across the brightening savanna.
    desired_eye = player_pos + to_clue * 2.15f + right_clue * 1.25f + UP * 1.62f;
    desired_target = player_pos + UP * 1.48f;
  }
  else if (stage == Stage::Monologue && look_at_clue)
  {
    // Over-the-shoulder reveal toward the glowing mother's photo at the north edge of the arena.
    desired_eye = player_pos - to_clue * 2.8f + right_clue * 1.15f + UP * 2.05f;
    desired_target = clue_pos + UP * 0.85f;
  }
  else
  {
    // Gentle wide vista over El Llano and the glowing clue while the closure sheet is shown.
    const float sway = Math::sin(vista_clock * 0.22f) * 1.6f;
    desired_eye = player_pos - to_clue * 5.2f + right_clue * (2.6f + sway) + UP * 3.1f;
    desired_target = player_pos.lerp(clue_pos, 0.55f) + UP * 1.25f;
  }

  const float blend = damp(CAM_DAMP_RATE, delta);
  cam_eye = cam_eye.lerp(desired_eye, blend);
  cam_target = cam_target.lerp(desired_target, blend);

  if (cam_eye.distance_squared_to(cam_target) > 0.04f)
    cine_camera->look_at_from_position(cam_eye, cam_target, UP);
}
