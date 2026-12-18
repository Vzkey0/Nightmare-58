#include <gdextension_interface.h>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

#include <game/enemies/combat_target.hpp>
#ifndef NDEBUG
#include <game/debug/designar_check.hpp>
#endif
#include <game/player/player_controller.hpp>
#include <game/enemies/bone_projectile.hpp>
#include <game/enemies/dog_enemy.hpp>
#include <game/enemies/guino_enemy.hpp>
#include <game/enemies/rat_enemy.hpp>
#include <game/enemies/silbon_enemy.hpp>
#include <game/enemies/skeleton_enemy.hpp>
#include <game/ui/combat_profile_overlay.hpp>
#include <game/ui/dialogue_box.hpp>
#include <game/ui/facet_plate.hpp>
#include <game/ui/key_button.hpp>
#include <game/ui/skill_tree_view.hpp>
#include <game/ui/game_menu.hpp>
#include <game/ui/item_slot.hpp>
#include <game/ui/stat_bar.hpp>
#include <game/ui/title_screen.hpp>
#include <game/ui/tutorial_overlay.hpp>
#include <game/enemies/training_dummy.hpp>
#include <game/weapons/weapon_trail.hpp>
#include <game/world/boss_arena_trigger.hpp>
#include <game/world/chapel.hpp>
#include <game/npcs/dialogue_npc.hpp>
#include <game/npcs/merchant.hpp>
#include <game/world/level_transition.hpp>
#include <game/world/shortcut_gate.hpp>
#include <game/weapons/thrown_machete.hpp>
#include <game/world/loot_pickup.hpp>
#include <game/world/lost_lochas.hpp>
#include <game/world/music_manager.hpp>
#include <game/world/opening_cutscene.hpp>
#include <game/world/silbon_victory_sequence.hpp>
#include <game/world/vfx_helper.hpp>

using namespace godot;

static void initialize(ModuleInitializationLevel level)
{
  if (level == MODULE_INITIALIZATION_LEVEL_SCENE)
  {
#ifndef NDEBUG
    GDREGISTER_CLASS(DesignarCheck);
#endif
    GDREGISTER_RUNTIME_CLASS(PlayerController);
    GDREGISTER_RUNTIME_CLASS(StatBar);
    GDREGISTER_RUNTIME_CLASS(CombatTarget);
    GDREGISTER_RUNTIME_CLASS(MeleeEnemy);
    GDREGISTER_RUNTIME_CLASS(SkeletonEnemy);
    GDREGISTER_RUNTIME_CLASS(RatEnemy);
    GDREGISTER_RUNTIME_CLASS(DogEnemy);
    GDREGISTER_RUNTIME_CLASS(GuinoEnemy);
    GDREGISTER_RUNTIME_CLASS(SilbonEnemy);
    GDREGISTER_RUNTIME_CLASS(BoneProjectile);
    GDREGISTER_RUNTIME_CLASS(TrainingDummy);
    GDREGISTER_RUNTIME_CLASS(WeaponTrail);
    GDREGISTER_RUNTIME_CLASS(GameMenu);
    GDREGISTER_RUNTIME_CLASS(DialogueBox);
    GDREGISTER_RUNTIME_CLASS(ItemSlot);
    GDREGISTER_RUNTIME_CLASS(FacetPlate);
    GDREGISTER_RUNTIME_CLASS(KeyButton);
    GDREGISTER_RUNTIME_CLASS(SkillTreeView);
    GDREGISTER_RUNTIME_CLASS(TitleScreen);
    GDREGISTER_RUNTIME_CLASS(TutorialOverlay);
    GDREGISTER_RUNTIME_CLASS(CombatProfileOverlay);
    GDREGISTER_RUNTIME_CLASS(BossArenaTrigger);
    GDREGISTER_RUNTIME_CLASS(Chapel);
    GDREGISTER_RUNTIME_CLASS(DialogueNpc);
    GDREGISTER_RUNTIME_CLASS(Merchant);
    GDREGISTER_RUNTIME_CLASS(LevelTransition);
    GDREGISTER_RUNTIME_CLASS(ShortcutGate);
    GDREGISTER_RUNTIME_CLASS(ThrownMachete);
    GDREGISTER_RUNTIME_CLASS(LostLochas);
    GDREGISTER_RUNTIME_CLASS(LootPickup);
    GDREGISTER_RUNTIME_CLASS(MusicManager);
    GDREGISTER_RUNTIME_CLASS(OpeningCutscene);
    GDREGISTER_RUNTIME_CLASS(SilbonVictorySequence);
  }
}

static void terminate(ModuleInitializationLevel level)
{
  if (level == MODULE_INITIALIZATION_LEVEL_SCENE)
    VfxHelper::clear_cache();
}

extern "C" GDExtensionBool GDE_EXPORT nightmare58_init(
  GDExtensionInterfaceGetProcAddress get_proc_address,
  GDExtensionClassLibraryPtr library,
  GDExtensionInitialization *initialization)
{
  GDExtensionBinding::InitObject init(get_proc_address, library, initialization);
  init.register_initializer(initialize);
  init.register_terminator(terminate);
  init.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);
  return init.init();
}
