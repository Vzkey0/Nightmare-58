#include <core/progression/boss_records.hpp>

#include <cmath>
#include <sstream>

#include <sort.hpp>

namespace
{
constexpr const char * RECORDS_HEADER = "nightmare58_records";
constexpr int RECORDS_VERSION = 1;

std::string sanitize_token(const std::string & raw, const char * fallback)
{
  std::string out;
  for (char c : raw)
  {
    if (c == '\r' || c == '\n')
      break;
    out.push_back(c == '|' ? '/' : c);
  }
  return out.empty() ? std::string(fallback) : out;
}

struct ByFastest
{
  bool operator()(const BossRecord & a, const BossRecord & b) const
  {
    if (a.duration_sec != b.duration_sec)
      return a.duration_sec < b.duration_sec;
    return a.score > b.score;
  }
};

struct ByLeastDamage
{
  bool operator()(const BossRecord & a, const BossRecord & b) const
  {
    if (a.damage_taken != b.damage_taken)
      return a.damage_taken < b.damage_taken;
    return a.duration_sec < b.duration_sec;
  }
};
}

int BossRecords::compute_score(float duration_sec, int damage_taken, int deaths)
{
  const int safe_time = duration_sec > 0.f ? static_cast<int>(std::round(duration_sec)) : 0;
  const int safe_dmg = damage_taken > 0 ? damage_taken : 0;
  const int safe_deaths = deaths > 0 ? deaths : 0;
  int score = 10000 - safe_time * 12 - safe_dmg * 8 - safe_deaths * 900;
  if (safe_dmg == 0)
    score += 1500; // No-hit mastery bonus.
  return score < 100 ? 100 : score;
}

int BossRecords::add(const std::string & boss_id, const std::string & player_name,
                     float duration_sec, int damage_taken, int deaths)
{
  BossRecord rec;
  rec.boss_id = sanitize_token(boss_id, "silbon");
  rec.player_name = sanitize_token(player_name, "Sin nombre");
  rec.duration_sec = duration_sec > 0.f ? duration_sec : 0.f;
  rec.damage_taken = damage_taken > 0 ? damage_taken : 0;
  rec.deaths = deaths > 0 ? deaths : 0;
  rec.score = compute_score(rec.duration_sec, rec.damage_taken, rec.deaths);
  rec.sequence = next_sequence++;

  entries.append(rec);
  ranked_tree.insert(rec);
  return rank_of(rec);
}

int BossRecords::upsert_best(const std::string & boss_id, const std::string & player_name,
                             float duration_sec, int damage_taken, int deaths)
{
  const std::string clean_boss = sanitize_token(boss_id, "silbon");
  BossRecord candidate;
  candidate.boss_id = clean_boss;
  candidate.player_name = sanitize_token(player_name, "Sin nombre");
  candidate.duration_sec = duration_sec > 0.f ? duration_sec : 0.f;
  candidate.damage_taken = damage_taken > 0 ? damage_taken : 0;
  candidate.deaths = deaths > 0 ? deaths : 0;
  candidate.score = compute_score(candidate.duration_sec, candidate.damage_taken, candidate.deaths);
  candidate.sequence = next_sequence++;

  int existing_idx = -1;
  for (Designar::nat_t i = 0; i < entries.size(); ++i)
  {
    if (entries[i].boss_id == clean_boss)
    {
      existing_idx = static_cast<int>(i);
      break;
    }
  }

  if (existing_idx < 0)
  {
    entries.append(candidate);
    ranked_tree.insert(candidate);
    return rank_of(candidate);
  }

  const BossRecord & prev = entries[static_cast<Designar::nat_t>(existing_idx)];
  const bool improved =
    (candidate.score > prev.score) ||
    (candidate.score == prev.score && candidate.duration_sec < prev.duration_sec) ||
    (candidate.score == prev.score && candidate.duration_sec == prev.duration_sec && candidate.damage_taken < prev.damage_taken);

  if (!improved)
    return rank_of(prev);

  ranked_tree.remove(prev);
  entries[static_cast<Designar::nat_t>(existing_idx)] = candidate;
  ranked_tree.insert(candidate);
  return rank_of(candidate);
}

