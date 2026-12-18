#include "player_internal.hpp"

using namespace godot;
using namespace PlayerInternal;

// PlayerController: death/revive, world interactions, NPC dialogues, chapel fast-travel (WorldTree), shop, and HUD.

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
  if (item == ItemCatalog::PHOTO && menu != nullptr)
    menu->open_photo_viewer();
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
      constexpr float SAMPLE_MAX_DIST = 18.f;
      constexpr float SAMPLE_MAX_DIST_SQ = SAMPLE_MAX_DIST * SAMPLE_MAX_DIST;
      float nearest_sq = SAMPLE_MAX_DIST_SQ;
      if (locked != nullptr && !locked->is_down())
      {
        nearest_sq = (locked->get_global_position() - get_global_position()).slide(UP).length_squared();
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
          const float d_sq = (target->get_global_position() - here).slide(UP).length_squared();
          if (d_sq < nearest_sq)
            nearest_sq = d_sq;
        }
      }
      if (nearest_sq < SAMPLE_MAX_DIST_SQ)
      {
        combat_profile.record_combat_distance(Math::sqrt(nearest_sq));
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
  constexpr int PRIEST_INTRO_ID = 205;
  DialogueNpc * npc = nearby_npc;
  const String pname = String::utf8(save.player_name().c_str());
  begin_dialogue_camera(npc);

  Designar::DynArray<DialogueLine> lines;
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
  const Designar::DynArray<DialogueLine> lines = {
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
      {
        if (tutorial != nullptr)
          tutorial->set_visible(false);
        menu->open(MenuScreen::Shop);
      }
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
  const Designar::DynArray<DialogueLine> lines = {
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

void PlayerController::unlock_bestiary(const char * key)
{
  if (key == nullptr || key[0] == '\0')
    return;
  const int bit = Bestiary::unlock_bit_for(key);
  if (bit >= 0 && !save.pickup_taken(bit))
    remember(bit);
}

bool PlayerController::is_bestiary_unlocked(int entry_index) const
{
  const Bestiary & bestiary = Bestiary::catalog();
  if (!bestiary.is_beast(entry_index))
    return true;
  const std::string key(bestiary[entry_index].key);
  const int bit = Bestiary::unlock_bit_for(key);
  if (bit >= 0 && save.pickup_taken(bit))
    return true;
  // Backward compatibility for existing saves where a boss was already beaten before bestiary unlocks existed.
  if (key == "guino" && save.inflation_frozen(Zone::Avenue))
    return true;
  if (key == "silbon" && save.inflation_frozen(Zone::Plain))
    return true;
  return false;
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

bool PlayerController::select_quick_item(ItemId item)
{
  if (item == NO_ITEM || ItemCatalog::instance()[item].kind != ItemKind::Consumable || save.inventory().count(item) <= 0)
    return false;
  save.quick_slots().add(item);
  if (!save.quick_slots().select(item))
    return false;
  refresh_hud();
  if (tutorial != nullptr)
    tutorial->notify_next_item();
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
  save.take_pickup(TutorialOverlay::BIT_TIP_CHAPEL);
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
  return N58::safe_call_or("PlayerController::has_chapel_teleport", false, [&]() {
    const Designar::DynArray<ChapelDestination> dests = WorldTree::chapter1().fast_travel_destinations(
      nearby_chapel->get_chapel_id(),
      save.pickup_taken(BIT_LLANO_CHAPEL_UNLOCKED));
    return !dests.is_empty();
  });
}

String PlayerController::chapel_teleport_label() const
{
  if (nearby_chapel == nullptr)
    return String::utf8("Viajar a otra capilla");
  return N58::safe_call_or("PlayerController::chapel_teleport_label", String::utf8("Viajar a otra capilla"), [&]() {
    const Designar::DynArray<ChapelDestination> dests = WorldTree::chapter1().fast_travel_destinations(
      nearby_chapel->get_chapel_id(),
      save.pickup_taken(BIT_LLANO_CHAPEL_UNLOCKED));
    if (dests.is_empty())
      return String::utf8("Viajar a otra capilla");
    const ChapelDestination & dest = dests[0];
    return vformat(String::utf8("Viajar a %s"), String::utf8(dest.name));
  });
}

void PlayerController::teleport_from_chapel()
{
  if (teleporting_chapel || !has_chapel_teleport())
    return;

  int target_chapel = LLANO_CHAPEL_ID;
  String target_scene = LLANO_SCENE_PATH;
  const bool resolved = N58::safe_call_or("PlayerController::teleport_from_chapel", false, [&]() {
    const Designar::DynArray<ChapelDestination> dests = WorldTree::chapter1().fast_travel_destinations(
      nearby_chapel->get_chapel_id(),
      save.pickup_taken(BIT_LLANO_CHAPEL_UNLOCKED));
    if (dests.is_empty())
      return false;
    target_chapel = dests[0].chapel_id;
    target_scene = String::utf8(dests[0].scene_path);
    return true;
  });
  if (!resolved)
    return;

  teleporting_chapel = true;

  save.take_pickup(BIT_LLANO_CHAPEL_UNLOCKED);
  save.take_pickup(TutorialOverlay::BIT_TUTORIAL_DONE);
  save.take_pickup(TutorialOverlay::BIT_TIP_CHAPEL);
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
    const ItemId before = save.quick_slots().current();
    save.quick_slots().next(save.inventory());
    refresh_hud();
    if (save.quick_slots().current() != before && item_slot != nullptr)
      item_slot_tween = Facet::pop(*item_slot, 1.f);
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
    if (tutorial != nullptr)
    {
      tutorial->notify_inventory_opened();
      tutorial->set_visible(false);
    }
    menu->open(MenuScreen::Inventory);
  }
  if (input->is_action_just_pressed(interact_input) && tutorial != nullptr && alive)
    tutorial->notify_interact();
  if (input->is_action_just_pressed(interact_input) && prompt_label->get_text().begins_with("E  "))
    prompt_label->press();
  if (input->is_action_just_pressed(interact_input) && prefer_npc_over_chapel() && alive)
    talk_to_npc();
  else if (input->is_action_just_pressed(interact_input) && nearby_chapel != nullptr && alive)
  {
    if (tutorial != nullptr)
    {
      tutorial->notify_chapel_opened();
      tutorial->set_visible(false);
    }
    menu->open(MenuScreen::Chapel);
  }
  else if (input->is_action_just_pressed(interact_input) && nearby_merchant != nullptr && alive)
  {
    constexpr int MERCHANT_INTRO_ID = 201;
    if (tutorial != nullptr)
    {
      tutorial->notify_merchant_opened();
      tutorial->set_visible(false);
    }
    if (!save.pickup_taken(MERCHANT_INTRO_ID))
      start_merchant_intro();
    else
      menu->open(MenuScreen::Shop);
  }
  else if (input->is_action_just_pressed(interact_input) && nearby_gate != nullptr && alive)
    nearby_gate->open(*this);
  else if (input->is_action_just_pressed(interact_input) && nearby_transition != nullptr && alive)
    nearby_transition->trigger(*this);

  const ItemId item = save.quick_slots().current();
  if (input->is_action_just_pressed(use_item_input) && item != NO_ITEM && save.inventory().count(item) > 0)
    actions.press(PlayerAction::UseItem);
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

  const bool in_dialogue = dialogue->is_open() || cutscene_active || teleporting_chapel;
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
        save.has_death_mark(),
        save.inventory().count(ItemCatalog::FIRE_GREASE) > 0 || save.inventory().count(ItemCatalog::ICE_GREASE) > 0);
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
  const int item_count = item == NO_ITEM ? 0 : save.inventory().count(item);
  item_slot->show_item(item, item_count, false);
  if (quick_item_label != nullptr)
  {
    if (item == NO_ITEM)
      quick_item_label->set_text(String());
    else
    {
      const bool is_coat = item == ItemCatalog::FIRE_GREASE || item == ItemCatalog::ICE_GREASE || item == ItemCatalog::HOLY_WATER;
      const char * verb = is_coat ? "untar" : "usar";
      const int available = save.quick_slots().available_count(save.inventory());
      const String item_title = String::utf8(ItemCatalog::instance()[item].name);
      if (available > 1 || item_count == 0)
        quick_item_label->set_text(vformat(String::utf8("%s  ·  [R] %s  ·  [F] cambiar"), item_title, String::utf8(verb)));
      else
        quick_item_label->set_text(vformat(String::utf8("%s  ·  [R] %s"), item_title, String::utf8(verb)));
    }
  }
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

