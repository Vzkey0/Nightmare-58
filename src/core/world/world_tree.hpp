#pragma once

#include <array.hpp>
#include <mtreenode.hpp>

#include <core/progression/inflation.hpp>

enum class WorldNodeId : int
{
  Chapter1 = 0,
  AvenueRegion = 1,
  AvenueChapel = 2,
  ShortcutGate = 3,
  CathedralPlaza = 4,
  PlainRegion = 5,
  LlanoChapel = 6,
  SilbonArena = 7,
  Count = 8
};

struct WorldZoneInfo
{
  WorldNodeId id = WorldNodeId::Chapter1;
  const char * name = "";
  const char * scene_path = "";
  Zone zone = Zone::Avenue;
  int chapel_id = -1; // >= 0 for fast-travel chapels, -1 otherwise.
  bool requires_llano = false;
};

struct ChapelDestination
{
  WorldNodeId node = WorldNodeId::AvenueChapel;
  int chapel_id = -1;
  const char * name = "";
  const char * region_name = "";
  const char * scene_path = "";
};

// J-020: Chapter 1 world hierarchy (Chapter -> Regions -> Sub-areas/Chapels) stored in
// Designar::MTreeNode (n-ary tree), matching the PDD design for zones and fast travel.
class WorldTree
{
public:
  static constexpr int AVENUE_CHAPEL_ID = 0;
  static constexpr int LLANO_CHAPEL_ID = 1;

  WorldTree();
  ~WorldTree();

  WorldTree(const WorldTree &) = delete;
  WorldTree & operator=(const WorldTree &) = delete;

  static const WorldTree & chapter1();

  const WorldZoneInfo * find(WorldNodeId id) const;
  WorldNodeId node_for_chapel(int chapel_id) const;

  // Returns the hierarchy path from the chapter root down to `id` (walking get_parent()).
  Designar::DynArray<WorldNodeId> breadcrumb(WorldNodeId id) const;

  // Preorder traversal collecting every unlocked chapel destination other than `from_chapel_id`.
  Designar::DynArray<ChapelDestination> fast_travel_destinations(
    int from_chapel_id,
    bool llano_unlocked) const;

  int node_count() const;

private:
  using Node = Designar::MTreeNode<WorldZoneInfo>;

  static const Node * find_node(const Node * node, WorldNodeId id);
  static const Node * find_chapel(const Node * node, int chapel_id);
  static int count_nodes(const Node * node);
  static void collect_chapels(
    const Node * node,
    int from_chapel_id,
    bool llano_unlocked,
    Designar::DynArray<ChapelDestination> & out);

  // J-020: real region-to-subzone hierarchy with arbitrary branching factor.
  Node * root = nullptr;
};