bool BossRecords::deduplicate_by_boss()
{
  if (entries.size() <= 1)
    return false;

  BossRecords compacted;
  bool removed_any = false;
  for (Designar::nat_t i = 0; i < entries.size(); ++i)
  {
    const BossRecord & r = entries[i];
    int existing_idx = -1;
    for (Designar::nat_t j = 0; j < compacted.entries.size(); ++j)
    {
      if (compacted.entries[j].boss_id == r.boss_id)
      {
        existing_idx = static_cast<int>(j);
        break;
      }
    }

    BossRecord copy = r;
    copy.sequence = compacted.next_sequence++;
    if (existing_idx < 0)
    {
      compacted.entries.append(copy);
      compacted.ranked_tree.insert(copy);
      continue;
    }

    removed_any = true;
    const BossRecord & prev = compacted.entries[static_cast<Designar::nat_t>(existing_idx)];
    const bool better =
      (copy.score > prev.score) ||
      (copy.score == prev.score && copy.duration_sec < prev.duration_sec) ||
      (copy.score == prev.score && copy.duration_sec == prev.duration_sec && copy.damage_taken < prev.damage_taken);
    if (better)
    {
      compacted.ranked_tree.remove(prev);
      compacted.entries[static_cast<Designar::nat_t>(existing_idx)] = copy;
      compacted.ranked_tree.insert(copy);
    }
  }

  if (removed_any)
    *this = std::move(compacted);
  return removed_any;
}

bool BossRecords::kth_best(int zero_based_rank, BossRecord & out) const
{
  if (zero_based_rank < 0 || static_cast<Designar::nat_t>(zero_based_rank) >= ranked_tree.size())
    return false;
  out = ranked_tree.select(static_cast<Designar::nat_t>(zero_based_rank));
  return true;
}

int BossRecords::rank_of(const BossRecord & record) const
{
  const Designar::int_t pos = ranked_tree.position(record);
  return pos >= 0 ? static_cast<int>(pos) + 1 : -1;
}

void BossRecords::clear()
{
  entries.clear();
  ranked_tree.clear();
  next_sequence = 1;
}

Designar::DynArray<BossRecord> BossRecords::sorted(RecordSort mode, const std::string & boss_filter) const
{
  Designar::DynArray<BossRecord> list;
  for (Designar::nat_t i = 0; i < entries.size(); ++i)
  {
    if (boss_filter.empty() || entries[i].boss_id == boss_filter)
      list.append(entries[i]);
  }
  if (list.size() <= 1)
    return list;

  // J-022: Designar::quicksort gives O(n lg n) average in-place sorting for leaderboard views
  // where stability is unnecessary (every record has a unique sequence tie-breaker).
  switch (mode)
  {
    case RecordSort::Fastest:
      Designar::quicksort(list, ByFastest());
      break;
    case RecordSort::LeastDamage:
      Designar::quicksort(list, ByLeastDamage());
      break;
    case RecordSort::Score:
    default:
      Designar::quicksort(list, HigherBossScore());
      break;
  }
  return list;
}

std::string BossRecords::to_text() const
{
  std::ostringstream out;
  out << RECORDS_HEADER << ' ' << RECORDS_VERSION << '\n';
  for (Designar::nat_t i = 0; i < entries.size(); ++i)
  {
    const BossRecord & r = entries[i];
    out << r.boss_id << '|' << r.player_name << '|'
        << r.duration_sec << '|' << r.damage_taken << '|'
        << r.deaths << '|' << r.score << '\n';
  }
  return out.str();
}

bool BossRecords::from_text(const std::string & text)
{
  std::istringstream in(text);
  std::string header;
  int version = 0;
  if (!(in >> header >> version) || header != RECORDS_HEADER || version != RECORDS_VERSION)
    return false;
  std::string line;
  std::getline(in, line); // Consume end of header line.

  BossRecords loaded;
  while (std::getline(in, line))
  {
    if (line.empty())
      continue;
    std::istringstream row(line);
    std::string boss_id, player_name, dur_s, dmg_s, death_s, score_s;
    if (!std::getline(row, boss_id, '|') ||
        !std::getline(row, player_name, '|') ||
        !std::getline(row, dur_s, '|') ||
        !std::getline(row, dmg_s, '|') ||
        !std::getline(row, death_s, '|') ||
        !std::getline(row, score_s))
      return false;

    BossRecord rec;
    try
    {
      rec.boss_id = sanitize_token(boss_id, "silbon");
      rec.player_name = sanitize_token(player_name, "Sin nombre");
      rec.duration_sec = std::stof(dur_s);
      rec.damage_taken = std::stoi(dmg_s);
      rec.deaths = std::stoi(death_s);
      rec.score = std::stoi(score_s);
    }
    catch (...)
    {
      return false;
    }
    if (rec.duration_sec < 0.f || rec.damage_taken < 0 || rec.deaths < 0 || rec.score < 0)
      return false;
    rec.sequence = loaded.next_sequence++;
    loaded.entries.append(rec);
    loaded.ranked_tree.insert(rec);
  }

  *this = std::move(loaded);
  return true;
}
