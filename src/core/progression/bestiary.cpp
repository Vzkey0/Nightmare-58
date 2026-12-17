#include <core/progression/bestiary.hpp>

#include <cctype>
#include <sort.hpp>

namespace
{
bool contains_id(const Designar::DynArray<int> & list, int id)
{
  for (Designar::nat_t i = 0; i < list.size(); ++i)
    if (list[i] == id)
      return true;
  return false;
}

int difficulty_tier(const BestiaryEntry & e)
{
  switch (e.category)
  {
    case BestiaryCategory::Boss: return 0;
    case BestiaryCategory::Miniboss: return 1;
    case BestiaryCategory::Enemy: return 2;
    case BestiaryCategory::Lore:
    default: return 3;
  }
}
}

std::string Bestiary::normalize(const std::string & text)
{
  std::string out;
  out.reserve(text.size());
  for (std::size_t i = 0; i < text.size(); ++i)
  {
    const unsigned char c = static_cast<unsigned char>(text[i]);
    // Fold common UTF-8 Spanish diacritics (0xC3 xx) to plain ASCII lowercase.
    if (c == 0xC3 && i + 1 < text.size())
    {
      const unsigned char next = static_cast<unsigned char>(text[i + 1]);
      char mapped = 0;
      switch (next)
      {
        case 0x81: case 0xA1: mapped = 'a'; break; // Á, á
        case 0x89: case 0xA9: mapped = 'e'; break; // É, é
        case 0x8D: case 0xAD: mapped = 'i'; break; // Í, í
        case 0x93: case 0xB3: mapped = 'o'; break; // Ó, ó
        case 0x9A: case 0xBA: case 0x9C: case 0xBC: mapped = 'u'; break; // Ú, ú, Ü, ü
        case 0x91: case 0xB1: mapped = 'n'; break; // Ñ, ñ
        default: break;
      }
      if (mapped != 0)
      {
        out.push_back(mapped);
        ++i;
        continue;
      }
    }
    if (std::isalnum(c))
      out.push_back(static_cast<char>(std::tolower(c)));
    else if (c == ' ' || c == '-' || c == '_')
    {
      if (!out.empty() && out.back() != ' ')
        out.push_back(' ');
    }
  }
  while (!out.empty() && out.back() == ' ')
    out.pop_back();
  return out;
}

Bestiary::Bestiary()
{
  add_entry(
    {"skeleton", "Esqueleto de la Avenida", "Avenida Devastada", "Agua bendita (+25 %) y combos rápidos",
     "Restos de quienes no alcanzaron a salir tras el terremoto. Atacan en turnos coordinados.",
     BestiaryCategory::Enemy, 70, 30, 0},
    {"esqueleto", "esqueletos", "muerto", "avenida"});

  add_entry(
    {"rat", "Rata gigante", "Ruta a la Catedral", "Ataques en barrido y grasa de fuego",
     "Criatura rápida que se mueve en jauría por los callejones oscuros buscando restos.",
     BestiaryCategory::Enemy, 40, 45, 1},
    {"rata", "rata gigante", "jauria"});

  add_entry(
    {"dog", "Perro callejero", "Ruta a la Catedral / El Llano", "Esquive lateral y contraataque tras salto",
     "Sabueso hambriento que patrulla la ruta nocturna y salta desde media distancia.",
     BestiaryCategory::Enemy, 60, 55, 1},
    {"perro", "perro callejero", "sabueso"});

  add_entry(
    {"guino", "Güino", "Plaza de la Catedral", "Grasa de hielo para frenar su fase furiosa",
     "Bestia descomunal que domina la plaza. Por debajo del 30 % de vida entra en furia abrasadora.",
     BestiaryCategory::Miniboss, 750, 400, 2},
    {"guino", "minijefe", "catedral", "bestia"});

  add_entry(
    {"silbon", "El Silbón", "Arena de El Llano", "Agua bendita y variar tus ataques para no volverte predecible",
     "Leyenda del llano que carga los huesos de su padre. Si su silbido suena cerca, está lejos; si casi no se oye, corre.",
     BestiaryCategory::Boss, 1100, 600, 3},
    {"el silbon", "silbon", "jefe", "leyenda", "llano"});

  add_entry(
    {"chapel", "Capilla", "Avenida / El Llano", "Punto seguro y viaje rápido",
     "Mientras arda una vela, las criaturas no entran. Descansar recarga el café, pero hace avanzar un día la inflación.",
     BestiaryCategory::Lore, 0, 0, 4},
    {"capilla", "altar", "padre", "viaje rapido"});

  add_entry(
    {"bachaquero", "El Bachaquero", "Avenida Devastada", "Vender coleccionables en días de alta inflación",
     "Mercader sobreviviente. Sube sus precios un 5 % cada vez que mueres, pero compra recuerdos al valor real del día.",
     BestiaryCategory::Lore, 0, 0, 4},
    {"bachaquero", "mercader", "tienda"});

  add_entry(
    {"locha", "Lochas e Inflación", "Todo el país", "Congelar la zona derrotando a su jefe",
     "Moneda vieja de cobre que pierde valor por escalones cada día. Derrotar a Güino o a El Silbón detiene la devaluación.",
     BestiaryCategory::Lore, 0, 0, 4},
    {"locha", "lochas", "inflacion", "economia"});

  add_entry(
    {"machete", "Machete y Modo Arrechera", "Equipo del protagonista", "Árbol de habilidades en el Bachaquero",
     "Hoja oxidada que puedes afilar, untar con grasas elementales, lanzar con G o potenciar con Modo Arrechera (V).",
     BestiaryCategory::Lore, 0, 0, 4},
    {"machete", "arrechera", "filo", "grasa"});

  add_entry(
    {"gaita", "Vinilo de gaita", "Arena de El Llano", "Recuerdo: +15 % recuperación de estamina",
     "Al derrotar a El Silbón, la música de diciembre vuelve a escucharse a lo lejos sobre el llano.",
     BestiaryCategory::Lore, 0, 150, 3},
    {"vinilo", "gaita", "cuatro", "coleccionable"});
}

