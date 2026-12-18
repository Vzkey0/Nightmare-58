// J-019: Bestiary prefix search with Designar::Trie<char> vs linear DynArray scan
// at expected size (5 creatures) and 20x scale (100 entries).
#include <iostream>
#include <string>

#include <array.hpp>
#include <now.hpp>
#include <sort.hpp>

#include <core/progression/bestiary.hpp>

static constexpr int SAMPLES = 101;
static constexpr int RUNS_PER_SAMPLE = 500;

template <class Run>
static double median_ns(Run run)
{
  Designar::DynArray<double> samples;
  Designar::Now now(Designar::Now::Precision::NANOSECONDS);
  for (int s = 0; s < SAMPLES; ++s)
  {
    now.start();
    for (int i = 0; i < RUNS_PER_SAMPLE; ++i)
      run(i);
    samples.append(now.elapsed() / RUNS_PER_SAMPLE);
  }
  Designar::insertion_sort(samples);
  return samples[SAMPLES / 2];
}

static void measure_bestiary(int extra_entries)
{
  Bestiary trie_bestiary;
  Designar::DynArray<std::string> linear_terms;
  for (int i = 0; i < trie_bestiary.size(); ++i)
    linear_terms.append(Bestiary::normalize(trie_bestiary[i].name));

  Designar::DynArray<std::string> generated_names;
  for (int i = 0; i < extra_entries; ++i)
  {
    const std::string name = "leyenda_capitulo_" + std::to_string(i);
    generated_names.append(name);
  }
  for (Designar::nat_t i = 0; i < generated_names.size(); ++i)
  {
    Designar::DynArray<std::string> aliases;
    aliases.append(generated_names[i]);
    trie_bestiary.add_entry(
      BestiaryEntry{generated_names[i].c_str(), generated_names[i].c_str(), "Zona", "Clave", "Lore", BestiaryCategory::Enemy, 50, 20},
      aliases);
    linear_terms.append(generated_names[i]);
  }

  const char * const queries[] = {"sil", "gui", "esq", "zzz", "leyenda_capitulo_7", "inexistente"};
  constexpr int Q = 6;
  int sink = 0;

  const double trie_ns = median_ns([&](int run) {
    const std::string q(queries[run % Q]);
    const Designar::DynArray<int> hits = trie_bestiary.search_prefix(q);
    sink += static_cast<int>(hits.size());
  });

  const double linear_ns = median_ns([&](int run) {
    const std::string q(queries[run % Q]);
    int matches = 0;
    for (Designar::nat_t i = 0; i < linear_terms.size(); ++i)
      if (linear_terms[i].size() >= q.size() && linear_terms[i].compare(0, q.size(), q) == 0)
        ++matches;
    sink += matches;
  });

  std::cout << trie_bestiary.size() << " entries, ns per prefix query: Designar::Trie " << trie_ns
            << ", linear DynArray scan " << linear_ns
            << " (" << (sink & 1) << ")\n";
}

int main()
{
  measure_bestiary(0);
  measure_bestiary(95);
  return 0;
}
