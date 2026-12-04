// J-017: priority selection of El Silbón's boss attacks with DeSiGNAR's FixedHeap.
// Compares FixedHeap against DynHeap, sorting a DynArray with insertion_sort, and a linear scan,
// at the expected kit size (7 attacks) and ten times that (70 candidates).
#include <cmath>
#include <iostream>

#include <array.hpp>
#include <heap.hpp>
#include <now.hpp>
#include <sort.hpp>

#include <core/ai/silbon_ai.hpp>

static constexpr int SAMPLES = 101;
static constexpr int RUNS_PER_SAMPLE = 2000;

static volatile float volatile_distance = 3.2f;

template <class Run>
static double median_ns(Run run)
{
  Designar::DynArray<double> samples;
  Designar::Now now(Designar::Now::Precision::NANOSECONDS);

  for (int sample = 0; sample < SAMPLES; ++sample)
  {
    now.start();
    for (int i = 0; i < RUNS_PER_SAMPLE; ++i)
      run(i);
    samples.append(now.elapsed() / RUNS_PER_SAMPLE);
  }

  Designar::insertion_sort(samples);
  return samples[SAMPLES / 2];
}

template <Designar::nat_t CAP>
static void measure_priority(int count)
{
  Designar::DynArray<SilbonCandidate> pool;
  for (int i = 0; i < count; ++i)
    pool.append(SilbonCandidate{static_cast<EnemyAction>(i % 7), 40.f + static_cast<float>((i * 37) % 60)});

  Designar::FixedHeap<SilbonCandidate, HigherAttackPriority, CAP> fixed_heap;
  Designar::DynHeap<SilbonCandidate, HigherAttackPriority> dyn_heap;
  Designar::DynArray<SilbonCandidate> sortable;
  HigherAttackPriority higher;

  int sink = 0;

  const double fixed_ns = median_ns([&](int run) {
    const float bias = static_cast<float>(run & 7) * 0.1f + (volatile_distance - 3.2f);
    fixed_heap.clear();
    for (int i = 0; i < count; ++i)
    {
      SilbonCandidate c = pool[i];
      c.priority += bias * static_cast<float>((i & 3) + 1);
      fixed_heap.insert(c);
    }
    sink += static_cast<int>(fixed_heap.top().action);
  });

  const double dyn_ns = median_ns([&](int run) {
    const float bias = static_cast<float>(run & 7) * 0.1f + (volatile_distance - 3.2f);
    dyn_heap.clear();
    for (int i = 0; i < count; ++i)
    {
      SilbonCandidate c = pool[i];
      c.priority += bias * static_cast<float>((i & 3) + 1);
      dyn_heap.insert(c);
    }
    sink += static_cast<int>(dyn_heap.top().action);
  });

  const double sort_ns = median_ns([&](int run) {
    const float bias = static_cast<float>(run & 7) * 0.1f + (volatile_distance - 3.2f);
    sortable.clear();
    for (int i = 0; i < count; ++i)
    {
      SilbonCandidate c = pool[i];
      c.priority += bias * static_cast<float>((i & 3) + 1);
      sortable.append(c);
    }
    Designar::insertion_sort(sortable, higher);
    sink += static_cast<int>(sortable[0].action);
  });

  const double linear_ns = median_ns([&](int run) {
    const float bias = static_cast<float>(run & 7) * 0.1f + (volatile_distance - 3.2f);
    SilbonCandidate best = pool[0];
    best.priority += bias;
    for (int i = 1; i < count; ++i)
    {
      SilbonCandidate c = pool[i];
      c.priority += bias * static_cast<float>((i & 3) + 1);
      if (higher(c, best))
        best = c;
    }
    sink += static_cast<int>(best.action);
  });

  std::cout << count << " candidates, ns per query: FixedHeap " << fixed_ns
            << ", DynHeap " << dyn_ns
            << ", DynArray+insertion_sort " << sort_ns
            << ", linear max " << linear_ns
            << " (" << (sink & 1) << ")\n";
}

static void measure_real_silbon()
{
  SilbonAI ai;
  ai.check_phase_transition(0.25f); // Phase 3: all 7 attacks unlocked.
  int sink = 0;
  const double real_ns = median_ns([&](int) {
    sink += static_cast<int>(ai.select_attack(volatile_distance));
  });
  std::cout << "SilbonAI::select_attack (Phase 3, 7 attacks): " << real_ns
            << " ns per decision (" << (sink & 1) << ")\n";
}

int main()
{
  measure_priority<7>(7);
  measure_priority<70>(70);
  measure_real_silbon();
  return 0;
}