int Bestiary::unlock_bit_for(const std::string & key)
{
  if (key == "skeleton") return BIT_SKELETON;
  if (key == "rat") return BIT_RAT;
  if (key == "dog") return BIT_DOG;
  if (key == "guino") return BIT_GUINO;
  if (key == "silbon") return BIT_SILBON;
  return -1;
}

int Bestiary::beast_count() const
{
  int total = 0;
  for (int i = 0; i < size(); ++i)
    if (is_beast(i))
      ++total;
  return total;
}

bool Bestiary::is_beast(int index) const
{
  return index >= 0 && index < size() && entries[static_cast<Designar::nat_t>(index)].category != BestiaryCategory::Lore;
}

Designar::DynArray<int> Bestiary::sorted(BestiarySort mode, const Designar::DynArray<bool> & unlocked) const
{
  Designar::DynArray<int> order;
  for (int i = 0; i < size(); ++i)
    order.append(i);

  auto is_open = [&](int id) {
    if (!is_beast(id))
      return true;
    return id >= 0 && static_cast<Designar::nat_t>(id) < unlocked.size() && unlocked[static_cast<Designar::nat_t>(id)];
  };

  auto cmp_difficulty = [&](int a, int b) {
    const BestiaryEntry & ea = entries[static_cast<Designar::nat_t>(a)];
    const BestiaryEntry & eb = entries[static_cast<Designar::nat_t>(b)];
    const int ta = difficulty_tier(ea);
    const int tb = difficulty_tier(eb);
    if (ta != tb)
      return ta < tb;
    if (ea.max_health != eb.max_health)
      return ea.max_health > eb.max_health;
    return a < b;
  };

  Designar::quicksort(order, [&](int a, int b) {
    const BestiaryEntry & ea = entries[static_cast<Designar::nat_t>(a)];
    const BestiaryEntry & eb = entries[static_cast<Designar::nat_t>(b)];
    switch (mode)
    {
      case BestiarySort::Zone:
        if (ea.zone_order != eb.zone_order)
          return ea.zone_order < eb.zone_order;
        return cmp_difficulty(a, b);
      case BestiarySort::Unlocked:
      {
        const bool ua = is_open(a);
        const bool ub = is_open(b);
        if (ua != ub)
          return ua && !ub;
        return cmp_difficulty(a, b);
      }
      case BestiarySort::Name:
      {
        const bool ua = is_open(a);
        const bool ub = is_open(b);
        if (ua != ub)
          return ua && !ub; // Keep locked beasts grouped at the bottom so their names are not leaked alphabetically.
        const std::string na = normalize(ea.name);
        const std::string nb = normalize(eb.name);
        if (na != nb)
          return na < nb;
        return a < b;
      }
      case BestiarySort::Difficulty:
      default:
        return cmp_difficulty(a, b);
    }
  });
  return order;
}

const Bestiary & Bestiary::catalog()
{
  static const Bestiary instance;
  return instance;
}

void Bestiary::index_term(const std::string & normalized_term, int entry_id)
{
  if (normalized_term.empty())
    return;
  prefix_trie.insert(normalized_term);

  std::string prefix;
  prefix.reserve(normalized_term.size());
  for (char ch : normalized_term)
  {
    prefix.push_back(ch);
    Designar::DynArray<int> * bucket = prefix_hits.search(prefix);
    if (bucket == nullptr)
    {
      Designar::DynArray<int> fresh;
      fresh.append(entry_id);
      prefix_hits.insert(prefix, fresh);
    }
    else if (!contains_id(*bucket, entry_id))
    {
      bucket->append(entry_id);
    }
  }
}

int Bestiary::add_entry(const BestiaryEntry & entry, const Designar::DynArray<std::string> & aliases)
{
  const int id = static_cast<int>(entries.size());
  entries.append(entry);

  index_term(normalize(entry.key), id);
  index_term(normalize(entry.name), id);
  for (Designar::nat_t i = 0; i < aliases.size(); ++i)
    index_term(normalize(aliases[i]), id);
  return id;
}

bool Bestiary::has_exact(const std::string & query) const
{
  const std::string norm = normalize(query);
  return !norm.empty() && prefix_trie.search(norm);
}

bool Bestiary::has_prefix(const std::string & prefix) const
{
  const std::string norm = normalize(prefix);
  if (norm.empty())
    return !entries.is_empty();
  return prefix_trie.has_prefix(norm);
}

Designar::DynArray<int> Bestiary::search_prefix(const std::string & prefix) const
{
  Designar::DynArray<int> result;
  const std::string norm = normalize(prefix);
  if (norm.empty())
  {
    for (int i = 0; i < size(); ++i)
      result.append(i);
    return result;
  }
  // J-019: O(L) prefix validation in Designar::Trie rejects non-matching queries immediately.
  if (!prefix_trie.has_prefix(norm))
    return result;

  const Designar::DynArray<int> * bucket = prefix_hits.search(norm);
  if (bucket != nullptr)
    return *bucket;
  return result;
}
