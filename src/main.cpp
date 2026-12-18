#include <iostream>

#include <core/ai/behavior_tree.hpp>
#include <core/ai/combat_profile.hpp>
#include <core/ai/silbon_ai.hpp>
#include <core/combat/lock_on.hpp>
#include <core/combat/status_effects.hpp>
#include <core/player/player_actions.hpp>
#include <core/progression/bestiary.hpp>
#include <core/progression/boss_records.hpp>
#include <core/progression/inflation.hpp>
#include <core/progression/player_progress.hpp>
#include <core/ui/menu_stack.hpp>
#include <core/world/world_tree.hpp>

int main()
{
  std::cout << "=== Nightmare 58 — Core DeSiGNAR Diagnostics ===\n";

  const ItemCatalog & catalog = ItemCatalog::instance();
  std::cout << "[ItemCatalog / HashMap+DynArray] items=" << catalog.size()
            << ", coffee_id=" << catalog.find("coffee") << "\n";

  PlayerProgress progress;
  progress.earn(500);
  progress.rest(0);
  std::cout << "[PlayerProgress / MTreeNode+DynBitSet+binary_search] day=" << progress.day()
            << ", rate=" << progress.exchange_rate(Zone::Avenue) << "%\n";

  const WorldTree & world = WorldTree::chapter1();
  const Designar::DynArray<WorldNodeId> path = world.breadcrumb(WorldNodeId::SilbonArena);
  std::cout << "[WorldTree / MTreeNode] nodes=" << world.node_count()
            << ", breadcrumb(SilbonArena) depth=" << path.size() << "\n";

  const Bestiary & bestiary = Bestiary::catalog();
  const Designar::DynArray<int> silbon_hits = bestiary.search_prefix("sil");
  std::cout << "[Bestiary / Trie] entries=" << bestiary.size()
            << ", prefix('sil') matches=" << silbon_hits.size() << "\n";

  CombatProfile profile;
  for (int i = 0; i < 12; ++i)
    profile.record_dodge();
  for (int i = 0; i < 8; ++i)
    profile.record_light_attack();
  SilbonAI silbon;
  silbon.apply_profile(profile);
  const EnemyAction top_move = silbon.select_attack(3.2f);
  std::cout << "[SilbonAI + CombatProfile / FixedHeap+FixedQueue] style="
            << silbon.current_analysis().style_label
            << ", top_attack_id=" << static_cast<int>(top_move) << "\n";

  BossRecords records;
  const int rank = records.add("El Silbón", "Jugador", 95.5f, 40, 0);
  std::cout << "[BossRecords / quicksort+RankedAVLTree] count=" << records.count()
            << ", rank=#" << rank << "\n";

  std::cout << "All DeSiGNAR core subsystems initialized cleanly.\n";
  return 0;
}
