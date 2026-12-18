// J-022: BossRecords sorting (quicksort vs merge_sort vs heap_sort) and O(lg n) rank lookup
// (RankedAVLTree::position / select vs sorting) at 20 and 200 records.
#include <iostream>
#include <string>

#include <array.hpp>
#include <avltree.hpp>
#include <now.hpp>
#include <sort.hpp>

#include <core/progression/boss_records.hpp>

static constexpr int SAMPLES = 101;
static constexpr int RUNS_PER_SAMPLE = 200;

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

static void measure_records(int count)
{
  BossRecords records;
  Designar::DynArray<BossRecord> base;
  for (int i = 0; i < count; ++i)
  {
    const float dur = 45.f + static_cast<float>((i * 37) % 180);
    const int dmg = (i * 29) % 240;
    const int deaths = i % 3;
    records.add("El Silbón", "Jugador_" + std::to_string(i), dur, dmg, deaths);
  }
  base = records.sorted(RecordSort::Fastest); // Unsorted by score for realistic sort tests.

  int sink = 0;
  HigherBossScore cmp;

  const double quick_ns = median_ns([&](int) {
    Designar::DynArray<BossRecord> copy(base);
    Designar::quicksort(copy, cmp);
    sink += copy[0].score;
  });

  const double merge_ns = median_ns([&](int) {
    Designar::DynArray<BossRecord> copy(base);
    Designar::merge_sort(copy, cmp);
    sink += copy[0].score;
  });

  const double heap_ns = median_ns([&](int) {
    Designar::DynArray<BossRecord> copy(base);
    Designar::heap_sort(copy, cmp);
    sink += copy[0].score;
  });

  const BossRecord probe = base[static_cast<Designar::nat_t>(count / 2)];
  const double ranked_avl_ns = median_ns([&](int run) {
    BossRecord out;
    records.kth_best(run % count, out);
    sink += records.rank_of(probe) + out.score;
  });

  std::cout << count << " records, ns per op: quicksort " << quick_ns
            << ", merge_sort " << merge_ns
            << ", heap_sort " << heap_ns
            << ", RankedAVLTree(rank+select) " << ranked_avl_ns
            << " (" << (sink & 1) << ")\n";
}

int main()
{
  measure_records(20);
  measure_records(200);
  return 0;
}
