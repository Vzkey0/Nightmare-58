#include <core/world/world_tree.hpp>

using Node = Designar::MTreeNode<WorldZoneInfo>;

WorldTree::WorldTree()
{
  root = new Node(WorldZoneInfo{
    WorldNodeId::Chapter1, "Capítulo 1", "", Zone::Avenue, -1, false
  });

  Node * avenue = new Node(WorldZoneInfo{
    WorldNodeId::AvenueRegion, "Avenida Devastada", "res://scenes/levels/avenue.tscn", Zone::Avenue, -1, false
  });
  avenue->append_child(new Node(WorldZoneInfo{
    WorldNodeId::AvenueChapel, "Capilla de la Avenida", "res://scenes/levels/avenue.tscn", Zone::Avenue, AVENUE_CHAPEL_ID, false
  }));
  avenue->append_child(new Node(WorldZoneInfo{
    WorldNodeId::ShortcutGate, "Portón Atajo", "res://scenes/levels/avenue.tscn", Zone::Avenue, -1, false
  }));
  avenue->append_child(new Node(WorldZoneInfo{
    WorldNodeId::CathedralPlaza, "Plaza de la Catedral", "res://scenes/levels/avenue.tscn", Zone::Avenue, -1, false
  }));

  Node * plain = new Node(WorldZoneInfo{
    WorldNodeId::PlainRegion, "El Llano", "res://scenes/levels/llano.tscn", Zone::Plain, -1, true
  });
  plain->append_child(new Node(WorldZoneInfo{
    WorldNodeId::LlanoChapel, "Capilla de El Llano", "res://scenes/levels/llano.tscn", Zone::Plain, LLANO_CHAPEL_ID, true
  }));
  plain->append_child(new Node(WorldZoneInfo{
    WorldNodeId::SilbonArena, "Arena de El Silbón", "res://scenes/levels/llano.tscn", Zone::Plain, -1, true
  }));

  root->append_child(avenue);
  root->append_child(plain);
}

WorldTree::~WorldTree()
{
  if (root != nullptr)
    Node::destroy_tree(root);
}

const WorldTree & WorldTree::chapter1()
{
  static const WorldTree instance;
  return instance;
}

const Node * WorldTree::find_node(const Node * node, WorldNodeId id)
{
  if (node == nullptr)
    return nullptr;
  if (node->get_key().id == id)
    return node;
  for (const Node * child = node->get_first_child(); child != nullptr; child = child->get_right_sibling())
  {
    if (const Node * hit = find_node(child, id))
      return hit;
  }
  return nullptr;
}

const Node * WorldTree::find_chapel(const Node * node, int chapel_id)
{
  if (node == nullptr)
    return nullptr;
  if (node->get_key().chapel_id == chapel_id)
    return node;
  for (const Node * child = node->get_first_child(); child != nullptr; child = child->get_right_sibling())
  {
    if (const Node * hit = find_chapel(child, chapel_id))
      return hit;
  }
  return nullptr;
}

int WorldTree::count_nodes(const Node * node)
{
  if (node == nullptr)
    return 0;
  int total = 1;
  for (const Node * child = node->get_first_child(); child != nullptr; child = child->get_right_sibling())
    total += count_nodes(child);
  return total;
}

const WorldZoneInfo * WorldTree::find(WorldNodeId id) const
{
  const Node * node = find_node(root, id);
  return node != nullptr ? &node->get_key() : nullptr;
}

WorldNodeId WorldTree::node_for_chapel(int chapel_id) const
{
  const Node * node = find_chapel(root, chapel_id);
  return node != nullptr ? node->get_key().id : WorldNodeId::Count;
}

Designar::DynArray<WorldNodeId> WorldTree::breadcrumb(WorldNodeId id) const
{
  Designar::DynArray<WorldNodeId> reversed;
  for (const Node * cur = find_node(root, id); cur != nullptr; cur = cur->get_parent())
    reversed.append(cur->get_key().id);

  Designar::DynArray<WorldNodeId> path;
  for (Designar::nat_t i = reversed.size(); i > 0; --i)
    path.append(reversed[i - 1]);
  return path;
}

void WorldTree::collect_chapels(
  const Node * node,
  int from_chapel_id,
  bool llano_unlocked,
  Designar::DynArray<ChapelDestination> & out)
{
  if (node == nullptr)
    return;
  const WorldZoneInfo & info = node->get_key();
  if (info.requires_llano && !llano_unlocked)
    return;

  if (info.chapel_id >= 0 && info.chapel_id != from_chapel_id)
  {
    const char * region = node->get_parent() != nullptr ? node->get_parent()->get_key().name : "";
    out.append(ChapelDestination{info.id, info.chapel_id, info.name, region, info.scene_path});
  }

  for (const Node * child = node->get_first_child(); child != nullptr; child = child->get_right_sibling())
    collect_chapels(child, from_chapel_id, llano_unlocked, out);
}

Designar::DynArray<ChapelDestination> WorldTree::fast_travel_destinations(
  int from_chapel_id,
  bool llano_unlocked) const
{
  Designar::DynArray<ChapelDestination> destinations;
  if (find_chapel(root, from_chapel_id) == nullptr)
    return destinations;
  const bool plain_open = llano_unlocked || from_chapel_id == LLANO_CHAPEL_ID;
  collect_chapels(root, from_chapel_id, plain_open, destinations);
  return destinations;
}

int WorldTree::node_count() const
{
  return count_nodes(root);
}
